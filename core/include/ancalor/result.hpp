#ifndef ANCALOR_RESULT_HPP
#define ANCALOR_RESULT_HPP

#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>

namespace ancalor {

enum class ErrorCode : std::uint8_t {
  kInvalidArgument,
  kIoError,
  kParseError,
  kInvalidStateTransition,
  kEngineError,
};

struct Error {
  ErrorCode code{ErrorCode::kInvalidArgument};
  std::string message;
};

template <typename T>
class [[nodiscard]] Result {
 public:
  Result(T value) : value_(std::move(value)) {}
  Result(Error error) : error_(std::move(error)) {}

  [[nodiscard]] bool ok() const noexcept { return value_.has_value(); }
  [[nodiscard]] explicit operator bool() const noexcept { return ok(); }

  [[nodiscard]] const T& value() const& {
    if (!value_.has_value()) {
      std::abort();
    }
    return *value_;
  }
  [[nodiscard]] T& value() & {
    if (!value_.has_value()) {
      std::abort();
    }
    return *value_;
  }
  [[nodiscard]] T&& value() && {
    if (!value_.has_value()) {
      std::abort();
    }
    return std::move(*value_);
  }

  [[nodiscard]] const Error& error() const& { return error_; }

 private:
  std::optional<T> value_;
  Error error_{};
};

struct Unit {};

using Status = Result<Unit>;

}  // namespace ancalor

#endif  // ANCALOR_RESULT_HPP
