# Cathode Drift

A plugin made for **Weserbergland's fourth album, working title "Tallin"** —
vibecoded with **Mistral** (via [Vibe](https://mistral.ai)) by Ketil Vestrum Einarsen.

![Cathode Drift GUI](docs/screenshot.png)

**Contributors**
- Ketil Vestrum Einarsen ([@Ketilpetil](https://github.com/Ketilpetil)) — design, DSP, GUI, build & release tooling, **built with [Mistral Vibe](https://mistral.ai)**

Hybrid tube-style saturation plugin (VST3 / AU / Standalone) built with JUCE 8 and CMake.
Combines a physically motivated triode preamp stage with up to two analytical
waveshaper stages, thermal drift, multiband saturation, a tone stage, an RMS
compressor — and a gain architecture where **drive only controls tone, never
perceived loudness**.

## Status & disclaimer

Cathode Drift is made for the author's own use, on Weserbergland's fourth album
(working title "Tallin"). It has **not** been professionally tested or validated in
commercial DAWs, and the author does not promise professional support, bugfixes or
further development. It works very well for its intended purpose — and if you like
it, you are welcome to use it, report issues, and develop it further (see
[LICENSE](LICENSE), GPL-3.0 — required because the plugin is built on JUCE).

## Download (prebuilt binaries)

Grab the latest release: **https://github.com/Ketilpetil/cathode-drift/releases/latest**

### One-line install

The script downloads the latest release, unpacks it and copies the plugin to the
correct folder on your system (on macOS it also fixes the Gatekeeper quarantine):

```bash
# macOS / Linux
curl -fsSL https://raw.githubusercontent.com/Ketilpetil/cathode-drift/main/scripts/install-from-release.sh | bash
```

```powershell
# Windows (PowerShell; run as Administrator for the all-users VST3 folder)
irm https://raw.githubusercontent.com/Ketilpetil/cathode-drift/main/scripts/install-from-release.ps1 | iex
```

Then rescan plugins in your DAW. Done.

### Manual install

| File | Contents | Install |
|---|---|---|
| `Cathode-Drift-macOS.zip` | VST3 + AU + Standalone app | unzip, run the `xattr -dr com.apple.quarantine ...` line from INSTALL.txt (plugins are not notarized), copy `.vst3` to `~/Library/Audio/Plug-Ins/VST3/` and `.component` to `~/Library/Audio/Plug-Ins/Components/`, rescan in your DAW |
| `Cathode-Drift-Windows.zip` | VST3 + Standalone `.exe` | unzip, copy the `.vst3` to `%COMMONPROGRAMFILES%\VST3\`, rescan in your DAW |
| `Cathode-Drift-Linux.tar.gz` | VST3 + Standalone | extract, copy the `.vst3` to `~/.vst3/` |

Binaries for all three OSes are built automatically by CI (`.github/workflows/release.yml`) on every `v*` tag.

## Quick install (from source)

Build once, then run the install script (copies the binaries to the standard
plugin folders on your OS):

```bash
# macOS / Linux
./scripts/build.sh && ./scripts/install.sh
```

```powershell
# Windows (PowerShell)
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\scripts\install.ps1
```

Or copy manually from `build/CathodeDrift_artefacts/Release/`:

| Format | macOS | Linux | Windows |
|---|---|---|---|
| VST3 | `~/Library/Audio/Plug-Ins/VST3/` | `~/.vst3/` | `%COMMONPROGRAMFILES%\VST3\` (all users) or `%LOCALAPPDATA%\VST3\` (per user) |
| AU (macOS only) | `~/Library/Audio/Plug-Ins/Components/` | — | — |
| Standalone | `~/Applications/` | `~/.local/bin/` | anywhere (`.exe`) |

Then rescan plugins in your DAW. The VST3 is the one most DAWs pick up.

### Troubleshooting: macOS says the plugin is "damaged"

Locally built plugins are not notarized, so macOS Gatekeeper can block them with
*"Cathode Drift.vst3 is damaged and can't be opened"* if the bundle carries the
`com.apple.quarantine` attribute (e.g. after copying it around). Fix:

```bash
xattr -dr com.apple.quarantine "$HOME/Library/Audio/Plug-Ins/VST3/Cathode Drift.vst3"
codesign --force --deep --sign - "$HOME/Library/Audio/Plug-Ins/VST3/Cathode Drift.vst3"
```

`scripts/install.sh` does this automatically on macOS. For distributing to other
machines you need a real Apple Developer ID signing + notarization.

## Building from source

### macOS (Xcode Command Line Tools)

```bash
xcode-select --install          # if not already installed
brew install ninja              # optional; otherwise use -G Xcode
./scripts/build.sh
```

Artifacts land in `build/CathodeDrift_artefacts/Release/`
(`Cathode Drift.vst3`, `Cathode Drift.component`, `Cathode Drift.app`).

### Linux (JUCE dependencies)

```bash
sudo apt install build-essential cmake ninja-build \
    libasound2-dev libfreetype6-dev libx11-dev libxext-dev libxinerama-dev \
    libxrandr-dev libxcursor-dev libgl1-mesa-dev libcurl4-openssl-dev \
    libwebkit2gtk-4.1-dev   # omit webkit if you only need VST3/Standalone
./scripts/build.sh
```

### Windows (Visual Studio 2022)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

JUCE 8 is fetched automatically via CMake FetchContent — no manual JUCE install needed.
C++17. Formats: VST3 + AU (macOS only) + Standalone.

## Signal chain (fixed order)

1. Input trim (−24..+24 dB, ref −18 dBFS) + RMS meter
2. Oversampling 8x (16x when drive + boost > 0.8), halfband polyphase, crossfaded dual path
3. Triode preamp (WDF-inspired, Child-Langmuir plate current, grid conduction, DC block)
4. Waveshaper stages B and C (on/off, own drive, own wet/dry blend, curves: tanh / asym / hard / fold / rect / diode)
5. Thermal drift (0.01–5 Hz, different seed per stage, depth 0–100 %)
6. Multiband saturation (LR4 @ 200 Hz / 2 kHz, per-band weight)
6b. TONE: high-pass / low-pass after saturation (transparent by default)
6c. Compressor (RMS, threshold + ratio, transparent by default)
7. Auto gain compensation (matches short-term output RMS to input, ~300 ms, optional; manual makeup otherwise)
8. Ceiling (always on, soft sine knee ending exactly at the ceiling, default −0.3 dBFS) + out trim

Per-stage makeup gain matches each stage's short-term RMS output to its input
(clamped ±24 dB), so every drive knob is a pure tone control.

## Parameters (27)

`inputTrim`, `drive`, `driveBoost`, `bias`, `trinnB`, `trinnBDrive`, `trinnBCurve`,
`trinnC`, `trinnCDrive`, `trinnCCurve`, `driftDepth`, `driftRate`,
`multiband`, `bandLow`, `bandMid`, `bandHigh`, `autoComp`, `makeupManual`,
`outTrim`, `ceiling`, `toneLow`, `toneHigh`, `compThresh`, `compRatio`,
`blendPre`, `blendB`, `blendC` (wet/dry mix per stage).

## Verification

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -G Ninja
ninja -C build cathode_verify
./build/cathode_verify    # prints PASS/FAIL per acceptance criterion, exit code = number of failures
```

All 14 criteria pass, including: output RMS within ±1 dB of input across a full
drive sweep with auto-comp on; no sample ever above ceiling + 0.05 dB; aliasing
components ≥ 60 dB below the fundamental at full drive; noise floor below
−90 dBFS; no clicks on parameter changes; all 27 parameters measurably reactive;
volume stable across all 15 presets × 3 input levels; 20 random parameter
combinations with no NaN and RMS within ±1.01 dB; plus practical tests
(criterion 14): sample rates 44.1–192 kHz × block sizes 64–2048 with a
guitar-like signal (max deviation 0.43 dB), all 15 presets on program material
(0.78 dB), silence→audio→silence mid-stream (start peak within 0.4 dB, tail
below −70 dBFS after 0.2 s), click-free preset switching while playing, and
CPU ≈ 18% of realtime at 48 kHz/512.

## Project structure

```
cathode-drift/
├── CMakeLists.txt            # JUCE 8 via FetchContent, C++17, VST3+AU+Standalone
├── Source/
│   ├── Parameters.h          # all 24 parameter IDs + APVTS layout
│   ├── PluginProcessor.h/.cpp# signal chain + APVTS + atomic meter values
│   ├── PluginEditor.h/.cpp   # custom pedalboard-style editor with live visualizations
│   └── dsp/
│       ├── TriodeStage.*     # WDF-inspired triode preamp (Child-Langmuir + Newton)
│       ├── WaveshaperStage.* # stages B/C: tanh / asym / hard / fold / rect / diode, own drive+blend, per-stage makeup
│       ├── DriftModulator.h  # thermal drift: slow LFO per stage, different seed
│       ├── MultibandStage.*  # 3 bands, LR4 crossovers at 200 Hz / 2 kHz
│       ├── ToneStage.*       # post-saturation high-pass / low-pass
│       ├── CompStage.*       # slow RMS compressor (threshold / ratio)
│       ├── CeilingLimiter.h  # always-on sine knee ending exactly at the ceiling
│       └── SmoothedParam.h   # one-pole parameter smoothing
├── tests/
│   └── verify_main.cpp       # verification harness (cathode_verify)
├── scripts/
│   ├── build.sh              # build script (macOS / Linux)
│   ├── install.sh            # installs VST3/AU/Standalone (macOS / Linux)
│   └── install.ps1           # installs VST3/Standalone (Windows)
└── README.md
```

## License

GPL-3.0 — see [LICENSE](LICENSE). JUCE is GPL-3.0 for open-source use, so this
plugin and its binaries are distributed under GPL-3.0 as well: free to use, study,
modify and share, with source included.

## Presets (15)

`Clean Glass`, `Warm Edge`, `Cascade Bloom`, `Overphysical`, `Living Amp`,
`Spectral Iron`, `Meltdown`, `Foldback`, `Iron Wall`, `Rectifier Riot`,
`Diode Bloom`, `Transient Wreck`, `Tintinnabuli Corrupted`, `Shortwave Ghost`,
`Pärt Static`
— see `CathodeDriftAudioProcessor::applyPreset()`.

## GUI

The editor opens in the plugin window (Standalone/VST3/AU), organized as a
pedalboard following the signal chain: IN → PREAMP → STAGE B → STAGE C → DRIFT →
BANDS → TONE → COMP → OUT, with a monitor column (scope, per-stage transfer
curves, level meters, saturation LEDs, ceiling indicator, drift strip, multiband
view). All views refresh at 30 Hz from the processor's atomic meter values, and
the curves are drawn from the same DSP math as the audio path
(`TriodeStage::plotTransfer`, `WaveshaperStage::plotShape`). The preamp curve is
shown together with a dim ghost reference at bias=0 plus a knee marker, so the
effect of the Bias knob (horizontal shift of the transfer curve) is directly
visible. Hover any control
for a short explanation in the status bar at the bottom.

## Milestones

- [x] M1 — compilable shell, all parameters registered
- [x] M2 — preamp (TriodeStage) + gain architecture (input trim, 8x/16x oversampling, per-stage makeup, auto-comp, ceiling)
- [x] M3 — verification script: all acceptance criteria PASS
- [x] M4 — waveshaper stages B and C
- [x] M5 — thermal drift
- [x] M6 — multiband saturation
- [x] M7 — six factory presets
- [x] M8 — extreme mode: `driveBoost`, `hard`/`fold` curves, 3 extra presets (9 total)
- [x] M9 — custom tape-deck-styled editor with live visualizations
- [x] M10 — pedalboard GUI following the signal chain
- [x] M11 — English GUI + hover tooltips; parameter effectiveness measured
- [x] M12 — TONE filter + COMP compressor + more extreme drift; 24 parameters
- [x] M13 — full parameter test matrix (criteria 9–12)
- [x] M14 — cold-start transient fixed (warmup window, DC-block priming, 100 ms fade-in; new criterion 13)
- [x] M15 — wet/dry blend per stage (preamp/B/C) + new curves rect & diode + 3 new presets
- [x] M16 — 3 album-concept presets (Tintinnabuli Corrupted, Shortwave Ghost, Pärt Static) — 15 presets total
- [x] M17 — practical test suite (criterion 14: sample rates × block sizes, program material, silence↔audio transitions, preset switching, CPU) + fixes: fade-in on audio-after-silence, silence freeze of makeup/autoComp
