#include "ancalor/version.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("core_info reports Ancalor Phase 0 metadata", "[version]") {
  const auto info = ancalor::core_info();
  REQUIRE(info.project_name == "ancalor");
  REQUIRE(info.version == "0.1.0");
  REQUIRE(info.phase == 0);
}
