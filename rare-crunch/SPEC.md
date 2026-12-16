# Rare Crunch — Product Spec (v0.1)

Rare Music / 8 Bit Engineering. Owner: Roman (Romanchikku). Spec author: RareTune Dev.
Goal: the unmistakable sound of vintage 12-bit samplers and 8-bit game consoles—bit reduction, sample-rate reduction, and converter grit—in two live-switchable looks: **8-bit** and **Modern**.
Tier: **Free** (flagship 8 Bit Engineering identity plugin). Difficulty: **S–M**.

## 1. Formats, IDs, and platforms
- Formats: VST3, AU, CLAP, Standalone. Windows 10+ (x64) and macOS 12+ (universal: `arm64` + `x86_64`).
- Must load cleanly in FL Studio, Ableton Live, Logic Pro, Reaper, Bitwig, Studio One.
- Plugin IDs: Manufacturer `Rrmc`, Plugin Code `Rcrn`, Bundle/CLAP ID `com.raremusic.rarecrunch`, AU type `aufx`.
- Stereo and mono inputs. Sample rates 44.1k–192k. Any buffer size, including variable sizes.
- Zero latency. Defaults are **bit-identical pass-through**.

## 2. Controls
- **Bits** (16.0 down to 1.0, continuous or stepped): quantization bit depth (16 = bypass quantization when Converter = Clean).
- **Rate** (Host SR down to 500 Hz, log-scaled): target sample-rate reduction (Max = bypass sample-and-hold).
- **Converter** (3 modes):
  - **Clean**: pure linear quantization + sample-and-hold.
  - **Old Sampler**: early 12-bit hardware sampler character—gentle input anti-imaging low-pass (~10–12 kHz), subtle compander-style nonlinear curve (mu-law/A-law inspired, published telephony/converter math), and warm output reconstruction rolloff.
  - **Console**: harsher, chiptune-like mid-tread quantization with crisp aliasing and slight asymmetry.
- **Dither** (0–100%): TPDF (triangular probability density function) dither scaled to 1 LSB at the active bit depth.
- **Jitter** (0–100%): deterministic seeded timing jitter on the sample-and-hold clock for gritty clock instability.
- **Pre Filter** (20 Hz–20 kHz, selectable LP/HP or low-pass cutoff): tames highs before sample-rate aliasing.
- **Post Filter** (20 Hz–20 kHz, low-pass with subtle resonance option): classic sampler reconstruction filter to smooth harsh imaging.
- **Drive** (0–24 dB): pre-converter input gain into soft clipping before quantization.
- **Mix** (0–100%): parallel wet/dry blend.
- **Output** (-24 dB to +12 dB).
- **DAW Automation & Right-Click Menu**: Every control is an automatable APVTS parameter with `beginChangeGesture()`/`endChangeGesture()` and right-click wired to `getHostContext()->getContextMenuForParameter(param)` (enabling native *"Create automation clip"* / *"Show automation"* in FL Studio and VST3/CLAP hosts, with a Reset-to-Default fallback).

## 3. DSP approach
- **Bit Reduction**: Uniform quantizer to $N$ bits with optional TPDF dither (seeded PRNG). Supports fractional bit depth smoothly via continuous step-size interpolation.
- **Sample-Rate Reduction**: Sample-and-hold accumulator running at fractional divider `hostSampleRate / targetRate` with optional Jitter modulation. Classic aliasing is intentional here (no anti-aliasing on the S&H itself; user shapes aliasing with Pre/Post Filters).
- **Converter Models**:
  - *Old Sampler*: pre-filter + published companding curve $\text{sgn}(x)\frac{\ln(1 + \mu|x|)}{\ln(1+\mu)}$ before quantization and matching expansion after, giving quiet tails extra resolution and loud hits classic 12-bit punch.
  - *Console*: zero-centered mid-tread quantizer + slight DC-blocked asymmetry for gritty 8-bit DAC character.
- **Waveform Tap**: Lock-free ring buffer feeds post-crusher waveform snapshots to the UI so the live waveform visibly steps into pixel blocks.
- **Bit-identical Pass-Through**: At default settings (Bits = 16, Rate = Max/Off, Converter = Clean, Drive = 0 dB, Filters bypassed, Output = 0 dB), audio passes bit-identically.

## 4. Presets and state
- Built-in presets: **12-Bit Sampler**, **Dusty 12**, **Game Console**, **Broken Toy**, **Subtle Grit**, **Chip Drums**.
- Full DAW state save/restore (all parameters and theme).

## 5. Looks (Two-theme system)
- Brand tokens: `#080808`, `#EADFC2`, `#F5C518`, `#7B3FC4`, `#15110E`; fonts `Press Start 2P` (8-bit) and `IBM Plex Mono` (Modern).
- Same layout across both themes, live-switchable, resizable with HiDPI support (default ~760×440).
- **8-bit theme**: Live waveform display is literally pixelated; block height grows as Bits drops and block width grows as Rate drops; chunky pixel controls.
- **Modern theme**: Dark panel, crisp cream waveform that steps into clean geometric blocks live as you turn Bits/Rate, yellow and purple controls, `IBM Plex Mono` readouts.

## 6. Quality bar (non-negotiable)
- Zero audio-thread allocations, locks, file I/O, or logging.
- CPU: < 1% of one core at 48 kHz / 256 samples, UI closed.
- Passes `pluginval` strictness 10 on Windows and macOS (`auval` on macOS).
- Catch2 unit tests:
  - Bit-identical pass-through at default parameters.
  - Quantization step count matches $2^N$ levels in Clean mode; TPDF dither decorrelates quantization error on low-level sine waves.
  - Sample-and-hold produces expected staircase hold length across 44.1k, 48k, 96k, and 192k sample rates.
  - Old Sampler compander round-trip is unity gain at 16-bit and boosts low-level SNR vs linear 8-bit.
  - No NaN/Inf/DC offset across extreme parameter automation.

## 7. Content proof & later
- Proof content: "clean keys to 12-bit sampler" before/after, 8-bit remix of a Rare beat, ear comparison with hardware sampler recordings.
- Later (not v1): pitch-tracking rate reduction (MIDI-controlled S&H), stereo clock offset.
