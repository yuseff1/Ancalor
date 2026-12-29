#include "ancalor/version.hpp"

namespace ancalor {

CoreInfo core_info() noexcept {
  return CoreInfo{
      .project_name = "ancalor",
      .version = "0.1.0",
      .phase = 0,
  };
}

}  // namespace ancalor
