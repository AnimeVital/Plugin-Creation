# AGENTS.md — Rare Wobble (for Antigravity / any coding agent)

Read `SPEC.md` first. It is the source of truth; ask before changing scope.

## Stack
- C++20, **JUCE 8**, CMake (no Projucer). CLAP via `clap-juce-extensions`.
- Formats: VST3, AU, CLAP, Standalone. Targets Windows (MSVC) and macOS (Xcode/clang, universal binary).
- Tests: Catch2 under `tests/`; `pluginval` strictness 10 in CI.
- Reuse `ModulatedDelay` and `SeededRng` directly from `rare-vinyl/` / `rare-common/`.

## Layout
```
rare-wobble/
  CMakeLists.txt
  src/dsp/        # DriftModulator, WobbleEngine (wraps shared ModulatedDelay + Stereo Spread)
  src/ui/         # DriftTraceVisualizer, controls, themes/ (8bit, modern)
  src/plugin/     # PluginProcessor, PluginEditor, APVTS parameters, presets, state save/restore
  resources/      # embedded Press Start 2P + IBM Plex Mono fonts
  tests/          # Catch2 unit tests + MANUAL.md
```

## Rules
1. Correctness before visuals. Verify pitch excursion, stereo decorrelation, determinism, and pass-through with Catch2 tests before UI polish.
2. Real-time safety: nothing on the audio thread that allocates, locks, waits, logs, or touches files.
3. Reuse `rare_dsp::ModulatedDelay` rather than duplicating fractional-delay interpolation code.
4. Every feature ships with an automated test or a manual test step in `tests/MANUAL.md`.
5. No telemetry, no network calls, no GPL plugin code.

## Build order (milestones)
1. **Skeleton**: CMake + JUCE + CLAP (`Rrmc`/`Rwbl`), pass-through builds and passes `pluginval` strictness 10.
2. **Modulation & Delay DSP + Tests**: Drift smoothed random walk, Wow/Flutter LFOs, Randomness, Stereo Spread, Mix/Output + Catch2 tests (determinism, cent excursion, L/R spread, pass-through).
3. **Modern UI & Presets**: Scrolling cream + purple L/R drift trace, controls, 6 factory presets, state save/restore.
4. **8-Bit Theme**: Live bending pixel waveform visualizer, chunky pixel knobs.
5. **Polish & Validation**: CPU check (< 1% core), `pluginval` strictness 10 on Windows + macOS, `auval`, DAW smoke test.
