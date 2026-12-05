#include "ToneStage.h"

void ToneStage::prepare (double newSampleRate, int /*maxBlockSize*/)
{
    sampleRate = newSampleRate;
    smoothCoef = 1.0f - std::exp (-1.0f / float (0.020 * sampleRate));
    reset();
}

void ToneStage::reset()
{
    for (auto& ch : channels)
        ch = ChannelState();
    lowHz = lowTargetHz;
    highHz = highTargetHz;
}

void ToneStage::setLowCutHz (float hz)  { lowTargetHz  = juce::jlimit (20.0f, 2000.0f, hz); }
void ToneStage::setHighCutHz (float hz) { highTargetHz = juce::jlimit (1000.0f, 20000.0f, hz); }

float ToneStage::processSample (float x, int channel)
{
    auto& s = channels[size_t (channel)];

    lowHz  += (lowTargetHz  - lowHz)  * smoothCoef;
    highHz += (highTargetHz - highHz) * smoothCoef;

    // high-pass (low cut): y = a*(y + x - x1), a = exp(-2*pi*fc/fs)
    const float hpA = std::exp (-2.0f * float (M_PI) * lowHz / float (sampleRate));
    const float hp = hpA * (s.hpY + x - s.hpX);
    s.hpX = x;
    s.hpY = hp;

    // low-pass (high cut): y += a*(x - y), a = 1 - exp(-2*pi*fc/fs)
    const float lpA = 1.0f - std::exp (-2.0f * float (M_PI) * highHz / float (sampleRate));
    s.lpY += lpA * (hp - s.lpY);

    return s.lpY;
}
