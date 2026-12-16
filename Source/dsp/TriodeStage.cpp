#include "TriodeStage.h"

void TriodeStage::prepare (double newSampleRate, int newMaxBlockSize)
{
    sampleRate   = newSampleRate;
    maxBlockSize = juce::jmax (1, newMaxBlockSize);

    smoothCoef = 1.0f - std::exp (-1.0f / float (0.040 * sampleRate));
    sampleCoef = 1.0f - std::exp (-1.0f / float (0.040 * sampleRate)); // makeup per prøve, tau 150 ms
    chargeCoef = 1.0f - std::exp (-1.0f / float (0.001 * sampleRate));
    leakCoef   = 1.0f - std::exp (-1.0f / float (0.050 * sampleRate));
    hpA        = std::exp (-2.0f * float (M_PI) * 7.0f / float (sampleRate));

    reset();
}

void TriodeStage::reset()
{
    for (auto& ch : channels)
        ch = ChannelState();

    blend01 = 1.0f;
    rmsIn = rmsOut = 0.0f;
    makeupDb = 0.0f;
    saturation = 0.0f;
    warmupLeft = int (0.150 * sampleRate); // 150 ms: ikke jag makeup mot +24 dB ved cold start
}

void TriodeStage::setDrive (float drive01) { driveTarget01 = juce::jlimit (0.0f, 1.0f, drive01); }
void TriodeStage::setBoost (float boost01) { boostTarget01 = juce::jlimit (0.0f, 1.0f, boost01); }
void TriodeStage::setBias  (float bias01)  { biasTarget01  = juce::jlimit (-1.0f, 1.0f, bias01); }
void TriodeStage::setBlend (float b)       { blendTarget = juce::jlimit (0.0f, 1.0f, b); }

float TriodeStage::estimateMakeup (float inRms, float outRms)
{
    if (inRms < 1.0e-6f || outRms < 1.0e-6f)
        return 1.0f; // stillhet: ikke pump støy

    const float gain = inRms / outRms;
    return juce::jlimit (juce::Decibels::decibelsToGain (-24.0f),
                         juce::Decibels::decibelsToGain (24.0f), gain);
}

float TriodeStage::plotTransfer (float input, float drive01, float boost01, float bias01)
{
    const float driveGain = static_cast<float> (std::pow (10.0, double (maxDriveDb * juce::jlimit (0.0f, 1.0f, drive01) + maxBoostDb * juce::jlimit (0.0f, 1.0f, boost01)) / 20.0));

    auto plate = [&] (float raw) // raw = gitterspenning i volt
    {
        const float vgk = raw <= 0.0f ? raw : gridClampV * std::tanh (raw / gridClampV);
        const float c = Rp * K / mu;
        const float rhs = vgk + Vp / mu;
        float u = juce::jmax (0.0f, rhs);
        for (int it = 0; it < 6; ++it)
        {
            const float sq = std::sqrt (juce::jmax (0.0f, u));
            u = juce::jmax (0.0f, u - (u + c * u * sq - rhs) / (1.0f + 1.5f * c * sq));
        }
        const float ip = u > 0.0f ? K * u * std::sqrt (u) : 0.0f;
        return Vp - Rp * ip; // platespenning
    };

    const float vQuiescent = plate (bias01 * biasScale);
    return (plate (input * driveGain * gridScale + bias01 * biasScale) - vQuiescent) * outScale;
}

float TriodeStage::processSample (float input, int channel)
{
    auto& s = channels[size_t (channel)];

    s.drive01   += (driveTarget01 - s.drive01) * smoothCoef;
    s.boost01   += (boostTarget01 - s.boost01) * smoothCoef;
    s.biasVolts += (biasTarget01 * biasScale - s.biasVolts) * smoothCoef;

    const float driveGain = static_cast<float> (std::pow (10.0, double (maxDriveDb * s.drive01 + maxBoostDb * s.boost01) / 20.0));
    const float raw = input * driveGain * gridScale + s.biasVolts;

    // Gitterledning: myk asymmetrisk diode-kne for positiv gitterspenning
    const float vgk = raw <= 0.0f ? raw : gridClampV * std::tanh (raw / gridClampV);

    // Koblingskondensator lades ved gitterledning (grid-leak bias-skift)
    const float chargeTarget = vgk > 0.0f ? vgk : 0.0f;
    s.gridCap += (chargeTarget - s.gridCap) * (vgk > 0.0f ? chargeCoef : leakCoef);
    const float vgkEff = vgk - s.gridCap;

    // Child-Langmuir + plate-last, implisitt: u + c*u^1.5 = vgkEff + Vp/mu
    const float c = Rp * K / mu;
    const float rhs = vgkEff + Vp / mu;
    float u = juce::jmax (0.0f, rhs);
    for (int it = 0; it < 5; ++it)
    {
        const float sq = std::sqrt (juce::jmax (0.0f, u));
        const float f  = u + c * u * sq - rhs;
        const float fp = 1.0f + 1.5f * c * sq; // alltid > 0: entydig rot
        u = juce::jmax (0.0f, u - f / fp);
    }

    const float ip   = u > 0.0f ? K * u * std::sqrt (u) : 0.0f;
    const float vout = Vp - Rp * ip; // platespenning

    // Likestrømsblokk (koblingskondensator, one-pole highpass)
    // Cold start: hpX/hpY starter i 0, så første samples ville sluppet gjennom
    // hele plate-likestrømmen til HP-en konvergerer (7 Hz) = hørbar smell.
    // Prime därför hpX med første vout slik at kun vekselstrømmen går videre.
    if (! s.hpPrimed)
    {
        s.hpX = vout;
        s.hpY = 0.0f;
        s.hpPrimed = true;
    }
    const float diff = vout - s.hpX;
    const float y = hpA * (s.hpY + diff);
    s.hpX = vout;
    s.hpY = y;

    if (channel == 0)
    {
        dbgU.store (u); dbgVout.store (vout); dbgY.store (y); dbgRaw.store (raw);
        dbgDiff.store (diff); dbgHpA.store (hpA);
    }

    return y * outScale;
}

