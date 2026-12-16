#include "WaveshaperStage.h"

void WaveshaperStage::prepare (double newSampleRate, int /*maxBlockSize*/)
{
    sampleRate = newSampleRate;
    smoothCoef = 1.0f - std::exp (-1.0f / float (0.020 * sampleRate));
    mixCoef    = 1.0f - std::exp (-1.0f / float (0.020 * sampleRate));
    sampleCoef = 1.0f - std::exp (-1.0f / float (0.040 * sampleRate));
    reset();
}

void WaveshaperStage::reset()
{
    drive01 = 0.0f;
    boost01 = 0.0f;
    enableMix = 0.0f;
    blend01 = 1.0f;
    rmsIn = rmsOut = 0.0f;
    makeupDb = 0.0f;
    saturation = 0.0f;
    warmupLeft = int (0.150 * sampleRate); // 150 ms: hold makeup på 0 dB ved cold start
}

void WaveshaperStage::setEnabled (bool on) { enableTarget = on ? 1.0f : 0.0f; }
void WaveshaperStage::setDrive (float d)   { driveTarget01 = juce::jlimit (0.0f, 1.0f, d); }
void WaveshaperStage::setBoost (float b)   { boostTarget01 = juce::jlimit (0.0f, 1.0f, b); }
void WaveshaperStage::setCurve (int c)     { curve = juce::jlimit (0, 5, c); }
void WaveshaperStage::setBlend (float b)   { blendTarget = juce::jlimit (0.0f, 1.0f, b); }

float WaveshaperStage::plotShape (float x, float drive01, float boost01, int curve)
{
    const float gain = static_cast<float> (std::pow (10.0, double (maxDriveDb * juce::jlimit (0.0f, 1.0f, drive01) + maxBoostDb * juce::jlimit (0.0f, 1.0f, boost01)) / 20.0));
    const float g = gain * x;

    switch (juce::jlimit (0, 5, curve))
    {
        case 0:  return std::tanh (g);
        case 1:  // asymmetrisk: ulik kne for positiv/negativ halvperiode (kontinuerlig i 0)
            return g >= 0.0f ? std::tanh (1.25f * g) : std::tanh (0.75f * g);
        case 2:  // hard-klipp (ekstremt)
            return juce::jlimit (-1.0f, 1.0f, g);
        case 3:  // foldback: bretter kurven tilbake, begrenset til ±1 (ekstremt)
            return float ((2.0 / M_PI) * std::asin (std::sin (double (g))));
        case 4:  // rect: likeretter-aktig — positiv halvperiode går nesten fri, negativ dempes hardt (M15)
            return g >= 0.0f ? std::tanh (1.4f * g) : 0.3f * std::tanh (3.0f * g);
        case 5:  // diode: myk kne over terskel, klassisk diode-klipp (M15)
        {
            const float a = std::abs (g);
            if (a <= 0.6f) return g;
            const float y = 0.6f + 0.4f * std::tanh ((a - 0.6f) / 0.4f);
            return g < 0.0f ? -y : y;
        }
        default: return std::tanh (g);
    }
}

float WaveshaperStage::shape (float x) const
{
    return plotShape (x, drive01, boost01, curve);
}

void WaveshaperStage::process (juce::dsp::AudioBlock<float>& block)
{
    const int numChannels = static_cast<int> (block.getNumChannels());
    const int numSamples  = static_cast<int> (block.getNumSamples());
    if (numChannels == 0 || numSamples == 0)
        return;

    const int chs = juce::jmin (numChannels, 2);
    const double blockDur = double (numSamples) / sampleRate;
    const float rmsCoef = 1.0f - std::exp (float (-blockDur / 0.030));
    const float satCoef = 1.0f - std::exp (float (-blockDur / 0.200));

    double sumIn = 0.0, sumOut = 0.0;
    int clipped = 0;

    for (int ch = 0; ch < chs; ++ch)
    {
        auto* data = block.getChannelPointer (size_t (ch));
        for (int i = 0; i < numSamples; ++i)
        {
            const float dry = data[i];
            drive01 += (driveTarget01 - drive01) * smoothCoef;
            boost01 += (boostTarget01 - boost01) * smoothCoef;
            enableMix += (enableTarget - enableMix) * mixCoef;
            blend01  += (blendTarget - blend01) * mixCoef;   // M15: wet/dry per prøve

            const float wet = shape (dry);
            const float y = dry + enableMix * blend01 * (wet - dry); // blend etter bypass-mix
            data[i] = y;

            sumIn  += double (dry) * double (dry);
            sumOut += double (y) * double (y); // mål faktisk ut (etter blend) før makeup
            if (std::abs (wet) > 0.95f)
                ++clipped;
        }
    }

    const float blockRmsIn  = float (std::sqrt (sumIn  / double (numSamples * chs)));
    const float blockRmsOut = float (std::sqrt (sumOut / double (numSamples * chs)));

    float mk = TriodeStage::estimateMakeup (rmsIn, rmsOut);
    float makeupTargetDb = juce::jlimit (-24.0f, 24.0f, juce::Decibels::gainToDecibels (mk));
    if (warmupLeft > 0)
    {
        warmupLeft -= numSamples;
        makeupTargetDb = 0.0f;   // oppvarming: unity gain, ingen smell
        makeupDb = 0.0f;
        mk = 1.0f;
    }
    else if (blockRmsIn < 1.0e-7f)
    {
        makeupTargetDb = 0.0f;   // stillhet: ikke boost hale
        mk = 1.0f;
    }
    else if (rmsOut < 1.0e-7f && blockRmsIn > 1.0e-7f)
    {
        // cold-start: snap estimatorene og makeup (unngår oppstarts-smell)
        rmsIn  = blockRmsIn;
        rmsOut = blockRmsOut;
        makeupDb = makeupTargetDb = juce::jlimit (-24.0f, 24.0f,
            juce::Decibels::gainToDecibels (TriodeStage::estimateMakeup (blockRmsIn, blockRmsOut)));
    }
    else
    {
        rmsIn  += (blockRmsIn  - rmsIn)  * rmsCoef;
        rmsOut += (blockRmsOut - rmsOut) * rmsCoef;
    }

    const float clipFrac = float (clipped) / float (numSamples * chs);
    saturation += (clipFrac - saturation) * satCoef;

    // makeup per prøve (bare når aktiv — ellers blir ikke drive en ren fargeparameter)
    for (int ch = 0; ch < chs; ++ch)
    {
        auto* data = block.getChannelPointer (size_t (ch));
        for (int i = 0; i < numSamples; ++i)
        {
            makeupDb += (makeupTargetDb - makeupDb) * sampleCoef;
            data[i] *= juce::Decibels::decibelsToGain (makeupDb) * enableMix
                     + (1.0f - enableMix); // ved bypass: makeup skal ikke påvirke
        }
    }
}
