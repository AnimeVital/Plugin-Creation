# Plugin-Creation

Audio plugins by **Rare Music / 8 Bit Engineering** (JUCE 8, C++20, CMake — VST3, AU, CLAP, Standalone).

See **[`LINEUP.md`](LINEUP.md)** for the full roadmap, shared `rare-common/` architecture, plugin ID registry, and build order.

## Plugins

| # | Plugin | Status | Summary | Spec |
| :-: | :--- | :--- | :--- | :--- |
| 0 | **[`rare-meter/`](rare-meter/README.md)** | In progress | All-in-one ITU-R BS.1770-4 / EBU R128 loudness, stereo field, FFT spectrum, streaming preview, and playhead-synced Reference A/B | [SPEC](rare-meter/SPEC.md) · [AGENTS](rare-meter/AGENTS.md) |
| 1 | **[`rare-vinyl/`](rare-vinyl/SPEC.md)** | Spec ready | Lo-fi vinyl noise (crackle, hiss, rumble) and wow/flutter with deterministic seeded renders | [SPEC](rare-vinyl/SPEC.md) · [AGENTS](rare-vinyl/AGENTS.md) |
| 2 | **[`rare-tape/`](rare-tape/SPEC.md)** | Spec ready | Multi-character tape saturator (Studio 15, Studio 30, Cassette, Worn) with oversampling and Lite/Full SKUs | [SPEC](rare-tape/SPEC.md) · [AGENTS](rare-tape/AGENTS.md) |
| 3 | **[`rare-crunch/`](rare-crunch/SPEC.md)** | Spec ready | Sampler-style bit and sample-rate crusher with Clean, Old Sampler, and Console converter modes | [SPEC](rare-crunch/SPEC.md) · [AGENTS](rare-crunch/AGENTS.md) |
| 4 | **[`rare-stop/`](rare-stop/SPEC.md)** | Spec ready | Tempo-synced tape stop, spin-up, rewind, backspin, and vinyl scratch performance effect | [SPEC](rare-stop/SPEC.md) · [AGENTS](rare-stop/AGENTS.md) |
| 5 | **[`rare-duck/`](rare-duck/SPEC.md)** | Spec ready | Tempo-synced sidechain / ducker with drawable pump curve, external sidechain, and internal low-end detect | [SPEC](rare-duck/SPEC.md) · [AGENTS](rare-duck/AGENTS.md) |
| 6 | **[`rare-drive/`](rare-drive/SPEC.md)** | Spec ready | Fast, punchy FET-style character compressor with 4/8/12/20/All ratios and original Rare UI | [SPEC](rare-drive/SPEC.md) · [AGENTS](rare-drive/AGENTS.md) |
| 7 | **[`rare-eq/`](rare-eq/SPEC.md)** | Spec ready | Up to 24-band parametric EQ with live pre/post spectrum, per-band M/S/L/R routing, and original Rare UI | [SPEC](rare-eq/SPEC.md) · [AGENTS](rare-eq/AGENTS.md) |
| 8 | **[`rare-wobble/`](rare-wobble/SPEC.md)** | Spec ready | Pitch drift and tape wobble with stereo spread and randomness for keys, samples, and beats | [SPEC](rare-wobble/SPEC.md) · [AGENTS](rare-wobble/AGENTS.md) |