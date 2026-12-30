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

---

## Phase 3: Voice loop (C++20 orchestrator)

Phase 3 builds the C++20 core library (`libancalor_core`) and native ARM64 terminal orchestrator (`ancalor_voice_loop`) that keeps Whisper, Silero VAD, Llama, and Piper resident in memory and streams LLM tokens directly into Piper sentence-by-sentence to beat the `< 1.5 s` end-of-speech-to-first-audio gate.

### Components

1. `Result<T>` (`core/include/ancalor/result.hpp`): explicit C++20 error/value return type (`std::variant<T, Error>`) marked `[[nodiscard]]`. No exceptions for control flow, no swallowed errors.
2. `SpscRingBuffer<T>` (`core/include/ancalor/spsc_ring_buffer.hpp`): lock-free single-producer/single-consumer power-of-two ring buffer using `std::atomic<std::size_t>` with acquire/release ordering. Zero allocations and zero locks in `push()`/`pop()`.
3. `Config` (`core/include/ancalor/config.hpp`, `core/src/config.cpp`): TOML subset parser reading `config/ancalor.toml` with documented defaults and explicit validation errors.
4. `EmotionParser` (`core/include/ancalor/emotion_parser.hpp`, `core/src/emotion_parser.cpp`): incremental parser that extracts a leading `[emotion:<name>]` tag from streamed LLM text, emits the typed `Emotion` enum, and strips the tag before TTS.
5. `SentenceChunker` (`core/include/ancalor/sentence_chunker.hpp`, `core/src/sentence_chunker.cpp`): accumulates streamed text chunks and flushes speakable segments early (first chunk flushes on `,`, `.`, `!`, `?`, `\n` once `>= 3` words; subsequent chunks flush on `.`, `!`, `?`, `\n`) so Piper starts speaking while the LLM is still generating.
6. `OrchestratorStateMachine` (`core/include/ancalor/state_machine.hpp`, `core/src/state_machine.cpp`): explicit finite state machine with 6 states (`Idle`, `Listening`, `Transcribing`, `Thinking`, `Speaking`, `Interrupted`), typed events, deterministic transitions, and `std::chrono::steady_clock` stage latency tracking.
7. Native engine wrappers (`core/src/native/`): RAII wrappers around `libwhisper.so`, `libllama.so`, and `libpiper.so` compiled on ARM64 with `-DANCALOR_ENABLE_NATIVE_ENGINES=ON`. `LlamaEngine` caches the system-prompt KV prefix (`n_sys_tokens`) so each user turn only evaluates the new user tokens.

### Data flow (Phase 3)

```text
Audio source (mic / 16 kHz PCM WAV)
  -> SpscRingBuffer<int16_t> (lock-free, no alloc)
  -> Silero VAD detects end-of-speech -> t0 = steady_clock::now()
  -> State: Listening -> Transcribing
  -> WhisperEngine (resident ggml-base-q5_1, -t 4, greedy, ac=256) -> transcript
  -> State: Transcribing -> Thinking
  -> LlamaEngine (resident Qwen3VL-2B Q4_K_M, cached system KV, cores 6-7, -t 2)
     -> streams tokens -> EmotionParser (strips [emotion:...])
     -> SentenceChunker (flushes first clause/sentence)
  -> State: Thinking -> Speaking
  -> PiperEngine (resident libpiper.so + en/es ONNX) -> first PCM audio chunk
  -> t1 = steady_clock::now()  (gate: t1 - t0 < 1,500 ms over N=20 turns)
```

### Threads and ownership

| Thread | Owner | Responsibility | Synchronization |
|---|---|---|---|
| Audio producer thread (or WAV feeder) | Audio capture layer | Writes 16 kHz PCM frames into `SpscRingBuffer` | Lock-free `SpscRingBuffer::push` (release) |
| Orchestrator main thread | `VoiceLoop` | Consumes audio, drives `OrchestratorStateMachine`, runs VAD -> Whisper -> LLM streaming -> Piper | Lock-free `SpscRingBuffer::pop` (acquire); `std::atomic<bool>` barge-in flag |
| ggml worker threads | `libwhisper` / `libllama` | Internal tensor compute (OpenMP off) | Managed inside each C library; never run concurrently with each other |

