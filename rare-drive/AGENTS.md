# AGENTS.md — Rare Drive (for Antigravity / any coding agent)

Read `SPEC.md` first. It is the source of truth; ask before changing scope.

## Stack
- C++20, **JUCE 8**, CMake (no Projucer). CLAP via `clap-juce-extensions`.
- Formats: VST3, AU, CLAP, Standalone. Targets Windows (MSVC) and macOS (Xcode/clang, universal binary).
- Tests: Catch2 under `tests/`; `pluginval` strictness 10 in CI.

## Layout
```
rare-drive/
  CMakeLists.txt
  src/dsp/        # FetGainComputer, ProgramDependentEnvelope, FetColorStage, SidechainHPF, Oversampler, DriveEngine
  src/ui/         # VerticalSlider, HorizontalGRMeter, RatioTabs, controls, themes/ (8bit, modern)
  src/plugin/     # PluginProcessor, PluginEditor, APVTS parameters, presets, state save/restore
  resources/      # embedded Press Start 2P + IBM Plex Mono fonts
  tests/          # Catch2 unit tests + MANUAL.md
```

## Rules
1. **Original Rare UI only**: Never imitate 1176 / CLA-76 faceplates, knob layout, colors, or names. Follow Section 1 and Section 6 of `SPEC.md` strictly.
2. Correctness before visuals. Verify compression ratios, attack/release step response, program-dependent release, THD, and oversampled dry/wet alignment with Catch2 tests before UI polish.
3. Real-time safety: nothing on the audio thread that allocates, locks, waits, logs, or touches files.
4. Always report oversampling latency via `setLatencySamples()` and delay-match the dry Mix path.
5. Every feature ships with an automated test or a manual test step in `tests/MANUAL.md`.
6. No telemetry, no network calls, no copied commercial or GPL plugin code.

## Build order (milestones)
1. **Skeleton**: CMake + JUCE + CLAP (`Rrmc`/`Rdrv`), pass-through builds and passes `pluginval` strictness 10.
2. **Core Compressor DSP + Tests**: Feedback FET topology inside 2x/4x oversampling, soft-knee gain computer (`4`/`8`/`12`/`20`/`All`), ultra-fast attack + program-dependent release, Sidechain HPF + Catch2 step-response & ratio tests.
3. **FET Coloration & Parallel Mix + Tests**: GR-dependent harmonic distortion stage (DC-blocked), latency-aligned Mix, Output trim, GR/IN/OUT meter taps + Catch2 THD/aliasing tests.
4. **Modern UI & Presets**: Original Rare charcoal panel, flanking cream vertical Input/Output sliders, horizontal purple GR meter, rounded ratio tabs with yellow active state, presets, state save/restore.
5. **8-Bit Theme**: Dark arcade-cabinet panel, pixel vertical sliders, yellow pixel ratio blocks, draining segmented pixel GR bar (+ optional pixel needle).
6. **Tuning, Polish & Validation**: Ear-tuning pass on drums/808s/vocals, CPU check (< 2.5% core at 2x), `pluginval` strictness 10, `auval`, crew blind test.
