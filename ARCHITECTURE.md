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

---

## Phase 1: Brain (local LLM on CPU)

Phase 1 verifies that a single 1B to 3B 4-bit GGUF instruct model runs fast enough on the phone's CPU both cold (minute 0) and hot (after 10 minutes of continuous load), with TTFT under 1 s.

### Components

1. `llama-bench` and `llama-cli` (`ggml-org/llama.cpp@333ab2e`): run the quantized GGUF model on the phone's ARMv8.2-A CPU (`fp16`, `dotprod`, OpenMP off).
2. `Qwen3VL-2B-Instruct-Q4_K_M.gguf` (1,056.1 MB, SHA256 verified by `scripts/download_models.sh`): single multimodal 2B model used for text in Phase 1 and paired with `mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf` in Phase 4.
3. `scripts/bench_phase1.sh`: deterministic benchmark runner (fixed prompt, fixed seed `42`, `N = 20` short-prompt TTFT + generation runs for median and p90, followed by a 10-minute continuous generation thermal soak and post-soak measurement).

### Data flow (Phase 1)

```text
scripts/download_models.sh -> verifies SHA256 -> models/Qwen3VL-2B-Instruct-Q4_K_M.gguf
scripts/bench_phase1.sh    -> 20x deterministic llama-cli runs (TTFT, tok/s, peak RSS)
                           -> 10-minute continuous llama-cli load loop (thermal soak)
                           -> post-soak llama-cli / llama-bench measurement -> BENCHMARKS.md
```

### Threads and ownership

- Thread count is pinned via `-t 4` (tested against `-t 2`, `-t 4`, `-t 6` in `llama-bench` to find the fastest setting on the 2x A78 + 6x A55 topology without starving the big cores).
- Single process per benchmark invocation; no background threads in `core/`.

### Interfaces

Phase 1 CLI invocation contract:
- `llama-cli -m <model.gguf> -t <threads> -c 2048 --seed 42 --temp 0 --no-display-prompt -n 64 -p "<fixed_prompt>"`
- `llama-bench -m <model.gguf> -t <threads> -p 32 -n 64 -r 5`

### Failure modes and handling

| Failure mode | Cause | Handling |
|---|---|---|
| SHA256 mismatch on download | Interrupted download or upstream file change | `scripts/download_models.sh` deletes the corrupted file and exits non-zero. |
| Generation < 8 tok/s or TTFT >= 1 s | Thread count mismatch on big.LITTLE cores or model too large | Sweep `-t 2/4/6` via `llama-bench`; if still below gate, stop and report before switching model (Rule 8). |
| Severe thermal throttling at min 10 | Sustained 6-core load heats SoC | Log exact min-0 and min-10 tok/s + battery/thermal zone temperature in `BENCHMARKS.md`; tune thread count to big cores if needed. |
| Peak RSS > 1,456 MB budget | Large context or extra buffers | Cap `-c 2048` and verify RSS via `/usr/bin/time -v` or `/proc/<pid>/status`. |

### Latency budget (Phase 1 gate)

| Metric | Gate requirement |
|---|---|
| Short-prompt TTFT (median) | < 1,000 ms |
| Generation throughput (minute 0) | >= 8.0 tok/s |
| Generation throughput (minute 10) | Recorded (thermal throttling baseline) |
| Peak RSS | <= 1,456 MB (inside 3,737 MB total RAM budget) |

---

## Phase 2: Ears (Silero VAD + whisper.cpp)

Phase 2 verifies local speech-to-text with Voice Activity Detection on the target phone (`24094RAD4G`), using deterministic 16 kHz mono WAV inputs (10 English + 10 Spanish golden sentences + a 5-second utterance) and Termux live mic capture where `termux-api` is available.

### Components

1. `whisper-cli` (`ggml-org/whisper.cpp@c331e9c`): runs both Silero VAD (`--vad -vm ggml-silero-v6.2.0.bin`) and Whisper transcription (`-m ggml-base-q5_1.bin`) in one native ARM64 process.
2. `ggml-silero-v6.2.0.bin` (0.8 MB, SHA256 verified): detects speech start/end so silence is stripped before Whisper runs.
3. `ggml-base-q5_1.bin` (56.9 MB, SHA256 verified): multilingual (English + Spanish) quantized Whisper Base model chosen to stay well within `RAM_BUDGET.md` and hit `< 2 s` latency on a 5 s utterance.
4. `bench/data/phase2_sentences.tsv` + `scripts/bench_phase2.sh`: 20 fixed test sentences (10 EN, 10 ES) rendered to 16 kHz mono WAVs using Piper TTS (`en_US-lessac-medium`, `es_ES-davefx-medium`) + `sox`, plus a 5.0 s utterance benchmark (`N = 20` runs, median and p90) and exact Word Error Rate (WER) calculation.

### Data flow (Phase 2)

```text
16 kHz mono PCM WAV (golden clip or live mic)
  -> whisper-cli --vad -vm ggml-silero-v6.2.0.bin -m ggml-base-q5_1.bin -t <threads> -l <en|es> -nt
  -> transcript text + elapsed wall-clock latency (ms)
  -> scripts/bench_phase2.sh computes exact WER (EN & ES) + 5 s latency (median & p90)
```

### Threads and ownership

- Thread count is swept on `24094RAD4G` (`-t 2` pinned to Cortex-A78 cores `6,7` vs `-t 4` vs `-t 6`) before running the N=20 latency gate.
- Single process per utterance; no shared mutable state.

### Interfaces

Phase 2 CLI invocation contract:
- `whisper-cli -m <whisper.bin> --vad -vm <silero.bin> -f <16khz.wav> -l <en|es> -t <threads> -nt -np`

### Failure modes and handling

| Failure mode | Cause | Handling |
|---|---|---|
| 5 s utterance latency >= 2.0 s | Model too large or sub-optimal thread/core pinning | Sweep `-t 2` (`taskset -c 6,7`) vs `-t 4`; if `base-q5_1` exceeds 2.0 s, stop and report before switching to `tiny` (Rule 8). |
| High WER on Spanish or English | Wrong sample rate (must be 16 kHz mono) or language flag | Enforce 16 kHz mono 16-bit PCM via `sox` and pass explicit `-l en` / `-l es` (or measure auto-detect separately). |
| `termux-microphone-record` unavailable | Termux:API Android companion app not installed or mic permission denied | Report honestly in known limitations and run full golden WAV gate first; never fake live mic capture. |

### Latency budget (Phase 2 gate)

| Metric | Gate requirement |
|---|---|
| 5 s utterance transcription after speech ends (median) | < 2,000 ms |
| 20-sentence WER (10 EN + 10 ES) | Measured and logged in `BENCHMARKS.md` |
| Peak RSS | <= 277 MB (inside 3,737 MB total RAM budget) |
