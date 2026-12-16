# AGENTS.md — Rare Duck (for Antigravity / any coding agent)

Read `SPEC.md` first. It is the source of truth; ask before changing scope.

## Stack
- C++20, **JUCE 8**, CMake (no Projucer). CLAP via `clap-juce-extensions`.
- Formats: VST3, AU, CLAP, Standalone. Targets Windows (MSVC) and macOS (Xcode/clang, universal binary).
- Bus layout: Main Stereo/Mono + optional Stereo Sidechain input bus.
- Tests: Catch2 under `tests/`; `pluginval` strictness 10 in CI.

## Layout
```
rare-duck/
  CMakeLists.txt
  src/dsp/        # CurveTable (lock-free double buffer), SyncClock, SidechainDetector, LookaheadDelay, DuckEngine
  src/ui/         # CurveEditorComponent, KickFlashIndicator, controls, themes/ (8bit, modern)
  src/plugin/     # PluginProcessor (sidechain bus + playhead), PluginEditor, APVTS parameters, presets
  resources/      # embedded Press Start 2P + IBM Plex Mono fonts
  tests/          # Catch2 unit tests + MANUAL.md
```

## Rules
1. Correctness before visuals. Verify PPQ sync, loop-jump stability, sidechain/detect triggering, and click-free gain smoothing with Catch2 tests before UI polish.
2. Real-time safety: curve editor edits must rebuild a lookup table off the audio thread and publish via atomic swap / lock-free double buffer.
3. Sidechain bus must be optional and safe when disconnected or mono.
4. Lookahead delay must be reported via `setLatencySamples()` and dry-matched for Mix.
5. Every feature ships with an automated test or a manual test step in `tests/MANUAL.md`.
6. No telemetry, no network calls, no GPL plugin code.

## Build order (milestones)
1. **Skeleton**: CMake + JUCE + CLAP (`Rrmc`/`Rdck`) with optional Sidechain bus, pass-through builds and passes `pluginval` strictness 10.
2. **Sync Engine & Curve Table + Tests**: Lock-free curve evaluator, sample-accurate PPQ sync (mid-bar start, loop wrap, tempo changes), Depth, De-Click smoothing + Catch2 tests.
3. **Sidechain, Detect & Lookahead + Tests**: Trigger SVF filter, envelope follower, Threshold/Attack/Release, Lookahead delay + latency reporting + Catch2 tests.
4. **Modern UI & Interactive Curve Editor**: Smooth cream curve, purple grid, draggable yellow nodes/tension handles, live waveform/GR overlay, presets, state save/restore.
5. **8-Bit Theme**: Chunky pixel-block curve rendering, flashing pixel kick trigger icon, pixel controls.
6. **Polish & Validation**: CPU check (< 1% core), `pluginval` strictness 10 (with & without sidechain), `auval`, DAW smoke test in FL/Ableton/Logic.
