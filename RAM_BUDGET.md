# RAM Budget

Target device: Xiaomi Redmi Note 14 5G (`24094RAD4G`), 7.3 GiB (7,475 MB) reported RAM.
Hard ceiling (`AGENTS.md`): **50% of device RAM = 3.65 GiB (3,737 MB)**.

## Worst-case simultaneous load (all models + runtimes)

| Component | Model / File | Weights (MB) | Runtime + KV / scratch (MB) | Total (MB) | Notes |
|---|---|---|---|---|---|
| Voice activity detection | `ggml-silero-v6.2.0.bin` | 1 | 15 | 16 | Always resident in voice loop |
| Speech-to-text (Ears) | `whisper.cpp` `ggml-base.bin` (or `base-q5_1`, 57 MB) | 141 | 220 | 361 | Worst-case FP16 `base`; drops to ~277 MB with `base-q5_1` |
| LLM Brain (EN + ES) | `Qwen3VL-2B-Instruct-Q4_K_M.gguf` | 1,056 | 400 | 1,456 | 2,048 context KV cache + ggml scratch |
| Vision encoder (Eyes) | `mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf` | 424 | 180 | 604 | Loaded on demand in Phase 4, still budgeted here |
| Text-to-speech (Voice) | Piper ONNX (1 EN + 1 ES medium voice) | 126 | 120 | 246 | `libpiper` + `libonnxruntime.so` + `espeak-ng` |
| App & orchestrator | Ancalor C++ core + Android Kotlin host (Phase 5) | 0 | 150 | 150 | Ring buffers, JNI, foreground service |
| **Total (with vision)** | | **1,748** | **1,085** | **2,833** | **37.9% of 7,475 MB (904 MB under ceiling)** |
| **Total (voice loop only)** | | **1,324** | **905** | **2,229** | **29.8% of 7,475 MB (1,508 MB under ceiling)** |

## Enforcement

- Phase 1 measures real peak RSS of `llama-cli` / `llama-bench` on `24094RAD4G` and verifies it stays within the 1,456 MB LLM slice.
- If measured RSS exceeds the budget in any phase, we switch to a smaller model or quantization before advancing.
