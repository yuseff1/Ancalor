#include "ancalor/vision_trigger.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("should_trigger_vision matches explicit English and Spanish visual prompts", "[vision]") {
  REQUIRE(ancalor::should_trigger_vision("What do you see on my desk right now?"));
  REQUIRE(ancalor::should_trigger_vision("Hey Ancalor, look at this circuit board."));
  REQUIRE(ancalor::should_trigger_vision("What's this object in front of you?"));
  REQUIRE(ancalor::should_trigger_vision("Que ves encima de mi escritorio?"));
  REQUIRE(ancalor::should_trigger_vision("Mira esto por favor."));
}

TEST_CASE("should_trigger_vision ignores non-visual conversation", "[vision]") {
  REQUIRE_FALSE(ancalor::should_trigger_vision("Good morning, how are you doing today?"));
  REQUIRE_FALSE(ancalor::should_trigger_vision("I see what you mean, thanks."));
  REQUIRE_FALSE(ancalor::should_trigger_vision("Set a timer for five minutes."));
  REQUIRE_FALSE(ancalor::should_trigger_vision(""));
}
