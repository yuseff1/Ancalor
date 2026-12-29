#include <jni.h>
#include <sched.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ancalor/emotion_parser.hpp"
#include "ancalor/result.hpp"
#include "ancalor/sentence_chunker.hpp"
#include "ancalor/spsc_ring_buffer.hpp"
#include "ancalor/state_machine.hpp"
#include "ancalor/vision_trigger.hpp"
#include "llama.h"
#include "piper.h"
#include "whisper.h"

namespace ancalor::jni {
namespace {

struct WhisperDeleter {
  void operator()(whisper_context* ctx) const noexcept {
    if (ctx != nullptr) {
      whisper_free(ctx);
    }
  }
};
struct LlamaModelDeleter {
  void operator()(llama_model* m) const noexcept {
    if (m != nullptr) {
      llama_model_free(m);
    }
  }
};
struct LlamaContextDeleter {
  void operator()(llama_context* c) const noexcept {
    if (c != nullptr) {
      llama_free(c);
    }
  }
};
struct LlamaSamplerDeleter {
  void operator()(llama_sampler* s) const noexcept {
    if (s != nullptr) {
      llama_sampler_free(s);
    }
  }
};
struct LlamaBatchDeleter {
  void operator()(llama_batch_ext* b) const noexcept {
    if (b != nullptr) {
      llama_batch_ext_free(b);
    }
  }
};
struct PiperDeleter {
  void operator()(piper_synthesizer* p) const noexcept {
    if (p != nullptr) {
      piper_free(p);
    }
  }
};

using WhisperPtr = std::unique_ptr<whisper_context, WhisperDeleter>;
using LlamaModelPtr = std::unique_ptr<llama_model, LlamaModelDeleter>;
using LlamaContextPtr = std::unique_ptr<llama_context, LlamaContextDeleter>;
using LlamaSamplerPtr = std::unique_ptr<llama_sampler, LlamaSamplerDeleter>;
using LlamaBatchPtr = std::unique_ptr<llama_batch_ext, LlamaBatchDeleter>;
using PiperPtr = std::unique_ptr<piper_synthesizer, PiperDeleter>;

void pin_big_cores() noexcept {
  cpu_set_t set;
  CPU_ZERO(&set);
  CPU_SET(6, &set);
  CPU_SET(7, &set);
  (void)sched_setaffinity(0, sizeof(set), &set);
}

std::vector<llama_token> tokenize_text(const llama_vocab* vocab, std::string_view text,
                                       bool add_special, bool parse_special) {
  const int32_t est = -llama_tokenize(vocab, text.data(), static_cast<int32_t>(text.size()),
                                      nullptr, 0, add_special, parse_special);
  if (est <= 0) {
    return {};
  }
  std::vector<llama_token> tokens(static_cast<std::size_t>(est));
  const int32_t got =
      llama_tokenize(vocab, text.data(), static_cast<int32_t>(text.size()), tokens.data(),
                     static_cast<int32_t>(tokens.size()), add_special, parse_special);
  if (got < 0) {
    return {};
  }
  tokens.resize(static_cast<std::size_t>(got));
  return tokens;
}

std::string token_to_string(const llama_vocab* vocab, llama_token token) {
  std::string buf(64, '\0');
  const int32_t n =
      llama_token_to_piece(vocab, token, buf.data(), static_cast<int32_t>(buf.size()), 0, true);
  if (n < 0) {
    buf.resize(static_cast<std::size_t>(-n));
    const int32_t n2 =
        llama_token_to_piece(vocab, token, buf.data(), static_cast<int32_t>(buf.size()), 0, true);
    if (n2 <= 0) {
      return {};
    }
    buf.resize(static_cast<std::size_t>(n2));
    return buf;
  }
  buf.resize(static_cast<std::size_t>(n));
  return buf;
}

Status decode_tokens(llama_context* ctx, llama_batch_ext* batch,
                     const std::vector<llama_token>& tokens, int32_t start_pos) {
  llama_batch_ext_clear(batch);
  for (std::size_t i = 0; i < tokens.size(); ++i) {
    const int32_t idx = llama_batch_ext_add_token(batch, 0, tokens[i]);
    if (idx < 0) {
      return Error{ErrorCode::kEngineError, "llama_batch_ext_add_token failed"};
    }
    const llama_pos pos = start_pos + static_cast<llama_pos>(i);
    (void)llama_batch_ext_set_pos(batch, idx, &pos);
    (void)llama_batch_ext_set_output_logits(batch, idx, i + 1 == tokens.size());
  }
  const int32_t rc = llama_process(ctx, LLAMA_PROCESS_TYPE_DECODE, batch);
  if (rc != 0) {
    return Error{ErrorCode::kEngineError, "llama_process failed: " + std::to_string(rc)};
  }
  return Unit{};
}

std::string jstring_to_std(JNIEnv* env, jstring s) {
  if (s == nullptr) {
    return {};
  }
  const char* chars = env->GetStringUTFChars(s, nullptr);
  if (chars == nullptr) {
    return {};
  }
  std::string out(chars);
  env->ReleaseStringUTFChars(s, chars);
  return out;
}

struct AncalorSession {
  WhisperPtr whisper;
  LlamaModelPtr llama_model_ptr;
  LlamaContextPtr llama_ctx;
  LlamaSamplerPtr sampler;
  LlamaBatchPtr batch;
  PiperPtr piper;
  const llama_vocab* vocab{nullptr};
  int32_t n_sys_tokens{0};

