#pragma once

#include <juce_dsp/juce_dsp.h>

// TONE (M12): ett-pols high-pass (low cut) + ett-pols low-pass (high cut)
// per kanal, etter metning og før auto-comp. Kne-frekvenser glattes per prøve.
// Default (20 Hz / 20 kHz) er transparent.
class ToneStage
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void setLowCutHz (float hz);   // high-pass kne
    void setHighCutHz (float hz);  // low-pass kne

    float processSample (float x, int channel);

private:
    struct ChannelState
    {
        float hpX = 0.0f, hpY = 0.0f;
        float lpY = 0.0f;
        float hpA = 0.999f, lpA = 0.0f;
    };

    double sampleRate = 44100.0;
    float lowTargetHz = 20.0f, highTargetHz = 20000.0f;
    float lowHz = 20.0f, highHz = 20000.0f;
    float smoothCoef = 0.0f; // 20 ms glatting av kne-frekvenser
    ChannelState channels[2];
};