### Interfaces

```cpp
enum class State { Idle, Listening, Transcribing, Thinking, Speaking, Interrupted };
enum class Event { SpeechStart, SpeechEnd, TranscriptReady, TranscriptEmpty,
                   FirstAudioReady, PlaybackComplete, BargeIn, ErrorOccurred, Reset };
enum class Emotion { Neutral, Happy, Angry, Thinking, Listening, Talking };
```

### Failure modes and handling

| Failure mode | Cause | Handling |
|---|---|---|
| Ring buffer overflow | Producer outruns consumer during heavy CPU load | `push()` returns exact count written (never blocks or allocates); caller increments drop counter and logs it. |
| Empty or silence-only transcript | Background noise tripped VAD | `Event::TranscriptEmpty` transitions `Transcribing -> Idle` without invoking LLM or TTS. |
| Malformed or missing `[emotion:...]` tag | Small LLM omits tag | `EmotionParser` defaults to `Emotion::Neutral` after buffering past tag prefix and forwards all text to TTS unchanged. |
| Barge-in during `Speaking` | User starts talking while Piper is playing | `Event::BargeIn` transitions `Speaking -> Interrupted -> Listening`, cancels remaining synthesis, and flushes playback buffer. |
| Missing/invalid config key or model file | Bad `ancalor.toml` or missing download | `parse_config()` / engine init returns `Result<T>` error; caller prints exact reason and exits non-zero. |

### Latency budget per stage (Phase 3 gate: < 1,500 ms total)

| Stage | Target budget (ms) |
|---|---|
| Resident Whisper STT (`base-q5_1`, greedy, `ac=256`, `-t 4`) | <= 600 |
| Resident LLM prompt eval (cached system KV, ~10 user tokens, cores 6-7) | <= 300 |
| LLM first clause generation (4 to 6 tokens @ 9.0 tok/s) | <= 500 |
| Piper first PCM audio synthesis (`libpiper.so` resident) | <= 100 |
| **Total end-of-speech to first audio out** | **< 1,500 ms (median and p90 logged over N=20)** |

---

## Phase 4: Eyes (on-demand VLM triggered by voice)

Phase 4 adds triggered vision using `Qwen3VL-2B-Instruct-Q4_K_M.gguf` + `mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf` via `llama-mtmd-cli` (and `libmtmd.so` for Phase 5 JNI). Vision NEVER runs continuously; it executes only when `ancalor::should_trigger_vision(transcript)` matches an explicit visual intent (English or Spanish).

### Components

1. `VisionTrigger` (`core/include/ancalor/vision_trigger.hpp`, `core/src/vision_trigger.cpp`): case-insensitive, accent-tolerant phrase matcher that returns `true` only for explicit visual queries ("what do you see", "look at", "what is this", "describe what", "que ves", "mira esto", "que hay en"). Unit-tested with Catch2.
2. Camera capture (`termux-camera-photo` in Phase 4 terminal mode; CameraX in Phase 5 app) or fixed 336x336 desk-scene golden images in `bench/data/desk_scenes/`.
3. `llama-mtmd-cli` (`ggml-org/llama.cpp@333ab2e`): runs `Qwen3VL-2B-Instruct-Q4_K_M.gguf` + `mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf` on demand, resized to `<= 336px` so image encoding stays fast on CPU (`< 5 s` gate).
4. `bench/bench_phase4.py` + `scripts/bench_phase4.sh`: runs 10 fixed desk-scene images through `llama-mtmd-cli`, checks expected object keywords, records latency per scene (median and p90), and verifies `>= 8/10` accuracy in `< 5 s`.

