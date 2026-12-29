#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "ancalor/emotion_parser.hpp"
#include "ancalor/result.hpp"
#include "ancalor/sentence_chunker.hpp"
#include "ancalor/spsc_ring_buffer.hpp"
#include "ancalor/state_machine.hpp"
#include "llama.h"
#include "piper.h"
#include "whisper.h"

namespace ancalor::native {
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

// Loads a 16-bit mono PCM WAV file into int16 samples (skips header to "data" chunk).
Result<std::vector<std::int16_t>> load_pcm16_wav(const std::string& path) {
  std::ifstream file(path, std::ios::binary);
  if (!file.is_open()) {
    return Error{ErrorCode::kIoError, "failed to open WAV: " + path};
  }
  std::vector<char> bytes((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
  if (bytes.size() < 44) {
    return Error{ErrorCode::kParseError, "WAV file too small: " + path};
  }

  std::size_t pos = 12;
  while (pos + 8 <= bytes.size()) {
    const std::string_view tag(bytes.data() + pos, 4);
    std::uint32_t chunk_size = 0;
    std::memcpy(&chunk_size, bytes.data() + pos + 4, sizeof(chunk_size));
    pos += 8;
    if (tag == "data") {
      const std::size_t avail = std::min<std::size_t>(chunk_size, bytes.size() - pos);
      const std::size_t samples = avail / sizeof(std::int16_t);
      std::vector<std::int16_t> pcm(samples);
      std::memcpy(pcm.data(), bytes.data() + pos, samples * sizeof(std::int16_t));
      return pcm;
    }
    pos += chunk_size;
  }
  return Error{ErrorCode::kParseError, "no data chunk in WAV: " + path};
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
    return Error{ErrorCode::kEngineError, "llama_process failed with code " + std::to_string(rc)};
  }
  return Unit{};
}

struct FirstAudioResult {
  std::size_t first_samples{0};
  std::chrono::steady_clock::time_point first_audio_time;
};

Result<FirstAudioResult> synthesize_first_chunk(piper_synthesizer* piper, const std::string& text) {
  const piper_synthesize_options opts = piper_default_synthesize_options(piper);
  if (piper_synthesize_start(piper, text.c_str(), &opts) != PIPER_OK) {
    return Error{ErrorCode::kEngineError, "piper_synthesize_start failed"};
  }
  piper_audio_chunk chunk{};
  const int st = piper_synthesize_next(piper, &chunk);
  if (st < 0) {
    return Error{ErrorCode::kEngineError, "piper_synthesize_next failed"};
  }
  const auto first_time = std::chrono::steady_clock::now();
  const std::size_t first_samples = chunk.num_samples;
  int cur = st;
  while (cur != PIPER_DONE) {
    cur = piper_synthesize_next(piper, &chunk);
    if (cur < 0) {
      break;
    }
  }
  return FirstAudioResult{.first_samples = first_samples, .first_audio_time = first_time};
}

double percentile(std::vector<double> vals, double p) {
  if (vals.empty()) {
    return 0.0;
  }
  std::sort(vals.begin(), vals.end());
  const auto idx = std::min<std::size_t>(
      vals.size() - 1,
      static_cast<std::size_t>(p * static_cast<double>(vals.size()) + 0.999999) - 1);
  return vals[idx];
}

struct CliArgs {
  std::string whisper_model;
  std::string vad_model;
  std::string llama_model_path;
  std::string piper_model;
  std::string espeak_data;
  std::vector<std::string> wav_files;
  int runs{20};
  int audio_ctx{256};
};

}  // namespace

int run_voice_loop(const CliArgs& args) {
  // 1. Load Whisper + Silero VAD
  whisper_context_params wcp = whisper_context_default_params();
  wcp.use_gpu = false;
  WhisperPtr whisper(whisper_init_from_file_with_params(args.whisper_model.c_str(), wcp));
  if (!whisper) {
    std::cerr << "ERROR: failed to load whisper model\n";
    return 1;
  }

  // 2. Load Llama (Qwen3VL-2B Q4_K_M) + pre-evaluate cached system prompt
  llama_backend_init();
  llama_model_params mparams = llama_model_default_params();
  LlamaModelPtr model(llama_model_load_from_file(args.llama_model_path.c_str(), mparams));
  if (!model) {
    std::cerr << "ERROR: failed to load llama model\n";
    return 1;
  }
  llama_context_params cparams = llama_context_default_params();
  cparams.n_ctx = 512;
  cparams.n_batch = 64;
  cparams.n_threads = 2;
  cparams.n_threads_batch = 2;
  LlamaContextPtr lctx(llama_init_from_model(model.get(), cparams));
  if (!lctx) {
    std::cerr << "ERROR: failed to create llama context\n";
    return 1;
  }

  const llama_vocab* vocab = llama_model_get_vocab(model.get());
  LlamaSamplerPtr sampler(llama_sampler_chain_init(llama_sampler_chain_default_params()));
  llama_sampler_chain_add(sampler.get(), llama_sampler_init_greedy());
  LlamaBatchPtr batch(llama_batch_ext_init(lctx.get()));
  if (!batch) {
    std::cerr << "ERROR: failed to init llama_batch_ext\n";
    return 1;
  }

  const std::string sys_prompt =
      "<|begin_of_text|><|start_header_id|>system<|end_header_id|>\n\n"
      "You are Ancalor, a helpful voice companion. "
      "Always start with [happy] then reply in one short sentence, like: "
      "[happy] Good morning, I am doing great!<|eot_id|>";
  const auto sys_tokens = tokenize_text(vocab, sys_prompt, false, true);
  if (const auto st = decode_tokens(lctx.get(), batch.get(), sys_tokens, 0); !st) {
    std::cerr << "ERROR: " << st.error().message << "\n";
    return 1;
  }
  const auto n_sys_tokens = static_cast<int32_t>(sys_tokens.size());

  // 3. Load Piper TTS
  PiperPtr piper(piper_create(args.piper_model.c_str(), nullptr, args.espeak_data.c_str()));
  if (!piper) {
    std::cerr << "ERROR: failed to load piper model\n";
    return 1;
  }

  // Preload WAV inputs
  std::vector<std::vector<std::int16_t>> wav_pcms;
  for (const auto& wf : args.wav_files) {
    auto pcm = load_pcm16_wav(wf);
    if (!pcm) {
      std::cerr << "ERROR: " << pcm.error().message << "\n";
      return 1;
    }
    wav_pcms.push_back(std::move(pcm).value());
  }

  SpscRingBuffer<std::int16_t> audio_rb(65536);
  OrchestratorStateMachine sm;
  EmotionParser emotion_parser;
  SentenceChunker chunker(2, 2);

  std::vector<double> stt_latencies;
  std::vector<double> llm_tts_latencies;
  std::vector<double> total_latencies;

  std::cout << "=== Phase 3 Voice Loop Benchmark (N=" << args.runs << ", ac=" << args.audio_ctx
            << ", +1 warmup) ===\n";

  for (int iter = -1; iter < args.runs; ++iter) {
    const int turn = iter < 0 ? 0 : iter;
    const auto& pcm16 = wav_pcms[static_cast<std::size_t>(turn) % wav_pcms.size()];
    audio_rb.clear();
    const std::size_t pushed = audio_rb.push(pcm16);
    if (pushed != pcm16.size()) {
      std::cerr << "WARN: ring buffer truncated audio\n";
    }

    (void)sm.on_event(Event::kReset);
    (void)sm.on_event(Event::kSpeechStart);

    // Drain ring buffer into float32 PCM (simulating end-of-speech handoff)
    std::vector<std::int16_t> drained(pushed);
    (void)audio_rb.pop(drained);
    std::vector<float> pcmf32(drained.size());
    for (std::size_t i = 0; i < drained.size(); ++i) {
      pcmf32[i] = static_cast<float>(drained[i]) / 32768.0F;
    }

    // End of user speech -> t0
    const auto t0 = std::chrono::steady_clock::now();
    (void)sm.on_event(Event::kSpeechEnd, t0);

    // Stage 1: Whisper STT (2 threads matching taskset -c 6,7 big cores; zero spin-barrier
    // contention)
    whisper_full_params wparams = whisper_full_default_params(WHISPER_SAMPLING_GREEDY);
    wparams.n_threads = 2;
    wparams.language = "en";
    wparams.no_timestamps = false;
    wparams.suppress_nst = true;
    wparams.no_context = true;
    wparams.single_segment = false;
    wparams.max_tokens = 32;
    wparams.temperature_inc = 0.0F;
    wparams.print_special = false;
    wparams.print_progress = false;
    wparams.print_realtime = false;
    wparams.print_timestamps = false;
    wparams.audio_ctx = args.audio_ctx;
    wparams.vad = false;

    if (whisper_full(whisper.get(), wparams, pcmf32.data(), static_cast<int>(pcmf32.size())) != 0) {
      std::cerr << "ERROR: whisper_full failed\n";
      return 1;
    }

    std::string transcript;
    const int n_seg = whisper_full_n_segments(whisper.get());
    for (int i = 0; i < n_seg; ++i) {
      transcript += whisper_full_get_segment_text(whisper.get(), i);
    }

    const auto t_stt = std::chrono::steady_clock::now();
    if (transcript.empty()) {
      (void)sm.on_event(Event::kTranscriptEmpty, t_stt);
      continue;
    }
    (void)sm.on_event(Event::kTranscriptReady, t_stt);

    // Stage 2 + 3: LLM streaming (cached system KV) -> EmotionParser -> SentenceChunker -> Piper
    (void)llama_memory_seq_rm(llama_get_memory(lctx.get()), 0, n_sys_tokens, -1);
    llama_sampler_reset(sampler.get());

    const std::string user_turn = "<|start_header_id|>user<|end_header_id|>\n\n" + transcript +
                                  "<|eot_id|><|start_header_id|>assistant<|end_header_id|>\n\n";
    const auto user_tokens = tokenize_text(vocab, user_turn, false, true);
    const auto t_p0 = std::chrono::steady_clock::now();
    if (const auto st = decode_tokens(lctx.get(), batch.get(), user_tokens, n_sys_tokens); !st) {
      std::cerr << "ERROR: " << st.error().message << "\n";
      return 1;
    }
    const auto t_p1 = std::chrono::steady_clock::now();

    int32_t cur_pos = n_sys_tokens + static_cast<int32_t>(user_tokens.size());
    emotion_parser.reset();
    chunker.reset();
    bool first_audio_emitted = false;
    std::string first_chunk_text;
    std::size_t first_pcm_samples = 0;
    double llm_prompt_ms = std::chrono::duration<double, std::milli>(t_p1 - t_p0).count();
    double llm_gen_ms = 0.0;
    double tts_ms = 0.0;
    int gen_tokens = 0;

    for (int step = 0; step < 32 && !first_audio_emitted; ++step) {
      const llama_token tok = llama_sampler_sample(sampler.get(), lctx.get(), -1);
      ++gen_tokens;
      if (llama_vocab_is_eog(vocab, tok)) {
        break;
      }
      const std::string piece = token_to_string(vocab, tok);
      const std::string spoken_delta = emotion_parser.feed(piece);
      const auto chunks = chunker.feed(spoken_delta);
      if (!chunks.empty()) {
        const auto t_g1 = std::chrono::steady_clock::now();
        llm_gen_ms = std::chrono::duration<double, std::milli>(t_g1 - t_p1).count();
        first_chunk_text = chunks.front();
        const auto pcm_res = synthesize_first_chunk(piper.get(), first_chunk_text);
        if (!pcm_res) {
          std::cerr << "ERROR: " << pcm_res.error().message << "\n";
          return 1;
        }
        tts_ms = std::chrono::duration<double, std::milli>(pcm_res.value().first_audio_time - t_g1)
                     .count();
        first_pcm_samples = pcm_res.value().first_samples;
        (void)sm.on_event(Event::kFirstAudioReady, pcm_res.value().first_audio_time);
        first_audio_emitted = true;
        break;
      }
      if (const auto st = decode_tokens(lctx.get(), batch.get(), {tok}, cur_pos++); !st) {
        std::cerr << "ERROR: " << st.error().message << "\n";
        return 1;
      }
    }

    if (!first_audio_emitted) {
      const auto t_g1 = std::chrono::steady_clock::now();
      llm_gen_ms = std::chrono::duration<double, std::milli>(t_g1 - t_p1).count();
      const auto rem_text = emotion_parser.finish();
      auto chunks = chunker.feed(rem_text);
      auto tail = chunker.finish();
      chunks.insert(chunks.end(), tail.begin(), tail.end());
      if (!chunks.empty()) {
        first_chunk_text = chunks.front();
        const auto pcm_res = synthesize_first_chunk(piper.get(), first_chunk_text);
        if (pcm_res) {
          tts_ms =
              std::chrono::duration<double, std::milli>(pcm_res.value().first_audio_time - t_g1)
                  .count();
          first_pcm_samples = pcm_res.value().first_samples;
          (void)sm.on_event(Event::kFirstAudioReady, pcm_res.value().first_audio_time);
          first_audio_emitted = true;
        }
      }
    }

    if (first_audio_emitted) {
      const double stt_ms = sm.last_timings().stt_ms().value_or(0.0);
      const double llm_tts_ms = sm.last_timings().llm_plus_tts_first_audio_ms().value_or(0.0);
      const double tot_ms = sm.last_timings().end_of_speech_to_first_audio_ms().value_or(0.0);
      if (iter >= 0) {
        stt_latencies.push_back(stt_ms);
        llm_tts_latencies.push_back(llm_tts_ms);
        total_latencies.push_back(tot_ms);
        std::printf(
            "turn=%02d total=%.1fms (stt=%.1f prompt=%.1f/%zutok gen=%.1f/%dtok tts=%.1f) "
            "samples=%zu tx='%s' chunk='%s'\n",
            iter + 1, tot_ms, stt_ms, llm_prompt_ms, user_tokens.size(), llm_gen_ms, gen_tokens,
            tts_ms, first_pcm_samples, transcript.c_str(), first_chunk_text.c_str());
      } else {
        std::printf("warmup total=%.1fms (discarded)\n", tot_ms);
      }
      (void)sm.on_event(Event::kPlaybackComplete);
    }
  }

  llama_backend_free();

  std::printf("\n=== Summary (N=%zu) ===\n", total_latencies.size());
  std::printf("stt_ms:      median=%.1f p90=%.1f\n", percentile(stt_latencies, 0.50),
              percentile(stt_latencies, 0.90));
  std::printf("llm_tts_ms:  median=%.1f p90=%.1f\n", percentile(llm_tts_latencies, 0.50),
              percentile(llm_tts_latencies, 0.90));
  std::printf("total_ms:    median=%.1f p90=%.1f min=%.1f max=%.1f\n",
              percentile(total_latencies, 0.50), percentile(total_latencies, 0.90),
              *std::min_element(total_latencies.begin(), total_latencies.end()),
              *std::max_element(total_latencies.begin(), total_latencies.end()));
  return 0;
}

}  // namespace ancalor::native

