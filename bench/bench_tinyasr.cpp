#include <sched.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "tinyasr.h"

namespace {

struct ModelsDeleter {
  void operator()(tinyasr_models* m) const noexcept { tinyasr_free(m); }
};
struct SessionDeleter {
  void operator()(tinyasr_session* s) const noexcept { tinyasr_session_free(s); }
};
using ModelsPtr = std::unique_ptr<tinyasr_models, ModelsDeleter>;
using SessionPtr = std::unique_ptr<tinyasr_session, SessionDeleter>;

void pin_big_cores() noexcept {
  cpu_set_t set;
  CPU_ZERO(&set);
  CPU_SET(6, &set);
  CPU_SET(7, &set);
  (void)sched_setaffinity(0, sizeof(set), &set);
}

bool load_wav_f32(const std::string& path, std::vector<float>& out) {
  std::ifstream f(path, std::ios::binary);
  if (!f) {
    return false;
  }
  char hdr[12];
  if (!f.read(hdr, 12)) {
    return false;
  }
  while (f) {
    char tag[4];
    std::uint32_t size = 0;
    if (!f.read(tag, 4) || !f.read(reinterpret_cast<char*>(&size), 4)) {
      return false;
    }
    if (std::memcmp(tag, "data", 4) == 0) {
      std::vector<std::int16_t> pcm(size / 2);
      f.read(reinterpret_cast<char*>(pcm.data()), static_cast<std::streamsize>(pcm.size() * 2));
      out.resize(pcm.size());
      for (std::size_t i = 0; i < pcm.size(); ++i) {
        out[i] = static_cast<float>(pcm[i]) / 32768.0F;
      }
      return true;
    }
    f.seekg(static_cast<std::streamoff>(size), std::ios::cur);
  }
  return false;
}

// Extracts all "text":"..." fields from commit events in TinyASR JSON output.
void extract_commit_words(std::string_view json, std::string& acc) {
  std::size_t pos = 0;
  while ((pos = json.find("\"type\":\"commit\"", pos)) != std::string_view::npos) {
    const std::size_t end_obj = json.find("]}", pos);
    const std::size_t limit = (end_obj == std::string_view::npos) ? json.size() : end_obj;
    std::size_t wpos = pos;
    while ((wpos = json.find("\"text\":\"", wpos)) != std::string_view::npos && wpos < limit) {
      wpos += 8;
      std::string word;
      while (wpos < limit && json[wpos] != '"') {
        if (json[wpos] == '\\' && wpos + 1 < limit) {
          ++wpos;
        }
        word.push_back(json[wpos++]);
      }
      if (!word.empty()) {
        if (!acc.empty()) {
          acc.push_back(' ');
        }
        acc += word;
      }
    }
    pos = limit;
  }
}

struct StreamResult {
  double total_compute_ms{0.0};
  double finish_ms{0.0};
  std::string text;
};

StreamResult run_streaming(const tinyasr_models* m, const char* lang, const std::vector<float>& pcm,
                           uint32_t beam) {
  char err[512]{};
  SessionPtr s(tinyasr_session_new(m, lang, nullptr, beam, 0, err, sizeof(err)));
  if (!s) {
    std::fprintf(stderr, "tinyasr_session_new failed: %s\n", err);
    return {};
  }
  const std::size_t chunk_samples = 16000 / 5;  // 200 ms chunks
  StreamResult res;
  const auto t_start = std::chrono::steady_clock::now();
  for (std::size_t i = 0; i < pcm.size(); i += chunk_samples) {
    const std::size_t n = std::min(chunk_samples, pcm.size() - i);
    const char* ev = tinyasr_session_push(s.get(), pcm.data() + i, n);
    if (ev != nullptr) {
      extract_commit_words(ev, res.text);
    }
  }
  const auto t_end_push = std::chrono::steady_clock::now();
  const char* ev_fin = tinyasr_session_finish(s.get());
  const auto t_fin = std::chrono::steady_clock::now();
  if (ev_fin != nullptr) {
    extract_commit_words(ev_fin, res.text);
  }
  res.total_compute_ms = std::chrono::duration<double, std::milli>(t_fin - t_start).count();
  res.finish_ms = std::chrono::duration<double, std::milli>(t_fin - t_end_push).count();
  return res;
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 5) {
    std::fprintf(stderr, "Usage: %s <model.tzf> <silero_vad.onnx> <wav_dir> <beam>\n", argv[0]);
    return 1;
  }
  pin_big_cores();

  char err[512]{};
  const auto t_load0 = std::chrono::steady_clock::now();
  ModelsPtr m(tinyasr_load_file(argv[1], argv[2], err, sizeof(err)));
  if (!m) {
    std::fprintf(stderr, "tinyasr_load_file failed: %s\n", err);
    return 2;
  }
  tinyasr_set_threads(m.get(), 2);
  const auto t_load1 = std::chrono::steady_clock::now();
  const double load_ms = std::chrono::duration<double, std::milli>(t_load1 - t_load0).count();
  std::printf("TINYASR_LOADED version=%u chunk_ms=%u load_ms=%.1f\n", tinyasr_version(),
              tinyasr_chunk_ms(m.get()), load_ms);

  const std::string wav_dir = argv[3];
  const auto beam = static_cast<uint32_t>(std::atoi(argv[4]));

  // 1. Latency on 5.0 s clip (N = 20 after 1 warmup)
  std::vector<float> clip5;
  const std::string clip5_path = wav_dir + "/clip_5s.wav";
  if (load_wav_f32(clip5_path, clip5)) {
    (void)run_streaming(m.get(), "en", clip5, beam);  // warmup
    std::vector<double> totals;
    std::vector<double> finishes;
    for (int i = 0; i < 20; ++i) {
      const auto r = run_streaming(m.get(), "en", clip5, beam);
      totals.push_back(r.total_compute_ms);
      finishes.push_back(r.finish_ms);
    }
    std::sort(totals.begin(), totals.end());
    std::sort(finishes.begin(), finishes.end());
    std::printf("CLIP5S_N20 total_med_ms=%.1f total_p90_ms=%.1f finish_med_ms=%.1f finish_p90_ms=%.1f\n",
                totals[10], totals[18], finishes[10], finishes[18]);
  }

  // 2. 20-sentence EN + ES golden set
  for (int i = 1; i <= 10; ++i) {
    char name[32];
    std::snprintf(name, sizeof(name), "en_%02d.wav", i);
    std::vector<float> pcm;
    if (load_wav_f32(wav_dir + "/" + name, pcm)) {
      const auto r = run_streaming(m.get(), "en", pcm, beam);
      std::printf("SENT %s total_ms=%.1f finish_ms=%.1f text=%s\n", name, r.total_compute_ms,
                  r.finish_ms, r.text.c_str());
    }
  }
  for (int i = 1; i <= 10; ++i) {
    char name[32];
    std::snprintf(name, sizeof(name), "es_%02d.wav", i);
    std::vector<float> pcm;
    if (load_wav_f32(wav_dir + "/" + name, pcm)) {
      const auto r = run_streaming(m.get(), "es", pcm, beam);
      std::printf("SENT %s total_ms=%.1f finish_ms=%.1f text=%s\n", name, r.total_compute_ms,
                  r.finish_ms, r.text.c_str());
    }
  }
  return 0;
}
