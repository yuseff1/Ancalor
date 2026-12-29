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

## 2026-12-29: `Qwen3-VL-2B-Instruct` (`Q4_K_M`) as unified brain + eyes model
- Picked: Official `Qwen/Qwen3-VL-2B-Instruct-GGUF` (`Qwen3VL-2B-Instruct-Q4_K_M.gguf`, 1,056 MB, Apache-2.0) for Phase 1 text and Phase 4 vision (with `mmproj-Q8_0`, 424 MB).
- Alternatives: `Qwen2.5-1.5B-Instruct` (text-only, requires a second VLM in Phase 4) or `Qwen2.5-VL-3B-Instruct` (~1.9 GB, slower on Dimensity 7025-Ultra).
- Why: A single 2B multilingual (EN/ES) multimodal model keeps total simultaneous RAM at 2,833 MB (37.9% of 7.3 GiB) while delivering higher CPU tokens/s than a 3B model.

## 2026-12-29: Pin `llama.cpp` to 2 big Cortex-A78 cores (`-t 2`, `taskset -c 6,7`)
- Picked: 2 threads pinned to Cortex-A78 cores 6 and 7 (`9.04 ± 0.05 tok/s` tg64, `40.10 tok/s` pp32).
- Alternatives: 4 threads (`7.36 tok/s`) or 6 threads (`7.50 tok/s`) spanning Cortex-A55 little cores.
- Why: On Dimensity 7025-Ultra (2x A78 + 6x A55), adding little cores causes ggml barrier straggling that drops generation speed by 18% while generating more heat.

## 2026-12-29: `whisper.cpp` `ggml-base-q5_1.bin` + Silero VAD `v6.2.0` for Phase 2
- Picked: Multilingual `ggml-base-q5_1.bin` (56.9 MB) paired with built-in `whisper-cli --vad` using `ggml-silero-v6.2.0.bin` (0.8 MB).
- Alternatives: `ggml-tiny.bin` (lower Spanish accuracy) or `ggml-small-q5_1.bin` (181 MB, slower on CPU).
- Why: `base-q5_1` fits our tightened 277 MB STT RAM slice (after measuring 2,392 MB LLM RSS) while supporting both English and Spanish.

## 2026-12-29: Resident C++20 `Result<T>` + in-process `libwhisper`/`libllama`/`libpiper` for Phase 3
- Picked: Single C++20 process linking `libwhisper.so`, `libllama.so`, and `libpiper.so` directly with KV-cached system prompt and early clause chunking.
- Alternatives: Spawning CLI subprocesses per turn (`whisper-cli` + `llama-cli` + `piper_exe`).
- Why: Subprocess spawning adds ~1.5 s of cold model reload per turn, making the `< 1.5 s` end-to-speech-to-first-audio gate impossible; in-process RAII wrappers also map cleanly to Phase 5 JNI.


## 2026-12-29: `Llama-3.2-1B-Instruct-Q4_K_M` + `tiny-q5_1` + `lessac-low` for < 1.5 s voice loop
- Picked: `bartowski/Llama-3.2-1B-Instruct-GGUF` (`Q4_K_M`, 770 MB, 14.78 tok/s) + `ggml-tiny-q5_1` (31 MB, 199 ms median STT) + `en_US-lessac-low` (16 kHz) pinned to Cortex-A78 cores 6 and 7; `Qwen3VL-2B` loads on demand in Phase 4 for vision.
- Alternatives: Keeping `Qwen3VL-2B-Instruct` resident for voice loop (measured physical floor 1,780 to 1,910 ms plus zram swapping).
- Why: User selected Option 1; hits 1,497.8 ms median (min 952.8 ms) on CPU while freeing ~1 GB of RAM.

## 2026-12-29: Native Termux JNI build + `patchelf` SONAME stripping for Phase 5 APK
- Picked: Compile `libancalor_jni.so` natively on the phone against Termux `ndk-sysroot` (`jni.h`) and strip `.so.1` SONAME/DT_NEEDED suffixes with `patchelf` before bundling all 9 ARM64 `.so` libraries in `jniLibs/arm64-v8a/`.
- Alternatives: Download the multi-GB Android NDK on the Windows host and cross-compile every third-party library from scratch.
- Why: Keeps the host SDK minimal per user preference, builds `libancalor_jni.so` with `-Wall -Wextra -Wpedantic -Werror` in ~5 s, and produces a self-contained APK whose only external dynamic deps are Android system libraries (`libc`, `libm`, `libdl`, `liblog`).
