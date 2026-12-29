#!/usr/bin/env bash
set -euo pipefail

# Runs the deterministic Phase 2 (Ears) benchmark on the Android device (Termux).
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
export ANCALOR_ROOT="${ANCALOR_ROOT:-$HOME/ancalor}"
export MODELS_DIR="${MODELS_DIR:-$ANCALOR_ROOT/models}"
export DATA_TSV="${DATA_TSV:-$ROOT_DIR/bench/data/phase2_sentences.tsv}"

python3 "$ROOT_DIR/bench/bench_phase2.py"
