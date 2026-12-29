#!/usr/bin/env python3
"""Deterministic Phase 2 (Ears) benchmark: Silero VAD + whisper.cpp.

Generates 20 fixed 16 kHz mono WAV files (10 EN + 10 ES) and a 5.0 s utterance
using local Piper TTS + sox, then measures:
  - 5.0 s utterance transcription latency (N=20 runs, median & p90, gate < 2.0 s)
  - Word Error Rate (WER) on 10 English and 10 Spanish sentences
  - Peak RSS (MB) of whisper-cli
"""

import os
import re
import statistics
import subprocess
import sys
import time
import unicodedata
import wave
from pathlib import Path

ANCALOR_ROOT = Path(os.environ.get("ANCALOR_ROOT", Path.home() / "ancalor"))
MODELS_DIR = Path(os.environ.get("MODELS_DIR", ANCALOR_ROOT / "models"))
DATA_TSV = Path(os.environ.get("DATA_TSV", ANCALOR_ROOT / "phase2_sentences.tsv"))
WAV_DIR = Path(os.environ.get("WAV_DIR", ANCALOR_ROOT / "phase2_wavs"))
WHISPER_CLI = ANCALOR_ROOT / "whisper.cpp" / "build" / "bin" / "whisper-cli"
PIPER_DIR = ANCALOR_ROOT / "piper1-gpl" / "libpiper" / "install"
PIPER_BIN = PIPER_DIR / "bin" / "piper_exe"
ESPEAK_DATA = PIPER_DIR / "share" / "espeak-ng-data"

WHISPER_MODEL = MODELS_DIR / os.environ.get("WHISPER_MODEL", "ggml-base-q5_1.bin")
VAD_MODEL = MODELS_DIR / "ggml-silero-v6.2.0.bin"
PIPER_EN = MODELS_DIR / "en_US-lessac-medium.onnx"
PIPER_ES = MODELS_DIR / "es_ES-davefx-medium.onnx"
THREADS = os.environ.get("THREADS", "2")
CPU_MASK = os.environ.get("CPU_MASK", "6,7")
LATENCY_RUNS = int(os.environ.get("LATENCY_RUNS", "20"))


def normalize_text(text: str) -> list[str]:
    text = unicodedata.normalize("NFKD", text)
    text = "".join(ch for ch in text if not unicodedata.combining(ch))
    text = text.lower()
    text = re.sub(r"[^a-z0-9\s]", " ", text)
    return [w for w in text.split() if w]


def edit_distance(ref: list[str], hyp: list[str]) -> int:
    dp = list(range(len(hyp) + 1))
    for i, r in enumerate(ref, 1):
        prev = dp[0]
        dp[0] = i
        for j, h in enumerate(hyp, 1):
            cur = dp[j]
            cost = 0 if r == h else 1
            dp[j] = min(dp[j] + 1, dp[j - 1] + 1, prev + cost)
            prev = cur
    return dp[-1]


