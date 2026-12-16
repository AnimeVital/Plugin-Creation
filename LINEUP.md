# Rare Music / 8 Bit Engineering — Plugin Lineup (v0.2)

- **Owner:** Roman (Romanchikku)
- **Drafted by:** RareTune Dev (Dec 16, 2026)
- **Stack:** C++20, JUCE 8, CMake (no Projucer), CLAP via `clap-juce-extensions`, Catch2 unit tests, `pluginval` strictness 10 in CI.
- **Formats & OS:** VST3, AU, CLAP, Standalone — Windows 10+ (x64) and macOS 12+ (universal: `arm64` + `x86_64`).
- **Quality bar:** Real DSP, not vibe-coded. Zero audio-thread allocations/locks. Every plugin ships with Catch2 tests and passes `pluginval` strictness 10.
- **Brand tokens:** Background `#080808`, Cream `#EADFC2`, Yellow `#F5C518`, Purple `#7B3FC4`, Ink `#15110E`.
- **Fonts:** `Press Start 2P` (8-bit theme) and `IBM Plex Mono` (Modern theme) — both SIL OFL, embedded via `juce_add_binary_data`.
- **Two-theme system:** Every plugin supports live-switchable **8-bit** and **Modern** themes sharing one layout and one set of design tokens.

---

## Lineup Summary & Plugin ID Registry

Manufacturer code for all Rare Music plugins: `Rrmc` (`COMPANY_NAME = "Rare Music"`, `COMPANY_WEBSITE = "https://raremusic.studio"`).

| # | Plugin | Folder | Code | Bundle / CLAP ID | AU Type | Tier | Diff | Spec |
| :-: | :--- | :--- | :-: | :--- | :-: | :--- | :-: | :--- |
| 0 | **Rare Meter** *(in progress)* | [`rare-meter/`](rare-meter/) | `Rmtr` | `com.raremusic.raremeter` | `aufx` | Free | L | [SPEC](rare-meter/SPEC.md) · [AGENTS](rare-meter/AGENTS.md) |
| 1 | **Rare Vinyl** | [`rare-vinyl/`](rare-vinyl/) | `Rvnl` | `com.raremusic.rarevinyl` | `aufx` | Free | S | [SPEC](rare-vinyl/SPEC.md) · [AGENTS](rare-vinyl/AGENTS.md) |
| 2 | **Rare Tape** | [`rare-tape/`](rare-tape/) | `Rtap` (`Rtpl` Lite) | `com.raremusic.raretape` (`...lite`) | `aufx` | Lite free / Full paid | M | [SPEC](rare-tape/SPEC.md) · [AGENTS](rare-tape/AGENTS.md) |
| 3 | **Rare Crunch** | [`rare-crunch/`](rare-crunch/) | `Rcrn` | `com.raremusic.rarecrunch` | `aufx` | Free | S–M | [SPEC](rare-crunch/SPEC.md) · [AGENTS](rare-crunch/AGENTS.md) |
| 4 | **Rare Stop** | [`rare-stop/`](rare-stop/) | `Rstp` | `com.raremusic.rarestop` | `aumf` | Free | M | [SPEC](rare-stop/SPEC.md) · [AGENTS](rare-stop/AGENTS.md) |
| 5 | **Rare Duck** | [`rare-duck/`](rare-duck/) | `Rdck` | `com.raremusic.rareduck` | `aufx` | Free | M | [SPEC](rare-duck/SPEC.md) · [AGENTS](rare-duck/AGENTS.md) |
| 6 | **Rare Drive** | [`rare-drive/`](rare-drive/) | `Rdrv` | `com.raremusic.raredrive` | `aufx` | Paid candidate | M–L | [SPEC](rare-drive/SPEC.md) · [AGENTS](rare-drive/AGENTS.md) |
| 7 | **Rare EQ** | [`rare-eq/`](rare-eq/) | `Reqq` | `com.raremusic.rareeq` | `aufx` | Paid candidate | L | [SPEC](rare-eq/SPEC.md) · [AGENTS](rare-eq/AGENTS.md) |
| 8 | **Rare Wobble** | [`rare-wobble/`](rare-wobble/) | `Rwbl` | `com.raremusic.rarewobble` | `aufx` | Free | S–M | [SPEC](rare-wobble/SPEC.md) · [AGENTS](rare-wobble/AGENTS.md) |

*Difficulty scale:* **S** = a few focused Antigravity sessions, **M** = moderate, **L** = large (many sessions, careful DSP and UI work).

---

## Shared Architecture (`rare-common/` roadmap)

As plugins are built out, shared DSP and UI code should be extracted into a repo-level `rare-common/` CMake library so bugfixes and brand styling stay consistent across all plugins:

