#include "ancalor/state_machine.hpp"

#include <catch2/catch_test_macros.hpp>
#include <chrono>

TEST_CASE("OrchestratorStateMachine full voice turn records steady_clock latencies",
          "[state_machine]") {
  using namespace std::chrono_literals;
  ancalor::OrchestratorStateMachine sm;
  const auto t0 = std::chrono::steady_clock::now();

  REQUIRE(sm.state() == ancalor::State::kIdle);
  REQUIRE(sm.on_event(ancalor::Event::kSpeechStart, t0).value() == ancalor::State::kListening);
  REQUIRE(sm.on_event(ancalor::Event::kSpeechEnd, t0 + 1000ms).value() ==
          ancalor::State::kTranscribing);
  REQUIRE(sm.on_event(ancalor::Event::kTranscriptReady, t0 + 1450ms).value() ==
          ancalor::State::kThinking);
  REQUIRE(sm.on_event(ancalor::Event::kFirstAudioReady, t0 + 2100ms).value() ==
          ancalor::State::kSpeaking);
  REQUIRE(sm.on_event(ancalor::Event::kPlaybackComplete, t0 + 4000ms).value() ==
          ancalor::State::kIdle);

  REQUIRE(sm.last_timings().stt_ms().value() == 450.0);
  REQUIRE(sm.last_timings().llm_plus_tts_first_audio_ms().value() == 650.0);
  REQUIRE(sm.last_timings().end_of_speech_to_first_audio_ms().value() == 1100.0);
}

TEST_CASE("OrchestratorStateMachine handles barge-in, empty transcript, and illegal transitions",
          "[state_machine]") {
  ancalor::OrchestratorStateMachine sm;

  // Illegal transition from Idle
  const auto bad = sm.on_event(ancalor::Event::kFirstAudioReady);
  REQUIRE_FALSE(bad.ok());
  REQUIRE(bad.error().code == ancalor::ErrorCode::kInvalidStateTransition);

  // Empty transcript returns to Idle cleanly
  REQUIRE(sm.on_event(ancalor::Event::kSpeechStart).ok());
  REQUIRE(sm.on_event(ancalor::Event::kSpeechEnd).ok());
  REQUIRE(sm.on_event(ancalor::Event::kTranscriptEmpty).value() == ancalor::State::kIdle);

  // Barge-in during Speaking -> Interrupted -> Listening
  REQUIRE(sm.on_event(ancalor::Event::kSpeechStart).ok());
  REQUIRE(sm.on_event(ancalor::Event::kSpeechEnd).ok());
  REQUIRE(sm.on_event(ancalor::Event::kTranscriptReady).ok());
  REQUIRE(sm.on_event(ancalor::Event::kFirstAudioReady).ok());
  REQUIRE(sm.on_event(ancalor::Event::kBargeIn).value() == ancalor::State::kInterrupted);
  REQUIRE(sm.on_event(ancalor::Event::kSpeechStart).value() == ancalor::State::kListening);
}
