#pragma once

#include <juce_core/juce_core.h>

// Termisk drift (M5): saktevandrende bias-modulering per aktivt trinn.
// Sinus-LFO per trinn med ulikt frø (fase) per trinn, 0.01-0.5 Hz,
// dybde 0-100 %. Oppdateres ved base-sampleRate; trinnene glatter videre selv.
class DriftModulator
{
public:
    void prepare (double sampleRate, uint32_t seed)
    {
        sr = sampleRate;
        phase = double (juce::Random (seed).nextFloat()) * 2.0 * M_PI;
    }

    void setRate (float hz)  { rateHz = juce::jlimit (0.01f, 5.0f, hz); }
    void setDepth (float d)  { depth = juce::jlimit (0.0f, 1.0f, d); }

    // neste LFO-verdi i [-1, 1]
    float next()
    {
        const float v = float (std::sin (phase)) * depth;
        phase += 2.0 * M_PI * double (rateHz) / sr;
        if (phase > 2.0 * M_PI)
            phase -= 2.0 * M_PI;
        return v;
    }

    float value() const { return float (std::sin (phase)) * depth; }

private:
    double sr = 44100.0;
    double phase = 0.0;
    float rateHz = 0.05f;
    float depth = 0.0f;
};
