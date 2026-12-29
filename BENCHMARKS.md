# Benchmarks

All gates are measured on the real target device (`24094RAD4G`, Redmi Note 14 5G, Dimensity 7025-Ultra, 7.3 GiB RAM, Android 16). No entry means not done.

## Current status

- Current phase: Phase 1 (Brain) - PASSED (`gate-phase1`)
- Next gate: Phase 2 (Ears: Silero VAD + `whisper.cpp`, 5 s utterance transcribed in < 2 s after speech ends, WER on 20 ES + EN sentences logged).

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

| Date | Device | Model file | Quantization | 5 s audio latency (s) | WER EN (%) | WER ES (%) | Status |
|---|---|---|---|---|---|---|---|

## Phase 3: Voice loop

Gate: < 1.5 s from end of user speech to first audio out over 20 turns (median and p90).

| Date | Device | Stack | Median (s) | p90 (s) | Status |
|---|---|---|---|---|---|

## Phase 4: Eyes

Gate: correctly describes 8 of 10 desk scenes in < 5 s.

| Date | Device | Model file | Quantization | Correct (/10) | Median latency (s) | Status |
|---|---|---|---|---|---|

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
