#pragma once

#include <juce_dsp/juce_dsp.h>
#include "TriodeStage.h" // for estimateMakeup

// Analytisk waveshaper-trinn (B og C). Samme gain-arkitektur som TriodeStage:
// trinnet måler kort RMS inn/ut, estimerer makeup (one-pole per prøve, clamp ±24 dB)
// slik at drive er en ren fargeparameter.
//
// Kurver: 0 = tanh, 1 = asymmetrisk (ulik forsterkning for positiv/negativ halvperiode).
// På/av går via en glattet bypass-mix (one-pole) slik at aktivering ikke klikker.
class WaveshaperStage
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    void setEnabled (bool on);      // glattes internt per prøve
    void setDrive (float drive01);  // 0..1 -> 0..+24 dB inngangsgain
    void setBoost (float boost01);  // 0..1 -> ekstra 0..+24 dB (ekstrem-modus)
    void setCurve (int curveIndex); // 0 = tanh, 1 = asym, 2 = hard, 3 = fold, 4 = rect, 5 = diode
    void setBlend (float b);        // M15: wet/dry-mix, 1 = full wet

    void process (juce::dsp::AudioBlock<float>& block); // in-place

    float getMakeupDb() const   { return makeupDb; }
    float getSaturation() const { return saturation; }

    // Statisk kurve for GUI-plot (samme som shape() med eksplisitte parametere)
    static float plotShape (float x, float drive01, float boost01, int curve);

private:
    float shape (float x) const;

    static constexpr float maxDriveDb = 24.0f;
    static constexpr float maxBoostDb = 24.0f;

    double sampleRate = 44100.0;

    float driveTarget01 = 0.0f;
    float boostTarget01 = 0.0f;
    float drive01 = 0.0f;
    float boost01 = 0.0f;
    int curve = 0;

    float enableTarget = 0.0f;
    float enableMix = 0.0f;
    float blendTarget = 1.0f;
    float blend01 = 1.0f;

    float smoothCoef  = 0.0f;  // 20 ms for drive
    float mixCoef     = 0.0f;  // 20 ms for bypass-mix
    float sampleCoef  = 0.0f;  // 40 ms for makeup per prøve

    float rmsIn = 0.0f, rmsOut = 0.0f;
    float makeupDb = 0.0f;
    int   warmupLeft = 0;        // etter reset: hold makeup på 0 dB (cold start)
    float saturation = 0.0f;
};
