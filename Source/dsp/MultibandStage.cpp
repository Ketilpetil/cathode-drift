#include "MultibandStage.h"

void MultibandStage::prepare (double newSampleRate, int maxBlockSize)
{
    sampleRate = newSampleRate;

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = newSampleRate;
    spec.maximumBlockSize = juce::uint32 (juce::jmax (1, maxBlockSize));
    spec.numChannels = 2;

    lp200.setType (juce::dsp::LinkwitzRileyFilter<float>::Type::lowpass);
    hp200.setType (juce::dsp::LinkwitzRileyFilter<float>::Type::highpass);
    lp2k.setType  (juce::dsp::LinkwitzRileyFilter<float>::Type::lowpass);
    hp2k.setType  (juce::dsp::LinkwitzRileyFilter<float>::Type::highpass);

    lp200.setCutoffFrequency (crossoverLowHz);
    hp200.setCutoffFrequency (crossoverLowHz);
    lp2k.setCutoffFrequency (crossoverHighHz);
    hp2k.setCutoffFrequency (crossoverHighHz);

    for (auto* f : { &lp200, &hp200, &lp2k, &hp2k })
    {
        f->prepare (spec);
        f->reset();
    }

    mixCoef    = 1.0f - std::exp (-1.0f / float (0.020 * newSampleRate));
    weightCoef = 1.0f - std::exp (-1.0f / float (0.020 * newSampleRate));
}

void MultibandStage::reset()
{
    for (auto* f : { &lp200, &hp200, &lp2k, &hp2k })
        f->reset();
    enableMix = 0.0f;
    wLow = wMid = wHigh = 0.0f;
}

void MultibandStage::setEnabled (bool on) { enableTarget = on ? 1.0f : 0.0f; }

void MultibandStage::setBandWeights (float low, float mid, float high)
{
    wLowT  = juce::jlimit (0.0f, 1.0f, low);
    wMidT  = juce::jlimit (0.0f, 1.0f, mid);
    wHighT = juce::jlimit (0.0f, 1.0f, high);
}

void MultibandStage::updateMix()
{
    enableMix += (enableTarget - enableMix) * mixCoef;
    wLow  += (wLowT  - wLow)  * weightCoef;
    wMid  += (wMidT  - wMid)  * weightCoef;
    wHigh += (wHighT - wHigh) * weightCoef;
}

float MultibandStage::processSample (float x, int channel)
{

    // 3-bånds split: low = LP200(x), mid = LP2k(HP200(x)), high = HP2k(HP200(x))
    const float low  = lp200.processSample (channel, x);
    const float rest = hp200.processSample (channel, x);
    const float mid  = lp2k.processSample (channel, rest);
    const float high = hp2k.processSample (channel, rest);

    // LR4 summerer flatt (allpass) før metning; per-bånd tanh holder småsignal-gain 1
    const float y = saturate (low, wLow) + saturate (mid, wMid) + saturate (high, wHigh);

    sumL += double (low) * double (low);
    sumM += double (mid) * double (mid);
    sumH += double (high) * double (high);

    return x + enableMix * (y - x);
}

void MultibandStage::updateBandMeters (int numCalls, double sr)
{
    if (numCalls <= 0)
        return;
    const double dur = double (numCalls) / (2.0 * sr); // sekunder med lyd (2 kanaler)
    const float coef = 1.0f - std::exp (float (-dur / 0.100));
    const float vals[3] = { float (sumL), float (sumM), float (sumH) };
    for (int i = 0; i < 3; ++i)
    {
        const float avgPow = vals[i] / float (numCalls);
        const float db = float (10.0 * std::log10 (double (juce::jmax (avgPow, 1.0e-12f))));
        bandDb[i].store (juce::jmax (-120.0f, bandDb[i].load() + (db - bandDb[i].load()) * coef));
    }
    sumL = sumM = sumH = 0.0;
}
