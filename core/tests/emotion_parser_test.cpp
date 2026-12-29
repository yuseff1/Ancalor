#include "ancalor/emotion_parser.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("EmotionParser strips streamed leading emotion tag", "[emotion]") {
  ancalor::EmotionParser parser;

  std::string spoken;
  spoken += parser.feed("[emo");
  REQUIRE_FALSE(parser.resolved());
  spoken += parser.feed("tion:hap");
  REQUIRE_FALSE(parser.resolved());
  spoken += parser.feed("py] Hello ");
  REQUIRE(parser.resolved());
  REQUIRE(parser.emotion() == ancalor::Emotion::kHappy);
  spoken += parser.feed("friend!");
  spoken += parser.finish();

  REQUIRE(spoken == "Hello friend!");
  REQUIRE(ancalor::emotion_to_string(parser.emotion()) == "happy");

  parser.reset();
  std::string compact = parser.feed("[hap");
  REQUIRE_FALSE(parser.resolved());
  compact += parser.feed("py] Hi there!");
  compact += parser.finish();
  REQUIRE(parser.resolved());
  REQUIRE(parser.emotion() == ancalor::Emotion::kHappy);
  REQUIRE(compact == "Hi there!");
}

TEST_CASE("EmotionParser defaults to neutral when tag is absent or unknown", "[emotion]") {
  ancalor::EmotionParser parser;
  std::string spoken = parser.feed("Plain reply without a tag.");
  spoken += parser.finish();
  REQUIRE(parser.resolved());
  REQUIRE(parser.emotion() == ancalor::Emotion::kNeutral);
  REQUIRE(spoken == "Plain reply without a tag.");

  parser.reset();
  std::string spoken2 = parser.feed("[emotion:confused] Still spoken.");
  spoken2 += parser.finish();
  REQUIRE(parser.resolved());
  REQUIRE(parser.emotion() == ancalor::Emotion::kNeutral);
  REQUIRE(spoken2 == "Still spoken.");
}