### Data flow (Phase 4)

```text
User speech transcript -> should_trigger_vision(transcript)
  - false -> normal Phase 3 text-only voice loop (zero vision RAM/CPU cost)
  - true  -> capture 1 frame (or load golden desk image, resized <= 336px)
          -> llama-mtmd-cli -m Qwen3VL-2B-Instruct-Q4_K_M.gguf --mmproj mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf --image <frame.jpg>
          -> spoken answer via Piper TTS
```

### Threads and ownership

- On-demand invocation: vision runs sequentially when triggered, never in a background frame loop.
- Thread count pinned via `taskset -c 6,7 -t 2` (or `-t 4` if faster for vision encoder — swept on device before logging).

### Failure modes and handling

| Failure mode | Cause | Handling |
|---|---|---|
| Latency >= 5 s per image | Raw high-res phone photo (4000x3000) produces too many visual patches | Downscale captured frame to `<= 336px` on the long edge before feeding `llama-mtmd-cli`. |
| False vision trigger on normal chat | Over-broad keyword match (e.g. "I see what you mean") | `VisionTrigger` matches explicit visual-request phrases and unit tests verify non-visual "I see" returns `false`. |
| `termux-camera-photo` permission denied | Android `CAMERA` permission not granted to Termux:API | Log honestly in known limitations; validate the 10-scene accuracy + `< 5 s` latency gate on 10 real golden desk-scene images. |

### Latency budget (Phase 4 gate)

| Metric | Gate requirement |
|---|---|
| Desk scene accuracy | >= 8 of 10 scenes correctly described |
| End-to-end vision latency per scene | < 5,000 ms |

---

## Phase 5: Real Android app (Kotlin + Jetpack Compose + JNI)

Phase 5 wraps the C++20 `ancalor_core` + native engines into a single-screen OLED Android app following `DESIGN.md`, built in two gated steps:
- Step 1 (UI review): Fake-states Compose screen installed on `24094RAD4G` with real screenshots of every eye state, Settings sheet, subtitles, and error bar. Wait for user "go".
- Step 2 (Pipeline wiring): Foreground service, Android `AudioRecord` with platform `AcousticEchoCanceler` + `NoiseSuppressor`, `AudioTrack`, JNI bridge to `core/`, barge-in (`<= 300 ms`, 10/10), and 30-minute airplane-mode soak.

### Components

1. `android/app/src/main/java/com/ancalor/app/ui/theme/Theme.kt`: single source of truth for all colors (`AncalorColors`), spacing tokens (`AncalorSpacing`), and Roboto type tokens (`AncalorTypography`). Zero hex values outside this file.
2. `android/app/src/main/res/drawable/ic_*.xml`: 7 original 24x24 1.5 dp rounded-stroke vector drawables (`ic_mic`, `ic_mic_off`, `ic_settings`, `ic_close`, `ic_body`, `ic_body_off`, `ic_camera`).
3. `AncalorEyes.kt`: single Jetpack Compose `Canvas` rendering all 6 presence states (`Idle`, `Listening`, `Thinking`, `Speaking`, `Seeing`, `Muted`) at <= 30 fps idle / 60 fps active, with zero per-frame bitmap decoding and static fallback when system animations are off.
4. `AncalorScreen.kt` + `SettingsSheet.kt`: pure `#000000` single screen with top-right settings icon, center eyes, optional 1-line subtitle (off by default, 3 s fade), 20 dp rounded frame preview when `Seeing`, `#F87171` 1-line error bar, bottom-center mic button, and 5-row bottom sheet. Debug-only (`BuildConfig.DEBUG`) long-press overlay for engineering metrics.
5. `AncalorForegroundService.kt` + `NativeBridge.kt` (Step 2): keeps audio + inference alive in airplane mode, owns `AudioRecord` (with `AcousticEchoCanceler` and `NoiseSuppressor`) -> JNI -> `SpscRingBuffer` -> `OrchestratorStateMachine` -> `AudioTrack`.

