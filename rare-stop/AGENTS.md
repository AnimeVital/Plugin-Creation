# AGENTS.md — Rare Stop (for Antigravity / any coding agent)

Read `SPEC.md` first. It is the source of truth; ask before changing scope.

## Stack
- C++20, **JUCE 8**, CMake (no Projucer). CLAP via `clap-juce-extensions`.
- Formats: VST3, AU (`aumf`, `NEEDS_MIDI_INPUT TRUE`), CLAP, Standalone. Targets Windows (MSVC) and macOS (Xcode/clang, universal binary).
- Tests: Catch2 under `tests/`; `pluginval` strictness 10 in CI.

## Layout
```
rare-stop/
  CMakeLists.txt
  src/dsp/        # CircularAudioBuffer, SpeedCurveGenerator, ScratchEngine, SpeedToneFilter, StopEngine
  src/ui/         # PlatterVisualizer, TriggerPads, controls, themes/ (8bit, modern)
  src/plugin/     # PluginProcessor (MIDI + host BPM), PluginEditor, APVTS parameters, presets
  resources/      # embedded Press Start 2P + IBM Plex Mono fonts
  tests/          # Catch2 unit tests + MANUAL.md
```

## Rules
1. Correctness before visuals. Verify ring-buffer bounds, speed curves, scratch read-head safety, and click-free transitions with Catch2 tests before UI polish.
2. Real-time safety: pre-allocate the full circular buffer in `prepareToPlay`; never allocate, lock, wait, or log on the audio thread.
3. Read head must NEVER overtake the live write head during scratches, spin-ups, or backspins.
4. Idle state must be zero-latency, bit-identical pass-through.
5. **Full DAW automation & right-click menu**: Every control (especially the main `trigger` pad) must be an automatable APVTS parameter with `beginChangeGesture()`/`endChangeGesture()` and right-click wired to `getHostContext()->getContextMenuForParameter(param)` (with Reset-to-Default fallback).
6. Every feature ships with an automated test or a manual test step in `tests/MANUAL.md`.
7. No telemetry, no network calls, no GPL plugin code.

## Build order (milestones)
1. **Skeleton**: CMake + JUCE + CLAP (`Rrmc`/`Rstp`, `aumf`, MIDI enabled), idle pass-through builds and passes `pluginval` strictness 10.
2. **Tape Stop / Spin Up / Rewind / Backspin DSP + Tests**: Pre-allocated circular buffer, Hermite interpolation, ms & BPM-synced curves, speed-following low-pass, click-free return crossfade + Catch2 tests.
3. **Scratch Engine & MIDI Triggering + Tests**: Baby, Chirp, Transform, Rewind patterns, crossfader curve, Momentary/Latch, MIDI note + automation triggering + Catch2 tests.
4. **Modern UI & Presets**: Cream platter with live speed indicator, yellow trigger pads, controls, presets, state save/restore.
5. **8-Bit Theme**: Pixel platter + reels animating with real-time playback rate, oversized pixel trigger pads.
6. **Polish & Validation**: CPU check (< 1.5% core), `pluginval` strictness 10, `auval -v aumf Rstp Rrmc`, Logic/FL/Ableton MIDI-trigger smoke test.
