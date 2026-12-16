# Rare Stop — Product Spec (v0.1)

Rare Music / 8 Bit Engineering. Owner: Roman (Romanchikku). Spec author: RareTune Dev.
Goal: one-button, tempo-synced tape stops, spin-ups, vinyl scratches, rewinds, and backspins for transitions, intros, and drops—in two live-switchable looks: **8-bit** and **Modern**.
Tier: **Free**. Difficulty: **M**.

## 1. Formats, IDs, and platforms
- Formats: VST3, AU, CLAP, Standalone. Windows 10+ (x64) and macOS 12+ (universal: `arm64` + `x86_64`).
- Must load cleanly in FL Studio, Ableton Live, Logic Pro, Reaper, Bitwig, Studio One.
- Plugin IDs: Manufacturer `Rrmc`, Plugin Code `Rstp`, Bundle/CLAP ID `com.raremusic.rarestop`, AU type `aumf` (`kAudioUnitType_MusicEffect`) with `NEEDS_MIDI_INPUT TRUE` so MIDI note triggers work reliably in Logic Pro as well as VST3/CLAP hosts.
- Stereo and mono inputs. Sample rates 44.1k–192k. Any buffer size, including variable sizes.
- **Zero latency when idle** (bit-identical pass-through while bypassed/idle).

## 2. Controls
- **Mode**: `Tape Stop`, `Spin Up`, `Scratch`, `Rewind`, `Backspin`.
- **Trigger**: Big UI pad, DAW automation parameter (`AudioParameterBool` `"trigger"`), or MIDI note trigger (configurable note mapping: e.g., C3 = Active Mode, or C3–E3 mapped per mode).
  - **Right-click DAW automation (all controls, especially Trigger)**: Every control—including the main **Trigger** pad, Mode selector, Stop/Start Time, Curve, Scratch Pattern, and Tone—is an automatable APVTS parameter with `beginChangeGesture()` / `endChangeGesture()` brackets and JUCE 8 `getHostContext()->getContextMenuForParameter(param)` wired to right-click. Right-clicking the Trigger pad in FL Studio / VST3 / CLAP hosts opens the DAW's native automation menu (*"Create automation clip"*, *"Link to controller"*, *"Show automation lane"*) so you can draw or record tape stops and scratches directly in the timeline.
- **Trigger Behavior**: `Momentary` (hold to engage, release to return/spin-up; automation `1` = engaged, `0` = return) or `Latch` (click/note toggles state).
- **Stop Time** & **Start Time**: Free (`10 ms`–`4000 ms`) or Tempo-Synced (`1/4` beat to `4 bars`, using host BPM from `AudioPlayHead`).
- **Curve**: `Linear`, `Exponential`, `Heavy Platter` (S-curve / inertia-weighted deceleration).
- **Scratch Controls**:
  - **Pattern**: `Baby`, `Chirp`, `Transform`, `Rewind`.
  - **Scratch Length**: Free or Tempo-Synced (`1/8` to `2 bars`).
  - **Crossfader Curve**: sharp DJ cut to smooth fade (mutes back-strokes where the pattern calls for it).
- **Tone** (0–100%): speed-following low-pass filter so highs darken naturally as tape/platter speed drops.
- **Mix** (0–100%) and **Output** (-24 dB to +12 dB).

## 3. DSP approach
- **Pre-allocated Circular Buffer**: Continuously captures incoming audio into a stereo ring buffer sized in `prepareToPlay` for worst-case duration (e.g., 4 bars at 40 BPM = 24 seconds per channel) — zero audio-thread allocations on trigger.
- **Variable-Speed Read Head**: Reads from the circular buffer with cubic/Hermite interpolation as playback rate ramps `1.0 → 0.0` (Tape Stop), `0.0 → 1.0` (Spin Up), or negative rates (Rewind / Backspin) along the selected Curve.
- **Speed-Following Tone & Level**: Dynamic low-pass cutoff tracks `|speed|` (scaled by Tone) and smoothly attenuates to silence at `speed == 0` so stops never hold a DC sample.
- **Scratch Engine**: Parametric hand-motion position curves per pattern (`Baby`, `Chirp`, `Transform`, `Rewind`) paired with a synchronized crossfader gain envelope (click-free 2–5 ms smoothing on fader cuts).
- **Return to Live Audio**: Short equal-power crossfade (~10–20 ms) back to live input when returning to idle, preventing clicks or phase pops.
- **Idle Pass-Through**: Bit-identical pass-through with zero latency when not actively triggered.

## 4. Presets and state
- Built-in presets: **Classic Tape Stop**, **Heavy Platter Drop**, **Quick Beat Brake**, **Baby Scratch**, **Chirp Cut**, **DJ Backspin**, **Spin-Up Intro**.
- Full DAW state save/restore (all parameters, MIDI trigger config, and theme).

## 5. Looks (Two-theme system)
- Brand tokens: `#080808`, `#EADFC2`, `#F5C518`, `#7B3FC4`, `#15110E`; fonts `Press Start 2P` (8-bit) and `IBM Plex Mono` (Modern).
- Same layout across both themes, live-switchable, resizable with HiDPI support (default ~760×440).
- **8-bit theme**: Pixel turntable platter and tape reels that visibly slow down, stop, and spin backwards in sync with playback rate; oversized pixel trigger pads.
- **Modern theme**: Dark deck with a clean cream platter ring, live playback-speed arc/readout (`1.00x` → `0.00x` / `-2.00x`), and yellow trigger pads.

## 6. Quality bar (non-negotiable)
- Zero audio-thread allocations, locks, file I/O, or logging.
- CPU: < 1.5% of one core at 48 kHz / 256 samples, UI closed.
- Passes `pluginval` strictness 10 on Windows and macOS (`auval -v aumf Rstp Rrmc` on macOS).
- Catch2 unit tests:
  - Bit-identical pass-through and zero latency when idle.
  - Tape Stop ramps pitch/rate smoothly from 1 to 0 over exact sample count for both ms and synced BPM modes, ending at true silence (no stuck DC).
  - Return-to-live crossfade has bounded sample-to-sample delta (no click spikes).
  - Scratch patterns stay within valid circular-buffer bounds (never read ahead of write head) across 44.1k–192k and variable block sizes.
  - MIDI note trigger and automation trigger behave identically in Momentary and Latch modes.

## 7. Content proof & later
- Proof content: "3 transitions with Rare Stop" video, tape-stop beat intro before/after.
- Later (not v1): custom drawable scratch curves, stereo split-speed stop (L/R stop at different rates).
