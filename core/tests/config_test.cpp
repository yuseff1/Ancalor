#include "ancalor/config.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("parse_config_toml parses valid sections and comments", "[config]") {
  const std::string toml = R"(
# Device settings
[device]
model_id = "24094RAD4G"
ram_budget_mb = 3740 # 50% ceiling
cpu_threads_generation = 2
cpu_affinity_big_cores = "6,7"

[audio]
sample_rate_hz = 16000
channels = 1
ring_buffer_frames = 16384

[latency_budget_ms]
total_voice_loop_max = 1500
barge_in_stop_max = 300
)";

  const auto res = ancalor::parse_config_toml(toml);
  REQUIRE(res.ok());
  REQUIRE(res.value().model_id == "24094RAD4G");
  REQUIRE(res.value().ram_budget_mb == 3740);
  REQUIRE(res.value().cpu_threads_generation == 2);
  REQUIRE(res.value().cpu_affinity_big_cores == "6,7");
  REQUIRE(res.value().ring_buffer_frames == 16384);
  REQUIRE(res.value().total_voice_loop_max_ms == 1500);
}

TEST_CASE("parse_config_toml rejects malformed lines and bad integers", "[config]") {
  const auto bad_line = ancalor::parse_config_toml("[device]\nnot_a_pair\n");
  REQUIRE_FALSE(bad_line.ok());
  REQUIRE(bad_line.error().code == ancalor::ErrorCode::kParseError);

  const auto bad_int = ancalor::parse_config_toml("[device]\nram_budget_mb = abc\n");
  REQUIRE_FALSE(bad_int.ok());
  REQUIRE(bad_int.error().code == ancalor::ErrorCode::kParseError);

  const auto missing_file = ancalor::load_config_file("/nonexistent/ancalor.toml");
  REQUIRE_FALSE(missing_file.ok());
  REQUIRE(missing_file.error().code == ancalor::ErrorCode::kIoError);
}
