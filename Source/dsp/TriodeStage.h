#pragma once

#include <juce_dsp/juce_dsp.h>

// WDF-inspirert triode-preamptrinn (selvstendig klassebibliotek).
//
// Fysisk modell (per kanal, per prøve, i "tube-volt"):
//   - Child-Langmuir plate-strøm:  Ip = K * (Vgk + Vpk/mu)^1.5, klippet ved 0.
//     Plate-last: Vpk = Vp - Rp*Ip, som gir den implisitte likningen
//     u + (Rp*K/mu) * u^1.5 = Vgk + Vp/mu  for  u = Vgk + Vpk/mu,
//     løst med Newton-iterasjon (f er monotont voksende, entydig rot).
//   - Gitterledning: når Vgk > 0 leder gitteret som diode (myk kne-clamp)
//     og lader koblingskondensatoren (grid-leak bias-skift, one-pole).
//   - Plattelast: Vout = Vp - Rp*Ip, likestrømsblokkert med
//     koblingskondensator (one-pole highpass).
//
// Grensesnittet (prepare/process/setDrive/setBias/estimateMakeup) er rent
// slik at klassen senere kan byttes til en chowdsp_wdf-implementering uten
// endringer i resten av kjeden.
class TriodeStage
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    // drive01: 0..1  ->  0..+36 dB inngangsgain
    // boost01: 0..1  ->  ekstra 0..+24 dB (ekstrem-modus, total opp til +60 dB)
    // bias01:  -1..1  ->  ±4 V gitterbias (overfysiske negative verdier tillates)
    void setDrive (float drive01);
    void setBoost (float boost01);
    void setBias (float bias01);
    void setBlend (float b);      // M15: wet/dry-mix, 1 = full wet

    // In-place behandling av et (oversamplet) blokk. Trinnet måler selv kort
    // RMS inn/ut, estimerer makeup-gain (one-pole glattet, clamp ±24 dB) og
    // påfører den — drive er dermed en ren fargeparameter.
    void process (juce::dsp::AudioBlock<float>& block);

    // Matcher outRms mot inRms; returnerer lineær gain clampet til ±24 dB.
    static float estimateMakeup (float inRms, float outRms);

    // Statisk overføringskurve (for GUI-plot): samme fysikk som processSample,
    // uten tilstand (grid-kondensator antatt utladet). Returnerer AC-utgang i FS.
    static float plotTransfer (float input, float drive01, float boost01, float bias01);

    float getMakeupDb() const    { return makeupDb; }
    float getSaturation() const  { return saturation; } // arbeidspunkt 0..1

    std::atomic<float> dbgLast { 0.0f }; // siste ut-prøve (debug)
    std::atomic<float> dbgU { 0.0f }, dbgVout { 0.0f }, dbgY { 0.0f }, dbgRaw { 0.0f };
    std::atomic<float> dbgDiff { 0.0f }, dbgHpA { 0.0f };

private:
    float processSample (float input, int channel);

    // Fysiske konstanter (12AX7-aktig): Vp=250 V, Rp=100k, mu=100,
    // K valgt slik at hvilepunkt ved Vgk=0 gir Ip=1 mA (Vpk≈119 V).
    static constexpr float Vp = 250.0f;
    static constexpr float Rp = 100000.0f;
    static constexpr float mu = 100.0f;
    static constexpr float K  = 0.001f;

    static constexpr float gridScale   = 10.0f;  // 0 dBFS ≈ 10 V gitterspenning
    static constexpr float biasScale   = 6.0f;   // bias01 -1..1 -> ±6 V
    static constexpr float gridClampV  = 0.8f;   // gitterdiode-kne
    static constexpr float outScale    = 1.0f / 25.0f;
    static constexpr float maxDriveDb  = 36.0f;
    static constexpr float maxBoostDb  = 24.0f;

    struct ChannelState
    {
        float drive01 = 0.0f;
        float boost01 = 0.0f;
        float biasVolts = 0.0f;
        float gridCap = 0.0f;   // koblingskondensator / grid-leak ladning
        float hpX = 0.0f;       // DC-blokk one-pole tilstand
        float hpY = 0.0f;
        bool  hpPrimed = false; // cold-start: prime hpX med første vout (unngår DC-smell)
    };

    double sampleRate = 44100.0;
    int maxBlockSize = 512;

    float blendTarget = 1.0f;
    float blend01 = 1.0f;
    float driveTarget01 = 0.0f;
    float boostTarget01 = 0.0f;
    float biasTarget01  = 0.0f;

    float smoothCoef  = 0.0f;   // 20 ms one-pole for drive/bias
    float sampleCoef  = 0.0f;   // 150 ms one-pole for makeup per prøve
    float chargeCoef  = 0.0f;   // ~1 ms lading av gitterkondensator
    float leakCoef    = 0.0f;   // ~50 ms lekking
    float hpA         = 0.0f;   // DC-blokk ~7 Hz

    float rmsIn  = 0.0f;        // glattet kort RMS før trinnet
    float rmsOut = 0.0f;        // glattet kort RMS etter ulinearitet (før makeup)
    int   warmupLeft = 0;        // etter reset: hold makeup på 0 dB til estimatorene er varme
    float makeupDb = 0.0f;      // glattet makeup, clamp ±24 dB
    float saturation = 0.0f;    // arbeidspunkt 0..1

    ChannelState channels[2];
};
