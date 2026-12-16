# Rare Tape — Product Spec (v0.1)

Rare Music / 8 Bit Engineering. Owner: Roman (Romanchikku). Spec author: RareTune Dev.
Goal: warm, punchy tape saturation with several distinct tape-machine characters—from subtle master-bus glue to crushed lo-fi cassette—in two live-switchable looks: **8-bit** and **Modern**.
Tier: **Lite free / Full paid** (option). Difficulty: **M**.

## 1. Formats, IDs, and platforms
- Formats: VST3, AU, CLAP, Standalone. Windows 10+ (x64) and macOS 12+ (universal: `arm64` + `x86_64`).
- Must load cleanly in FL Studio, Ableton Live, Logic Pro, Reaper, Bitwig, Studio One.
- Plugin IDs (separate IDs so Lite and Full can coexist in DAW sessions without breaking project recall):
  - **Full**: Manufacturer `Rrmc`, Plugin Code `Rtap`, Bundle/CLAP ID `com.raremusic.raretape`, AU type `aufx`.
  - **Lite** (CMake compile flag `RARE_TAPE_LITE=1`): Manufacturer `Rrmc`, Plugin Code `Rtpl`, Bundle/CLAP ID `com.raremusic.raretapelite`, AU type `aufx`.
- Stereo and mono inputs. Sample rates 44.1k–192k. Any buffer size, including variable sizes.
- Oversampling latency is reported accurately via `setLatencySamples()` whenever Oversampling mode changes.

## 2. Controls
- **Machine** (4 original Rare models — no real hardware brand names):
  - **Studio 15**: clean, subtle glue, tight lows, gentle top rounding.
  - **Studio 30**: rounder lows, softer highs, lush midrange saturation.
  - **Cassette**: narrow bandwidth, soft transient rounding, slightly unstable pitch, higher noise floor.
  - **Worn**: aged, dull highs, heavier asymmetry and dropout micro-fluctuations.
- **Drive / Input** (-12 dB to +24 dB): drives signal into the tape stage.
- **Output** (-24 dB to +12 dB).
- **Auto Gain** (toggle): compensates perceived output level as Drive increases, plus level-matched bypass for fair A/B.
- **Tape Speed** (`7.5` / `15` / `30` ips-style): shifts head-bump center frequency, high-frequency rolloff, and saturation threshold.
- **Bias** (0–100%): controls harmonic asymmetry (even vs odd harmonics) and high-frequency self-erasure feel.
- **Head Bump** (0–100%): low-end resonant shelf amount tied to Tape Speed.
- **Highs** (-12 dB to +6 dB): post-tape high-frequency damping / air trim.
- **Wow & Flutter** (0–100%): reuses Rare Vinyl's modulated fractional delay engine.
- **Mix** (0–100%): parallel wet/dry blend (latency-compensated against oversampling).
- **Oversampling** (`Off` / `2x` / `4x`).
- **Meters**: Input, Output, and Saturation "Heat" meter (shows nonlinear compression/harmonic intensity).
- **Lite SKU scope**: Exposes Studio 15 machine, Drive, Auto Gain, Mix, Output, and Heat meter.
- **DAW Automation & Right-Click Menu**: Every control is an automatable APVTS parameter with `beginChangeGesture()`/`endChangeGesture()` and right-click wired to `getHostContext()->getContextMenuForParameter(param)` (enabling native *"Create automation clip"* / *"Show automation"* in FL Studio and VST3/CLAP hosts, with a Reset-to-Default fallback).

## 3. DSP approach
- **Pre/De-emphasis**: Pre-emphasis high-shelf before the nonlinear stage and complementary de-emphasis after, so high frequencies saturate earlier and roll off smoothly like magnetic tape.
- **Core Saturator**: Smooth soft-clipping transfer function (`tanh` / `atan` family) with bias-controlled DC-blocked asymmetry and 1st-order **ADAA (Antiderivative Anti-Aliasing)** so `Off` oversampling remains clean and musical.
- **Optional Hysteresis Upgrade**: Simplified Jiles–Atherton-inspired magnetic hysteresis model (from published DAFx / JAES tape-emulation literature) gated behind CPU budget (< 3% core at 4x oversampling).
- **Head Bump**: Speed-dependent resonant low shelf (e.g., ~55–65 Hz at 7.5 ips, ~90–110 Hz at 15 ips, ~140–160 Hz at 30 ips).
- **Anti-Aliasing**: Minimum-phase IIR or linear-phase FIR half-band oversampling (`2x` / `4x`) around the nonlinear stage; dry path in Mix is delay-matched to oversampling latency.
- **Wow & Flutter**: Shared `rare_dsp::ModulatedDelay`.
- **Clean-room DSP**: No copied or GPL tape-plugin code.

## 4. Presets and state
- Built-in presets: **Master Glue**, **Drum Bus Punch**, **Warm 808**, **Lo-Fi Cassette**, **Worn Keys**, **Vocal Velvet**.
- Full DAW state save/restore (all parameters and theme).

## 5. Looks (Two-theme system)
- Brand tokens: `#080808`, `#EADFC2`, `#F5C518`, `#7B3FC4`, `#15110E`; fonts `Press Start 2P` (8-bit) and `IBM Plex Mono` (Modern).
- Same layout across both themes, live-switchable, resizable with HiDPI support (default ~820×480).
- **8-bit theme**: Pixel cassette / reel-to-reel deck; reels spin with playback and speed up with Drive/Tape Speed; saturation heat shown as segmented pixel LEDs.
- **Modern theme**: Dark deck face with two clean cream reels, yellow horizontal heat bar, purple machine tabs, `IBM Plex Mono` labels.

## 6. Quality bar (non-negotiable)
- Zero audio-thread allocations, locks, file I/O, or logging.
- CPU: < 2.5% of one core at 48 kHz / 256 samples (`2x` oversampling), UI closed.
- Passes `pluginval` strictness 10 on Windows and macOS (`auval` on macOS).
- Catch2 unit tests:
  - Aliasing suppression test: high-frequency sine sweep (e.g., 8 kHz driven hard) shows measurable aliasing reduction between `Off`, `2x`, and `4x`.
  - Head-bump frequency response shifts cleanly across `7.5` / `15` / `30` ips.
  - Bias increases 2nd-harmonic (even) ratio while maintaining zero DC offset at output.
  - Auto Gain keeps RMS within ±1.5 dB across Drive sweep on pink noise; dry/wet Mix has zero phase cancellation at 50% when Drive = 0 and Wow/Flutter = 0.
  - Both Full and Lite targets build and pass tests.

## 7. Content proof & later
- Proof content: drum bus before/after, "cassette vs studio tape" comparison, master-bus glue blind test.
- Later (not v1): tape hiss/dropout toggle, M/S drive split, custom tape-formula designer.
