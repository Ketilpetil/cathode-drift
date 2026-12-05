#include "CompStage.h"

void CompStage::prepare (double newSampleRate, int /*maxBlockSize*/)
{
    sampleRate = newSampleRate;
    smoothCoef = 1.0f - std::exp (-1.0f / float (0.020 * sampleRate));
    gainCoef   = 1.0f - std::exp (-1.0f / float (0.050 * sampleRate));
    reset();
}

void CompStage::reset()
{
    threshDb = threshTargetDb;
    ratio = ratioTarget;
    powSm = 0.0f;
    gainTargetDb = 0.0f;
    gainDb = 0.0f;
}

void CompStage::updatePower (float blockPow, float blockDur)
{
    const float powCoef = 1.0f - std::exp (-blockDur / 0.300f); // ~300 ms integrasjon
    powSm += (juce::jmax (blockPow, 1.0e-12f) - powSm) * powCoef;

    threshDb += (threshTargetDb - threshDb) * smoothCoef;
    ratio    += (ratioTarget - ratio) * smoothCoef;

    const float levelDb = float (10.0 * std::log10 (double (powSm)));
    const float over = levelDb - threshDb;
    gainTargetDb = over > 0.0f ? -over * (1.0f - 1.0f / ratio) : 0.0f;
}

float CompStage::gainNext()
{
    gainDb += (gainTargetDb - gainDb) * gainCoef;
    return juce::Decibels::decibelsToGain (gainDb);
}