void TriodeStage::process (juce::dsp::AudioBlock<float>& block)
{
    const int numChannels = static_cast<int> (block.getNumChannels());
    const int numSamples  = static_cast<int> (block.getNumSamples());
    if (numChannels == 0 || numSamples == 0)
        return;

    const int chs = juce::jmin (numChannels, 2);

    double sumIn = 0.0, sumOut = 0.0;
    int clipped = 0;

    for (int ch = 0; ch < chs; ++ch)
    {
        auto* data = block.getChannelPointer (size_t (ch));
        for (int i = 0; i < numSamples; ++i)
        {
            const float in = data[i];
            blend01 += (blendTarget - blend01) * smoothCoef; // M15: wet/dry per prøve
            const float wet = processSample (in, ch);
            const float y = in + blend01 * (wet - in);        // mål etter blend
            data[i] = y;
            sumIn  += double (in) * double (in);
            sumOut += double (y) * double (y);
            if (std::abs (y) > 0.95f)
                ++clipped;
        }
    }

    // Kort RMS inn/ut (etter ulinearitet, før makeup) med one-pole glatting
    const double blockDur = double (numSamples) / sampleRate;
    const float rmsCoef   = 1.0f - std::exp (float (-blockDur / 0.030));
    const float satCoef   = 1.0f - std::exp (float (-blockDur / 0.200));

    const float blockRmsIn  = static_cast<float> (std::sqrt (sumIn  / double (numSamples * chs)));
    const float blockRmsOut = static_cast<float> (std::sqrt (sumOut / double (numSamples * chs)));

    // Makeup estimeres fra forrige glattede verdier (ikke in-block feedback),
    // deretter glattes RMS videre og makeup target settes for dette blokket.
    float mk = estimateMakeup (rmsIn, rmsOut);
    float makeupTargetDb = juce::jlimit (-24.0f, 24.0f, juce::Decibels::gainToDecibels (mk));
    if (warmupLeft > 0)
    {
        warmupLeft -= numSamples;
        makeupTargetDb = 0.0f;          // oppvarming: unity gain, ingen smell
        makeupDb = 0.0f;
        mk = 1.0f;
    }
    else if (blockRmsIn < 1.0e-7f)
    {
        makeupTargetDb = 0.0f;            // stillhet: ikke boost hale
        mk = 1.0f;
    }
    else if (rmsOut < 1.0e-7f && blockRmsIn > 1.0e-7f)
    {
        // cold-start: snap estimatorene og makeup — ellers jager makeup mot
        // +24 dB i første sekund etter stillhet (hørbar oppstarts-smell)
        rmsIn  = blockRmsIn;
        rmsOut = blockRmsOut;
        makeupDb = makeupTargetDb = juce::jlimit (-24.0f, 24.0f,
            juce::Decibels::gainToDecibels (estimateMakeup (blockRmsIn, blockRmsOut)));
    }
    else
    {
        rmsIn  += (blockRmsIn  - rmsIn)  * rmsCoef;
        rmsOut += (blockRmsOut - rmsOut) * rmsCoef;
    }

    const float clipFrac = float (clipped) / float (numSamples * chs);
    saturation += (clipFrac - saturation) * satCoef;

    // Påfør makeup per prøve med one-pole mot blokkens target (klikkfri)
    for (int ch = 0; ch < chs; ++ch)
    {
        auto* data = block.getChannelPointer (size_t (ch));
        for (int i = 0; i < numSamples; ++i)
        {
            makeupDb += (makeupTargetDb - makeupDb) * sampleCoef;
            data[i] *= juce::Decibels::decibelsToGain (makeupDb);
        }
    }

    dbgLast.store (block.getChannelPointer (0)[size_t (numSamples - 1)]);
}
