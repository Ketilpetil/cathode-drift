#include "PluginProcessor.h"
#include "PluginEditor.h"

CathodeDriftAudioProcessor::CathodeDriftAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", CathodeDriftParams::createParameterLayout())
{
}

CathodeDriftAudioProcessor::~CathodeDriftAudioProcessor() = default;

const juce::String CathodeDriftAudioProcessor::getName() const { return JucePlugin_Name; }

bool CathodeDriftAudioProcessor::acceptsMidi() const  { return false; }
bool CathodeDriftAudioProcessor::producesMidi() const { return false; }
bool CathodeDriftAudioProcessor::isMidiEffect() const { return false; }
double CathodeDriftAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int CathodeDriftAudioProcessor::getNumPrograms()       { return 1; }
int CathodeDriftAudioProcessor::getCurrentProgram()    { return 0; }
void CathodeDriftAudioProcessor::setCurrentProgram (int) {}
const juce::String CathodeDriftAudioProcessor::getProgramName (int) { return {}; }
void CathodeDriftAudioProcessor::changeProgramName (int, const juce::String&) {}

void CathodeDriftAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused (sampleRate, samplesPerBlock);
}

void CathodeDriftAudioProcessor::releaseResources() {}

bool CathodeDriftAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono())
        return false;

    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;

    return true;
}

template <typename FloatType>
void CathodeDriftAudioProcessor::processBlockTyped (juce::AudioBuffer<FloatType>& buffer,
                                                    juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    // M1: ren passthrough (bufferen inneholder allerede inngangssignalet).
    // Signalkjeden (trim -> oversampling -> preamp -> waveshapers -> drift ->
    // multiband -> auto-comp -> ceiling -> out trim) kobles inn fra M2 og
    // utover i fast rekkefølge.
    juce::ignoreUnused (buffer);
}

void CathodeDriftAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    processBlockTyped (buffer, midiMessages);
}

void CathodeDriftAudioProcessor::processBlock (juce::AudioBuffer<double>& buffer, juce::MidiBuffer& midiMessages)
{
    processBlockTyped (buffer, midiMessages);
}

bool CathodeDriftAudioProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* CathodeDriftAudioProcessor::createEditor()
{
    // M1: generisk editor. Egen teip-estetikk kommer senere.
    return new juce::GenericAudioProcessorEditor (*this);
}

void CathodeDriftAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void CathodeDriftAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CathodeDriftAudioProcessor();
}
