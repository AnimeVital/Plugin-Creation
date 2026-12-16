# AGENTS.md — Rare Tape (for Antigravity / any coding agent)

Read `SPEC.md` first. It is the source of truth; ask before changing scope.

## Stack
- C++20, **JUCE 8**, CMake (no Projucer). CLAP via `clap-juce-extensions`.
- Formats: VST3, AU, CLAP, Standalone. Targets Windows (MSVC) and macOS (Xcode/clang, universal binary).
- Tests: Catch2 under `tests/`; `pluginval` strictness 10 in CI.
- Reuse `ModulatedDelay` from `rare-vinyl/` / `rare-common/`.

## Layout
```
rare-tape/
  CMakeLists.txt  # supports both RareTape (Rtap) and optional RareTapeLite (Rtpl)
  src/dsp/        # TapeSaturator (ADAA/hysteresis), PreDeEmphasis, HeadBumpFilter, Oversampler, AutoGain, TapeEngine
  src/ui/         # TapeDeckVisualizer, HeatMeter, controls, themes/ (8bit, modern)
  src/plugin/     # PluginProcessor, PluginEditor, APVTS parameters, presets, state save/restore
  resources/      # embedded Press Start 2P + IBM Plex Mono fonts
  tests/          # Catch2 unit tests + MANUAL.md
```

## Rules
1. Correctness before visuals. Verify harmonic profile, aliasing suppression, DC blocking, and latency reporting with Catch2 tests before UI polish.
2. Real-time safety: nothing on the audio thread that allocates, locks, waits, logs, or touches files.
3. No real hardware tape brand names in UI, presets, or code identifiers exposed to the user.
4. Dry/wet Mix must be latency-aligned with the oversampler so parallel blending never comb-filters.
5. Every feature ships with an automated test or a manual test step in `tests/MANUAL.md`.
6. No telemetry, no network calls, no GPL plugin code.

## Build order (milestones)
1. **Skeleton**: CMake + JUCE + CLAP (`Rrmc`/`Rtap` + `Rtpl` Lite flag), pass-through builds and passes `pluginval` strictness 10.
2. **Core Saturator + ADAA + Oversampling**: Pre/de-emphasis, asymmetric saturator with DC blocker, 1st-order ADAA, `Off`/`2x`/`4x` oversampling with latency compensation + aliasing/harmonic Catch2 tests.
3. **Machine Models, Speed & Modulation**: Studio 15, Studio 30, Cassette, Worn curves; 7.5/15/30 ips Head Bump + Highs; Auto Gain; Wow & Flutter integration + tests.
4. **Modern UI & Presets**: Dark deck face with animated cream reels, yellow heat bar, purple machine tabs, meters, presets, state save/restore.
5. **8-Bit Theme**: Pixel reel/cassette deck, pixel LED heat meter, chunky controls.
6. **Polish & Validation**: Optional hysteresis A/B evaluation, CPU profiling (< 2.5% core at 2x), `pluginval` strictness 10 on Windows + macOS, crew blind test.
