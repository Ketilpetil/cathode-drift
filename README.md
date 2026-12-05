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
│   ├── PluginProcessor.h/.cpp# signalkjede + APVTS + atomiske meter-verdier
│   ├── PluginEditor.h/.cpp   # M1: GenericAudioProcessorEditor (innebygd)
│   └── dsp/
│       ├── TriodeStage.*     # WDF-inspirert triode-preamp (Child-Langmuir + Newton)
│       ├── WaveshaperStage.* # trinn B/C: tanh / asym, egen drive, per-trinn makeup
│       ├── DriftModulator.h  # termisk drift: sakte LFO per trinn, ulikt frø
│       ├── MultibandStage.*  # 3 bånd, LR4-kryssfiltre 200 Hz / 2 kHz
│       ├── CeilingLimiter.h  # alltid-aktiv sinus-kne som ender på ceiling
│       └── SmoothedParam.h   # one-pole parameter-glatting
├── tests/
│   └── verify_main.cpp       # verifikasjonsharness (cathode_verify)
├── scripts/
│   └── build.sh              # byggskript
└── README.md
```

## Signalkjede (fast rekkefølge)

1. Input trim (-24..+24 dB, ref -18 dBFS) + RMS-meter
2. Oversampling 8x (16x ved drive > 0.8), halfband polyphase, kryssfadet
3. Triode-preamp (WDF-inspirert)
4. Waveshaper B og C (av/på, drive, tanh/asym)
5. Termisk drift (0.01–0.5 Hz, ulikt frø per trinn, dybde 0–100 %)
6. Multibåndsmetning (LR4 @ 200 Hz / 2 kHz, per-bånd vekt)
6b. TONE: high-pass/low-pass etter metning (default transparent)
6c. Kompressor (RMS, terskel + ratio, default av)
7. Auto gain-comp (matcher kort RMS mot inngang, ~300 ms, valgfri; manuell makeup ellers)
8. Ceiling (alltid på, ender eksakt på ceiling, default -0.3 dBFS) + out trim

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
- [x] M3 — verifikasjonsskript: alle målkriterier PASS (RMS ±0.25 dB, ceiling eksakt,
      alias -85 dB, støygulv -300 dBFS, ingen klikk, kaskade 0.06 dB)
- [x] M4 — waveshaper-trinn B og C (tanh/asym, egen drive, per-trinn makeup)
- [x] M5 — termisk drift (0.01–0.5 Hz, ulikt frø per trinn)
- [x] M6 — multibåndsmetning (LR4 @ 200 Hz / 2 kHz)
- [x] M7 — seks starter-preseter: Clean Glass, Warm Edge, Cascade Bloom,
      Overphysical, Living Amp, Spectral Iron
- [x] M8 — ekstrem-modus: `driveBoost` (+24 dB ekstra på alle trinn), kurvene
      `hard`/`fold` i B/C, preseter Meltdown / Foldback / Iron Wall (9 totalt)
- [x] M9 — egen editor med teip-estetikk og levende visninger: scope (inn/ut),
      overføringskurver per trinn (reagerer på drive/boost/bias/kurve), nivåmålere,
      metnings-LEDs per trinn, ceiling-indikator, drift-strip og multibånd-visning
      (vekt + bånd-energi). 20 kontroller (rotasjonsknapper, toggle, kurvevalg) + preset-boks.
- [x] M10 — GUI organisert som signalkjede-pedalbrett: paneler IN → PREAMP → STAGE B →
      STAGE C → DRIFT → BANDS → OUT i signalflytens rekkefølge, fargekodet etter kurvene;
      kurvevalg er klikk-for-å-bla-knapper; større fonter; monitor-kolonne til venstre.
- [x] M11 — Engelsk GUI + hover-forklaringer i statuslinjen nederst; parameter-sjekk
      (kriterium 9: alle parametere målt til hørbar effekt); bias styrket (±6 V);
      mer kontrast i bånd-metning (1+8·vekt).
- [x] M12 — TONE-filter (low-cut 20 Hz-2 kHz / high-cut 1-20 kHz etter metning),
      COMP (RMS-kompressor, terskel/ratio, transparent ved default), drift mer
      reaktiv/ekstrem (0.01-5 Hz, full bias-sving; depth-fiks). 24 parametere totalt
      (over original maks-20 — etter brukerønske). Nye paneler TONE og COMP i GUI.
- [x] M13 — Full parameter-testmatrise (kriterium 9-12 i `cathode_verify`):
      9) alle 24 parametere målt individuelt — hver gir tydelig hørbar endring
      (min->maks > -45 dB relativt signal); 10) volum følger inngang over alle
      9 preseter x 3 inngangsnivåer (maks avvik 0.77 dB, grense ±1.5 dB);
      11) 20 tilfeldige kombinasjoner av alle 24 parametere samtidig — ingen NaN,
      ceiling overholdt, RMS innen ±1.01 dB; 12) 18 parametere endret samtidig
      midt i strømmen — ingen diskontinuitet. Alle 12 kriterier PASS.

## GUI

Editor åpnes i plugin-vinduet (Standalone/VST3/AU). Visningene oppdateres 30 ggr/s
from prosessorens atomiske meterverdier og scope-ringbuffer, og kurvene tegnes fra
samme DSP-matematikk som lydkjeden (`TriodeStage::plotTransfer`, `WaveshaperStage::plotShape`).

## Preseter

`Clean Glass`, `Warm Edge`, `Cascade Bloom`, `Overphysical`, `Living Amp`, `Spectral Iron`
— se `CathodeDriftAudioProcessor::applyPreset()`.
