#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Egen editor (M9): teip-estetikk med levende visninger —
// scope (inn/ut), overføringskurver per trinn, nivåmålere, metnings-LEDs,
// ceiling-indikator, drift-strip og multibånd-visning. Alt reagerer på
// parameterendringer og på lyden via atomiske meter-verdier fra prosessoren.
class CathodeDriftEditor final : public juce::AudioProcessorEditor,
                                private juce::Timer
{
public:
    explicit CathodeDriftEditor (CathodeDriftAudioProcessor&);
    ~CathodeDriftEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

private:
    CathodeDriftAudioProcessor& proc;

    void addKnob (const char* paramId, const juce::String& label);
    void addToggle (const char* paramId, const juce::String& label);
    void addChoice (const char* paramId, const juce::String& label);

    std::vector<std::pair<juce::Component*, juce::Label*>> controlCells; // i rekkefølge
    std::vector<std::unique_ptr<juce::Slider>> sliders;
    std::vector<std::unique_ptr<juce::ToggleButton>> toggles;
    std::vector<std::unique_ptr<juce::ComboBox>> combos;
    std::vector<std::unique_ptr<juce::Label>> labels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>> comboAttachments;

    juce::ComboBox presetBox;
    juce::Label titleLabel;

    std::unique_ptr<juce::Component> scopeView;
    std::unique_ptr<juce::Component> curveView;
    std::unique_ptr<juce::Component> meterView;
    std::unique_ptr<juce::Component> ledView;
    std::unique_ptr<juce::Component> driftView;
    std::unique_ptr<juce::Component> bandView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CathodeDriftEditor)
};
