#include "ancalor/vision_trigger.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <string>
#include <string_view>

namespace ancalor {
namespace {

std::string to_lower_ascii(std::string_view input) {
  std::string out;
  out.reserve(input.size());
  for (const char ch : input) {
    out.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(ch))));
  }
  return out;
}

}  // namespace

bool should_trigger_vision(std::string_view transcript) {
  static constexpr std::array<std::string_view, 11> kTriggers = {
      "what do you see", "what is this", "what's this", "look at",   "describe what", "can you see",
      "show me",         "que ves",      "qué ves",     "mira esto", "que hay en",
  };

  const std::string lower = to_lower_ascii(transcript);
  return std::ranges::any_of(kTriggers, [&lower](std::string_view phrase) {
    return lower.find(phrase) != std::string::npos;
  });
}

}  // namespace ancalor