def synthesize_16k_wav(text: str, voice: Path, out_wav: Path, target_sec: float | None = None) -> float:
    raw_wav = out_wav.with_suffix(".raw.wav")
    env = os.environ.copy()
    env["LD_LIBRARY_PATH"] = str(PIPER_DIR / "lib")
    subprocess.run(
        [
            str(PIPER_BIN),
            "-m", str(voice),
            "--espeak_data", str(ESPEAK_DATA),
            "-f", str(raw_wav),
        ],
        input=(text + "\n").encode("utf-8"),
        env=env,
        check=True,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    sox_cmd = ["sox", str(raw_wav), "-r", "16000", "-c", "1", "-b", "16", str(out_wav)]
    if target_sec is not None:
        # Pad with 0.3s leading silence and trailing silence to hit exact duration
        sox_cmd += ["pad", "0.3", "2.0", "trim", "0", f"{target_sec:.2f}"]
    else:
        sox_cmd += ["pad", "0.2", "0.2"]
    subprocess.run(sox_cmd, check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    raw_wav.unlink(missing_ok=True)
    with wave.open(str(out_wav), "rb") as wf:
        return wf.getnframes() / float(wf.getframerate())


def run_whisper(wav_path: Path, lang: str, threads: str, cpu_mask: str | None) -> tuple[str, float]:
    cmd = []
    if cpu_mask:
        cmd += ["taskset", "-c", cpu_mask]
    cmd += [
        str(WHISPER_CLI),
        "-m", str(WHISPER_MODEL),
        "--vad", "-vm", str(VAD_MODEL),
        "-f", str(wav_path),
        "-l", lang,
        "-t", str(threads),
        "-bs", "1", "-bo", "1", "-ac", "512",
        "-nt", "-np",
    ]
    t0 = time.monotonic()
    res = subprocess.run(cmd, capture_output=True, text=True, check=True)
    elapsed_ms = (time.monotonic() - t0) * 1000.0
    transcript = " ".join(line.strip() for line in res.stdout.splitlines() if line.strip())
    return transcript, elapsed_ms


def measure_peak_rss(wav_path: Path, lang: str, threads: str, cpu_mask: str | None) -> float:
    cmd = []
    if cpu_mask:
        cmd += ["taskset", "-c", cpu_mask]
    cmd += [
        str(WHISPER_CLI),
        "-m", str(WHISPER_MODEL),
        "--vad", "-vm", str(VAD_MODEL),
        "-f", str(wav_path),
        "-l", lang,
        "-t", str(threads),
        "-bs", "1", "-bo", "1", "-ac", "512",
        "-nt", "-np",
    ]
    proc = subprocess.Popen(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    max_kb = 0
    while proc.poll() is None:
        try:
            status = Path(f"/proc/{proc.pid}/status").read_text()
            for line in status.splitlines():
                if line.startswith(("VmHWM:", "VmRSS:")):
                    kb = int(line.split()[1])
                    if kb > max_kb:
                        max_kb = kb
        except OSError:
            pass
        time.sleep(0.05)
    proc.wait()
    return max_kb / 1024.0


def percentile(values: list[float], p: float) -> float:
    s = sorted(values)
    idx = min(len(s) - 1, max(0, int(p * len(s) + 0.999999) - 1))
    return s[idx]


def main() -> int:
    WAV_DIR.mkdir(parents=True, exist_ok=True)

    print("=== Phase 2 Benchmark (Silero VAD + whisper.cpp) ===")
    print(f"model: {WHISPER_MODEL.name}")
    print(f"vad:   {VAD_MODEL.name}")

    # 1. Synthesize 5.0 s golden utterance
    five_sec_text = (
        "Good morning, please set a timer for five minutes and tell me what you see on my desk right now."
    )
    five_sec_wav = WAV_DIR / "utterance_5s.wav"
    dur = synthesize_16k_wav(five_sec_text, PIPER_EN, five_sec_wav, target_sec=5.0)
    print(f"5s_clip: {five_sec_wav.name} duration={dur:.2f}s")

    # 2. Thread sweep on 5.0 s clip (2 big cores vs 4 threads vs 6 threads)
    print("=== Thread sweep (5.0 s clip) ===")
    sweep_configs = [("4", None), ("6", None), ("8", None)]
    best_cfg = (THREADS, CPU_MASK)
    best_ms = 1e9
    for th, mask in sweep_configs:
        _, ms = run_whisper(five_sec_wav, "en", th, mask)
        print(f"  threads={th} mask={mask or 'all'}: {ms:.1f} ms")
        if ms < best_ms:
            best_ms = ms
            best_cfg = (th, mask)
    use_threads, use_mask = best_cfg
    print(f"selected: threads={use_threads} mask={use_mask or 'all'}")

    # 3. Peak RSS
    rss_mb = measure_peak_rss(five_sec_wav, "en", use_threads, use_mask)
    print(f"peak_rss_mb={rss_mb:.1f}")

    # 4. N=20 latency on 5.0 s utterance
    latencies = []
    last_tx = ""
    for _ in range(LATENCY_RUNS):
        last_tx, ms = run_whisper(five_sec_wav, "en", use_threads, use_mask)
        latencies.append(ms)
    med_ms = statistics.median(latencies)
    p90_ms = percentile(latencies, 0.90)
    print(
        f"5s_latency_ms: n={len(latencies)} median={med_ms:.1f} p90={p90_ms:.1f} "
        f"min={min(latencies):.1f} max={max(latencies):.1f}"
    )
    print(f"5s_transcript: {last_tx}")

    # 5. 20-sentence WER (10 EN + 10 ES)
    print("=== 20-sentence WER (10 EN + 10 ES) ===")
    totals = {"en": [0, 0], "es": [0, 0]}  # [errors, ref_words]
    for raw_line in DATA_TSV.read_text(encoding="utf-8").splitlines():
        if not raw_line.strip():
            continue
        lang, clip_id, text = raw_line.split("\t", 2)
        voice = PIPER_EN if lang == "en" else PIPER_ES
        wav_path = WAV_DIR / f"{clip_id}.wav"
        synthesize_16k_wav(text, voice, wav_path)
        hyp_text, ms = run_whisper(wav_path, lang, use_threads, use_mask)
        ref_w = normalize_text(text)
        hyp_w = normalize_text(hyp_text)
        err = edit_distance(ref_w, hyp_w)
        totals[lang][0] += e
        totals[lang][1] += len(ref_w)
        print(f"  {clip_id} ({ms:.0f}ms, err={err}/{len(ref_w)}): hyp='{hyp_text}'")

    for lang in ("en", "es"):
        err, words = totals[lang]
        wer = (100.0 * err / words) if words else 0.0
        print(f"WER_{lang.upper()}: {wer:.2f}% ({err}/{words} words)")

    total_err = totals["en"][0] + totals["es"][0]
    total_words = totals["en"][1] + totals["es"][1]
    print(f"WER_TOTAL: {100.0 * total_err / total_words:.2f}% ({total_err}/{total_words} words)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
