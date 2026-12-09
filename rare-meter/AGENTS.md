# AGENTS.md — Rare Meter (for Antigravity / any coding agent)

Read SPEC.md first. It is the source of truth; ask before changing scope.

## Stack
- C++20, **JUCE 8**, CMake (no Projucer). CLAP via `clap-juce-extensions`.
- Formats: VST3, AU, CLAP, Standalone. Targets Windows (MSVC) and macOS (Xcode/clang, universal binary).
- Tests: Catch2 (or JUCE UnitTest) under `tests/`; `pluginval` in CI.
- CI: GitHub Actions building Windows + macOS on every push, running tests and pluginval, uploading artifacts.

## Layout
```
rare-meter/
  CMakeLists.txt
  src/dsp/        # loudness (K-weight, gating, true peak), stereo, FFT, reference player, platform model
  src/ui/         # components; themes/ (8bit, modern) built on shared design tokens
  src/plugin/     # AudioProcessor / Editor glue, state save/restore, host playhead handling
  resources/      # fonts, pixel art, platforms.json
  tests/          # unit tests + EBU 3341/3342 signals
```

## Rules
1. Correctness before visuals. Build and verify DSP (section 2 of SPEC) with tests before any UI polish.
2. Real-time safety: nothing on the audio thread that allocates, locks, waits, logs or touches files.
3. Pass-through is bit-identical unless PREVIEW or A/B is on.
4. Platform loudness numbers live only in `resources/platforms.json`.
5. Every feature ships with a test or a written manual test step in `tests/MANUAL.md`.
6. Small, reviewable commits. Don't vendor huge libraries; fetch JUCE with CMake FetchContent pinned to a tag.
7. No telemetry, no network calls, no AI services in the plugin.
8. Don't copy code from GPL plugins (e.g. other open-source meters); reading papers and standards is fine.

## Build order (milestones)
1. Skeleton: CMake + JUCE, empty pass-through plugin loads in FL Studio and Ableton (VST3) and Logic (AU). CI green.
2. Loudness engine + tests (Momentary/Short-term/Integrated/LRA/True Peak) passing EBU 3341/3342.
3. Stereo (correlation, goniometer, band width) + spectrum analyzer.
4. Basic UI in the Modern theme showing all meters; state save/restore.
5. Platform preview buttons with `platforms.json`.
6. Reference slot: load file, background analysis, playhead-synced playback, A/B with crossfade, level match, offset.
7. Timeline waveforms + side-by-side spectrum + difference curve.
8. 8-bit theme.
9. Performance pass, pluginval strictness 10 on both OSes, crew blind test.
