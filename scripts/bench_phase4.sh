#!/usr/bin/env bash
set -euo pipefail

# Runs the deterministic Phase 4 (Eyes) 10-scene vision benchmark on the phone (Termux).
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export ANCALOR_ROOT="${ANCALOR_ROOT:-$HOME/ancalor}"
export MODELS_DIR="${MODELS_DIR:-$ANCALOR_ROOT/models}"
export SCENES_DIR="${SCENES_DIR:-$ROOT_DIR/bench/data/desk_scenes}"

python3 "$ROOT_DIR/bench/bench_phase4.py"
