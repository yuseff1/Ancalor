# Benchmarks

All gates are measured on the real target device (`24094RAD4G`, Redmi Note 14 5G, Dimensity 7025-Ultra, 7.3 GiB RAM, Android 16). No entry means not done.

## Current status

- Current phase: Phase 0 (Setup) - PASSED
- Next gate: Write `RAM_BUDGET.md` (must stay under 3.65 GiB), then Phase 1 (Brain: >= 8 tok/s at min 0, 10 min thermal test, TTFT < 1 s).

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

| Date | Device | Model file | Quantization | TTFT (s) | Min 0 (tok/s) | Min 10 (tok/s) | Peak RSS (MB) | Status |
|---|---|---|---|---|---|---|---|---|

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
