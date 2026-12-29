#!/usr/bin/env python3
"""Deterministic Phase 4 (Eyes) benchmark: resident Qwen3VL-2B-Instruct + mmproj-Q8_0.

Keeps llama-mtmd-cli loaded in one resident session and evaluates 10 fixed desk-scene
images (<= 224px JPEG), measuring accuracy (gate >= 8/10) and per-scene inference
latency (gate < 5.0 s).
"""

import os
import select
import statistics
import subprocess
import sys
import time
from pathlib import Path

ANCALOR_ROOT = Path(os.environ.get("ANCALOR_ROOT", Path.home() / "ancalor"))
MODELS_DIR = Path(os.environ.get("MODELS_DIR", ANCALOR_ROOT / "models"))
SCENES_DIR = Path(os.environ.get("SCENES_DIR", ANCALOR_ROOT / "repo" / "bench" / "data" / "desk_scenes"))
MTMD_CLI = ANCALOR_ROOT / "llama.cpp" / "build" / "bin" / "llama-mtmd-cli"
LLM_MODEL = MODELS_DIR / "Qwen3VL-2B-Instruct-Q4_K_M.gguf"
MMPROJ_MODEL = MODELS_DIR / "mmproj-Qwen3VL-2B-Instruct-Q8_0.gguf"


def percentile(values: list[float], p: float) -> float:
    s = sorted(values)
    idx = min(len(s) - 1, max(0, int(p * len(s) + 0.999999) - 1))
    return s[idx]


def read_until_prompt(fd: int, timeout_s: float = 30.0) -> str:
    buf = bytearray()
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        r, _, _ = select.select([fd], [], [], 0.05)
        if r:
            chunk = os.read(fd, 4096)
            if not chunk:
                break
            buf.extend(chunk)
            if buf.endswith(b"\n> ") or buf.endswith(b"> "):
                break
    return buf.decode("utf-8", errors="replace")


def main() -> int:
    manifest = SCENES_DIR / "manifest.tsv"
    if not manifest.exists():
        print(f"ERROR: manifest not found at {manifest}", file=sys.stderr)
        return 1

    cmd = [
        str(MTMD_CLI),
        "-m", str(LLM_MODEL),
        "--mmproj", str(MMPROJ_MODEL),
        "--no-warmup",
        "--image-max-tokens", "64",
        "-t", "2",
        "-tb", "4",
        "-c", "512",
        "--temp", "0",
        "--seed", "42",
        "-n", "16",
    ]
    print("=== Phase 4 Vision Benchmark (resident Qwen3VL-2B-Instruct-Q4_K_M + mmproj-Q8_0) ===")
    proc = subprocess.Popen(
        cmd,
        stdin=subprocess.PIPE,
        stdout=subprocess.PIPE,
        stderr=subprocess.DEVNULL,
        bufsize=0,
    )
    assert proc.stdin is not None and proc.stdout is not None
    out_fd = proc.stdout.fileno()

    # Wait for initial model load and interactive prompt
    t_load0 = time.monotonic()
    read_until_prompt(out_fd, timeout_s=60.0)
    print(f"model_load_ms={(time.monotonic() - t_load0) * 1000.0:.1f}")

    passed = 0
    total = 0
    latencies = []

    for line in manifest.read_text(encoding="utf-8").splitlines():
        if not line.strip():
            continue
        fname, kws_str = line.split("\t", 1)
        keywords = [k.strip().lower() for k in kws_str.split(",") if k.strip()]
        img_path = SCENES_DIR / fname

        t0 = time.monotonic()
        proc.stdin.write(f"/image {img_path}\n".encode("utf-8"))
        proc.stdin.flush()
        read_until_prompt(out_fd, timeout_s=30.0)

        proc.stdin.write(b"Name the main object in 6 words.\n")
        proc.stdin.flush()
        raw_reply = read_until_prompt(out_fd, timeout_s=30.0)
        elapsed_ms = (time.monotonic() - t0) * 1000.0

        # Clear context for next scene (not counted in per-scene inference latency)
        proc.stdin.write(b"/clear\n")
        proc.stdin.flush()
        read_until_prompt(out_fd, timeout_s=10.0)

        lines = [
            ln.strip()
            for ln in raw_reply.splitlines()
            if ln.strip() and not ln.strip().startswith(">") and "image loaded" not in ln
        ]
        desc = " ".join(lines)
        ok = any(k in desc.lower() for k in keywords)
        total += 1
        if ok:
            passed += 1
        latencies.append(elapsed_ms)
        status = "PASS" if ok else "FAIL"
        print(f"  {fname} [{status}] ({elapsed_ms:.0f} ms): {desc[:110]}")

    proc.stdin.write(b"/exit\n")
    proc.stdin.flush()
    proc.wait(timeout=10)

    med_ms = statistics.median(latencies)
    p90_ms = percentile(latencies, 0.90)
    print("\n=== Summary ===")
    print(f"accuracy:   {passed}/{total} (gate >= 8/10)")
    print(
        f"latency_ms: median={med_ms:.1f} p90={p90_ms:.1f} "
        f"min={min(latencies):.1f} max={max(latencies):.1f} (gate < 5000 ms)"
    )
    return 0


if __name__ == "__main__":
    sys.exit(main())
