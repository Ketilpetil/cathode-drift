#pragma once

#include <juce_dsp/juce_dsp.h>

// Multibåndsmetning (M6): 3 bånd med Linkwitz-Riley 4.ordens kryssfiltre
// (24 dB/oct, sum = flat allpass) ved 200 Hz og 2 kHz. Per bånd en vekt 0..1
// som styrer metningsgrad (tanh med liten-signal-gain 1, slik at bånd-summen
// ikke endrer nivå). På/av via glattet mix. Prosesseres ved base-rate.
class MultibandStage
{
public:
    static constexpr float crossoverLowHz  = 200.0f;
    static constexpr float crossoverHighHz = 2000.0f;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void setEnabled (bool on);
    void setBandWeights (float low, float mid, float high); // målverdier, glattes per prøve

    void updateMix();                          // kall én gang per prøve
    float processSample (float x, int channel); // ren båndprosessering

    void updateBandMeters (int numCalls, double sampleRate); // per blokk: bånd-energi i dB
    std::atomic<float> bandDb[3] { -120.0f, -120.0f, -120.0f }; // GUI-meter per bånd

private:
    static float saturate (float x, float weight)
    {
        const float g = 1.0f + 6.0f * weight;
        return std::tanh (g * x) / std::tanh (g); // liten-signal-gain = 1
    }

    juce::dsp::LinkwitzRileyFilter<float> lp200 { }, hp200 { }, lp2k { }, hp2k { };

    float wLowT = 0.0f, wMidT = 0.0f, wHighT = 0.0f;
    float wLow = 0.0f, wMid = 0.0f, wHigh = 0.0f;

    float enableTarget = 0.0f;
    float enableMix = 0.0f;
    float mixCoef = 0.0f;
    float weightCoef = 0.0f;
    double sampleRate = 44100.0;

    double sumL = 0.0, sumM = 0.0, sumH = 0.0;
};
