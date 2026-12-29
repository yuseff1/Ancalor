#!/usr/bin/env bash
set -euo pipefail

# Phase 0 verification script: runs on the target Android device (Termux)
# Verifies that llama-cli, whisper-cli, and piper_exe execute --help cleanly.

ANCALOR_ROOT="${ANCALOR_ROOT:-$HOME/ancalor}"

echo "=== Device ==="
echo "model: $(getprop ro.product.model)"
echo "android: $(getprop ro.build.version.release)"
echo "arch: $(uname -m)"

echo "=== Commits ==="
echo "llama.cpp: $(git -C "$ANCALOR_ROOT/llama.cpp" rev-parse --short HEAD)"
echo "whisper.cpp: $(git -C "$ANCALOR_ROOT/whisper.cpp" rev-parse --short HEAD)"
echo "piper1-gpl: $(git -C "$ANCALOR_ROOT/piper1-gpl" rev-parse --short HEAD)"

echo "=== Binary checks ==="
"$ANCALOR_ROOT/llama.cpp/build/bin/llama-cli" --help >/dev/null 2>&1
echo "llama-cli --help: PASS"

"$ANCALOR_ROOT/whisper.cpp/build/bin/whisper-cli" --help >/dev/null 2>&1
echo "whisper-cli --help: PASS"

LD_LIBRARY_PATH="$ANCALOR_ROOT/piper1-gpl/libpiper/install/lib" \
  "$ANCALOR_ROOT/piper1-gpl/libpiper/install/bin/piper_exe" --help >/dev/null 2>&1
echo "piper_exe --help: PASS"
