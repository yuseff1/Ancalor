#ifndef ANCALOR_STATE_MACHINE_HPP
#define ANCALOR_STATE_MACHINE_HPP

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

#include "ancalor/result.hpp"

namespace ancalor {

enum class State : std::uint8_t {
  kIdle,
  kListening,
  kTranscribing,
  kThinking,
  kSpeaking,
  kInterrupted,
};

enum class Event : std::uint8_t {
  kSpeechStart,
  kSpeechEnd,
  kTranscriptReady,
  kTranscriptEmpty,
  kFirstAudioReady,
  kPlaybackComplete,
  kBargeIn,
  kErrorOccurred,
  kReset,
};

[[nodiscard]] std::string_view state_to_string(State state) noexcept;
[[nodiscard]] std::string_view event_to_string(Event event) noexcept;

struct TurnTimings {
  std::optional<std::chrono::steady_clock::time_point> speech_end;
  std::optional<std::chrono::steady_clock::time_point> transcript_ready;
  std::optional<std::chrono::steady_clock::time_point> first_audio_ready;

  [[nodiscard]] std::optional<double> end_of_speech_to_first_audio_ms() const noexcept;
  [[nodiscard]] std::optional<double> stt_ms() const noexcept;
  [[nodiscard]] std::optional<double> llm_plus_tts_first_audio_ms() const noexcept;
};

class OrchestratorStateMachine {
 public:
  using TimePoint = std::chrono::steady_clock::time_point;

  [[nodiscard]] State state() const noexcept { return state_; }
  [[nodiscard]] const TurnTimings& last_timings() const noexcept { return timings_; }

  [[nodiscard]] Result<State> on_event(Event event,
                                       TimePoint now = std::chrono::steady_clock::now());

 private:
  State state_{State::kIdle};
  TurnTimings timings_{};
};

}  // namespace ancalor

#endif  // ANCALOR_STATE_MACHINE_HPP
