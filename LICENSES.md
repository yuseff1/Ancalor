# Licenses

Every third-party dependency used by Ancalor, its license, and what that means for distribution.

| Dependency | Pinned version / commit | License | What it means for Ancalor |
|---|---|---|---|
| `ggml-org/llama.cpp` | `333ab2e` | MIT | Permissive. Allowed in open-source or closed-source builds with copyright notice. |
| `ggml-org/whisper.cpp` | `c331e9c` | MIT | Permissive. Allowed in open-source or closed-source builds with copyright notice. |
| `OHF-Voice/piper1-gpl` (`libpiper`) | `30dbae4` | GPL-3.0 | Strong copyleft. Fine for an open-source GPL-3.0 repo; if Ancalor ever ships closed-source, `piper1-gpl` must be replaced or kept in a separate process boundary according to GPL terms. |
| `espeak-ng` (built by `libpiper`) | `212928b3` | GPL-3.0 | Strong copyleft. Same implication as `piper1-gpl` above. |
| `tsukumijima/open_jtalk` (built by `libpiper`) | `4a1ef708` | Modified BSD (3-clause) | Permissive. Requires copyright notice and disclaimer. |
| `microsoft/onnxruntime` (`onnxruntime-android`) | `1.22.0` | MIT | Permissive. Allowed in open-source or closed-source builds with copyright notice. |
| `Catch2` (desktop unit tests only) | Ubuntu `catch2` package (dev/test only) | BSL-1.0 (Boost Software License) | Permissive. Test-only dependency; not linked into Android runtime binaries. |
| `Qwen/Qwen3-VL-2B-Instruct-GGUF` | `Q4_K_M` (`089d75c5...`) | Apache-2.0 | Permissive. Allowed in open-source or closed-source builds with license and notice. |
| `ggerganov/whisper.cpp` (`ggml-base-q5_1.bin`) | `422f1ae4...` | MIT | Permissive. Allowed in open-source or closed-source builds with copyright notice. |
| `Silero VAD` (`ggml-silero-v6.2.0.bin`) | `v6.2.0` (`2aa269b7...`) | MIT | Permissive. Allowed in open-source or closed-source builds with copyright notice. |
| `rhasspy/piper-voices` (`en_US-lessac-medium`, `es_ES-davefx-medium`) | medium ONNX | MIT | Permissive voice model weights (note: `libpiper` runtime itself remains GPL-3.0). |
| `Llama-3.2-1B-Instruct` (`bartowski/Llama-3.2-1B-Instruct-GGUF`) | `Q4_K_M` (`6f85a640...`) | Llama 3.2 Community License | Free for personal/commercial use under 700M MAU; requires "Built with Llama" attribution. |
| `ggerganov/whisper.cpp` (`ggml-tiny-q5_1.bin`) | `81871056...` | MIT | Permissive. Allowed in open-source or closed-source builds with copyright notice. |
