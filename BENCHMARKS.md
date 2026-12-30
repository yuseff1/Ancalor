# Benchmarks

All gates are measured on the real target device (`24094RAD4G`, Redmi Note 14 5G, Dimensity 7025-Ultra, 7.3 GiB RAM, Android 16). No entry means not done.

## Current status

- Completed gates: Phase 0 (`gate-phase0`), Phase 1 (`gate-phase1`), Phase 2 (`gate-phase2`), Phase 3 (`gate-phase3`), Phase 4 (`gate-phase4`), Phase 5 (`gate-phase5`).
- Phase 6 (ESP32 body): parked until ESP32 hardware is available.
- Current phase: Phase 7 (Acceleration + `TinyASR` streaming STT + end-to-end optimization).

## Phase 0: Setup

- Repo commit: `b45380b`
- Device verification command: `~/ancalor/bench_phase0.sh` (from `scripts/bench_phase0.sh`)
- Desktop sanitizer command: `wsl -d Ubuntu-24.04 -- /mnt/d/Ancalor/scripts/build_desktop.sh` (Clang 18.1.3, ASan+UBSan, clang-format, clang-tidy, Catch2 1/1 PASS)

| Date | Device | Git commit | Binary | Source / Commit | Build flags | `--help` status |
|---|---|---|---|---|---|---|
| 2026-12-29 | `24094RAD4G` | `b45380b` | `llama-cli` | `ggml-org/llama.cpp@333ab2e` | `-G Ninja -DCMAKE_BUILD_TYPE=Release -DGGML_OPENMP=OFF -DGGML_NATIVE=OFF -DLLAMA_BUILD_TESTS=OFF -DLLAMA_CURL=OFF -DCMAKE_C/CXX_FLAGS='-march=armv8.2-a+fp16+dotprod'` | PASS |
| 2026-12-29 | `24094RAD4G` | `b45380b` | `whisper-cli` | `ggml-org/whisper.cpp@c331e9c` | `-G Ninja -DCMAKE_BUILD_TYPE=Release -DGGML_OPENMP=OFF -DGGML_NATIVE=OFF -DWHISPER_BUILD_TESTS=OFF -DCMAKE_C/CXX_FLAGS='-march=armv8.2-a+fp16+dotprod'` | PASS |
| 2026-12-29 | `24094RAD4G` | `b45380b` | `piper_exe` (+ `libpiper.so`) | `OHF-Voice/piper1-gpl@30dbae4` + `onnxruntime-android 1.22.0` | `-G Ninja -DCMAKE_BUILD_TYPE=Release -DONNXRUNTIME_DIR=~/ancalor/onnxruntime-android-1.22.0 -DPIPER_BUILD_TESTS=OFF -DCMAKE_C/CXX_FLAGS='-march=armv8.2-a+fp16+dotprod'` | PASS |

## Phase 1: Brain

Gate: >= 8 tok/s at minute 0, tok/s recorded after 10 min continuous load, TTFT < 1 s for a short prompt.

- Repo commit: `b676ba6`
- Command: `~/ancalor/bench_phase1.sh` (from `scripts/bench_phase1.sh`, `taskset -c 6,7`, `-t 2`, `-c 2048`, `--seed 42`, `--temp 0`, `N = 20` cold + `600s` soak + `N = 20` hot)
- Model SHA256: `089d75c52f4b7ffc56ba998ffc50aae89fcafc755f9e7208aacca281dca6c2ae`
- Battery temperature: `26.5 C` before soak -> `30.4 C` after 10-min soak (+3.9 C; plugged into USB)
- `llama-bench` cross-check (`-t 2`, `taskset -c 6,7`, `-r 5`):
  - Min 0: `pp16 = 38.62 ± 0.36 t/s`, `pp32 = 40.09 ± 0.52 t/s`, `tg64 = 9.02 ± 0.02 t/s`
  - Min 10: `pp16 = 38.67 ± 0.45 t/s`, `pp32 = 40.33 ± 0.37 t/s`, `tg64 = 9.05 ± 0.02 t/s`

