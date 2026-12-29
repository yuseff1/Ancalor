# Architecture

## Phase 0: Toolchain and core scaffold

Phase 0 establishes the offline build environment on the target phone (`24094RAD4G`, ARM64) and a desktop Linux x86_64 build with AddressSanitizer and UndefinedBehaviorSanitizer. No model weights or live audio run yet.

### Components

1. `llama.cpp` (`ggml-org/llama.cpp@333ab2e`): local LLM/VLM inference engine compiled for ARMv8.2-A (`fp16`, `dotprod`, OpenMP off). Exposes `llama-cli` and `llama-bench`.
2. `whisper.cpp` (`ggml-org/whisper.cpp@c331e9c`): local speech-to-text engine compiled with the same ARMv8.2-A flags. Exposes `whisper-cli`.
3. `libpiper` (`OHF-Voice/piper1-gpl@30dbae4` + `onnxruntime-android 1.22.0`): local neural TTS engine (`libpiper.so` + `piper_exe`) using statically linked `espeak-ng` and `open_jtalk`, dynamically linked to Bionic `libonnxruntime.so`.
4. `core/` (`libancalor_core`): C++20 core library scaffold built with `-Wall -Wextra -Wpedantic -Werror`. In Phase 0 it only provides build metadata (`ancalor::core_info()`) to verify compiler flags, `clang-format`, `clang-tidy`, unit tests (Catch2), and ASan/UBSan end to end.

### Data flow (Phase 0)

Phase 0 has no runtime audio or model pipeline. Verification flow is:

```text
scripts/build_android.sh -> builds llama-cli, whisper-cli, piper_exe on device
scripts/bench_phase0.sh  -> invokes each binary with --help -> exit code 0 -> BENCHMARKS.md

scripts/build_desktop.sh -> builds core/ + core/tests/ with ASan+UBSan -> ctest -> PASS
```

### Threads and ownership

- Phase 0 `core/` is single-threaded (no background threads, no shared mutable state).
- `llama.cpp` and `whisper.cpp` manage their own internal ggml pthread worker pools (OpenMP disabled to prevent Bionic big.LITTLE contention).
- Future Phase 3 audio capture will use a lock-free SPSC ring buffer between the audio callback thread (producer, zero locks, zero allocations) and the orchestrator thread (consumer).

### Interfaces

Phase 0 C++ interface in `core/include/ancalor/version.hpp`:

```cpp
namespace ancalor {

struct CoreInfo {
    std::string_view project_name;
    std::string_view version;
    int phase;
};

[[nodiscard]] CoreInfo core_info() noexcept;

}  // namespace ancalor
```

Phase 0 CLI contracts verified on device:
- `llama-cli --help` exits 0 and prints usage to stdout/stderr.
- `whisper-cli --help` exits 0 and prints usage.
- `LD_LIBRARY_PATH=<piper_lib_dir> piper_exe --help` exits 0 and prints usage.

### Failure modes and handling

| Failure mode | Cause | Handling |
|---|---|---|
| `SIGILL` on device binary | Enabling unsupported ARM extensions (`+i8mm`, `+sve`, `+bf16`) | Pin `-DGGML_NATIVE=OFF` and `-march=armv8.2-a+fp16+dotprod` in `scripts/build_android.sh` based on `DEVICE.md`. |
| `libonnxruntime.so` load failure (`DT_NEEDED` or glibc mismatch) | Using desktop glibc NuGet ONNX Runtime instead of Android Bionic | Download `onnxruntime-android-1.22.0.aar` from Maven Central and pass `-DONNXRUNTIME_DIR`. |
| OpenMP crashes/stalls on Android big.LITTLE | Bionic/libomp thread contention across 2x A78 + 6x A55 | Disable OpenMP (`-DGGML_OPENMP=OFF`) in both `llama.cpp` and `whisper.cpp`. |
| Compiler warnings or UB creeping into `core/` | Unchecked return values, sign conversions, memory errors | Enforce `-Wall -Wextra -Wpedantic -Werror`, `clang-tidy`, and desktop ASan+UBSan in `scripts/build_desktop.sh`. |

### Latency budget per stage (target for Phase 3 voice loop)

Phase 0 measures binary execution only (no inference latency yet). Target budgets for the upcoming phases (mirrored in `config/ancalor.toml`):

| Stage | Target budget (ms) | Phase gate |
|---|---|---|
| End-of-speech VAD detection | <= 200 | Phase 2 / 3 |
| Speech-to-text (`whisper.cpp`) | <= 600 (short turn) / < 2000 (5 s clip) | Phase 2 / 3 |
| LLM time to first token (`llama.cpp`) | <= 500 (loop) / < 1000 (Phase 1 gate) | Phase 1 / 3 |
| TTS first audio chunk (`libpiper`) | <= 200 | Phase 3 |
| Total voice loop (end of speech to first audio) | < 1500 | Phase 3 |
| Barge-in TTS stop | <= 300 | Phase 5 |
| ESP32 "listening" state update | <= 200 | Phase 6 |
