#include "ancalor/sentence_chunker.hpp"

#include <catch2/catch_test_macros.hpp>

TEST_CASE("SentenceChunker flushes early on first clause and on sentence boundaries", "[chunker]") {
  ancalor::SentenceChunker chunker(3);

  auto c1 = chunker.feed("Sure, ");
  REQUIRE(c1.empty());  // Only 1 word before comma; keep buffering

  auto c2 = chunker.feed("the capital of Spain, ");
  REQUIRE(c2.size() == 1);
  REQUIRE(c2[0] == "Sure, the capital of Spain,");

  // After first chunk, commas do not flush; sentence punctuation does.
  auto c3 = chunker.feed("which is sunny, is Madrid.");
  REQUIRE(c3.size() == 1);
  REQUIRE(c3[0] == "which is sunny, is Madrid.");

  auto c4 = chunker.feed(" Enjoy your trip");
  REQUIRE(c4.empty());
  auto c5 = chunker.finish();
  REQUIRE(c5.size() == 1);
  REQUIRE(c5[0] == "Enjoy your trip");
}

TEST_CASE("SentenceChunker flushes first phrase at max_first_chunk_words", "[chunker]") {
  ancalor::SentenceChunker chunker(3, 4);
  auto c1 = chunker.feed("I will set a ");
  REQUIRE(c1.size() == 1);
  REQUIRE(c1[0] == "I will set a");

  // Subsequent chunks wait for sentence boundary.
  auto c2 = chunker.feed("timer for five minutes now.");
  REQUIRE(c2.size() == 1);
  REQUIRE(c2[0] == "timer for five minutes now.");
}
