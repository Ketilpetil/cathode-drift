#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/CeilingLimiter.h"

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

void CathodeDriftAudioProcessor::prepareToPlay (double newSampleRate, int samplesPerBlock)
{
    sampleRate = newSampleRate;

    os8.initProcessing (size_t (samplesPerBlock));
    os16.initProcessing (size_t (samplesPerBlock));
    os8.reset();
    os16.reset();

    preamp8.prepare  (sampleRate * 8.0,  samplesPerBlock * 8);
    preamp16.prepare (sampleRate * 16.0, samplesPerBlock * 16);

    for (auto* p : { &trimDb, &driveP, &biasP, &outTrimDb, &ceilingDb, &compDb })
        p->prepare (sampleRate, 0.020f);

    latencySamples = int (std::ceil (double (os16.getLatencyInSamples())));
    setLatencySamples (latencySamples);
    delay8Len = juce::jmax (0, int (std::lround (double (os16.getLatencyInSamples() - os8.getLatencyInSamples()))));
    delay8.assign (2, std::vector<float> (size_t (delay8Len) + 1, 0.0f));
    delay8Pos = 0;

    inPowSm = outPowSm = ceilingHitSm = 0.0f;
    xf16 = 0.0f;
    highTarget = false;

    work.setSize (2, samplesPerBlock, false, false, true);
    tmp8.setSize (2, samplesPerBlock, false, false, true);
    tmp16.setSize (2, samplesPerBlock, false, false, true);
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

void CathodeDriftAudioProcessor::processBlockFloat (juce::AudioBuffer<float>& buffer,
                                                    juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused (midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int numSamples  = buffer.getNumSamples();
    const int outChannels = buffer.getNumChannels();
    if (numSamples == 0 || outChannels == 0)
        return;

    const int numChannels = 2; // internt alltid stereo (mono dupliseres)

    // --- les parametere, sett glattede mål ---
    const float inputTrimRaw = paramF (CathodeDriftParams::inputTrim);
    const float driveRaw     = paramF (CathodeDriftParams::drive);
    const float biasRaw      = paramF (CathodeDriftParams::bias);
    const float outTrimRaw   = paramF (CathodeDriftParams::outTrim);
    const float ceilingRaw   = paramF (CathodeDriftParams::ceiling);
    const bool  autoComp     = paramB (CathodeDriftParams::autoComp);
    const float makeupMan    = paramF (CathodeDriftParams::makeupManual);

    trimDb.setTarget (inputTrimRaw);
    driveP.setTarget (driveRaw);
    biasP.setTarget (biasRaw);
    outTrimDb.setTarget (outTrimRaw);
    ceilingDb.setTarget (ceilingRaw);

    // hysterese for 8x/16x
    if (driveRaw > 0.8f)       highTarget = true;
    else if (driveRaw < 0.75f) highTarget = false;

    work.setSize (2, numSamples, false, false, true);
    tmp8.setSize (2, numSamples, false, false, true);
    tmp16.setSize (2, numSamples, false, false, true);

    // --- 1) input trim + inngangs-RMS (post-trim) ---
    double sumIn = 0.0;
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = juce::Decibels::decibelsToGain (trimDb.getNext());
        for (int ch = 0; ch < 2; ++ch)
        {
            const int srcCh = juce::jmin (ch, outChannels - 1);
            const float x = buffer.getSample (srcCh, i) * g;
            work.setSample (ch, i, x);
            sumIn += double (x) * double (x);
        }
    }

    const float blockDur  = float (numSamples) / float (sampleRate);
    const float inPowCoef = 1.0f - std::exp (-blockDur / 0.030f);
    const float blockInPow = float (sumIn / double (numSamples * numChannels));
    inPowSm += (blockInPow - inPowSm) * inPowCoef; // glatting i effekt-domene (kvadrat)
    inputRmsDb.store (juce::jmax (-120.0f, float (10.0 * std::log10 (double (juce::jmax (inPowSm, 1.0e-12f))))));

    // --- 2) oversampling: kjør både 8x og 16x, kryssfade ved bytte ---
    preamp8.setDrive (driveRaw);
    preamp8.setBias (biasRaw);
    preamp16.setDrive (driveRaw);
    preamp16.setBias (biasRaw);

    juce::dsp::AudioBlock<float> workBlock (work);
    workBlock = workBlock.getSubBlock (0, size_t (numSamples));

    auto up8  = os8.processSamplesUp (workBlock);
    auto up16 = os16.processSamplesUp (workBlock);

    // --- 3) triode-preamp i oversamplet domene ---
    preamp8.process (up8);
    preamp16.process (up16);
    dbgPreampOut.store (preamp8.dbgLast.load());
    dbgU.store (preamp8.dbgU.load());
    dbgVout.store (preamp8.dbgVout.load());
    dbgY.store (preamp8.dbgY.load());
    dbgRaw.store (preamp8.dbgRaw.load());
    dbgDiff.store (preamp8.dbgDiff.load());
    dbgHpA.store (preamp8.dbgHpA.load());

    juce::dsp::AudioBlock<float> down8 (tmp8);
    juce::dsp::AudioBlock<float> down16 (tmp16);
    down8  = down8.getSubBlock (0, size_t (numSamples));
    down16 = down16.getSubBlock (0, size_t (numSamples));
    os8.processSamplesDown (down8);
    os16.processSamplesDown (down16);

    // --- kryssfade 8x/16x med forsinkelseskompensert 8x-sti ---
    const float xfCoef = 1.0f - std::exp (-1.0f / (0.030f * float (sampleRate)));
    const float xfTarget = highTarget ? 1.0f : 0.0f;
    bool ceilingHit = false;

    // --- 7) auto gain-comp mål: match utgang mot inngang målt FØR comp
    // (feedforward — ellers konvergerer sløyfen til midtpunktet) ---
    const float compTargetDb = autoComp
        ? (inPowSm < 1.0e-6f   // stillhet (< -90 dBFS): fryse comp, ikke pumpe støy
            ? 0.0f
            : juce::jlimit (-24.0f, 24.0f, float (10.0 * std::log10 (double (juce::jmax (inPowSm, 1.0e-12f) / juce::jmax (outPowSm, 1.0e-12f))))))
        : makeupMan;
    compDb.setTarget (compTargetDb);

    double sumOut = 0.0;

    for (int i = 0; i < numSamples; ++i)
    {
        xf16 += (xfTarget - xf16) * xfCoef;
        const float a = 1.0f - xf16;

        // per-prøve glattede gain-verdier (én avlesning per parameter per prøve)
        const float compGain    = juce::Decibels::decibelsToGain (compDb.getNext());
        const float ceilingLin  = juce::Decibels::decibelsToGain (ceilingDb.getNext());
        const float outGain     = juce::Decibels::decibelsToGain (outTrimDb.getNext());

        for (int ch = 0; ch < 2; ++ch)
        {
            // aligner 8x-stien mot 16x-stien
            float delayed8 = tmp8.getSample (ch, i);
            if (delay8Len > 0)
            {
                auto& dl = delay8[size_t (ch)];
                const float d = dl[size_t (delay8Pos)];
                dl[size_t (delay8Pos)] = delayed8;
                delayed8 = d;
            }

            float x = a * delayed8 + xf16 * tmp16.getSample (ch, i);

            // mål ut-effekt før comp (feedforward-målepunkt for auto-comp)
            sumOut += double (x) * double (x);

            // 7) auto gain-compensation / manuell makeup
            x *= compGain;

            // 8) ceiling: alltid aktiv, myk sinus-kne
            x = CeilingLimiter::processSample (x, ceilingLin, ceilingHit);

            // 8b) manuell out trim (skriv tilbake til faktiske utgangskanaler)
            if (ch < outChannels)
                buffer.setSample (ch, i, x * outGain);
        }

        if (delay8Len > 0)
            delay8Pos = (delay8Pos + 1) % (delay8Len + 1);
    }

    // --- metere ---
    const float outPowCoef = 1.0f - std::exp (-blockDur / 0.060f);
    const float blockOutPow = float (sumOut / double (numSamples * numChannels));
    outPowSm += (blockOutPow - outPowSm) * outPowCoef;

    const float hitCoef = 1.0f - std::exp (-blockDur / 0.100f);
    ceilingHitSm += ((ceilingHit ? 1.0f : 0.0f) - ceilingHitSm) * hitCoef;
    outputCeilingHit.store (ceilingHitSm);

    stageSaturation[0].store ((1.0f - xf16) * preamp8.getSaturation() + xf16 * preamp16.getSaturation());
    stageSaturation[1].store (0.0f);
    stageSaturation[2].store (0.0f);

    auto& proc = *this;
    proc.dbgInDb.store (float (10.0 * std::log10 (double (juce::jmax (inPowSm, 1.0e-12f)))));
    proc.dbgOutDb.store (float (10.0 * std::log10 (double (juce::jmax (outPowSm, 1.0e-12f)))));
    proc.dbgCompDb.store (compDb.getCurrent());
    proc.dbgStageMkDb.store (xf16 < 0.5f ? preamp8.getMakeupDb() : preamp16.getMakeupDb());
}

void CathodeDriftAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    processBlockFloat (buffer, midiMessages);
}

void CathodeDriftAudioProcessor::processBlock (juce::AudioBuffer<double>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::AudioBuffer<float> floatBuffer (buffer.getNumChannels(), buffer.getNumSamples());
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            floatBuffer.setSample (ch, i, static_cast<float> (buffer.getSample (ch, i)));

    processBlockFloat (floatBuffer, midiMessages);

    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (int i = 0; i < buffer.getNumSamples(); ++i)
            buffer.setSample (ch, i, static_cast<double> (floatBuffer.getSample (ch, i)));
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