* **`rare_dsp`**:
  * `LockFreeRingBuffer` and `SpectrumAnalyzer` (from `rare-meter/`, reused by `rare-eq/`).
  * `ModulatedDelay` fractional-delay LFO + drift engine (reused by `rare-vinyl/`, `rare-tape/`, `rare-wobble/`).
  * Deterministic seeded PRNG (`Xoroshiro128+` / `PCG32`) for repeatable offline DAW renders.
  * Oversampling wrapper (2x/4x) and 1st-order ADAA helpers (reused by `rare-tape/`, `rare-drive/`).
  * Parameter smoothing and level-matched wet/dry + bypass utilities.
* **`rare_ui`**:
  * Embedded `Press Start 2P` and `IBM Plex Mono` fonts via `juce_add_binary_data`.
  * Shared brand palette, base `DesignTokens`, `RareLookAndFeel`, theme switcher, pixel/modern knobs, vertical sliders, and segmented meters.
  * **DAW Automation & Right-Click Menu (`ParameterContextMenu`)**: Every interactive control across all plugins is backed by an automatable APVTS parameter (`isAutomatable() == true`) with proper `beginChangeGesture()` / `endChangeGesture()` brackets, and right-clicking any control invokes JUCE 8's `getHostContext()->getContextMenuForParameter(param)` so DAWs (e.g., FL Studio, Studio One, Bitwig, Cubase) show native *"Create automation clip"* / *"Show automation"* / *"Link to controller"* options directly, with a clean Rare fallback menu (Reset to Default, MIDI Learn) in hosts without native menus.
* **CI**: Refactor `.github/workflows/ci.yml` into a reusable per-plugin workflow triggered by path filters, running Catch2, `pluginval` (strictness 10), `auval` (macOS), and `clap-validator`.

---

## Design and Legal Guardrails (Trade Dress & DSP Cleanliness)

Aiming for familiar pro workflows (e.g., an interactive spectrum EQ or a fast FET compressor) is completely fine. Copying a competitor's exact faceplate, knob shapes, color scheme, textures, typography, or trademarks is not:

1. **Original Rare faces:** **Rare EQ** and **Rare Drive** each have an original Rare Music / 8 Bit Engineering layout built from our brand palette and two themes.
2. **No third-party marks:** No FabFilter, Universal Audio, Waves, or hardware tape-brand names, logos, or look-alike panels in the UI, presets, product names, or marketing images.
3. **Clean-room DSP:** No copied, leaked, or decompiled code from commercial plugins, and no code from GPL-licensed plugins. Use published, well-understood DSP literature (textbooks, JAES/DAFx papers, standards).

---

## Recommended Build Order (After Rare Meter)

1. **Rare Vinyl (S):** Easiest win, essential for lo-fi, visually engaging in content, free giveaway for site launch.
2. **Rare Tape (M):** Flagship tone plugin with high appeal; reuses Rare Vinyl's wow/flutter delay engine.
3. **Rare Crunch (S–M):** Small and unmistakably 8 Bit Engineering; quick third free release.
4. **Rare Stop (M):** Strong content moments (transitions/scratches), moderate DSP.
5. **Rare Duck (M):** Everyday mixing utility, moderate DSP plus host PPQ sync + sidechain bus.
6. **Rare Drive (M–L):** Character FET compressor; careful nonlinear/attack tuning and original UI.
7. **Rare EQ (L):** Biggest UI/interaction job; build once the shared UI system and spectrum engine are proven.
8. **Rare Wobble (S–M):** Lightweight bonus plugin built directly on `rare_dsp::ModulatedDelay` (or folded into Vinyl/Tape presets).

### Earlier Ideas (Scope TBD)
* **Rare Key Link:** Key/BPM helper using RareTune's detection (Rare Meter's spec lists key/BPM readout as groundwork). Needs Roman to confirm.
* **Rare Dig:** Possible sample/crate helper. Needs Roman to confirm.
* **Rare Ref:** Possible standalone reference-track switcher (overlaps Rare Meter's Reference A/B). Needs Roman to confirm.

---

## Workflow for Building Each Plugin with Antigravity

1. Work on a dedicated branch per plugin (e.g., `feat/rare-vinyl`).
2. Start with: *"Read `rare-<name>/SPEC.md` and `rare-<name>/AGENTS.md`. Build Milestone 1 only, then stop and show me the build and test results."*
3. Go milestone by milestone. Verify DSP with Catch2 tests before UI polish.
4. Load the VST3 in FL Studio / Ableton and the AU in Logic Pro on macOS, and verify `pluginval` strictness 10 is green.
5. Never commit secrets, license keys, or audio files you don't have rights to distribute.
