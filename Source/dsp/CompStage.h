#pragma once

#include <juce_dsp/juce_dsp.h>

// COMP (M12): sakte RMS-kompressor (etter tone, før auto-comp/ceiling).
// Threshold -60..-6 dBFS (default -60 = aldri aktiv), ratio 1..20 (default 1 = transparent).
// Blokk-effekt glattes 300 ms, gain per prøve (klikkfri).
class CompStage
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void setThresholdDb (float t) { threshTargetDb = juce::jlimit (-60.0f, -6.0f, t); }
    void setRatio (float r)        { ratioTarget = juce::jlimit (1.0f, 20.0f, r); }

    void updatePower (float blockPow, float blockDur); // kall én gang per blokk
    float gainNext();                                  // kall per prøve

private:
    double sampleRate = 44100.0;
    float threshTargetDb = -60.0f, ratioTarget = 1.0f;
    float threshDb = -60.0f, ratio = 1.0f;
    float powSm = 0.0f;
    float gainTargetDb = 0.0f;
    float gainDb = 0.0f;
    float smoothCoef = 0.0f; // 20 ms på terskel/ratio
    float gainCoef = 0.0f;   // 50 ms på gain per prøve
};
