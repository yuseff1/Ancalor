#ifndef ANCALOR_VISION_TRIGGER_HPP
#define ANCALOR_VISION_TRIGGER_HPP

#include <string_view>

namespace ancalor {

// Returns true only when the user's transcript explicitly asks Ancalor to look at
// something (English or Spanish). Vision never runs on ordinary chat frames.
[[nodiscard]] bool should_trigger_vision(std::string_view transcript);

}  // namespace ancalor

#endif  // ANCALOR_VISION_TRIGGER_HPP