### Threads and ownership (Step 2)

| Thread | Owner | Responsibility |
|---|---|---|
| Main / UI thread | Jetpack Compose | Renders `AncalorEyes` Canvas (< 16 ms/frame), never blocks on JNI or audio |
| Audio capture thread | `AncalorForegroundService` | Reads `AudioRecord` (16 kHz mono, AEC + NS enabled), pushes into C++ `SpscRingBuffer` |
| Orchestrator thread | C++20 `core/` via JNI | Runs VAD -> Whisper -> Llama streaming -> Piper, triggers barge-in stop <= 300 ms |
| Audio playback thread | `AncalorForegroundService` | Streams Piper PCM into `AudioTrack`; flushes immediately on `Event::kBargeIn` |

### Failure modes and handling

| Failure mode | Cause | Handling |
|---|---|---|
| Mic or Camera permission denied | User denied or revoked OS permission | Show 1-line `#F87171` error above mic button ("Mic blocked. Open settings.") with direct action. |
| UI jank (> 16 ms/frame) | Heavy allocations or inference on main thread | All inference and audio run off the UI thread; eyes draw simple vector geometry on one `Canvas`. |
| Speaker echo triggers false barge-in | Mic picks up Piper output | Attach Android `AcousticEchoCanceler` + `NoiseSuppressor` to `AudioRecord` audio session ID. |

### Performance & gate budget (Phase 5)

| Metric | Gate requirement |
|---|---|
| UI frame time with eyes animating | < 16 ms (verified on phone) |
| Voice loop latency inside app | Within 5% of Phase 3 terminal median (`977.5 ms`) and p90 (`1,302.9 ms`) |
| Barge-in TTS stop | <= 300 ms (10 of 10) |
| Airplane-mode soak | 30 minutes without crashing |

---

## Phase 7: Acceleration and end-to-end latency optimization

Phase 6 (ESP32 body) is parked until ESP32 hardware is available. Phase 7 targets the three measured latency bottlenecks on `24094RAD4G` (Dimensity 7025-Ultra: 2x Cortex-A78 + 6x Cortex-A55, PowerVR BXM-8-256 GPU with `/vendor/lib64/libOpenCL.so` and `/vendor/lib64/hw/vulkan.mtk.so`, MediaTek NeuroPilot `/vendor/lib64/libneuron_runtime.5.so`).

### Measured baseline (Phase 5, `3f81a02`)

Total end-of-speech to first audio out is `835.5 ms` median (`1,067.3 ms` p90):
- STT (`whisper.cpp` `ggml-tiny-q5_1.bin`, non-streaming): `~182 ms` (22%)
- LLM prefill + first 2-word decode (`llama.cpp` CPU, `Llama-3.2-1B-Instruct-Q4_0.gguf`, 2x Cortex-A78): `~550 ms` (66%)
- TTS first chunk (`libpiper` `en_US-lessac-low.onnx`): `~100 ms` (12%)

### Components

