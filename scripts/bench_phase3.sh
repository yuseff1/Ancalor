#!/usr/bin/env bash
set -euo pipefail

# Builds and runs the Phase 3 native ARM64 C++20 voice loop benchmark on the phone (Termux).
ANCALOR_ROOT="${ANCALOR_ROOT:-$HOME/ancalor}"
SRC_DIR="${SRC_DIR:-$ANCALOR_ROOT/repo}"
BUILD_DIR="${BUILD_DIR:-$ANCALOR_ROOT/build-core}"
MODELS_DIR="${MODELS_DIR:-$ANCALOR_ROOT/models}"
WAV_DIR="${WAV_DIR:-$ANCALOR_ROOT/phase2_wavs}"
RUNS="${RUNS:-20}"
AUDIO_CTX="${AUDIO_CTX:-256}"

cmake -S "$SRC_DIR" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DANCALOR_BUILD_TESTS=OFF \
  -DANCALOR_ENABLE_NATIVE_ENGINES=ON \
  -DANCALOR_DEPS_ROOT="$ANCALOR_ROOT" \
  -DCMAKE_CXX_FLAGS="-march=armv8.2-a+fp16+dotprod"

cmake --build "$BUILD_DIR" --target ancalor_voice_loop -j6

LD_LIBRARY_PATH="$ANCALOR_ROOT/llama.cpp/build/bin:$ANCALOR_ROOT/whisper.cpp/build/bin:$ANCALOR_ROOT/piper1-gpl/libpiper/install/lib" \
  "$BUILD_DIR/ancalor_voice_loop" \
  --whisper "$MODELS_DIR/ggml-base-q5_1.bin" \
  --vad "$MODELS_DIR/ggml-silero-v6.2.0.bin" \
  --llama "$MODELS_DIR/Qwen3VL-2B-Instruct-Q4_K_M.gguf" \
  --piper "$MODELS_DIR/en_US-lessac-medium.onnx" \
  --espeak "$ANCALOR_ROOT/piper1-gpl/libpiper/install/share/espeak-ng-data" \
  --wav "$WAV_DIR/en_01.wav" \
  --wav "$WAV_DIR/en_02.wav" \
  --wav "$WAV_DIR/en_03.wav" \
  --wav "$WAV_DIR/en_04.wav" \
  --wav "$WAV_DIR/en_05.wav" \
  --audio-ctx "$AUDIO_CTX" \
  --runs "$RUNS"