| Date | Device | Git commit | Model file | Quantization | TTFT median / p90 (ms) | Min 0 median / p90 (tok/s) | Min 10 median / p90 (tok/s) | Peak RSS (MB) | Status |
|---|---|---|---|---|---|---|---|---|---|
| 2026-12-29 | `24094RAD4G` | `b676ba6` | `Qwen3VL-2B-Instruct-Q4_K_M.gguf` | `Q4_K_M` | `833.95` / `862.90` | `9.00` / `9.10` | `9.00` / `9.00` | `2391.9` | **PASS** |

## Phase 2: Ears

Gate: 5 s utterance transcribed in < 2 s after speech ends; WER on 20 test sentences (ES + EN) logged.

- Repo commit: `7e7c419`
- Command: `python3 ~/ancalor/bench_phase2.py` (from `scripts/bench_phase2.sh`, `whisper-cli -m ggml-base-q5_1.bin --vad -vm ggml-silero-v6.2.0.bin -t 4 -bs 1 -bo 1 -ac 512 -nt -np`)
- Whisper SHA256: `422f1ae452ade6f30a004d7e5c6a43195e4433bc370bf23fac9cc591f01a8898`
- Silero VAD SHA256: `2aa269b785eeb53a82983a20501ddf7c1d9c48e33ab63a41391ac6c9f7fb6987`
- Peak RSS: `130.7 MB` (146.3 MB under the 277 MB STT budget)
- 5.0 s clip (`N = 20` runs): `median = 1886.8 ms`, `p90 = 2894.1 ms`, `min = 1720.4 ms`, `max = 4014.8 ms`

| Date | Device | Git commit | Model file | Quantization | 5 s latency median / p90 (ms) | WER EN (%) | WER ES (%) | WER Total (%) | Peak RSS (MB) | Status |
|---|---|---|---|---|---|---|---|---|---|---|
| 2026-12-29 | `24094RAD4G` | `7e7c419` | `ggml-base-q5_1.bin` + `ggml-silero-v6.2.0.bin` | `Q5_1` | `1886.8` / `2894.1` | `1.27` (1/79) | `12.86` (9/70) | `6.71` (10/149) | `130.7` | **PASS** |

## Phase 3: Voice loop

Gate: < 1.5 s from end of user speech to first audio out over 20 turns (both median and p90 < 1,500 ms).

- Repo commit: `ddb0b1c`
- Command: `~/ancalor/repo/scripts/bench_phase3.sh` (`taskset -c 6,7`, resident `libwhisper.so` + `libllama.so` + `libpiper.so` in one C++20 process, `ac=192`, `n_ctx=512`, `n_batch=64`, greedy, KV-cached system prompt, `SentenceChunker(2, 2)`, 1 warmup + `N = 20` timed turns)
- Models (all SHA256-verified):
  - `ggml-tiny-q5_1.bin` (`81871056...`)
  - `Llama-3.2-1B-Instruct-Q4_0.gguf` (`fa0390e7...`, `71.96 tok/s` prompt, `13.84 tok/s` gen)
  - `en_US-lessac-low.onnx` (`f7d01dde...`)
- Stage breakdown (`N = 20` turns, 20/20 completed with real PCM audio):
  - STT: `median = 191.3 ms`, `p90 = 194.7 ms`
  - LLM + TTS first audio: `median = 789.8 ms`, `p90 = 1110.5 ms`
  - Total end-of-speech to first PCM audio out: `median = 977.5 ms`, `p90 = 1302.9 ms`, `min = 924.5 ms`, `max = 1543.3 ms`

| Date | Device | Git commit | Stack | Median (ms) | p90 (ms) | Min (ms) | Status |
|---|---|---|---|---|---|---|---|
| 2026-12-29 | `24094RAD4G` | `ddb0b1c` | `tiny-q5_1` + `Llama-3.2-1B-Q4_0` + `lessac-low` (C++20 resident) | `977.5` | `1302.9` | `924.5` | **PASS** |

## Phase 4: Eyes

Gate: correctly describes 8 of 10 desk scenes in < 5 s.

- Repo commit: `ddb0b1c`
- Command: `~/ancalor/repo/scripts/bench_phase4.sh` (resident `llama-mtmd-cli --no-warmup --image-max-tokens 64 -t 2 -tb 4 -c 512 --temp 0 --seed 42 -n 16` over 10 verified 224px JPEG desk scenes in `bench/data/desk_scenes/`)
- Model SHA256: `089d75c5...` (`Qwen3VL-2B-Instruct-Q4_K_M.gguf`) + `f9a68fab...` (`mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf`)
- One-time load: `6316.1 ms`
- Per-scene resident inference (`N = 10`): `median = 3970.5 ms`, `p90 = 4146.8 ms`, `min = 2463.6 ms`, `max = 4147.4 ms`

