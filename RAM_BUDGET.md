# RAM Budget

Target device: Xiaomi Redmi Note 14 5G (`24094RAD4G`), 7.3 GiB (7,475 MB) reported RAM.
Hard ceiling (`AGENTS.md`): **50% of device RAM = 3.65 GiB (3,737 MB)**.

## Worst-case simultaneous load (all models + runtimes)

| Component | Model / File | Weights (MB) | Runtime + KV / scratch (MB) | Total (MB) | Notes |
|---|---|---|---|---|---|
| Voice activity detection | `ggml-silero-v6.2.0.bin` | 1 | 15 | 16 | Always resident in voice loop |
| Speech-to-text (Ears) | `whisper.cpp` `ggml-base-q5_1.bin` | 57 | 74 | 131 | **Measured peak RSS on `24094RAD4G` (`130.7 MB`, includes Silero VAD)** |
| LLM Brain (EN + ES) | `Qwen3VL-2B-Instruct-Q4_K_M.gguf` | 1,056 | 1,336 | 2,392 | **Measured peak RSS on `24094RAD4G` (`-c 2048`, includes mmap + ARM repack + KV)** |
| Vision encoder (Eyes) | `mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf` | 424 | 180 | 604 | Loaded on demand in Phase 4, still budgeted here |
| Text-to-speech (Voice) | Piper ONNX (1 active medium voice + ORT) | 63 | 120 | 183 | `libpiper` + `libonnxruntime.so` + `espeak-ng` |
| App & orchestrator | Ancalor C++ core + Android Kotlin host (Phase 5) | 0 | 150 | 150 | Ring buffers, JNI, foreground service |
| **Total (with vision)** | | **1,601** | **2,021** | **3,622** | **48.5% of 7,475 MB (115 MB under ceiling)** |
| **Total (voice loop only)** | | **1,177** | **1,841** | **3,018** | **40.4% of 7,475 MB (719 MB under ceiling)** |

## Enforcement

- Phase 1 measures real peak RSS of `llama-cli` / `llama-bench` on `24094RAD4G` and verifies it stays within the 1,456 MB LLM slice.
- If measured RSS exceeds the budget in any phase, we switch to a smaller model or quantization before advancing.
