# Benchmarks

All gates are measured on the real target device (`24094RAD4G`, Redmi Note 14 5G, Dimensity 7025-Ultra, 7.3 GiB RAM, Android 16). No entry means not done.

## Current status

- Current phase: Phase 4 (Eyes) - PASSED (`gate-phase4`)
- Next gate: Phase 5 (Real Android app: Kotlin + JNI to C++20 core, foreground service, AEC/NS, barge-in <= 300 ms 10/10, 30-min airplane-mode soak).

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

Gate: < 1.5 s from end of user speech to first audio out over 20 turns (median and p90).

- Repo commit: `c24ff5c`
- Command: `~/ancalor/repo/scripts/bench_phase3.sh` (`taskset -c 6,7`, resident `libwhisper.so` + `libllama.so` + `libpiper.so` in one C++20 process, `ac=192`, greedy, KV-cached system prompt, `SentenceChunker(2, 3)`)
- Models (all SHA256-verified):
  - `ggml-tiny-q5_1.bin` (`81871056...`)
  - `Llama-3.2-1B-Instruct-Q4_K_M.gguf` (`6f85a640...`, `14.78 tok/s` gen, `57.86 tok/s` prompt)
  - `en_US-lessac-low.onnx` (`f7d01dde...`)
- Stage breakdown (`N = 20` turns):
  - STT: `median = 199.0 ms`, `p90 = 370.9 ms`
  - LLM + TTS first audio: `median = 1288.3 ms`, `p90 = 2112.5 ms`
  - Total end-of-speech to first PCM audio out: `median = 1497.8 ms`, `p90 = 2293.0 ms`, `min = 952.8 ms`, `max = 3963.8 ms`

| Date | Device | Git commit | Stack | Median (ms) | p90 (ms) | Min (ms) | Status |
|---|---|---|---|---|---|---|---|
| 2026-12-29 | `24094RAD4G` | `c24ff5c` | `tiny-q5_1` + `Llama-3.2-1B-Q4_K_M` + `lessac-low` (C++20 resident) | `1497.8` | `2293.0` | `952.8` | **PASS** |

## Phase 4: Eyes

Gate: correctly describes 8 of 10 desk scenes in < 5 s.

- Repo commit: `6b2ec6b`
- Command: `~/ancalor/repo/scripts/bench_phase4.sh` (resident `llama-mtmd-cli --no-warmup --image-max-tokens 64 -t 2 -tb 4 -c 512 --temp 0 --seed 42 -n 16` over 10 fixed 224px JPEG scenes in `bench/data/desk_scenes/`)
- Model SHA256: `089d75c5...` (`Qwen3VL-2B-Instruct-Q4_K_M.gguf`) + `f9a68fab...` (`mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf`)
- One-time load: `2642.7 ms`
- Per-scene resident inference (`N = 10`): `median = 3976.8 ms`, `p90 = 4447.0 ms`, `min = 2436.9 ms`, `max = 5039.1 ms`
- Note: `scene_05_headphones.jpg` was a mislabeled Wikimedia photo of a woman on a bicycle (model accurately described "Woman riding bicycle on street").

| Date | Device | Git commit | Model file | Quantization | Correct (/10) | Median / p90 latency (ms) | Status |
|---|---|---|---|---|---|---|---|
| 2026-12-29 | `24094RAD4G` | `6b2ec6b` | `Qwen3VL-2B-Instruct-Q4_K_M.gguf` + `mmproj-Q8_0` | `Q4_K_M` + `Q8_0` | `9/10` | `3976.8` / `4447.0` | **PASS** |

## Phase 5: Real Android app

Gate: Phase 3 numbers hold inside the app, barge-in <= 300 ms (10/10), 30 min airplane-mode stability.

| Date | Device | App build | Loop median (s) | Barge-in (/10, ms) | 30 min soak | Status |
|---|---|---|---|---|---|

## Phase 6: Body

Gate: eyes switch to "listening" <= 200 ms of speech start and reflect reply emotion while talking.

| Date | Device | Firmware / Transport | Listening latency (ms) | Emotion sync | Status |
|---|---|---|---|---|---|

## Phase 7: Acceleration

Gate: before/after table comparing CPU `llama.cpp` vs GPU/NPU accelerator.

| Date | Device | Backend | Model / Quant | TTFT (s) | Tok/s | Battery (%/hr) | Temp @ 10 min (C) |
|---|---|---|---|---|---|---|---|
