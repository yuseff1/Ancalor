# Decisions

Every model, library, or architectural choice is logged here in 3 lines: picked, alternatives, and why.

## 2026-12-29: Native Termux builds for Phases 0 to 4
- Picked: Compile `llama.cpp`, `whisper.cpp`, and `Piper` natively inside Termux on the phone using `clang` and `cmake`.
- Alternatives: Cross-compile from Windows with the Android NDK.
- Why: Native builds detect the exact ARMv8.2-A CPU features (`asimddp`, `asimdhp`, no `i8mm`) directly and avoid Windows NDK path friction until Phase 5 JNI.

## 2026-12-29: Official `ggml-org` repos with OpenMP disabled
- Picked: `ggml-org/llama.cpp` and `ggml-org/whisper.cpp` built via CMake with OpenMP disabled (`-DGGML_OPENMP=OFF`).
- Alternatives: Default OpenMP build or prebuilt binaries.
- Why: Termux/Bionic builds with OpenMP frequently crash or contend on heterogeneous big.LITTLE cores (2x A78 + 6x A55); ggml's own pthreads pool is cleaner and more predictable on Android.

## 2026-12-29: `OHF-Voice/piper1-gpl` (`libpiper`) for TTS
- Picked: `OHF-Voice/piper1-gpl` (`libpiper` C/C++ library and CLI) linked against Android ARM64 `libonnxruntime.so`.
- Alternatives: Archived `rhasspy/piper` repo or Python `piper-tts` wheel.
- Why: `OHF-Voice/piper1-gpl` is the active maintained C/C++ repo, and `AGENTS.md` forbids Python in the final runtime path; `libpiper` also gives us a clean C API (`piper.h`) ready for Phase 3 C++ orchestration and Phase 5 JNI.

## 2026-12-29: Catch2 v3 + WSL2 Ubuntu 24.04 for desktop sanitizer tests
- Picked: Catch2 v3 unit tests built with Clang 18, Ninja, `-Wall -Wextra -Wpedantic -Werror`, and `-fsanitize=address,undefined` on Linux x86_64 (WSL2 Ubuntu 24.04).
- Alternatives: GoogleTest or Windows MSVC builds.
- Why: `AGENTS.md` requires a Linux x86 desktop build with ASan + UBSan before any gate passes; Catch2 v3 has minimal boilerplate and BSL-1.0 licensing, and WSL2 runs real Linux sanitizers including LeakSanitizer.
