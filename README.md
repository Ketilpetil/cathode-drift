# Cathode Drift

Hybrid røreffekt-plugin (VST3 / AU / Standalone) bygget med JUCE 8 og CMake.
Kombinerer et fysisk motivert triode-preamptrinn med opptil to analytiske
waveshaper-trinn, termisk drift, multibåndsmetning og en gain-arkitektur der
drive utelukkende styrer farge — aldri opplevd volum.

## Prosjektstruktur

```
cathode-drift/
├── CMakeLists.txt            # JUCE 8 via FetchContent, C++17, VST3+AU+Standalone
├── Source/
│   ├── Parameters.h          # alle 19 parameter-ID-er + APVTS-layout
│   ├── PluginProcessor.h/.cpp
│   └── PluginEditor.h/.cpp   # M1: GenericAudioProcessorEditor (innebygd)
├── scripts/
│   └── build.sh              # byggskript
└── README.md
```

## Bygg

### macOS (Xcode Command Line Tools)

```bash
xcode-select --install          # hvis ikke allerede installert
brew install ninja              # valgfritt, ellers bruk -G Xcode
./scripts/build.sh
```

Binærer havner i `build/CathodeDrift_artefacts/Release/`
(`Cathode Drift.vst3`, `Cathode Drift.component`, `Cathode Drift.app`).

### Windows (Visual Studio 2022)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

## Parametere (19 totalt)

`inputTrim`, `drive`, `bias`, `trinnB`, `trinnBDrive`, `trinnBCurve`,
`trinnC`, `trinnCDrive`, `trinnCCurve`, `driftDepth`, `driftRate`,
`multiband`, `bandLow`, `bandMid`, `bandHigh`, `autoComp`, `makeupManual`,
`outTrim`, `ceiling`.

## Verifikasjon (M3)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -G Ninja
ninja -C build cathode_verify
./build/cathode_verify    # skriver PASS/FAIL per akseptansekriterium, exit-kode = antall feil
```

## Milepæler

- [x] M1 — kompilerbart skall, alle parametere registrert
- [x] M2 — preamp (TriodeStage) + gain-arkitektur (input trim, 8x/16x oversampling,
      per-trinn makeup, auto-comp, ceiling)
- [x] M3 — verifikasjonsskript: alle 5 målkriterier PASS (RMS ±0.25 dB, ceiling eksakt,
      alias -77 dB, støygulv -300 dBFS, ingen klikk)
- [ ] M4 — waveshaper-trinn B og C
- [ ] M5 — termisk drift
- [ ] M6 — multibåndsmetning
- [ ] M7 — seks starter-preseter
