#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"

// Cathode Drift — hybrid røreffekt (VST3/AU/Standalone).
// M1: skall med alle parametere registrert. DSP-kjeden bygges i milepæler.
class CathodeDriftAudioProcessor final : public juce::AudioProcessor
{
public:
    CathodeDriftAudioProcessor();
    ~CathodeDriftAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlock (juce::AudioBuffer<double>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;
    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Metering til GUI som atomiske verdier (fylles fra M2 og utover).
    std::atomic<float> inputRmsDb   { -120.0f };
    std::atomic<float> outputCeilingHit { 0.0f };   // 1.0 når ceiling-klammmer er aktiv
    std::atomic<float> stageSaturation[3] { 0.0f, 0.0f, 0.0f }; // arbeidspunkt per trinn 0..1

private:
    template <typename FloatType>
    void processBlockTyped (juce::AudioBuffer<FloatType>& buffer, juce::MidiBuffer& midiMessages);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CathodeDriftAudioProcessor)
};