| Date | Device | Git commit | Model file | Quantization | Correct (/10) | Median / p90 latency (ms) | Status |
|---|---|---|---|---|---|---|---|
| 2026-12-29 | `24094RAD4G` | `ddb0b1c` | `Qwen3VL-2B-Instruct-Q4_K_M.gguf` + `mmproj-Q8_0` | `Q4_K_M` + `Q8_0` | `10/10` | `3970.5` / `4146.8` | **PASS** |

## Phase 5: Real Android app

Gate: Phase 3 numbers hold inside the app, barge-in <= 300 ms (10/10), 30 min airplane-mode stability.

- Command: `adb shell am start -n com.ancalor.app/.MainActivity --ez run_bench_phase5 true` (awake screen, `Cpus_allowed_list: 0-7`, `AncalorForegroundService`, `ggml-tiny-q5_1.bin` + `Llama-3.2-1B-Instruct-Q4_0.gguf` + `en_US-lessac-low.onnx`, 1 warmup + `N = 20` turns + 10/10 `AudioTrack` barge-in stop test + `dumpsys gfxinfo com.ancalor.app`)
- In-app 20-turn voice loop: `median = 851.1 ms`, `p90 = 1099.0 ms`, `min = 787.5 ms`, `max = 1134.0 ms` (20/20 completed, faster than Phase 3 terminal `977.5 ms` / `1302.9 ms`)
- Barge-in stop latency: `10/10` passed (`0, 2, 6, 3, 5, 7, 12, 4, 6, 7 ms`, `max = 12 ms`, gate `<= 300 ms`)
- Compose UI frame time (`dumpsys gfxinfo`, 589 frames during live inference): `p50 = 8 ms`, `p90 = 11 ms`, `p95 = 13 ms`, janky frames `4 / 589 (0.68%)` (gate `< 16 ms`)
- Release APK (`assembleRelease`): `34 MB` R8-minified, zero errors, zero hex outside `Theme.kt`, zero Material icons
- 30-minute airplane-mode soak (`soak_phase5.ps1`, `airplane_mode=1` start through end, `1861 s`, same `PID 22630`, zero crashes):
  - Min 0 (`N=20`): `median = 843.3 ms`, `p90 = 1084.0 ms`, barge-in `10/10` (`max = 38 ms`)
  - Min 10 (`N=20`): `median = 805.0 ms`, `p90 = 1048.8 ms`, barge-in `10/10` (`max = 11 ms`), PSS `1712 MB`, temp `24.0 C`
  - Min 20 (`N=20`): `median = 805.5 ms`, `p90 = 1052.5 ms`, barge-in `10/10` (`max = 7 ms`), PSS `1710 MB`, temp `23.5 C`
  - Min 30 (`N=20`): `median = 835.5 ms`, `p90 = 1067.3 ms`, barge-in `10/10` (`max = 7 ms`), PSS `1283 MB`, temp `23.8 C`

| Date | Device | App build | Loop median / p90 (ms) | Barge-in (/10, max ms) | UI frame p50 / p90 (ms) | 30 min soak | Status |
|---|---|---|---|---|---|---|---|
| 2026-12-29 | `24094RAD4G` | `f20b9de` (debug JNI) | `835.5` / `1067.3` (min 30) | `40/40` (`38 ms` max, `7 ms` min 30) | `8` / `11` | **PASS** (`1861 s`, `PID 22630`, `airplane_mode=1`) | **PASS** |

## Phase 6: Body

Gate: eyes switch to "listening" <= 200 ms of speech start and reflect reply emotion while talking.

| Date | Device | Firmware / Transport | Listening latency (ms) | Emotion sync | Status |
|---|---|---|---|---|---|

## Phase 7: Acceleration

Gate: before/after table comparing CPU `llama.cpp` vs GPU/NPU accelerator.

| Date | Device | Backend | Model / Quant | TTFT (s) | Tok/s | Battery (%/hr) | Temp @ 10 min (C) |
|---|---|---|---|---|---|---|---|
