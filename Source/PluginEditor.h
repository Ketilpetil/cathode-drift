#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

class StagePanel;

// Egen editor (M9/M10): signalkjede organisert som pedalbrett — hver modul
// (IN, PREAMP, TRINN B, TRINN C, DRIFT, MULTIBAND, OUT) i eget panel i
// signalflytens rekkefølge; venstre kolonne er monitor (scope, kurver,
// målere, LEDs, drift, bånd).
class CathodeDriftEditor final : public juce::AudioProcessorEditor,
                                private juce::Timer
{
public:
    explicit CathodeDriftEditor (CathodeDriftAudioProcessor&);
    ~CathodeDriftEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void timerCallback() override;

    void setStatus (const juce::String&); // hover-forklaring nederst i vinduet

private:
    CathodeDriftAudioProcessor& proc;
    juce::Label statusLabel;
    std::unique_ptr<juce::MouseListener> hoverListener;
    void watch (juce::Component& c, const juce::String& tip);

    void addKnob   (StagePanel&, const char* paramId, const juce::String& label, const juce::String& tip);
    void addToggle (StagePanel&, const char* paramId, const juce::String& label, const juce::String& tip);
    void addCycle  (StagePanel&, const char* paramId, const juce::String& label, const juce::String& tip);

    juce::ComboBox presetBox;
    juce::Label titleLabel;
    std::unique_ptr<juce::LookAndFeel> laf;

    std::vector<std::unique_ptr<StagePanel>> panels;
    std::vector<std::unique_ptr<juce::Slider>> sliders;
    std::vector<std::unique_ptr<juce::ToggleButton>> toggles;
    std::vector<std::unique_ptr<juce::TextButton>> cycles; // klikk-for-å-bla kurveknapper
    std::vector<std::unique_ptr<juce::Label>> labels;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> sliderAttachments;
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>> buttonAttachments;

    std::unique_ptr<juce::Component> monitorPanel;
    std::unique_ptr<juce::Component> scopeView;
    std::unique_ptr<juce::Component> curveView;
    std::unique_ptr<juce::Component> meterView;
    std::unique_ptr<juce::Component> ledView;
    std::unique_ptr<juce::Component> driftView;
    std::unique_ptr<juce::Component> bandView;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CathodeDriftEditor)
};
