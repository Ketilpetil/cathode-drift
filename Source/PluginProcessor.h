#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"
#include "dsp/SmoothedParam.h"
#include "dsp/TriodeStage.h"
#include "dsp/WaveshaperStage.h"
#include "dsp/DriftModulator.h"
#include "dsp/MultibandStage.h"
#include "dsp/ToneStage.h"
#include "dsp/CompStage.h"

// Cathode Drift — hybrid røreffekt (VST3/AU/Standalone).
//
// Signalkjede (fast rekkefølge):
//   1 input trim -> 2 oversampling (8x, 16x ved drive>0.8) -> 3 triode-preamp
//   -> 4 waveshaper B/C (M4) -> 5 drift (M5) -> 6 multiband (M6)
//   -> 7 auto gain-comp -> 8 ceiling + out trim
class CathodeDriftAudioProcessor final : public juce::AudioProcessor
{
public:
    CathodeDriftAudioProcessor();
    ~CathodeDriftAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void reset() override;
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

    void applyPreset (int index);

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Metering til GUI som atomiske verdier.
    std::atomic<float> inputRmsDb        { -120.0f };
    std::atomic<float> outputRmsDb       { -120.0f };
    std::atomic<float> outputCeilingHit  { 0.0f };                 // 1.0 når ceiling klämmer
    std::atomic<float> stageSaturation[3] { 0.0f, 0.0f, 0.0f };     // arbeidspunkt per trinn 0..1
    std::atomic<float> driftValue        { 0.0f };                 // nåværende drift-LFO-verdi
    std::atomic<float> bandDb[3]         { -120.0f, -120.0f, -120.0f }; // bånd-energi (multiband)

    // Scope: ringbuffer med (inn, ut) per prøve, mono (venstre kanal)
    static constexpr int scopeFifoSize = 4096;
    juce::AbstractFifo scopeFifo { scopeFifoSize };
    std::vector<float> scopeBuf; // 2 * scopeFifoSize

    // debug-utgang for verifikasjonsharness (M3)
    std::atomic<float> dbgInDb { -120.0f }, dbgOutDb { -120.0f }, dbgCompDb { 0.0f }, dbgStageMkDb { 0.0f };
    std::atomic<float> dbgPreampOut { 0.0f };
    std::atomic<float> dbgU { 0.0f }, dbgVout { 0.0f }, dbgY { 0.0f }, dbgRaw { 0.0f }, dbgDiff { 0.0f }, dbgHpA { 0.0f };

private:
    void processBlockFloat (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages);

    float paramF (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    bool  paramB (const char* id) const { return apvts.getRawParameterValue (id)->load() > 0.5f; }

    // Glattede parametere (one-pole 20 ms)
    SmoothedParam trimDb, driveP, biasP, outTrimDb, ceilingDb, compDb;

    // Oversampling: 8x standard, 16x ved drive over 0.8 (kryssfadet, forsinkelseskompensert)
    juce::dsp::Oversampling<float> os8  { 2, 3, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Oversampling<float> os16 { 2, 4, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    TriodeStage preamp8, preamp16;
    WaveshaperStage shaperB8, shaperC8, shaperB16, shaperC16;

    // --- 5) termisk drift: én modulator per trinn, ulikt frø ---
    DriftModulator driftA { }, driftB { }, driftC { };

    // --- 6) multibåndsmetning ved base-rate ---
    MultibandStage multibandStage;

    // --- 6b) TONE (M12) og 6c) kompressor (M12), også ved base-rate ---
    ToneStage toneStage;
    CompStage compStage;
    float xf16 = 0.0f;          // kryssfade 8x -> 16x
    int startupRampTotal = 1;   // fade-in etter reset (maskerer cold-start)
    int startupRampLeft  = -1;  // -1 = ikke initialisert ennå (sett ved første blokk)
    int warmupLeft = 0;         // etter reset: autoComp holdes på 0 dB til RMS-estimatorene er varme
    bool highTarget = false;    // hysterese for 16x
    int latencySamples = 0;

    // Forsinkelseslinje for å alignere 8x- og 16x-stiene ved kryssfade
    std::vector<std::vector<float>> delay8;
    int delay8Len = 0;
    int delay8Pos = 0;

    // RMS/makeup tilstand (blokk-nivå)
    float inPowSm  = 0.0f;      // etter input trim, effekt-domene, tau ~100 ms
    float outPowSm = 0.0f;      // før comp (feedforward), effekt-domene, tau ~300 ms
    float ceilingHitSm = 0.0f;
    float compTargetSm = 0.0f;
    float outPowSmFinal = 0.0f;   // ut-effekt etter out trim (GUI-meter)

    juce::AudioBuffer<float> work, tmp8, tmp16;
    double sampleRate = 44100.0;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CathodeDriftAudioProcessor)
};