1. **LiteRT-LM Android backend (`com.google.ai.edge.litertlm:litertlm-android`)**: benchmarks GPU (PowerVR BXM-8-256 via OpenCL) vs CPU (XNNPACK + KleidiAI) on ungated `.litertlm` models (`Qwen2.5-1.5B-Instruct`, `Qwen3-0.6B`) directly inside the Android app, reporting TTFT, decode tok/s, battery %/hr, and 10-minute battery temperature against CPU `llama.cpp`.
2. **`llama.cpp` ARM/GPU backend tests**: evaluates `-DGGML_CPU_KLEIDIAI=ON` (Arm KleidiAI `dotprod` micro-kernels) and `-DGGML_VULKAN=ON` (PowerVR BXM-8-256 Vulkan compute) on the exact same `Llama-3.2-1B-Instruct-Q4_0.gguf` and `Qwen3VL-2B-Instruct-Q4_K_M.gguf` weights so the CPU vs accelerator comparison is strictly apples-to-apples.
3. **Telegram `TinyASR` (`dkaraush/tinyasr`, Apache-2.0, `c-api` + `TelegramMessenger/TinyASR` `en-es-it-pt.tzf`)**: streaming Zipformer RNN-T/TDT + built-in Silero VAD and end-of-turn head. Audio is encoded chunk-by-chunk *during* speech so end-of-speech finalization drops from `~182 ms` (`whisper.cpp`) toward `< 35 ms`, while covering both English and Spanish in one ~35 MB INT4 pack. Benchmarked head-to-head against `whisper.cpp` on the 20-sentence EN/ES golden set for both latency and WER.
4. **Live mic-to-speaker loop in `MainActivity.kt`**: wires `AudioPipeline.startCapture()` -> VAD -> streaming STT -> LLM -> Piper -> `AudioTrack` with live barge-in so every speedup is verified in real voice conversation.

### Data flow (Phase 7 target)

```text
AudioRecord (16 kHz, AEC+NS)
   -> SpscRingBuffer (lock-free, zero alloc)
   -> TinyASR streaming chunks DURING speech (or whisper.cpp fallback)
   -> Speech-end EOU (< 35 ms final text)
   -> Accelerated LLM backend (fastest verified winner: LiteRT-LM GPU/CPU vs llama.cpp KleidiAI/Vulkan)
   -> SentenceChunker(2, 2) -> libpiper -> AudioTrack (barge-in <= 300 ms)
```

### Threads and ownership

| Thread | Owner | Responsibility |
|---|---|---|
| Main / UI thread | Jetpack Compose | Renders `AncalorEyes` Canvas (< 16 ms/frame), never blocks on JNI or audio |
| Audio capture thread | `AudioPipeline` | Reads 16 kHz mono frames from `AudioRecord` (AEC+NS), checks RMS barge-in, feeds streaming STT / ring buffer |
| Inference thread | C++20 JNI or LiteRT-LM engine | Runs STT finalization + accelerated LLM + Piper synthesis off the UI thread |
| Playback thread | `AudioPipeline` | Streams Piper PCM into `AudioTrack`, flushes immediately on `triggerBargeIn()` |

### Failure modes and handling

| Failure mode | Cause | Handling |
|---|---|---|
| PowerVR OpenCL/Vulkan driver rejects FP16/INT4 shader or falls back to CPU | Imagination BXM-8-256 mobile GPU driver limitations | Detect actual backend execution time + logcat driver messages; never claim GPU acceleration if it silently falls back to CPU; log real numbers honestly in `BENCHMARKS.md`. |
| `TinyASR` WER regresses on Spanish/English vs `whisper.cpp` | INT4 Zipformer vs Whisper `base-q5_1` | Measure exact EN + ES WER on the same 20 golden WAVs before replacing `whisper.cpp`. Keep whichever wins on real numbers. |
| Thermal throttling over 10-minute sustained GPU/NPU load | SoC power envelope (~4-5 W sustained) | Measure TTFT, tok/s, battery %/hr, and battery temperature at minute 0 and minute 10 for every backend in `BENCHMARKS.md`. |

### Latency & gate budget (Phase 7)

| Metric | Baseline (CPU `llama.cpp`) | Target |
|---|---|---|
| Before/after table in `BENCHMARKS.md` | `Llama-3.2-1B-Q4_0` + `Qwen3VL-2B-Q4_K_M` | Complete table: TTFT, tok/s, battery %/hr, temp @ 10 min |
| STT end-of-speech latency | `182 ms` (`whisper tiny-q5_1`) | `< 40 ms` (`TinyASR` streaming) |
| End-to-end voice loop median | `835.5 ms` | `< 500 ms` (target) |
