# Ancalor — offline companion (agent instructions)

Project name: Ancalor. Read this whole file before writing any code.
These rules override your defaults. You are working as a senior embedded/systems engineer, not a code generator.

## What we are building

An offline companion that runs fully on a cheap Android phone (under 350 €).

- It hears: always-on mic, voice activity detection, speech-to-text.
- It thinks: a small local LLM.
- It sees: camera frame plus a vision-language model, only when triggered.
- It talks: local text-to-speech, and you can interrupt it.
- It has a body: an ESP32 with a screen showing eyes and emotions, driven by the phone.

It runs in airplane mode. There are no cloud APIs, ever.

## Hard rules (breaking one means stop and report)

1. NO web apps. NO TypeScript. NO JavaScript. NO Electron. NO React. NO browser UI.
2. NO cloud APIs, API keys or network calls at runtime (Wi-Fi to the ESP32 is the only exception).
3. NO mocks, stubs or fake outputs presented as working. If something does not run, say so.
4. NO UI until Phase 5. Phases 0–4 are terminal programs only.
5. One phase at a time. Do not start a phase until the previous phase's gate is PASSED with real measured numbers.
6. Every gate is measured on the real target device and logged in `BENCHMARKS.md`
   (date, device, git commit, model file + SHA256, quantization, exact command, number). No number means not done.
7. Allowed languages: C/C++ (core), Python (scripts and benchmarks only, never in the final runtime path),
   Kotlin (Android app, Phase 5+), C++ for the ESP32 (Arduino or ESP-IDF).
8. If a step fails, STOP. Show the exact error and the cause, and propose one fix. Do not switch to a different
   technology without asking me.
9. Explain each new file in 2–3 sentences: what it does and why. I am learning; I must understand every layer.
10. Before choosing any model or library version, check its current repo and README for
    Android/ARM support. Do not rely on memory.
11. Never claim something works without pasting the command you ran and its real output.

## Engineering standards (mandatory for every line of code)

### Design before code
- Before writing code for a phase, update `ARCHITECTURE.md` for that phase with: components, data flow,
  threads and who owns what, interfaces (function signatures / message formats), failure modes and how each is handled,
  and the latency budget per stage (ms).
- Show me the design and wait for my "go" before writing code.

### C++ rules
- C++20. CMake. Build with `-Wall -Wextra -Wpedantic -Werror`. Warnings are bugs.
- RAII for every resource (files, models, audio devices, threads, sockets). No raw `new`/`delete`. No `malloc` outside
  third-party code.
- No global mutable state. No singletons. Pass dependencies explicitly.
- Every function that can fail returns an explicit result (`std::expected` or a status + value). Every return value is
  checked. No empty `catch` blocks. No swallowed errors. No "fallback" that hides a failure.
- Threads: document each thread in `ARCHITECTURE.md`. Use lock-free single-producer/single-consumer ring buffers for
  audio. No allocation and no locks in the audio callback.
- Time is measured with `std::chrono::steady_clock` only.
- No hardcoded paths or magic numbers: everything goes in one config file (`config/ancalor.toml` or similar) with
  defaults documented.
- Keep functions short (aim < 50 lines) and files focused on one responsibility.
- Format with `clang-format` and lint with `clang-tidy` (config files committed). Both must pass before each commit.
- Third-party code lives in `third_party/` at pinned commits. Never edit it in place; patches go in `patches/`.

### Testing
- Unit tests (Catch2 or GoogleTest) for all pure logic: orchestrator state machine, sentence chunking for TTS, emotion
  tag parsing, config parsing, ring buffers.
- Golden tests: fixed WAV files and fixed images in `bench/data/` with expected outputs.
- A desktop (Linux x86) build exists so tests also run with AddressSanitizer + UndefinedBehaviorSanitizer.
  Sanitizer-clean is required before a gate is marked PASSED.
