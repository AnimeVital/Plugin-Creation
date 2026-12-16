# AGENTS.md — Rare Crunch (for Antigravity / any coding agent)

Read `SPEC.md` first. It is the source of truth; ask before changing scope.

## Stack
- C++20, **JUCE 8**, CMake (no Projucer). CLAP via `clap-juce-extensions`.
- Formats: VST3, AU, CLAP, Standalone. Targets Windows (MSVC) and macOS (Xcode/clang, universal binary).
- Tests: Catch2 under `tests/`; `pluginval` strictness 10 in CI.

## Layout
```
rare-crunch/
  CMakeLists.txt
  src/dsp/        # BitQuantizer, SampleRateReducer, ConverterModels, PrePostFilters, CrunchEngine
  src/ui/         # PixelWaveformDisplay, controls, themes/ (8bit, modern)
  src/plugin/     # PluginProcessor, PluginEditor, APVTS parameters, presets, state save/restore
  resources/      # embedded Press Start 2P + IBM Plex Mono fonts
  tests/          # Catch2 unit tests + MANUAL.md
```

## Rules
1. Correctness before visuals. Verify quantization math, S&H across sample rates, companding, and pass-through with Catch2 tests before UI polish.
2. Real-time safety: nothing on the audio thread that allocates, locks, waits, logs, or touches files.
3. Defaults must be bit-identical pass-through.
4. Waveform UI data must travel from audio thread to UI via a lock-free ring buffer.
5. Every feature ships with an automated test or a manual test step in `tests/MANUAL.md`.
6. No telemetry, no network calls, no GPL plugin code.

## Build order (milestones)
1. **Skeleton**: CMake + JUCE + CLAP (`Rrmc`/`Rcrn`), pass-through builds and passes `pluginval` strictness 10.
2. **Core Crusher DSP + Tests**: Bit quantization + TPDF dither, sample-and-hold + Jitter, Pre/Post filters, Drive, Mix, Output — verified with Catch2 tests (including bit-identical default pass-through).
3. **Converter Modes + Tests**: Clean, Old Sampler (companding + reconstruction rolloff), Console (mid-tread + harsh character) + unit tests.
4. **Modern UI & Live Waveform**: Crisp cream stepped waveform display fed by lock-free FIFO, all controls, 6 factory presets, state save/restore.
5. **8-Bit Theme**: Pixelated waveform blocks scaling with Bits and Rate, chunky pixel knobs and switches.
6. **Polish & Validation**: CPU check (< 1% core), `pluginval` strictness 10 on Windows + macOS, `auval` pass, DAW smoke test.
