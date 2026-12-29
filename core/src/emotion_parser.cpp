#include "ancalor/emotion_parser.hpp"

#include <cctype>
#include <string>
#include <string_view>

namespace ancalor {
namespace {

std::string_view ltrim_space(std::string_view sv) noexcept {
  while (!sv.empty() && std::isspace(static_cast<unsigned char>(sv.front())) != 0) {
    sv.remove_prefix(1);
  }
  return sv;
}

}  // namespace

std::string_view emotion_to_string(Emotion emotion) noexcept {
  switch (emotion) {
    case Emotion::kNeutral:
      return "neutral";
    case Emotion::kHappy:
      return "happy";
    case Emotion::kAngry:
      return "angry";
    case Emotion::kThinking:
      return "thinking";
    case Emotion::kListening:
      return "listening";
    case Emotion::kTalking:
      return "talking";
  }
  return "neutral";
}

std::optional<Emotion> parse_emotion_name(std::string_view name) noexcept {
  if (name == "neutral") {
    return Emotion::kNeutral;
  }
  if (name == "happy") {
    return Emotion::kHappy;
  }
  if (name == "angry") {
    return Emotion::kAngry;
  }
  if (name == "thinking") {
    return Emotion::kThinking;
  }
  if (name == "listening") {
    return Emotion::kListening;
  }
  if (name == "talking") {
    return Emotion::kTalking;
  }
  return std::nullopt;
}

void EmotionParser::reset() noexcept {
  resolved_ = false;
  emotion_ = Emotion::kNeutral;
  buffer_.clear();
}

std::string EmotionParser::feed(std::string_view delta) {
  if (resolved_) {
    return std::string(delta);
  }

  buffer_.append(delta);
  const std::string_view trimmed = ltrim_space(buffer_);
  if (trimmed.empty()) {
    return {};
  }

  // Must start with '[' for either "[emotion:<name>]" or compact "[<name>]".
  if (trimmed.front() != '[') {
    resolved_ = true;
    std::string out = std::move(buffer_);
    buffer_.clear();
    return out;
  }

  const std::size_t close_pos = trimmed.find(']', 1);
  if (close_pos == std::string_view::npos) {
    if (trimmed.size() > kMaxTagLength) {
      resolved_ = true;
      std::string out = std::move(buffer_);
      buffer_.clear();
      return out;
    }
    return {};
  }

  std::string_view inner = trimmed.substr(1, close_pos - 1);
  constexpr std::string_view kPrefix = "emotion:";
  if (inner.size() >= kPrefix.size() && inner.substr(0, kPrefix.size()) == kPrefix) {
    inner.remove_prefix(kPrefix.size());
  }

  if (const auto parsed = parse_emotion_name(inner); parsed.has_value()) {
    emotion_ = *parsed;
  } else {
    emotion_ = Emotion::kNeutral;
  }
  resolved_ = true;

  const std::string_view rest = ltrim_space(trimmed.substr(close_pos + 1));
  std::string out(rest);
  buffer_.clear();
  return out;
}

std::string EmotionParser::finish() {
  if (resolved_) {
    return {};
  }
  resolved_ = true;
  std::string out = std::move(buffer_);
  buffer_.clear();
  return out;
}

}  // namespace ancalor
