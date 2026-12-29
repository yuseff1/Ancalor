#ifndef ANCALOR_VERSION_HPP
#define ANCALOR_VERSION_HPP

#include <string_view>

namespace ancalor {

struct CoreInfo {
  std::string_view project_name;
  std::string_view version;
  int phase;
};

[[nodiscard]] CoreInfo core_info() noexcept;

}  // namespace ancalor

#endif  // ANCALOR_VERSION_HPP
