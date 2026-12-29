#!/usr/bin/env bash
set -euo pipefail

# Reproducible Phase 0 ARM64 native build script for Termux on Android
# Target: Redmi Note 14 5G (24094RAD4G, Dimensity 7025-Ultra, ARMv8.2-A fp16+dotprod, no i8mm)

ANCALOR_ROOT="${ANCALOR_ROOT:-$HOME/ancalor}"
JOBS="${JOBS:-6}"
ARM_FLAGS="-march=armv8.2-a+fp16+dotprod"

LLAMA_COMMIT="333ab2e"
WHISPER_COMMIT="c331e9c"
PIPER_COMMIT="30dbae4"
ORT_VERSION="1.22.0"
ORT_URL="https://repo1.maven.org/maven2/com/microsoft/onnxruntime/onnxruntime-android/${ORT_VERSION}/onnxruntime-android-${ORT_VERSION}.aar"

mkdir -p "$ANCALOR_ROOT"

clone_at_commit() {
  local repo_url="$1"
  local dir="$2"
  local commit="$3"
  if [ ! -d "$dir/.git" ]; then
    git clone "$repo_url" "$dir"
  fi
  git -C "$dir" fetch --depth 1 origin "$commit" 2>/dev/null || true
  git -C "$dir" checkout --quiet "$commit"
}

echo "[1/3] Building llama.cpp @ ${LLAMA_COMMIT}"
clone_at_commit "https://github.com/ggml-org/llama.cpp.git" "$ANCALOR_ROOT/llama.cpp" "$LLAMA_COMMIT"
cmake -S "$ANCALOR_ROOT/llama.cpp" -B "$ANCALOR_ROOT/llama.cpp/build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DGGML_OPENMP=OFF \
  -DGGML_NATIVE=OFF \
  -DLLAMA_BUILD_TESTS=OFF \
  -DLLAMA_CURL=OFF \
  -DCMAKE_C_FLAGS="$ARM_FLAGS" \
  -DCMAKE_CXX_FLAGS="$ARM_FLAGS"
cmake --build "$ANCALOR_ROOT/llama.cpp/build" --target llama-cli llama-bench -j"$JOBS"

echo "[2/3] Building whisper.cpp @ ${WHISPER_COMMIT}"
clone_at_commit "https://github.com/ggml-org/whisper.cpp.git" "$ANCALOR_ROOT/whisper.cpp" "$WHISPER_COMMIT"
cmake -S "$ANCALOR_ROOT/whisper.cpp" -B "$ANCALOR_ROOT/whisper.cpp/build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DGGML_OPENMP=OFF \
  -DGGML_NATIVE=OFF \
  -DWHISPER_BUILD_TESTS=OFF \
  -DCMAKE_C_FLAGS="$ARM_FLAGS" \
  -DCMAKE_CXX_FLAGS="$ARM_FLAGS"
cmake --build "$ANCALOR_ROOT/whisper.cpp/build" --target whisper-cli -j"$JOBS"

echo "[3/3] Building OHF-Voice/piper1-gpl (libpiper) @ ${PIPER_COMMIT} + ORT ${ORT_VERSION}"
ORT_DIR="$ANCALOR_ROOT/onnxruntime-android-${ORT_VERSION}"
if [ ! -f "$ORT_DIR/lib/libonnxruntime.so" ]; then
  TMP_DIR="$ANCALOR_ROOT/.tmp_ort"
  rm -rf "$TMP_DIR"
  mkdir -p "$ORT_DIR/lib" "$ORT_DIR/include" "$TMP_DIR/ext"
  curl -fSL -o "$TMP_DIR/ort.aar" "$ORT_URL"
  unzip -qo "$TMP_DIR/ort.aar" -d "$TMP_DIR/ext"
  cp "$TMP_DIR/ext/jni/arm64-v8a/libonnxruntime.so" "$ORT_DIR/lib/"
  cp -r "$TMP_DIR/ext/headers/"* "$ORT_DIR/include/"
  rm -rf "$TMP_DIR"
fi

clone_at_commit "https://github.com/OHF-Voice/piper1-gpl.git" "$ANCALOR_ROOT/piper1-gpl" "$PIPER_COMMIT"
cmake -S "$ANCALOR_ROOT/piper1-gpl/libpiper" -B "$ANCALOR_ROOT/piper1-gpl/libpiper/build" -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_INSTALL_PREFIX="$ANCALOR_ROOT/piper1-gpl/libpiper/install" \
  -DONNXRUNTIME_DIR="$ORT_DIR" \
  -DPIPER_BUILD_TESTS=OFF \
  -DCMAKE_C_FLAGS="$ARM_FLAGS" \
  -DCMAKE_CXX_FLAGS="$ARM_FLAGS"
cmake --build "$ANCALOR_ROOT/piper1-gpl/libpiper/build" -j"$JOBS"
cmake --install "$ANCALOR_ROOT/piper1-gpl/libpiper/build"

echo "Phase 0 ARM64 build complete in $ANCALOR_ROOT"
