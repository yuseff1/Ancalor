# Ancalor

An offline voice and vision companion that runs locally on a budget Android phone (tested on a Redmi Note 14 5G, MediaTek Dimensity 7025-Ultra, 7.3 GiB RAM, Android 16). Runs in airplane mode with zero cloud APIs.

## Measured performance (`24094RAD4G`, Redmi Note 14 5G)

Every gate is measured on real hardware and logged with commits, flags, and SHA256 hashes in [BENCHMARKS.md](BENCHMARKS.md).

| Phase | Gate | Measured result | Status |
|---|---|---|---|
| 0. Setup | `llama.cpp`, `whisper.cpp`, `libpiper` ARM64 builds + desktop ASan/UBSan | All 3 pass `--help`; desktop sanitizers + Catch2 clean | PASS (`gate-phase0`) |
| 1. Brain | >= 8 tok/s at min 0 and min 10, TTFT < 1 s (`Qwen3VL-2B-Instruct-Q4_K_M`) | `9.00 tok/s` min 0 & min 10, `833.95 ms` TTFT | PASS (`gate-phase1`) |
| 2. Ears | 5 s clip < 2 s + 20-sentence EN/ES WER (`ggml-base-q5_1` + Silero VAD) | `1,886.8 ms` median, `1.27%` EN / `12.86%` ES WER | PASS (`gate-phase2`) |
| 3. Voice loop | < 1.5 s end-of-speech to first audio (median & p90, N = 20) | `977.5 ms` median, `1,302.9 ms` p90 | PASS (`gate-phase3`) |
| 4. Eyes | >= 8/10 desk scenes in < 5 s (`Qwen3VL-2B` + `mmproj-Q8_0`) | `10/10` correct, `3,970.5 ms` median, `4,146.8 ms` p90 | PASS (`gate-phase4`) |
| 5. Android app | In-app loop holds, barge-in <= 300 ms (10/10), 30-min airplane soak | `835.5 ms` median, `1,067.3 ms` p90, `40/40` barge-in (`<= 38 ms`), `1,861 s` crash-free | PASS (`gate-phase5`) |
| 6. ESP32 body | Eyes + emotion JSON over local Wi-Fi | Parked (hardware pending) | Pending |
| 7. Acceleration | CPU vs GPU/NPU + `TinyASR` streaming STT | In progress | In progress |

## Stack

- **Core (`core/`)**: C++20 (`-Wall -Wextra -Wpedantic -Werror`), RAII resource management, lock-free SPSC audio ring buffer, explicit orchestrator state machine, emotion tag parser, sentence chunker, vision trigger, and JNI bridge (`core/src/jni/ancalor_jni.cpp`).
- **Speech-to-text**: `whisper.cpp` (`ggml-tiny-q5_1.bin` in voice loop, `ggml-base-q5_1.bin` + Silero VAD v6.2.0) and Telegram `TinyASR` benchmark harness (`bench/bench_tinyasr.cpp`).
- **LLM / VLM**: `llama.cpp` (`Llama-3.2-1B-Instruct-Q4_0.gguf` resident for voice loop; `Qwen3VL-2B-Instruct-Q4_K_M.gguf` + `mmproj-Q8_0` on demand for vision), pinned to the 2 Cortex-A78 performance cores.
- **Text-to-speech**: `OHF-Voice/piper1-gpl` (`libpiper` + `onnxruntime-android 1.22.0`).
- **Android app (`android/`)**: Kotlin + Jetpack Compose OLED `#000000` UI, foreground service, `AudioRecord` with platform `AcousticEchoCanceler` and `NoiseSuppressor`, `AudioTrack` low-latency barge-in.

## Build and test

Desktop C++20 unit tests with Clang AddressSanitizer, UndefinedBehaviorSanitizer, `clang-format`, and `clang-tidy`:

```bash
./scripts/build_desktop.sh
```

Android APK (runs `DESIGN.md` static checks and Gradle):

```bash
./scripts/build_apk.sh assembleDebug
```

Download SHA256-verified model weights (weights are never committed):

```bash
./scripts/download_models.sh
```

## Documentation

- [ARCHITECTURE.md](ARCHITECTURE.md): components, threads, ownership, failure modes, and latency budgets per phase.
- [BENCHMARKS.md](BENCHMARKS.md): all real-device measurements, exact commands, and model SHA256 hashes.
- [DECISIONS.md](DECISIONS.md): architecture and model trade-offs.
- [DESIGN.md](DESIGN.md): Phase 5 UI specification and color/icon rules.
- [DEVICE.md](DEVICE.md) and [RAM_BUDGET.md](RAM_BUDGET.md): target hardware profile and memory budget.
- [LICENSES.md](LICENSES.md): third-party dependencies and license terms (`piper1-gpl` and `espeak-ng` are GPL-3.0).
