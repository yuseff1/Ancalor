#!/usr/bin/env bash
set -euo pipefail

# Deterministic Phase 1 (Brain) benchmark on Android (Termux).
# Measures:
#   1) Minute 0 (cold): N=20 deterministic llama-cli runs (median & p90 TTFT + tok/s) + llama-bench + peak RSS
#   2) 10-minute continuous load (thermal soak), logging tok/s every minute
#   3) Minute 10 (hot): post-soak llama-bench + N=20 llama-cli runs (median & p90)

ANCALOR_ROOT="${ANCALOR_ROOT:-$HOME/ancalor}"
MODEL="${MODEL:-$ANCALOR_ROOT/models/Qwen3VL-2B-Instruct-Q4_K_M.gguf}"
LLAMA_CLI="$ANCALOR_ROOT/llama.cpp/build/bin/llama-cli"
LLAMA_BENCH="$ANCALOR_ROOT/llama.cpp/build/bin/llama-bench"
THREADS="${THREADS:-2}"
CPU_MASK="${CPU_MASK:-6,7}"
RUNS="${RUNS:-20}"
SOAK_SECONDS="${SOAK_SECONDS:-600}"
PROMPT="Reply in one short sentence: what is the capital of Spain?"

if [ ! -f "$MODEL" ]; then
  echo "ERROR: Model not found at $MODEL. Run scripts/download_models.sh phase1 first." >&2
  exit 1
fi

stats_from_file() {
  local file="$1"
  sort -g "$file" | awk '
    { a[NR] = $1 }
    END {
      if (NR == 0) { print "n=0 median=NaN p90=NaN"; exit }
      mid = int((NR + 1) / 2)
      med = (NR % 2 == 1) ? a[mid] : (a[mid] + a[mid+1]) / 2.0
      idx90 = int(0.9 * NR + 0.999999)
      if (idx90 > NR) idx90 = NR
      printf "n=%d median=%.2f p90=%.2f min=%.2f max=%.2f\n", NR, med, a[idx90], a[1], a[NR]
    }'
}

run_n_cli() {
  local label="$1"
  local n="$2"
  local tmp_prompt="$ANCALOR_ROOT/.bench_p1_prompt.txt"
  local tmp_gen="$ANCALOR_ROOT/.bench_p1_gen.txt"
  local tmp_ttft="$ANCALOR_ROOT/.bench_p1_ttft.txt"
  : > "$tmp_prompt"
  : > "$tmp_gen"
  : > "$tmp_ttft"

  echo "=== ${label}: ${n} deterministic llama-cli runs (threads=${THREADS}, cpus=${CPU_MASK}, seed=42) ==="
  for i in $(seq 1 "$n"); do
    out="$(taskset -c "$CPU_MASK" "$LLAMA_CLI" \
      -m "$MODEL" -t "$THREADS" -c 2048 --seed 42 --temp 0 -n 24 --single-turn \
      -p "$PROMPT" 2>&1)"
    line="$(printf '%s\n' "$out" | grep '\[ Prompt:' | tail -n 1 || true)"
    ptps="$(printf '%s\n' "$line" | sed -n 's/.*Prompt: \([0-9.]*\) t\/s.*/\1/p')"
    gtps="$(printf '%s\n' "$line" | sed -n 's/.*Generation: \([0-9.]*\) t\/s.*/\1/p')"
    if [ -n "$ptps" ] && [ -n "$gtps" ]; then
      echo "$ptps" >> "$tmp_prompt"
      echo "$gtps" >> "$tmp_gen"
      # Short prompt is ~26 tokens including chat template; compute exact TTFT estimate in ms from prompt t/s + 1st gen token
      awk -v p="$ptps" -v g="$gtps" 'BEGIN { printf "%.1f\n", (26.0 / p + 1.0 / g) * 1000.0 }' >> "$tmp_ttft"
    fi
  done

  echo "${label} prompt_tps: $(stats_from_file "$tmp_prompt")"
  echo "${label} gen_tps:    $(stats_from_file "$tmp_gen")"
  echo "${label} ttft_ms:    $(stats_from_file "$tmp_ttft")"
  rm -f "$tmp_prompt" "$tmp_gen" "$tmp_ttft"
}

measure_peak_rss() {
  echo "=== Peak RSS check ==="
  taskset -c "$CPU_MASK" "$LLAMA_CLI" \
    -m "$MODEL" -t "$THREADS" -c 2048 --seed 42 --temp 0 -n 64 --single-turn \
    -p "Count slowly from one to thirty in words." >/dev/null 2>&1 &
  local pid=$!
  local max_kb=0
  while kill -0 "$pid" 2>/dev/null; do
    local rss_kb
    rss_kb="$(awk '/VmHWM:|VmRSS:/ { if ($2 > m) m = $2 } END { print m+0 }' "/proc/$pid/status" 2>/dev/null || echo 0)"
    if [ "$rss_kb" -gt "$max_kb" ]; then
      max_kb="$rss_kb"
    fi
    sleep 0.1
  done
  wait "$pid" || true
  awk -v kb="$max_kb" 'BEGIN { printf "peak_rss_mb=%.1f\n", kb / 1024.0 }'
}

echo "=== Phase 1 Benchmark ==="
echo "date: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
echo "device: $(getprop ro.product.model) (Android $(getprop ro.build.version.release))"
echo "model: $(basename "$MODEL")"
echo "sha256: $(sha256sum "$MODEL" | awk '{print $1}')"
echo "threads: $THREADS (taskset -c $CPU_MASK)"

measure_peak_rss

echo "=== Minute 0: llama-bench ==="
taskset -c "$CPU_MASK" "$LLAMA_BENCH" -m "$MODEL" -t "$THREADS" -p 16,32 -n 64 -r 5

run_n_cli "min0" "$RUNS"

echo "=== Thermal soak: ${SOAK_SECONDS}s continuous load ==="
start_s="$(date +%s)"
iter=0
while true; do
  now_s="$(date +%s)"
  elapsed=$((now_s - start_s))
  if [ "$elapsed" -ge "$SOAK_SECONDS" ]; then
    break
  fi
  iter=$((iter + 1))
  soak_out="$(taskset -c "$CPU_MASK" "$LLAMA_CLI" \
    -m "$MODEL" -t "$THREADS" -c 2048 --seed 42 --temp 0 -n 256 --single-turn \
    -p "Write a detailed paragraph about how processors manage heat and clock speeds." 2>&1)"
  soak_line="$(printf '%s\n' "$soak_out" | grep '\[ Prompt:' | tail -n 1 || true)"
  now_s="$(date +%s)"
  elapsed=$((now_s - start_s))
  echo "soak t=${elapsed}s iter=${iter}: ${soak_line}"
done

echo "=== Minute 10 (hot): llama-bench ==="
taskset -c "$CPU_MASK" "$LLAMA_BENCH" -m "$MODEL" -t "$THREADS" -p 16,32 -n 64 -r 5

run_n_cli "min10" "$RUNS"

echo "=== Phase 1 Benchmark Complete ==="
