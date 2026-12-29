#include "ancalor/config.hpp"

#include <charconv>
#include <fstream>
#include <sstream>
#include <string>
#include <string_view>

namespace ancalor {
namespace {

std::string_view trim_sv(std::string_view sv) noexcept {
  while (!sv.empty() && (sv.front() == ' ' || sv.front() == '\t' || sv.front() == '\r')) {
    sv.remove_prefix(1);
  }
  while (!sv.empty() && (sv.back() == ' ' || sv.back() == '\t' || sv.back() == '\r')) {
    sv.remove_suffix(1);
  }
  return sv;
}

std::string_view strip_comment(std::string_view line) noexcept {
  bool in_quotes = false;
  for (std::size_t i = 0; i < line.size(); ++i) {
    if (line[i] == '"') {
      in_quotes = !in_quotes;
    } else if (line[i] == '#' && !in_quotes) {
      return line.substr(0, i);
    }
  }
  return line;
}

Result<std::string> parse_quoted_string(std::string_view raw) {
  if (raw.size() < 2 || raw.front() != '"' || raw.back() != '"') {
    return Error{ErrorCode::kParseError, "expected quoted string value: " + std::string(raw)};
  }
  return std::string(raw.substr(1, raw.size() - 2));
}

template <typename IntT>
Result<IntT> parse_int_value(std::string_view raw) {
  IntT val{};
  const char* begin = raw.data();
  const char* end = raw.data() + raw.size();
  const auto [ptr, ec] = std::from_chars(begin, end, val);
  if (ec != std::errc{} || ptr != end) {
    return Error{ErrorCode::kParseError, "invalid integer value: " + std::string(raw)};
  }
  return val;
}

Status apply_device_key(Config& cfg, std::string_view key, std::string_view val) {
  if (key == "model_id") {
    auto r = parse_quoted_string(val);
    if (!r) {
      return r.error();
    }
    cfg.model_id = std::move(r).value();
  } else if (key == "ram_budget_mb") {
    auto r = parse_int_value<std::int64_t>(val);
    if (!r) {
      return r.error();
    }
    cfg.ram_budget_mb = r.value();
  } else if (key == "cpu_threads_generation") {
    auto r = parse_int_value<int>(val);
    if (!r) {
      return r.error();
    }
    cfg.cpu_threads_generation = r.value();
  } else if (key == "cpu_threads_batch") {
    auto r = parse_int_value<int>(val);
    if (!r) {
      return r.error();
    }
    cfg.cpu_threads_batch = r.value();
  } else if (key == "cpu_affinity_big_cores") {
    auto r = parse_quoted_string(val);
    if (!r) {
      return r.error();
    }
    cfg.cpu_affinity_big_cores = std::move(r).value();
  }
  return Unit{};
}

Status apply_paths_key(Config& cfg, std::string_view key, std::string_view val) {
  auto r = parse_quoted_string(val);
  if (!r) {
    return r.error();
  }
  if (key == "android_workspace") {
    cfg.android_workspace = std::move(r).value();
  } else if (key == "models_dir") {
    cfg.models_dir = std::move(r).value();
  } else if (key == "llama_cli") {
    cfg.llama_cli = std::move(r).value();
  } else if (key == "llama_bench") {
    cfg.llama_bench = std::move(r).value();
  } else if (key == "whisper_cli") {
    cfg.whisper_cli = std::move(r).value();
  } else if (key == "piper_bin") {
    cfg.piper_bin = std::move(r).value();
  } else if (key == "piper_lib_dir") {
    cfg.piper_lib_dir = std::move(r).value();
  }
  return Unit{};
}

Status apply_audio_or_budget_key(Config& cfg, std::string_view section, std::string_view key,
                                 std::string_view val) {
  auto r = parse_int_value<int>(val);
  if (!r) {
    return r.error();
  }
  if (section == "audio") {
    if (key == "sample_rate_hz") {
      cfg.sample_rate_hz = r.value();
    } else if (key == "channels") {
      cfg.channels = r.value();
    } else if (key == "ring_buffer_frames") {
      cfg.ring_buffer_frames = r.value();
    }
  } else if (section == "latency_budget_ms") {
    if (key == "total_voice_loop_max") {
      cfg.total_voice_loop_max_ms = r.value();
    } else if (key == "barge_in_stop_max") {
      cfg.barge_in_stop_max_ms = r.value();
    } else if (key == "esp32_emotion_max") {
      cfg.esp32_emotion_max_ms = r.value();
    }
  }
  return Unit{};
}

}  // namespace

Result<Config> parse_config_toml(std::string_view toml_text) {
  Config cfg{};
  std::string section;
  std::size_t pos = 0;

  while (pos < toml_text.size()) {
    const std::size_t nl = toml_text.find('\n', pos);
    const std::string_view raw_line =
        (nl == std::string_view::npos) ? toml_text.substr(pos) : toml_text.substr(pos, nl - pos);
    pos = (nl == std::string_view::npos) ? toml_text.size() : nl + 1;

    const std::string_view line = trim_sv(strip_comment(raw_line));
    if (line.empty()) {
      continue;
    }
    if (line.front() == '[' && line.back() == ']') {
      section = std::string(trim_sv(line.substr(1, line.size() - 2)));
      continue;
    }
    const std::size_t eq = line.find('=');
    if (eq == std::string_view::npos) {
      return Error{ErrorCode::kParseError, "expected key = value: " + std::string(line)};
    }
    const std::string_view key = trim_sv(line.substr(0, eq));
    const std::string_view val = trim_sv(line.substr(eq + 1));

    Status st = Unit{};
    if (section == "device") {
      st = apply_device_key(cfg, key, val);
    } else if (section == "paths") {
      st = apply_paths_key(cfg, key, val);
    } else if (section == "audio" || section == "latency_budget_ms") {
      st = apply_audio_or_budget_key(cfg, section, key, val);
    }
    if (!st) {
      return st.error();
    }
  }
  return cfg;
}

Result<Config> load_config_file(const std::string& path) {
  std::ifstream file(path);
  if (!file.is_open()) {
    return Error{ErrorCode::kIoError, "failed to open config file: " + path};
  }
  std::ostringstream ss;
  ss << file.rdbuf();
  return parse_config_toml(ss.str());
}

}  // namespace ancalor
