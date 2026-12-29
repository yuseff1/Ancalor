#!/usr/bin/env bash
set -euo pipefail

# Downloads and SHA256-verifies model weights into models/ (gitignored).
# Usage: ./scripts/download_models.sh [phase1|phase2|all]

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MODELS_DIR="${MODELS_DIR:-$ROOT_DIR/models}"
TARGET="${1:-all}"

mkdir -p "$MODELS_DIR"

verify_sha256() {
  local file="$1"
  local expected="$2"
  local actual
  actual="$(sha256sum "$file" | awk '{print $1}')"
  if [ "$actual" != "$expected" ]; then
    echo "ERROR: SHA256 mismatch for $file (expected $expected, got $actual)" >&2
    rm -f "$file"
    exit 1
  fi
  echo "SHA256 OK: $(basename "$file") ($actual)"
}

download_verified() {
  local url="$1"
  local out="$2"
  local sha256="$3"
  if [ -f "$out" ]; then
    verify_sha256 "$out" "$sha256"
    return 0
  fi
  echo "Downloading $(basename "$out")..."
  curl -fSL --retry 3 -o "${out}.part" "$url"
  mv "${out}.part" "$out"
  verify_sha256 "$out" "$sha256"
}

download_phase1() {
  download_verified \
    "https://huggingface.co/Qwen/Qwen3-VL-2B-Instruct-GGUF/resolve/main/Qwen3VL-2B-Instruct-Q4_K_M.gguf" \
    "$MODELS_DIR/Qwen3VL-2B-Instruct-Q4_K_M.gguf" \
    "089d75c52f4b7ffc56ba998ffc50aae89fcafc755f9e7208aacca281dca6c2ae"
}

download_phase2() {
  download_verified \
    "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-base-q5_1.bin" \
    "$MODELS_DIR/ggml-base-q5_1.bin" \
    "422f1ae452ade6f30a004d7e5c6a43195e4433bc370bf23fac9cc591f01a8898"

  download_verified \
    "https://huggingface.co/ggml-org/whisper-vad/resolve/main/ggml-silero-v6.2.0.bin" \
    "$MODELS_DIR/ggml-silero-v6.2.0.bin" \
    "2aa269b785eeb53a82983a20501ddf7c1d9c48e33ab63a41391ac6c9f7fb6987"

  # Piper EN + ES medium voices (used for Phase 2 golden test synthesis and Phase 3 TTS)
  download_verified \
    "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx" \
    "$MODELS_DIR/en_US-lessac-medium.onnx" \
    "5efe09e69902187827af646e1a6e9d269dee769f9877d17b16b1b46eeaaf019f"
  curl -fSL --retry 3 -o "$MODELS_DIR/en_US-lessac-medium.onnx.json" \
    "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/medium/en_US-lessac-medium.onnx.json"

  download_verified \
    "https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_ES/davefx/medium/es_ES-davefx-medium.onnx" \
    "$MODELS_DIR/es_ES-davefx-medium.onnx" \
    "d2c9224e122321aac3c33343957fff4d0f465226cb74c66b0f520ca3f8c0dd07"
  curl -fSL --retry 3 -o "$MODELS_DIR/es_ES-davefx-medium.onnx.json" \
    "https://huggingface.co/rhasspy/piper-voices/resolve/main/es/es_ES/davefx/medium/es_ES-davefx-medium.onnx.json"
}

download_phase3() {
  download_verified \
    "https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny-q5_1.bin" \
    "$MODELS_DIR/ggml-tiny-q5_1.bin" \
    "818710568da3ca15689e31a743197b520007872ff9576237bda97bd1b469c3d7"

  download_verified \
    "https://huggingface.co/bartowski/Llama-3.2-1B-Instruct-GGUF/resolve/main/Llama-3.2-1B-Instruct-Q4_K_M.gguf" \
    "$MODELS_DIR/Llama-3.2-1B-Instruct-Q4_K_M.gguf" \
    "6f85a640a97cf2bf5b8e764087b1e83da0fdb51d7c9fab7d0fece9385611df83"

  download_verified \
    "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/low/en_US-lessac-low.onnx" \
    "$MODELS_DIR/en_US-lessac-low.onnx" \
    "f7d01dde371555732c4c314111ac79672b1a5ce2fc19266ab42178fd8df7f375"
  curl -fSL --retry 3 -o "$MODELS_DIR/en_US-lessac-low.onnx.json" \
    "https://huggingface.co/rhasspy/piper-voices/resolve/main/en/en_US/lessac/low/en_US-lessac-low.onnx.json"
}

download_phase4() {
  download_phase1
  download_verified \
    "https://huggingface.co/Qwen/Qwen3-VL-2B-Instruct-GGUF/resolve/main/mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf" \
    "$MODELS_DIR/mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf" \
    "f9a68fabba69c3b81e153367b2c7521030b0fa8bb0de400c9599c8e6725f9c82"
}

case "$TARGET" in
  phase1)
    download_phase1
    ;;
  phase2)
    download_phase2
    ;;
  phase3)
    download_phase3
    ;;
  phase4)
    download_phase4
    ;;
  all)
    download_phase1
    download_phase2
    download_phase3
    download_phase4
    ;;
  *)
    echo "Usage: $0 [phase1|phase2|phase3|phase4|all]" >&2
    exit 1
    ;;
esac
