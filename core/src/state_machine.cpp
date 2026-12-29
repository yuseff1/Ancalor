#include "ancalor/state_machine.hpp"

#include <chrono>
#include <string>

namespace ancalor {
namespace {

double elapsed_ms(std::chrono::steady_clock::time_point start,
                  std::chrono::steady_clock::time_point end) noexcept {
  return std::chrono::duration<double, std::milli>(end - start).count();
}

}  // namespace

std::string_view state_to_string(State state) noexcept {
  switch (state) {
    case State::kIdle:
      return "idle";
    case State::kListening:
      return "listening";
    case State::kTranscribing:
      return "transcribing";
    case State::kThinking:
      return "thinking";
    case State::kSpeaking:
      return "speaking";
    case State::kInterrupted:
      return "interrupted";
  }
  return "idle";
}

std::string_view event_to_string(Event event) noexcept {
  switch (event) {
    case Event::kSpeechStart:
      return "speech_start";
    case Event::kSpeechEnd:
      return "speech_end";
    case Event::kTranscriptReady:
      return "transcript_ready";
    case Event::kTranscriptEmpty:
      return "transcript_empty";
    case Event::kFirstAudioReady:
      return "first_audio_ready";
    case Event::kPlaybackComplete:
      return "playback_complete";
    case Event::kBargeIn:
      return "barge_in";
    case Event::kErrorOccurred:
      return "error_occurred";
    case Event::kReset:
      return "reset";
  }
  return "reset";
}

std::optional<double> TurnTimings::end_of_speech_to_first_audio_ms() const noexcept {
  if (!speech_end.has_value() || !first_audio_ready.has_value()) {
    return std::nullopt;
  }
  return elapsed_ms(*speech_end, *first_audio_ready);
}

std::optional<double> TurnTimings::stt_ms() const noexcept {
  if (!speech_end.has_value() || !transcript_ready.has_value()) {
    return std::nullopt;
  }
  return elapsed_ms(*speech_end, *transcript_ready);
}

std::optional<double> TurnTimings::llm_plus_tts_first_audio_ms() const noexcept {
  if (!transcript_ready.has_value() || !first_audio_ready.has_value()) {
    return std::nullopt;
  }
  return elapsed_ms(*transcript_ready, *first_audio_ready);
}

Result<State> OrchestratorStateMachine::on_event(Event event, TimePoint now) {
  if (event == Event::kReset || event == Event::kErrorOccurred) {
    state_ = State::kIdle;
    return state_;
  }

  switch (state_) {
    case State::kIdle:
      if (event == Event::kSpeechStart) {
        timings_ = TurnTimings{};
        state_ = State::kListening;
        return state_;
      }
      break;

    case State::kListening:
      if (event == Event::kSpeechEnd) {
        timings_.speech_end = now;
        state_ = State::kTranscribing;
        return state_;
      }
      break;

    case State::kTranscribing:
      if (event == Event::kTranscriptReady) {
        timings_.transcript_ready = now;
        state_ = State::kThinking;
        return state_;
      }
      if (event == Event::kTranscriptEmpty) {
        state_ = State::kIdle;
        return state_;
      }
      break;

    case State::kThinking:
      if (event == Event::kFirstAudioReady) {
        timings_.first_audio_ready = now;
        state_ = State::kSpeaking;
        return state_;
      }
      if (event == Event::kBargeIn) {
        state_ = State::kInterrupted;
        return state_;
      }
      break;

    case State::kSpeaking:
      if (event == Event::kPlaybackComplete) {
        state_ = State::kIdle;
        return state_;
      }
      if (event == Event::kBargeIn) {
        state_ = State::kInterrupted;
        return state_;
      }
      break;

    case State::kInterrupted:
      if (event == Event::kSpeechStart) {
        timings_ = TurnTimings{};
        state_ = State::kListening;
        return state_;
      }
      if (event == Event::kPlaybackComplete) {
        state_ = State::kIdle;
        return state_;
      }
      break;
  }

  return Error{
      ErrorCode::kInvalidStateTransition,
      "invalid transition from " + std::string(state_to_string(state_)) + " on " +
          std::string(event_to_string(event)),
  };
}

}  // namespace ancalor