int main(int argc, char** argv) {
  ancalor::native::CliArgs args;
  for (int i = 1; i < argc; ++i) {
    const std::string_view arg(argv[i]);
    if (arg == "--whisper" && i + 1 < argc) {
      args.whisper_model = argv[++i];
    } else if (arg == "--vad" && i + 1 < argc) {
      args.vad_model = argv[++i];
    } else if (arg == "--llama" && i + 1 < argc) {
      args.llama_model_path = argv[++i];
    } else if (arg == "--piper" && i + 1 < argc) {
      args.piper_model = argv[++i];
    } else if (arg == "--espeak" && i + 1 < argc) {
      args.espeak_data = argv[++i];
    } else if (arg == "--runs" && i + 1 < argc) {
      args.runs = std::stoi(argv[++i]);
    } else if (arg == "--audio-ctx" && i + 1 < argc) {
      args.audio_ctx = std::stoi(argv[++i]);
    } else if (arg == "--wav" && i + 1 < argc) {
      args.wav_files.emplace_back(argv[++i]);
    }
  }
  if (args.whisper_model.empty() || args.llama_model_path.empty() || args.piper_model.empty() ||
      args.wav_files.empty()) {
    std::cerr << "Usage: ancalor_voice_loop --whisper <bin> --vad <bin> --llama <gguf> "
                 "--piper <onnx> --espeak <dir> --wav <wav> [--wav ...] [--runs 20]\n";
    return 1;
  }
  return ancalor::native::run_voice_loop(args);
}