- Benchmarks are deterministic: fixed prompts, fixed seed, fixed inputs, N ≥ 20 runs, report median and p90.
- Regression rule: if a number in `BENCHMARKS.md` gets more than 10% worse, stop and report it.

### Reproducibility
- `scripts/` holds one script per job: `build_android.sh`, `build_desktop.sh`, `download_models.sh`, `bench_phaseN.sh`.
  A fresh clone + these scripts must reproduce every result. Pin every commit, version and flag.
- `download_models.sh` verifies SHA256 for every model file.
- Never commit model weights or built binaries.

### Git
- One logical change per commit. Message format: `phaseN(area): what changed` + one line of why.
- Commit after each small working step, not one giant commit at the end.
- Tag each passed gate: `gate-phase0`, `gate-phase1`, ...

### Licenses
- `LICENSES.md` lists every dependency, its license, and what that means for us (for example piper1-gpl is GPL:
  fine for an open-source repo, a problem if this is ever shipped closed-source).

## Definition of done (for every step and every gate)

Before you say "done", you must post this checklist with each item checked and evidence:
1. Builds with zero warnings (paste the build command and the tail of the output).
2. clang-format and clang-tidy pass.
3. Unit tests pass (paste the summary).
4. Sanitizer build is clean (for gates).
5. Measured on the phone; numbers logged in `BENCHMARKS.md` with the commit hash.
6. `ARCHITECTURE.md` and `DECISIONS.md` are updated.
7. Self-review: list the 3 most likely ways this code is wrong or fragile, and what you did about each.
8. Known limitations: what does not work yet. Be honest; an empty list is suspicious.

## Stack

| Layer | Tool | Notes |
|---|---|---|
| Voice detection | Silero VAD | decides when the user starts and stops talking |
| Ears | whisper.cpp | tiny/base/small; pick the smallest that passes the gate |
| Brain + eyes | llama.cpp | ONE multimodal model for text and vision if RAM requires it |
| Voice | Piper TTS | Spanish and English voices |
| Phone dev (Phases 0–4) | Termux on Android | build natively on the phone, or cross-compile with the Android NDK |
| App (Phase 5) | Kotlin + JNI to the C++ core | Android audio APIs with echo cancellation |
| Accelerator (Phase 7) | LiteRT or ExecuTorch | move the LLM to the GPU/NPU |
| Body | ESP32 + display | receives emotion/gaze commands over Wi-Fi (UDP or WebSocket) |

## Target device

Redmi Note 14 5G (24094RAD4G). The agent records `cat /proc/cpuinfo`, `free -h`, `getprop ro.product.model` and the
SoC name in `DEVICE.md`.

## RAM budget

Before Phase 1, write `RAM_BUDGET.md`: MB for every model plus runtime, all loaded at once.
The total must stay under 50% of the device's RAM. If it doesn't fit, choose smaller models. Do not hope.

## Phase 0 audit (do this NOW, before Phase 1)

Phase 0 was completed before these engineering standards existed. Audit it against them:
- Are the builds reproducible from `scripts/` on a fresh clone, with pinned commits and flags?
- Is the repo layout below in place, with clang-format, clang-tidy, CMake warnings-as-errors and a test target set up
  (even if there are few tests yet)?
- Is the desktop sanitizer build set up?
- Are `DEVICE.md`, `LICENSES.md`, `ARCHITECTURE.md` and `DECISIONS.md` created?
- Was anything faked, skipped or left out of `BENCHMARKS.md`?

Report every gap as a list, fix them in small commits, then post the Definition of done checklist for Phase 0 and wait
for my "go".

## Phases and gates

### Phase 0: setup
- Termux with build tools; clone and build llama.cpp, whisper.cpp and Piper for ARM64.
- Gate: all three binaries run `--help` on the phone. Record build flags.