  SpscRingBuffer<std::int16_t> ring_buffer{65536};
  OrchestratorStateMachine sm;
  EmotionParser emotion_parser;
  SentenceChunker chunker{2, 2};
  std::atomic<bool> cancel_requested{false};

  std::vector<std::int16_t> last_pcm_out;
  std::string last_reply;
  std::string last_emotion{"neutral"};
  double last_stt_ms{0.0};
  double last_total_ms{0.0};
  bool last_vision_triggered{false};
};

}  // namespace
}  // namespace ancalor::jni

extern "C" {

JNIEXPORT jlong JNICALL
Java_com_ancalor_app_NativeBridge_nativeCreate(JNIEnv* env, jobject /*thiz*/, jstring j_whisper,
                                               jstring j_llama, jstring j_piper, jstring j_espeak) {
  using namespace ancalor::jni;
  pin_big_cores();

  auto session = std::make_unique<AncalorSession>();

  const std::string whisper_path = jstring_to_std(env, j_whisper);
  const std::string llama_path = jstring_to_std(env, j_llama);
  const std::string piper_path = jstring_to_std(env, j_piper);
  const std::string espeak_path = jstring_to_std(env, j_espeak);

  whisper_context_params wcp = whisper_context_default_params();
  wcp.use_gpu = false;
  session->whisper.reset(whisper_init_from_file_with_params(whisper_path.c_str(), wcp));
  if (!session->whisper) {
    return 0;
  }

  llama_backend_init();
  llama_model_params mparams = llama_model_default_params();
  session->llama_model_ptr.reset(llama_model_load_from_file(llama_path.c_str(), mparams));
  if (!session->llama_model_ptr) {
    return 0;
  }

  llama_context_params cparams = llama_context_default_params();
  cparams.n_ctx = 512;
  cparams.n_batch = 64;
  cparams.n_threads = 2;
  cparams.n_threads_batch = 2;
  session->llama_ctx.reset(llama_init_from_model(session->llama_model_ptr.get(), cparams));
  if (!session->llama_ctx) {
    return 0;
  }

  session->vocab = llama_model_get_vocab(session->llama_model_ptr.get());
  session->sampler.reset(llama_sampler_chain_init(llama_sampler_chain_default_params()));
  llama_sampler_chain_add(session->sampler.get(), llama_sampler_init_greedy());
  session->batch.reset(llama_batch_ext_init(session->llama_ctx.get()));
  if (!session->batch) {
    return 0;
  }

  const std::string sys_prompt =
      "<|begin_of_text|><|start_header_id|>system<|end_header_id|>\n\n"
      "You are Ancalor, a helpful voice companion. "
      "Always start with [happy] then reply in one short sentence, like: "
      "[happy] Good morning, I am doing great!<|eot_id|>";
  const auto sys_tokens = tokenize_text(session->vocab, sys_prompt, false, true);
  if (!decode_tokens(session->llama_ctx.get(), session->batch.get(), sys_tokens, 0)) {
    return 0;
  }
  session->n_sys_tokens = static_cast<int32_t>(sys_tokens.size());

  session->piper.reset(piper_create(piper_path.c_str(), nullptr, espeak_path.c_str()));
  if (!session->piper) {
    return 0;
  }

  return reinterpret_cast<jlong>(session.release());
}

JNIEXPORT void JNICALL Java_com_ancalor_app_NativeBridge_nativeDestroy(JNIEnv* /*env*/,
                                                                       jobject /*thiz*/,
                                                                       jlong handle) {
  auto* session = reinterpret_cast<ancalor::jni::AncalorSession*>(handle);
  delete session;
}

JNIEXPORT void JNICALL Java_com_ancalor_app_NativeBridge_nativeBargeIn(JNIEnv* /*env*/,
                                                                       jobject /*thiz*/,
                                                                       jlong handle) {
  auto* session = reinterpret_cast<ancalor::jni::AncalorSession*>(handle);
  if (session == nullptr) {
    return;
  }
  session->cancel_requested.store(true, std::memory_order_release);
  session->ring_buffer.clear();
  (void)session->sm.on_event(ancalor::Event::kBargeIn);
}

JNIEXPORT jboolean JNICALL Java_com_ancalor_app_NativeBridge_nativeProcessTurn(
    JNIEnv* env, jobject /*thiz*/, jlong handle, jshortArray j_pcm16) {
  using namespace ancalor;
  using namespace ancalor::jni;
  auto* session = reinterpret_cast<AncalorSession*>(handle);
  if (session == nullptr || j_pcm16 == nullptr) {
    return JNI_FALSE;
  }
  pin_big_cores();
  session->cancel_requested.store(false, std::memory_order_release);
  session->last_pcm_out.clear();
  session->last_reply.clear();
  session->last_vision_triggered = false;

  const jsize len = env->GetArrayLength(j_pcm16);
  std::vector<std::int16_t> pcm16(static_cast<std::size_t>(len));
  env->GetShortArrayRegion(j_pcm16, 0, len, pcm16.data());

  session->ring_buffer.clear();
  const std::size_t pushed = session->ring_buffer.push(pcm16);
  std::vector<std::int16_t> drained(pushed);
  (void)session->ring_buffer.pop(drained);

  std::vector<float> pcmf32(drained.size());
  for (std::size_t i = 0; i < drained.size(); ++i) {
    pcmf32[i] = static_cast<float>(drained[i]) / 32768.0F;
  }

  (void)session->sm.on_event(Event::kReset);
  (void)session->sm.on_event(Event::kSpeechStart);
  const auto t0 = std::chrono::steady_clock::now();
  (void)session->sm.on_event(Event::kSpeechEnd, t0);

  whisper_full_params wparams = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
  wparams.n_threads = 2;
  wparams.language = "en";
  wparams.no_timestamps = false;
  wparams.suppress_nst = true;
  wparams.no_context = true;
  wparams.single_segment = false;
  wparams.max_tokens = 32;
  wparams.temperature_inc = 0.0F;
  wparams.audio_ctx = 192;
  wparams.vad = false;

  if (whisper_full(session->whisper.get(), wparams, pcmf32.data(),
                   static_cast<int>(pcmf32.size())) != 0) {
    return JNI_FALSE;
  }

  std::string transcript;
  const int n_seg = whisper_full_n_segments(session->whisper.get());
  for (int i = 0; i < n_seg; ++i) {
    transcript += whisper_full_get_segment_text(session->whisper.get(), i);
  }
  const auto t_stt = std::chrono::steady_clock::now();
  if (transcript.empty() || session->cancel_requested.load(std::memory_order_acquire)) {
    (void)session->sm.on_event(Event::kTranscriptEmpty, t_stt);
    return JNI_FALSE;
  }
  (void)session->sm.on_event(Event::kTranscriptReady, t_stt);
  session->last_vision_triggered = should_trigger_vision(transcript);

  (void)llama_memory_seq_rm(llama_get_memory(session->llama_ctx.get()), 0, session->n_sys_tokens,
                            -1);
  llama_sampler_reset(session->sampler.get());

  const std::string user_turn = "<|start_header_id|>user<|end_header_id|>\n\n" + transcript +
                                "<|eot_id|><|start_header_id|>assistant<|end_header_id|>\n\n";
  const auto user_tokens = tokenize_text(session->vocab, user_turn, false, true);
  if (!decode_tokens(session->llama_ctx.get(), session->batch.get(), user_tokens,
                     session->n_sys_tokens)) {
    return JNI_FALSE;
  }

  int32_t cur_pos = session->n_sys_tokens + static_cast<int32_t>(user_tokens.size());
  session->emotion_parser.reset();
  session->chunker.reset();

  std::string first_chunk;
  for (int step = 0; step < 32; ++step) {
    if (session->cancel_requested.load(std::memory_order_acquire)) {
      return JNI_FALSE;
    }
    const llama_token tok =
        llama_sampler_sample(session->sampler.get(), session->llama_ctx.get(), -1);
    if (llama_vocab_is_eog(session->vocab, tok)) {
      break;
    }
    const std::string piece = token_to_string(session->vocab, tok);
    const std::string spoken = session->emotion_parser.feed(piece);
    const auto chunks = session->chunker.feed(spoken);
    if (!chunks.empty()) {
      first_chunk = chunks.front();
      break;
    }
    if (!decode_tokens(session->llama_ctx.get(), session->batch.get(), {tok}, cur_pos++)) {
      return JNI_FALSE;
    }
  }
  if (first_chunk.empty()) {
    const auto rem = session->emotion_parser.finish();
    auto chunks = session->chunker.feed(rem);
    auto tail = session->chunker.finish();
    chunks.insert(chunks.end(), tail.begin(), tail.end());
    if (!chunks.empty()) {
      first_chunk = chunks.front();
    }
  }
  if (first_chunk.empty() || session->cancel_requested.load(std::memory_order_acquire)) {
    return JNI_FALSE;
  }

  const piper_synthesize_options opts = piper_default_synthesize_options(session->piper.get());
  if (piper_synthesize_start(session->piper.get(), first_chunk.c_str(), &opts) != PIPER_OK) {
    return JNI_FALSE;
  }
  piper_audio_chunk chunk{};
  int st = piper_synthesize_next(session->piper.get(), &chunk);
  if (st < 0) {
    return JNI_FALSE;
  }
  const auto t_audio = std::chrono::steady_clock::now();
  (void)session->sm.on_event(Event::kFirstAudioReady, t_audio);

  auto append_chunk = [&](const piper_audio_chunk& c) {
    const std::size_t base = session->last_pcm_out.size();
    session->last_pcm_out.resize(base + c.num_samples);
    for (std::size_t i = 0; i < c.num_samples; ++i) {
      const float clamped = std::clamp(c.samples[i], -1.0F, 1.0F);
      session->last_pcm_out[base + i] = static_cast<std::int16_t>(clamped * 32767.0F);
    }
  };
  append_chunk(chunk);
  while (st != PIPER_DONE && !session->cancel_requested.load(std::memory_order_acquire)) {
    st = piper_synthesize_next(session->piper.get(), &chunk);
    if (st < 0) {
      break;
    }
    append_chunk(chunk);
  }

  session->last_reply = first_chunk;
  session->last_emotion = std::string(emotion_to_string(session->emotion_parser.emotion()));
  session->last_stt_ms = session->sm.last_timings().stt_ms().value_or(0.0);
  session->last_total_ms =
      session->sm.last_timings().end_of_speech_to_first_audio_ms().value_or(0.0);
  (void)session->sm.on_event(Event::kPlaybackComplete);
  return JNI_TRUE;
}

JNIEXPORT jshortArray JNICALL Java_com_ancalor_app_NativeBridge_nativeGetLastPcm(JNIEnv* env,
                                                                                 jobject /*thiz*/,
                                                                                 jlong handle) {
  auto* session = reinterpret_cast<ancalor::jni::AncalorSession*>(handle);
  if (session == nullptr) {
    return nullptr;
  }
  jshortArray arr = env->NewShortArray(static_cast<jsize>(session->last_pcm_out.size()));
  if (arr != nullptr && !session->last_pcm_out.empty()) {
    env->SetShortArrayRegion(arr, 0, static_cast<jsize>(session->last_pcm_out.size()),
                             session->last_pcm_out.data());
  }
  return arr;
}

JNIEXPORT jstring JNICALL Java_com_ancalor_app_NativeBridge_nativeGetLastReply(JNIEnv* env,
                                                                               jobject /*thiz*/,
                                                                               jlong handle) {
  auto* session = reinterpret_cast<ancalor::jni::AncalorSession*>(handle);
  return env->NewStringUTF(session != nullptr ? session->last_reply.c_str() : "");
}

JNIEXPORT jdouble JNICALL Java_com_ancalor_app_NativeBridge_nativeGetLastTotalMs(JNIEnv* /*env*/,
                                                                                 jobject /*thiz*/,
                                                                                 jlong handle) {
  auto* session = reinterpret_cast<ancalor::jni::AncalorSession*>(handle);
  return session != nullptr ? session->last_total_ms : 0.0;
}

JNIEXPORT jdouble JNICALL Java_com_ancalor_app_NativeBridge_nativeGetLastSttMs(JNIEnv* /*env*/,
                                                                               jobject /*thiz*/,
                                                                               jlong handle) {
  auto* session = reinterpret_cast<ancalor::jni::AncalorSession*>(handle);
  return session != nullptr ? session->last_stt_ms : 0.0;
}

}  // extern "C"
