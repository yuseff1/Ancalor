#!/usr/bin/env bash
set -euo pipefail

# Downloads and SHA256-verifies model weights into models/ (gitignored).
# Phase 0 uses no model weights; Phase 1+ entries will be added here with pinned URLs and SHA256 sums.

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MODELS_DIR="${MODELS_DIR:-$ROOT_DIR/models}"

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
}

echo "Phase 0: no model weights required yet. Ready for Phase 1+ entries in $MODELS_DIR."
