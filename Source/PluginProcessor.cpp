#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "dsp/CeilingLimiter.h"

CathodeDriftAudioProcessor::CathodeDriftAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMETERS", CathodeDriftParams::createParameterLayout())
{
    scopeBuf.resize (size_t (scopeFifoSize) * 2, 0.0f);
}

CathodeDriftAudioProcessor::~CathodeDriftAudioProcessor() = default;

const juce::String CathodeDriftAudioProcessor::getName() const { return JucePlugin_Name; }

bool CathodeDriftAudioProcessor::acceptsMidi() const  { return false; }
bool CathodeDriftAudioProcessor::producesMidi() const { return false; }
bool CathodeDriftAudioProcessor::isMidiEffect() const { return false; }
double CathodeDriftAudioProcessor::getTailLengthSeconds() const { return 0.0; }

int CathodeDriftAudioProcessor::getNumPrograms()    { return 15; }
int CathodeDriftAudioProcessor::getCurrentProgram() { return currentProgram; }

void CathodeDriftAudioProcessor::setCurrentProgram (int index)
{
    if (index >= 0 && index < getNumPrograms())
    {
        currentProgram = index;
        applyPreset (index);
    }
}

const juce::String CathodeDriftAudioProcessor::getProgramName (int index)
{
    switch (index)
    {
        case 0: return "Clean Glass";
        case 1: return "Warm Edge";
        case 2: return "Cascade Bloom";
        case 3: return "Overphysical";
        case 4: return "Living Amp";
        case 5: return "Spectral Iron";
        case 6: return "Meltdown";
        case 7: return "Foldback";
        case 8: return "Iron Wall";
        case 9: return "Rectifier Riot";
        case 10: return "Diode Bloom";
        case 11: return "Transient Wreck";
        case 12: return "Tintinnabuli Corrupted";
        case 13: return "Shortwave Ghost";
        case 14: return "Pärt Static";
        default: return {};
    }
}

void CathodeDriftAudioProcessor::changeProgramName (int, const juce::String&) {}