### Phase 1: brain
- Run a 1–3B instruct model, 4-bit (GGUF), with the llama.cpp CLI.
- Gate: ≥ 8 tokens/s generation at minute 0, and record tokens/s again after 10 minutes of continuous load
  (thermal throttling). Time to first token < 1 s for a short prompt.

### Phase 2: ears
- Silero VAD + whisper.cpp on live mic audio (Termux audio or recorded WAV first, then live).
- Gate: a 5 s utterance is transcribed in < 2 s after speech ends. Word error rate on 20 test sentences
  (Spanish and English) is recorded in `BENCHMARKS.md`.

### Phase 3: voice loop
- A C++ orchestrator: mic → VAD → whisper → LLM (streaming) → Piper (starts speaking on the first sentence) → speaker.
- The orchestrator is an explicit state machine (idle, listening, transcribing, thinking, speaking, interrupted),
  documented in `ARCHITECTURE.md` and fully unit-tested.
- Gate: < 1.5 s from end of user speech to the first audio out, measured over 20 turns (report median and p90).

### Phase 4: eyes
- Capture a camera frame (termux-camera-photo is fine for now) → VLM → spoken answer.
- Vision runs ONLY when triggered (a voice command like "what do you see"), never every frame.
- Gate: correctly describes 8 of 10 desk scenes, in < 5 s.

### Phase 5: real Android app
- A Kotlin app with the C++ core over JNI. A foreground service keeps it alive.
- All UI follows `DESIGN.md`. Read it before writing any UI code. Its process (fake states, screenshots, my "go")
  comes before wiring the real pipeline.
- Use the platform's acoustic echo cancellation and noise suppression.
- Barge-in: if the user speaks while it is talking, TTS stops within 300 ms and it listens.
- Gate: Phase 3 numbers still hold inside the app; barge-in works 10 of 10 times; it runs 30 min
  without crashing in airplane mode.

### Phase 6: body
- ESP32 firmware: eyes on the display, emotions (neutral, happy, angry, thinking, listening, talking), gaze.
- The phone sends small JSON commands over Wi-Fi, e.g. `{"emotion":"thinking"}`. The message format is versioned
  and documented in `ARCHITECTURE.md`.
- The LLM outputs an emotion tag with each reply; the orchestrator strips it and sends it to the ESP32.
- Gate: eyes switch to "listening" within 200 ms of speech start, and reflect the reply's emotion while talking.

### Phase 7: acceleration (the hiring differentiator)
- Port the LLM to the phone's GPU/NPU with LiteRT or ExecuTorch.
- Gate: a before/after table in `BENCHMARKS.md` (tokens/s, time to first token, watts or battery %/hour,
  temperature after 10 min) comparing CPU llama.cpp vs the accelerator.

## Repo layout

```
core/          C++ orchestrator, audio pipeline, model wrappers
core/tests/    unit tests
android/       Kotlin app (Phase 5+)
firmware/      ESP32 code (Phase 6)
bench/         benchmark scripts
bench/data/    fixed test inputs (WAVs, photos, prompts) + expected outputs
config/        runtime config with documented defaults
scripts/       build, download, bench scripts
third_party/   pinned dependencies (untouched)
patches/       our patches to third-party code
models/        download script output only; never committed
DEVICE.md  RAM_BUDGET.md  BENCHMARKS.md  DECISIONS.md  ARCHITECTURE.md  LICENSES.md  DESIGN.md
```

`DECISIONS.md`: every time you choose a model, library or approach, write one entry with what you picked, the
alternatives, and why, in 3 lines.

## How to work with me

- Start every session by reading `BENCHMARKS.md` and `ARCHITECTURE.md`, then tell me the current phase, the next gate,
  and the next small step.
- Work in small steps: design, change, build, test, run on the device, measure, commit.
- When a gate passes, post the Definition of done checklist and wait for my "go".
- If you are unsure, ask. Do not guess and build on top of the guess.
- Code you cannot explain line by line to me is not finished.
