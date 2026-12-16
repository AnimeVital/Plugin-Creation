# AGENTS.md — Rare EQ (for Antigravity / any coding agent)

Read `SPEC.md` first. It is the source of truth; ask before changing scope.

## Stack
- C++20, **JUCE 8**, CMake (no Projucer). CLAP via `clap-juce-extensions`.
- Formats: VST3, AU, CLAP, Standalone. Targets Windows (MSVC) and macOS (Xcode/clang, universal binary).
- Tests: Catch2 under `tests/`; `pluginval` strictness 10 in CI.
- Reuse `SpectrumAnalyzer` and `LockFreeRingBuffer` from `rare-meter/` / `rare-common/`.

## Layout
```
rare-eq/
  CMakeLists.txt
  src/dsp/        # DoubleBiquad, VicanekFilter, CutCascade, EqBand, EqEngine (24 bands + M/S + Solo), PrePostSpectrum
  src/ui/         # EqCanvasComponent, RightInspectorPanel, TopToolbar (A/B, Undo/Redo, Scale), themes/ (8bit, modern)
  src/plugin/     # PluginProcessor, PluginEditor, APVTS parameters, UndoManager, presets, state save/restore
  resources/      # embedded Press Start 2P + IBM Plex Mono fonts
  tests/          # Catch2 unit tests + MANUAL.md
```

## Rules
1. **Original Rare UI only**: Never imitate FabFilter Pro-Q's bottom control bar, glowing round band dots, colors, or names. Use the slim right-side inspector and yellow diamond / pixel-sprite nodes defined in `SPEC.md`.
2. Correctness before visuals. Verify frequency responses, low-frequency double-precision stability, Nyquist matching, M/S routing, and click-free band switching with Catch2 tests before UI polish.
3. Real-time safety: pre-allocate all 24 bands and FFT buffers in `prepareToPlay`; zero allocations, locks, or file I/O on the audio thread.
4. Keep v1 focused on Zero-Latency Minimum Phase (Dynamic EQ and Linear Phase are v2).
5. Every feature ships with an automated test or a manual test step in `tests/MANUAL.md`.
6. No telemetry, no network calls, no copied commercial or GPL plugin code.

## Build order (milestones)
1. **Skeleton**: CMake + JUCE + CLAP (`Rrmc`/`Reqq`), pass-through builds and passes `pluginval` strictness 10.
2. **Core Filter Bank + Tests**: Double-precision RBJ/SVF biquads, Vicanek Nyquist bells/shelves, 6–96 dB/oct cut cascades, analytical transfer function + Catch2 frequency-response & 192 kHz stability tests.
3. **24-Band Engine, M/S Routing & Band Solo + Tests**: Click-free band add/remove/switch, Stereo/L/R/M/S routing, level-safe Band Solo, Global Scale, bit-identical bypass + Catch2 tests.
4. **Pre/Post Spectrum & Spectrum Grab**: Dual lock-free FFT taps (reusing `SpectrumAnalyzer`), tilt/freeze, peak detection for Spectrum Grab.
5. **Modern UI & Interaction**: Interactive EQ canvas (double-click add, drag freq/gain, wheel Q), cream curve + soft purple fill, yellow diamond nodes, slim right-side inspector, A/B, Undo/Redo, presets, state save/restore.
6. **8-Bit Theme**: Stepped pixel EQ curve, pixel-block spectrum, per-band-type pixel sprites, pixel inspector readout.
7. **Polish & Validation**: CPU check (< 2% core with 8 bands), `pluginval` strictness 10 on Windows + macOS, `auval`, DAW smoke test in FL/Ableton/Logic.
