# AGENTS.md — Rare Vinyl (for Antigravity / any coding agent)

Read `SPEC.md` first. It is the source of truth; ask before changing scope.

## Stack
- C++20, **JUCE 8**, CMake (no Projucer). CLAP via `clap-juce-extensions`.
- Formats: VST3, AU, CLAP, Standalone. Targets Windows (MSVC) and macOS (Xcode/clang, universal binary).
- Tests: Catch2 under `tests/`; `pluginval` strictness 10 in CI.
- Shared code: design the modulated fractional delay and seeded PRNG cleanly so they can be shared with `rare-tape/` and `rare-wobble/` (via `rare-common/`).

## Layout
```
rare-vinyl/
  CMakeLists.txt
  src/dsp/        # SeededRng, CrackleGenerator, HissGenerator, RumbleGenerator, ModulatedDelay, VinylEngine
  src/ui/         # TurntableVisualizer, controls, themes/ (8bit, modern) on shared DesignTokens
  src/plugin/     # PluginProcessor, PluginEditor, APVTS parameters, presets, state save/restore
  resources/      # embedded Press Start 2P + IBM Plex Mono fonts (or linked from rare-common)
  tests/          # Catch2 unit tests + MANUAL.md
```

## Rules
1. Correctness before visuals. Build and verify all DSP modules with Catch2 tests before UI polish.
2. Real-time safety: nothing on the audio thread that allocates, locks, waits, logs, or touches files.
3. Deterministic renders: identical seed + identical input must produce identical output.
4. Bit-identical pass-through when Mix = 0% or all generators/pitch modulation are at 0% and Output = 0 dB.
5. Every feature ships with an automated test or a manual test step in `tests/MANUAL.md`.
6. No telemetry, no network calls, no GPL plugin code.

## Build order (milestones)
1. **Skeleton**: CMake + JUCE + CLAP (`Rrmc`/`Rvnl`), empty pass-through plugin builds and passes `pluginval` strictness 10.
2. **Noise Generators + Tests**: Seeded PRNG, Crackle (Poisson bursts + scratches), Hiss, Rumble, Stereo Width, Noise Only, Age macro — verified with Catch2 tests.
3. **Wow & Flutter + Tests**: Interpolated `ModulatedDelay` with slow wow + fast flutter + drift, Mix/Output smoothing, pass-through and determinism tests.
4. **Modern UI & Presets**: Complete Modern theme with record-groove visual, all controls, `New Vinyl` seed button, 5 factory presets, and full state save/restore.
5. **8-Bit Theme**: Pixel turntable, spinning platter animation, pixel dust specks on crackle events, chunky pixel knobs.
6. **Polish & Validation**: CPU check (< 1% core), `pluginval` strictness 10 on Windows + macOS, `auval` pass, DAW smoke test in FL Studio / Ableton / Logic.
