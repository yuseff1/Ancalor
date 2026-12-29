#!/usr/bin/env bash
set -euo pipefail

# Builds the Ancalor Android APK (debug or release) and runs DESIGN.md static checks.
ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
TASK="${1:-assembleDebug}"

export ANDROID_HOME="${ANDROID_HOME:-/mnt/d/android-sdk}"
export JAVA_HOME="${JAVA_HOME:-/usr/lib/jvm/java-17-openjdk-amd64}"
GRADLE_BIN="${GRADLE_BIN:-/opt/gradle-8.9/bin/gradle}"

echo "=== DESIGN.md check: zero hex values outside Theme.kt ==="
if grep -rnE "0x[0-9A-Fa-f]{6,8}|#[0-9A-Fa-f]{6}" "$ROOT_DIR/android/app/src/main/java/" --exclude="Theme.kt"; then
  echo "ERROR: hex color found outside Theme.kt" >&2
  exit 1
fi
echo "PASS: zero hex outside Theme.kt"

echo "=== DESIGN.md check: zero Material icons ==="
if grep -rn "Icons\." "$ROOT_DIR/android/app/src/main/java/"; then
  echo "ERROR: Material Icons usage found; use res/drawable/ic_*.xml only" >&2
  exit 1
fi
echo "PASS: zero Material icons"

cd "$ROOT_DIR/android"
"$GRADLE_BIN" --no-daemon "$TASK"
ls -lh "$ROOT_DIR/android/app/build/outputs/apk/"*/*.apk
