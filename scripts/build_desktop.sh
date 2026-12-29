#!/usr/bin/env bash
set -euo pipefail

# Desktop Linux x86_64 sanitizer build, lint, format check, and unit test runner.
# Runs natively on Linux or inside WSL2 (Ubuntu 24.04).

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-/tmp/ancalor-build-desktop-san}"

echo "[1/4] Checking clang-format"
find "$ROOT_DIR/core" \( -name '*.cpp' -o -name '*.hpp' -o -name '*.h' \) -print0 \
  | xargs -0 clang-format --dry-run --Werror

echo "[2/4] Configuring and building with Clang + ASan + UBSan"
cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Debug \
  -DANCALOR_ENABLE_SANITIZERS=ON \
  -DANCALOR_BUILD_TESTS=ON
cmake --build "$BUILD_DIR"

echo "[3/4] Running clang-tidy"
find "$ROOT_DIR/core/src" -maxdepth 1 -name '*.cpp' -print0 \
  | xargs -0 clang-tidy -p "$BUILD_DIR"

echo "[4/4] Running unit tests under ASan + UBSan"
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
  ctest --test-dir "$BUILD_DIR" --output-on-failure

echo "Desktop sanitizer build, lint, format, and unit tests PASSED."
