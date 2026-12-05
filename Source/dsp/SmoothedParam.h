#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

// One-pole glattet parameter (krav: alle parametere glattes 10-50 ms).
struct SmoothedParam
{
    void prepare (double sampleRate, float rampSeconds = 0.020f)
    {
        value.reset (sampleRate, rampSeconds);
    }

    void setTarget (float target) { value.setCurrentAndTargetValue (target); }
    float getNext()                { return value.getNextValue(); }
    float getCurrent() const       { return value.getCurrentValue(); }

    juce::LinearSmoothedValue<float> value { 0.0f };
};
