#include "ancalor/emotion_parser.hpp"

#include <cctype>
#include <string>
#include <string_view>

namespace ancalor {
namespace {

constexpr std::string_view kTagPrefix = "[emotion:";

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

  // If the first non-space character cannot start "[emotion:", resolve immediately as neutral.
  if (trimmed.size() < kTagPrefix.size()) {
    if (kTagPrefix.substr(0, trimmed.size()) != trimmed) {
      resolved_ = true;
      std::string out = std::move(buffer_);
      buffer_.clear();
      return out;
    }
    return {};
  }

  if (trimmed.substr(0, kTagPrefix.size()) != kTagPrefix) {
    resolved_ = true;
    std::string out = std::move(buffer_);
    buffer_.clear();
    return out;
  }

  const std::size_t close_pos = trimmed.find(']', kTagPrefix.size());
  if (close_pos == std::string_view::npos) {
    if (trimmed.size() > kMaxTagLength) {
      resolved_ = true;
      std::string out = std::move(buffer_);
      buffer_.clear();
      return out;
    }
    return {};
  }

  const std::string_view name = trimmed.substr(kTagPrefix.size(), close_pos - kTagPrefix.size());
  if (const auto parsed = parse_emotion_name(name); parsed.has_value()) {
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
