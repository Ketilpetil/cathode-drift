#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

// Alle parameter-ID-er og bygging av APVTS-layout for Cathode Drift.
// Maks 20 parametere totalt (19 stk her).
namespace CathodeDriftParams
{
    inline constexpr const char* inputTrim     = "inputTrim";
    inline constexpr const char* drive         = "drive";
    inline constexpr const char* driveBoost    = "driveBoost";
    inline constexpr const char* bias          = "bias";
    inline constexpr const char* trinnB        = "trinnB";
    inline constexpr const char* trinnBDrive   = "trinnBDrive";
    inline constexpr const char* trinnBCurve   = "trinnBCurve";
    inline constexpr const char* trinnC        = "trinnC";
    inline constexpr const char* trinnCDrive   = "trinnCDrive";
    inline constexpr const char* trinnCCurve   = "trinnCCurve";
    inline constexpr const char* driftDepth    = "driftDepth";
    inline constexpr const char* driftRate     = "driftRate";
    inline constexpr const char* multiband     = "multiband";
    inline constexpr const char* bandLow       = "bandLow";
    inline constexpr const char* bandMid       = "bandMid";
    inline constexpr const char* bandHigh      = "bandHigh";
    inline constexpr const char* autoComp      = "autoComp";
    inline constexpr const char* makeupManual  = "makeupManual";
    inline constexpr const char* outTrim       = "outTrim";
    inline constexpr const char* ceiling       = "ceiling";
    inline constexpr const char* toneLow       = "toneLow";   // high-pass kne, Hz
    inline constexpr const char* toneHigh      = "toneHigh";  // low-pass kne, Hz
    inline constexpr const char* compThresh    = "compThresh"; // kompressor terskel dBFS
    inline constexpr const char* compRatio     = "compRatio";  // kompressor ratio
    inline constexpr const char* blendPre      = "blendPre";   // M15: wet/dry-mix preamp (1 = full wet)
    inline constexpr const char* blendB        = "blendB";     // M15: wet/dry-mix trinn B
    inline constexpr const char* blendC        = "blendC";     // M15: wet/dry-mix trinn C

    // 0=tanh, 1=asym, 2=hard-klipp, 3=foldback, 4=rectifier, 5=diode (M15: flere kurver)
    inline juce::StringArray curveNames() { return { "tanh", "asym", "hard", "fold", "rect", "diode" }; }

    inline juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        auto dbRange = [](float lo, float hi)
        {
            return juce::NormalisableRange<float> (lo, hi, 0.1f);
        };

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { inputTrim, 1 }, "Input Trim",
            dbRange (-24.0f, 24.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { drive, 1 }, "Drive",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.3f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { driveBoost, 1 }, "Drive Boost",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("ekstrem")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { bias, 1 }, "Bias",
            juce::NormalisableRange<float> (-1.0f, 1.0f, 0.001f), 0.0f));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { trinnB, 1 }, "Stage B", false));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { trinnBDrive, 1 }, "Stage B Drive",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { trinnBCurve, 1 }, "Stage B Curve", curveNames(), 0));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { trinnC, 1 }, "Stage C", false));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { trinnCDrive, 1 }, "Stage C Drive",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { trinnCCurve, 1 }, "Stage C Curve", curveNames(), 0));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { driftDepth, 1 }, "Drift Depth",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("%")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { driftRate, 1 }, "Drift Rate",
            juce::NormalisableRange<float> (0.01f, 5.0f, 0.0001f), 0.05f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { compThresh, 1 }, "Comp Threshold",
            dbRange (-60.0f, -6.0f), -60.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dBFS")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { compRatio, 1 }, "Comp Ratio",
            juce::NormalisableRange<float> (1.0f, 20.0f, 0.01f), 1.0f));

        // M15: blend (wet/dry) per metningstrinn — 1.0 = full effekt, 0.0 = tørt signal
        for (auto [id, name] : std::initializer_list<std::pair<const char*, const char*>> {
                { blendPre, "Preamp Blend" }, { blendB, "Stage B Blend" }, { blendC, "Stage C Blend" } })
            layout.add (std::make_unique<juce::AudioParameterFloat> (
                juce::ParameterID { id, 1 }, name,
                juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 1.0f,
                juce::AudioParameterFloatAttributes().withLabel ("mix")));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { multiband, 1 }, "Multiband", false));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { bandLow, 1 }, "Band Low",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { bandMid, 1 }, "Band Mid",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { bandHigh, 1 }, "Band High",
            juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f));

        layout.add (std::make_unique<juce::AudioParameterBool> (
            juce::ParameterID { autoComp, 1 }, "Auto Comp", true));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { makeupManual, 1 }, "Manual Makeup",
            dbRange (-24.0f, 24.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { outTrim, 1 }, "Out Trim",
            dbRange (-24.0f, 12.0f), 0.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { ceiling, 1 }, "Ceiling",
            dbRange (-12.0f, 0.0f), -0.3f,
            juce::AudioParameterFloatAttributes().withLabel ("dBFS")));

        // TONE (M12): logaritmiske frekvensområder, default = av
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { toneLow, 1 }, "Tone Low Cut",
            juce::NormalisableRange<float> (20.0f, 2000.0f, 1.0f, 0.35f), 20.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz")));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { toneHigh, 1 }, "Tone High Cut",
            juce::NormalisableRange<float> (1000.0f, 20000.0f, 10.0f, 0.45f), 20000.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz")));

        return layout;
    }
}
