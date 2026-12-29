#!/usr/bin/env bash
set -euo pipefail

# Downloads and SHA256-verifies model weights into models/ (gitignored).
# Usage: ./scripts/download_models.sh [phase1|all]

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MODELS_DIR="${MODELS_DIR:-$ROOT_DIR/models}"
TARGET="${1:-phase1}"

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

case "$TARGET" in
  phase1|all)
    download_phase1
    ;;
  *)
    echo "Usage: $0 [phase1|all]" >&2
    exit 1
    ;;
esac