static void setP (juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
{
    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (apvts.getParameter (id)))
        rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

void CathodeDriftAudioProcessor::applyPreset (int index)
{
    using namespace CathodeDriftParams;
    // defaults
    setP (apvts, inputTrim, 0.0f);  setP (apvts, drive, 0.3f);     setP (apvts, driveBoost, 0.0f); setP (apvts, bias, 0.0f);
    setP (apvts, trinnB, 0.0f);     setP (apvts, trinnBDrive, 0.0f); setP (apvts, trinnBCurve, 0.0f);
    setP (apvts, trinnC, 0.0f);     setP (apvts, trinnCDrive, 0.0f); setP (apvts, trinnCCurve, 0.0f);
    setP (apvts, driftDepth, 0.0f); setP (apvts, driftRate, 0.05f);
    setP (apvts, multiband, 0.0f);
    setP (apvts, bandLow, 0.0f);    setP (apvts, bandMid, 0.0f);    setP (apvts, bandHigh, 0.0f);
    setP (apvts, autoComp, 1.0f);   setP (apvts, makeupManual, 0.0f);
    setP (apvts, blendPre, 1.0f); setP (apvts, blendB, 1.0f); setP (apvts, blendC, 1.0f);
    setP (apvts, outTrim, 0.0f);    setP (apvts, ceiling, -0.3f);

    switch (index)
    {
        case 0: // Clean Glass: kun preamp, lav drive, ingen drift
            setP (apvts, drive, 0.15f);
            break;
        case 1: // Warm Edge: preamp i metningsgrensen, mild drift
            setP (apvts, drive, 0.75f);
            setP (apvts, bias, 0.1f);
            setP (apvts, driftDepth, 0.3f);
            setP (apvts, driftRate, 0.05f);
            break;
        case 2: // Cascade Bloom: alle tre trinn, moderat drive, autoComp på
            setP (apvts, drive, 0.5f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 0.5f); setP (apvts, trinnBCurve, 0.0f);
            setP (apvts, trinnC, 1.0f); setP (apvts, trinnCDrive, 0.5f); setP (apvts, trinnCCurve, 0.0f);
            setP (apvts, driftDepth, 0.2f); setP (apvts, driftRate, 0.1f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 3: // Overphysical: negativ bias, asymmetriske kurver (invert-lignende), 16x via drive 1.0
            setP (apvts, drive, 1.0f);
            setP (apvts, bias, -0.8f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 0.8f); setP (apvts, trinnBCurve, 1.0f);
            setP (apvts, trinnC, 1.0f); setP (apvts, trinnCDrive, 0.8f); setP (apvts, trinnCCurve, 1.0f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 4: // Living Amp: tre trinn, dyp sakte drift, mildt multibånd
            setP (apvts, drive, 0.5f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 0.4f);
            setP (apvts, trinnC, 1.0f); setP (apvts, trinnCDrive, 0.4f);
            setP (apvts, driftDepth, 0.8f); setP (apvts, driftRate, 0.02f);
            setP (apvts, multiband, 1.0f);
            setP (apvts, bandLow, 0.2f); setP (apvts, bandMid, 0.3f); setP (apvts, bandHigh, 0.5f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 5: // Spectral Iron: kraftig toppbåndsmetning, preamp + trinn B
            setP (apvts, drive, 0.6f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 0.7f); setP (apvts, trinnBCurve, 1.0f);
            setP (apvts, multiband, 1.0f);
            setP (apvts, bandLow, 0.0f); setP (apvts, bandMid, 0.3f); setP (apvts, bandHigh, 1.0f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 6: // Meltdown: full drive + full boost, negativ bias, hard-klipp i B og C
            setP (apvts, drive, 1.0f);
            setP (apvts, driveBoost, 1.0f);
            setP (apvts, bias, -0.5f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 0.9f); setP (apvts, trinnBCurve, 2.0f);
            setP (apvts, trinnC, 1.0f); setP (apvts, trinnCDrive, 0.9f); setP (apvts, trinnCCurve, 2.0f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 7: // Foldback: boost + foldback-kurve i C, asym i B
            setP (apvts, drive, 0.8f);
            setP (apvts, driveBoost, 0.8f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 0.7f); setP (apvts, trinnBCurve, 1.0f);
            setP (apvts, trinnC, 1.0f); setP (apvts, trinnCDrive, 0.9f); setP (apvts, trinnCCurve, 3.0f);
            setP (apvts, driftDepth, 0.2f); setP (apvts, driftRate, 0.05f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 8: // Iron Wall: boost + kraftig toppbåndsmetning + hard-klipp i B
            setP (apvts, drive, 0.9f);
            setP (apvts, driveBoost, 1.0f);
            setP (apvts, bias, 0.3f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 0.8f); setP (apvts, trinnBCurve, 2.0f);
            setP (apvts, multiband, 1.0f);
            setP (apvts, bandLow, 0.2f); setP (apvts, bandMid, 0.6f); setP (apvts, bandHigh, 1.0f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 9: // Rectifier Riot: likeretter-kurve i B, delvis blend for å beholde transienter (M15)
            setP (apvts, drive, 0.85f);
            setP (apvts, bias, 0.4f);
            setP (apvts, blendPre, 0.6f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 0.9f); setP (apvts, trinnBCurve, 4.0f); // rect
            setP (apvts, blendB, 0.7f);
            setP (apvts, driftDepth, 0.3f); setP (apvts, driftRate, 0.1f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 10: // Diode Bloom: diode-klipp i C, toppbåndsmetning, mørk tone (M15)
            setP (apvts, drive, 0.6f);
            setP (apvts, trinnC, 1.0f); setP (apvts, trinnCDrive, 0.85f); setP (apvts, trinnCCurve, 5.0f); // diode
            setP (apvts, blendC, 0.5f);
            setP (apvts, multiband, 1.0f);
            setP (apvts, bandLow, 0.1f); setP (apvts, bandMid, 0.5f); setP (apvts, bandHigh, 0.9f);
            setP (apvts, toneHigh, 8000.0f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 11: // Transient Wreck: maks boost + fold i B, lav blend = knallharde transienter (M15)
            setP (apvts, drive, 1.0f);
            setP (apvts, driveBoost, 1.0f);
            setP (apvts, blendPre, 0.35f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 1.0f); setP (apvts, trinnBCurve, 3.0f); // fold
            setP (apvts, blendB, 0.4f);
            setP (apvts, driftDepth, 0.8f); setP (apvts, driftRate, 2.0f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 12: // Tintinnabuli Corrupted: rene klokke-linjer gjennom rect — "ødelagte kirkeklokker" (Pärt x BM)
            setP (apvts, drive, 0.35f);
            setP (apvts, bias, 0.1f);
            setP (apvts, blendPre, 0.8f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 0.5f); setP (apvts, trinnBCurve, 4.0f); // rect
            setP (apvts, blendB, 0.6f);   // behold klokke-anslaget
            setP (apvts, toneHigh, 14000.0f); // mørkere, orgel-aktig
            setP (apvts, driftDepth, 0.0f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 13: // Shortwave Ghost: fold i C + båndbegrenset tone = radiostøy-fragmenter (Stockhausen)
            setP (apvts, drive, 0.7f);
            setP (apvts, blendPre, 0.5f);
            setP (apvts, trinnC, 1.0f); setP (apvts, trinnCDrive, 0.9f); setP (apvts, trinnCCurve, 3.0f); // fold
            setP (apvts, blendC, 0.6f);
            setP (apvts, multiband, 1.0f);
            setP (apvts, bandLow, 0.0f); setP (apvts, bandMid, 0.4f); setP (apvts, bandHigh, 0.9f);
            setP (apvts, toneLow, 300.0f);  // tynn, radio-aktig
            setP (apvts, toneHigh, 6000.0f);
            setP (apvts, driftDepth, 0.6f); setP (apvts, driftRate, 0.03f);
            setP (apvts, autoComp, 1.0f);
            break;
        case 14: // Pärt Static: lang, pustende drone — dyp sakte drift, asymmetrisk B, ingen hard kutt
            setP (apvts, drive, 0.8f);
            setP (apvts, bias, -0.3f);
            setP (apvts, blendPre, 0.9f);
            setP (apvts, trinnB, 1.0f); setP (apvts, trinnBDrive, 0.6f); setP (apvts, trinnBCurve, 1.0f); // asym
            setP (apvts, blendB, 0.8f);
            setP (apvts, multiband, 1.0f);
            setP (apvts, bandLow, 0.8f); setP (apvts, bandMid, 0.7f); setP (apvts, bandHigh, 0.2f);
            setP (apvts, toneHigh, 18000.0f);
            setP (apvts, driftDepth, 1.0f); setP (apvts, driftRate, 0.02f); // veldig sakte pusting
            setP (apvts, autoComp, 1.0f);
            break;
        default:
            break;
    }
}

void CathodeDriftAudioProcessor::reset()
{
    // Nullstill ALL DSP-tilstand (cold start) og armer 50 ms output fade-in,
    // slik at første lydblokk ikke får transient fra filtre/estimatorer.
    preamp8.reset();  preamp16.reset();
    shaperB8.reset(); shaperC8.reset(); shaperB16.reset(); shaperC16.reset();
    multibandStage.reset();
    toneStage.reset();
    compStage.reset();
    os8.reset(); os16.reset();
    for (auto& d : delay8) std::fill (d.begin(), d.end(), 0.0f);
    delay8Pos = 0;
    xf16 = 0.0f;
    highTarget = false;
    inPowSm = outPowSm = ceilingHitSm = compTargetSm = outPowSmFinal = 0.0f;
    startupRampTotal = juce::jmax (1, int (0.100 * sampleRate));
    startupRampLeft  = startupRampTotal;
    warmupLeft = juce::jmax (1, int (0.150 * sampleRate)); // 150 ms: autoComp holdes på 0 dB ved cold start
    scopeFifo.reset();
}

void CathodeDriftAudioProcessor::prepareToPlay (double newSampleRate, int samplesPerBlock)
{
    sampleRate = newSampleRate;

    os8.initProcessing (size_t (samplesPerBlock));
    os16.initProcessing (size_t (samplesPerBlock));
    os8.reset();
    os16.reset();

    preamp8.prepare  (sampleRate * 8.0,  samplesPerBlock * 8);
    preamp16.prepare (sampleRate * 16.0, samplesPerBlock * 16);
    shaperB8.prepare  (sampleRate * 8.0,  samplesPerBlock * 8);
    shaperC8.prepare  (sampleRate * 8.0,  samplesPerBlock * 8);
    shaperB16.prepare (sampleRate * 16.0, samplesPerBlock * 16);
    shaperC16.prepare (sampleRate * 16.0, samplesPerBlock * 16);

    driftA.prepare (sampleRate, 0x1A2B3C01u);
    driftB.prepare (sampleRate, 0x5EED5EEDu);
    driftC.prepare (sampleRate, 0xC0FFEE42u);

    multibandStage.prepare (sampleRate, samplesPerBlock);
    toneStage.prepare (sampleRate, samplesPerBlock);
    compStage.prepare (sampleRate, samplesPerBlock);

    for (auto* p : { &trimDb, &driveP, &outTrimDb, &ceilingDb, &compDb })
        p->prepare (sampleRate, 0.020f);
    biasP.prepare (sampleRate, 0.040f); // bias har størst utslag — lengre glatting mot klikk

    latencySamples = int (std::ceil (double (os16.getLatencyInSamples())));
    setLatencySamples (latencySamples);
    delay8Len = juce::jmax (0, int (std::lround (double (os16.getLatencyInSamples() - os8.getLatencyInSamples()))));
    delay8.assign (2, std::vector<float> (size_t (delay8Len) + 1, 0.0f));
    delay8Pos = 0;

    inPowSm = outPowSm = ceilingHitSm = compTargetSm = outPowSmFinal = 0.0f;
    startupRampTotal = juce::jmax (1, int (0.100 * sampleRate)); // 100 ms fade-in
    startupRampLeft  = startupRampTotal;
    warmupLeft = juce::jmax (1, int (0.150 * sampleRate)); // 150 ms: autoComp holdes på 0 dB ved cold start
    scopeFifo.reset();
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
    if (startupRampLeft < 0) // første blokk etter konstruksjon/reset: 50 ms fade-in
    {
        startupRampTotal = juce::jmax (1, int (0.100 * sampleRate));
        startupRampLeft  = startupRampTotal;
    warmupLeft = juce::jmax (1, int (0.150 * sampleRate)); // 150 ms: autoComp holdes på 0 dB ved cold start
    }

    // --- les parametere, sett glattede mål ---
    const float inputTrimRaw = paramF (CathodeDriftParams::inputTrim);
    const float driveRaw     = paramF (CathodeDriftParams::drive);
    const float boostRaw     = paramF (CathodeDriftParams::driveBoost);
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

    // hysterese for 8x/16x (effektiv drive inkl. boost)
    const float effDrive = juce::jlimit (0.0f, 1.5f, driveRaw + boostRaw);
    if (effDrive > 0.8f)       highTarget = true;
    else if (effDrive < 0.75f) highTarget = false;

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
    // cold-start: ved første lydblokk etter stillhet — snap estimatorene (unngår
    // at auto-comp jager mot +24 dB før RMS konvergerer = hørbar oppstarts-smell)
    if (inPowSm < 1.0e-7f && blockInPow > 1.0e-7f)
    {
        inPowSm = blockInPow;
        startupRampLeft = juce::jmax (startupRampLeft, startupRampTotal); // kort fade ved lyd-på etter stillhet
    }
    else
        inPowSm += (blockInPow - inPowSm) * inPowCoef; // glatting i effekt-domene (kvadrat)
    inputRmsDb.store (juce::jmax (-120.0f, float (10.0 * std::log10 (double (juce::jmax (inPowSm, 1.0e-12f))))));

    // --- 5) termisk drift: bias-modulering per aktivt trinn (RMS måles før dette punktet) ---
    const float driftDepth = paramF (CathodeDriftParams::driftDepth);
    const float driftRate  = paramF (CathodeDriftParams::driftRate);
    driftA.setRate (driftRate); driftA.setDepth (driftDepth);
    driftB.setRate (driftRate); driftB.setDepth (driftDepth);
    driftC.setRate (driftRate); driftC.setDepth (driftDepth);
    const float biasEff = juce::jlimit (-1.0f, 1.0f, biasRaw + driftA.next()); // next() inkluderer allerede depth

    // --- 2) oversampling: kjør både 8x og 16x, kryssfade ved bytte ---
    const float blendPre = paramF (CathodeDriftParams::blendPre); // M15
    preamp8.setDrive (driveRaw);
    preamp8.setBoost (boostRaw);
    preamp8.setBias (biasEff);
    preamp8.setBlend (blendPre);
    preamp16.setDrive (driveRaw);
    preamp16.setBoost (boostRaw);
    preamp16.setBias (biasEff);
    preamp16.setBlend (blendPre);

    // --- 4) waveshaper B og C (M4), hver med av/på, drive, kurve ---
    const bool  bOn = paramB (CathodeDriftParams::trinnB);
    const float bDrv = juce::jlimit (0.0f, 1.0f, paramF (CathodeDriftParams::trinnBDrive) + driftB.next() * 0.5f);
    const int   bCrv = int (paramF (CathodeDriftParams::trinnBCurve));
    const bool  cOn = paramB (CathodeDriftParams::trinnC);
    const float cDrv = juce::jlimit (0.0f, 1.0f, paramF (CathodeDriftParams::trinnCDrive) + driftC.next() * 0.5f);
    const int   cCrv = int (paramF (CathodeDriftParams::trinnCCurve));

    const float blendB = paramF (CathodeDriftParams::blendB); // M15
    const float blendC = paramF (CathodeDriftParams::blendC); // M15
    shaperB8.setEnabled (bOn);  shaperB8.setDrive (bDrv);  shaperB8.setBoost (boostRaw); shaperB8.setCurve (bCrv);  shaperB8.setBlend (blendB);
    shaperC8.setEnabled (cOn);  shaperC8.setDrive (cDrv);  shaperC8.setBoost (boostRaw); shaperC8.setCurve (cCrv);  shaperC8.setBlend (blendC);
    shaperB16.setEnabled (bOn); shaperB16.setDrive (bDrv); shaperB16.setBoost (boostRaw); shaperB16.setCurve (bCrv); shaperB16.setBlend (blendB);
    shaperC16.setEnabled (cOn); shaperC16.setDrive (cDrv); shaperC16.setBoost (boostRaw); shaperC16.setCurve (cCrv); shaperC16.setBlend (blendC);

    // --- 6) multibånd ---
    toneStage.setLowCutHz (paramF (CathodeDriftParams::toneLow));
    toneStage.setHighCutHz (paramF (CathodeDriftParams::toneHigh));
    compStage.setThresholdDb (paramF (CathodeDriftParams::compThresh));
    compStage.setRatio (paramF (CathodeDriftParams::compRatio));

    multibandStage.setEnabled (paramB (CathodeDriftParams::multiband));
    multibandStage.setBandWeights (paramF (CathodeDriftParams::bandLow),
                              paramF (CathodeDriftParams::bandMid),
                              paramF (CathodeDriftParams::bandHigh));

    juce::dsp::AudioBlock<float> workBlock (work);
    workBlock = workBlock.getSubBlock (0, size_t (numSamples));

    auto up8  = os8.processSamplesUp (workBlock);
    auto up16 = os16.processSamplesUp (workBlock);

    // --- 3) triode-preamp -> 4) waveshaper B -> C, i oversamplet domene ---
    preamp8.process (up8);
    shaperB8.process (up8);
    shaperC8.process (up8);

    preamp16.process (up16);
    shaperB16.process (up16);
    shaperC16.process (up16);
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
    // Cold start: outPowSm oppdateres først etter sample-løkken, så bruk inPowSm
    // som ut-referanse mens den ennå er 0 — ellers blir comp +24 dB i første blokk.
    const bool warming = warmupLeft > 0;
    const float outPowRef = outPowSm < 1.0e-7f ? inPowSm : outPowSm;
    const float compTargetDb = (autoComp && ! warming)
        ? (inPowSm < 1.0e-6f || blockInPow < 1.0e-7f   // stillhet: fryse comp, ikke pumpe støy/hale
            ? 0.0f
            : juce::jlimit (-24.0f, 24.0f, float (10.0 * std::log10 (double (juce::jmax (inPowSm, 1.0e-12f) / juce::jmax (outPowRef, 1.0e-12f))))))
        : makeupMan;
    compDb.setTarget (compTargetDb);

    double sumOut = 0.0;
    double sumFinal = 0.0;
    double sumPre = 0.0;

    for (int i = 0; i < numSamples; ++i)
    {
        xf16 += (xfTarget - xf16) * xfCoef;
        const float a = 1.0f - xf16;
        multibandStage.updateMix();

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

            // 6) multibåndsmetning (base-rate, etter nedoversampling)
            x = multibandStage.processSample (x, ch);

            // 6b) TONE: high-pass/low-pass etter metning
            x = toneStage.processSample (x, ch);

            // 6c) kompressor: måler effekt før egen gain, påfører glattet gain per prøve
            sumPre += double (x) * double (x);
            x *= compStage.gainNext();

            // mål ut-effekt før auto-comp (feedforward-målepunkt)
            sumOut += double (x) * double (x);

            // 7) auto gain-compensation / manuell makeup
            x *= compGain;

            // 8) ceiling: alltid aktiv, myk sinus-kne
            x = CeilingLimiter::processSample (x, ceilingLin, ceilingHit);

            // 8b) manuell out trim (skriv tilbake til faktiske utgangskanaler)
            if (ch < outChannels)
            {
                // startup fade-in: maskerer cold-start-transienter (oversampling-filtre,
                // kryssfiltre, estimatorer) når lyd går inn rett etter lasting
                float ramp = 1.0f;
                if (startupRampLeft > 0)
                {
                    ramp = 1.0f - float (startupRampLeft) / float (startupRampTotal);
                    --startupRampLeft;
                }
                const float finalSample = x * outGain * ramp;
                buffer.setSample (ch, i, finalSample);
                if (ch == 0)
                    sumFinal += double (finalSample) * double (finalSample);
            }
        }

        if (delay8Len > 0)
            delay8Pos = (delay8Pos + 1) % (delay8Len + 1);
        if (warmupLeft > 0)
            warmupLeft -= numSamples;
    }

    // --- metere ---
    const float outPowCoef = 1.0f - std::exp (-blockDur / 0.060f);
    const float blockOutPow = float (sumOut / double (numSamples * numChannels));
    if (outPowSm < 1.0e-7f && blockOutPow > 1.0e-7f)
        outPowSm = blockOutPow;   // cold-start snap (se inPowSm over)
    else
        outPowSm += (blockOutPow - outPowSm) * outPowCoef;

    compStage.updatePower (float (sumPre / double (numSamples * numChannels)), blockDur);

    const float hitCoef = 1.0f - std::exp (-blockDur / 0.100f);
    ceilingHitSm += ((ceilingHit ? 1.0f : 0.0f) - ceilingHitSm) * hitCoef;
    outputCeilingHit.store (ceilingHitSm);

    // ut-nivå (etter out trim) + scope-ringbuffer + drift/bånd-meter til GUI
    const float outPowCoef2 = 1.0f - std::exp (-blockDur / 0.100f);
    outPowSmFinal += (float (sumFinal / double (numSamples * numChannels)) - outPowSmFinal) * outPowCoef2;
    outputRmsDb.store (juce::jmax (-120.0f, float (10.0 * std::log10 (double (juce::jmax (outPowSmFinal, 1.0e-12f))))));

    {
        int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
        scopeFifo.prepareToWrite (numSamples, start1, size1, start2, size2);
        int offset = 0;
        auto writePart = [&] (int start, int size)
        {
            for (int i = 0; i < size; ++i)
            {
                const int fifoIdx = (start + i) % scopeFifoSize;
                scopeBuf[size_t (fifoIdx * 2)]     = work.getSample (0, offset + i);   // inn (post-trim)
                scopeBuf[size_t (fifoIdx * 2 + 1)] = buffer.getSample (0, offset + i); // ut
            }
            offset += size;
        };
        writePart (start1, size1);
        writePart (start2, size2);
        scopeFifo.finishedWrite (size1 + size2);
    }

    driftValue.store (driftA.value());
    multibandStage.updateBandMeters (2 * numSamples, sampleRate);
    for (int b = 0; b < 3; ++b)
        bandDb[b].store (multibandStage.bandDb[b].load());

    stageSaturation[0].store ((1.0f - xf16) * preamp8.getSaturation() + xf16 * preamp16.getSaturation());
    stageSaturation[1].store ((1.0f - xf16) * shaperB8.getSaturation() + xf16 * shaperB16.getSaturation());
    stageSaturation[2].store ((1.0f - xf16) * shaperC8.getSaturation() + xf16 * shaperC16.getSaturation());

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
    return new CathodeDriftEditor (*this);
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
