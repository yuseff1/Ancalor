#ifndef ANCALOR_EMOTION_PARSER_HPP
#define ANCALOR_EMOTION_PARSER_HPP

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace ancalor {

enum class Emotion : std::uint8_t {
  kNeutral,
  kHappy,
  kAngry,
  kThinking,
  kListening,
  kTalking,
};

[[nodiscard]] std::string_view emotion_to_string(Emotion emotion) noexcept;
[[nodiscard]] std::optional<Emotion> parse_emotion_name(std::string_view name) noexcept;

// Incrementally parses and strips a leading "[emotion:<name>]" tag from streamed LLM output.
// If the model omits or malforms the tag, defaults to kNeutral and passes all text through.
class EmotionParser {
 public:
  void reset() noexcept;

  // Feeds the next streamed text delta and returns text safe to forward to TTS.
  [[nodiscard]] std::string feed(std::string_view delta);

  // Flushes any buffered prefix at end-of-stream (if response ended before tag resolved).
  [[nodiscard]] std::string finish();

  [[nodiscard]] bool resolved() const noexcept { return resolved_; }
  [[nodiscard]] Emotion emotion() const noexcept { return emotion_; }

 private:
  static constexpr std::size_t kMaxTagLength = 32;

  bool resolved_{false};
  Emotion emotion_{Emotion::kNeutral};
  std::string buffer_;
};

}  // namespace ancalor

#endif  // ANCALOR_EMOTION_PARSER_HPP
