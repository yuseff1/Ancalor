#ifndef ANCALOR_CONFIG_HPP
#define ANCALOR_CONFIG_HPP

#include <cstdint>
#include <string>
#include <string_view>

#include "ancalor/result.hpp"

namespace ancalor {

struct Config {
  std::string model_id = "24094RAD4G";
  std::int64_t ram_budget_mb = 3740;
  int cpu_threads_generation = 2;
  int cpu_threads_batch = 2;
  std::string cpu_affinity_big_cores = "6,7";

  std::string android_workspace = "~/ancalor";
  std::string models_dir = "models";
  std::string llama_cli = "~/ancalor/llama.cpp/build/bin/llama-cli";
  std::string llama_bench = "~/ancalor/llama.cpp/build/bin/llama-bench";
  std::string whisper_cli = "~/ancalor/whisper.cpp/build/bin/whisper-cli";
  std::string piper_bin = "~/ancalor/piper1-gpl/libpiper/install/bin/piper_exe";
  std::string piper_lib_dir = "~/ancalor/piper1-gpl/libpiper/install/lib";

  int sample_rate_hz = 16000;
  int channels = 1;
  int ring_buffer_frames = 32768;

  int total_voice_loop_max_ms = 1500;
  int barge_in_stop_max_ms = 300;
  int esp32_emotion_max_ms = 200;
};

[[nodiscard]] Result<Config> parse_config_toml(std::string_view toml_text);
[[nodiscard]] Result<Config> load_config_file(const std::string& path);

}  // namespace ancalor

#endif  // ANCALOR_CONFIG_HPP
