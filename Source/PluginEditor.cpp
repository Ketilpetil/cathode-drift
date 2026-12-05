#include "PluginEditor.h"
#include "dsp/TriodeStage.h"
#include "dsp/WaveshaperStage.h"

namespace
{
const juce::Colour bgColour      { 26, 24, 22 };
const juce::Colour panelColour   { 38, 35, 32 };
const juce::Colour amberColour   { 255, 176, 66 };
const juce::Colour dimColour     { 120, 110, 100 };
const juce::Colour cyanColour    { 90, 200, 220 };
const juce::Colour magentaColour { 230, 110, 200 };
const juce::Colour greenColour   { 120, 220, 120 };
const juce::Colour yellowColour  { 240, 210, 80 };
const juce::Colour redColour     { 240, 80, 60 };

float param (CathodeDriftAudioProcessor& p, const char* id)
{
    return p.apvts.getRawParameterValue (id)->load();
}

static void text (juce::Graphics& g, const juce::String& s, juce::Rectangle<float> r, juce::Justification j)
{
    g.drawText (s, r, j);
}

// --- Scope: inn (grå) og ut (amber) bølgeform fra ringbuffer -----------------
class ScopeView final : public juce::Component
{
public:
    explicit ScopeView (CathodeDriftAudioProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.fillAll (panelColour);
        g.setColour (dimColour);
        g.drawRect (b, 1.0f);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        text (g, "IN / OUT", b.removeFromTop (14.0f), juce::Justification::left);

        auto plot = b.reduced (4.0f);
        const float midY = plot.getCentreY();
        const float scale = plot.getHeight() * 0.45f;

        g.setColour (dimColour);
        g.drawHorizontalLine (juce::roundToInt (midY), plot.getX(), plot.getRight());

        auto drawWave = [&] (int channel, juce::Colour c)
        {
            const int fifoSize = CathodeDriftAudioProcessor::scopeFifoSize;
            const int available = proc.scopeFifo.getNumReady();
            const int n = juce::jmin (available, 1024);
            if (n < 2)
                return;

            int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
            proc.scopeFifo.prepareToRead (n, start1, size1, start2, size2);

            g.setColour (c);
            juce::Path path;
            int offset = 0;
            auto drawPart = [&] (int start, int size)
            {
                for (int i = 0; i < size; ++i)
                {
                    const int fifoIdx = (start + i) % fifoSize;
                    const float v = proc.scopeBuf[size_t (fifoIdx * 2 + channel)];
                    const float x = plot.getX() + plot.getWidth() * float (offset + i) / float (n - 1);
                    const float y = midY - juce::jlimit (-1.5f, 1.5f, v) * scale;
                    if (offset + i == 0)
                        path.startNewSubPath (x, y);
                    else
                        path.lineTo (x, y);
                }
                offset += size;
            };
            drawPart (start1, size1);
            drawPart (start2, size2);
            proc.scopeFifo.finishedRead (size1 + size2);
            g.strokePath (path, juce::PathStrokeType (1.2f));
        };

        drawWave (0, dimColour);   // inn
        drawWave (1, amberColour); // ut
    }

private:
    CathodeDriftAudioProcessor& proc;
};

// --- CurveView: overføringskurver for preamp (amber), B (cyan), C (magenta) -
class CurveView final : public juce::Component
{
public:
    explicit CurveView (CathodeDriftAudioProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.fillAll (panelColour);
        g.setColour (dimColour);
        g.drawRect (b, 1.0f);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        text (g, "OVERFØRINGSKURVER  (preamp / B / C)", b.removeFromTop (14.0f), juce::Justification::left);

        auto plot = b.reduced (6.0f);
        const float midX = plot.getCentreX();
        const float midY = plot.getCentreY();
        const float sx = plot.getWidth() * 0.5f / 2.0f;   // x-akse: ±2 FS
        const float sy = plot.getHeight() * 0.5f / 2.0f;  // y-akse: ±2 FS

        g.setColour (dimColour);
        g.drawHorizontalLine (juce::roundToInt (midY), plot.getX(), plot.getRight());
        g.drawVerticalLine (juce::roundToInt (midX), plot.getY(), plot.getBottom());
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        text (g, "-2", { plot.getX(), plot.getBottom() - 12.0f, 14.0f, 12.0f }, juce::Justification::left);
        text (g, "+2", { plot.getRight() - 16.0f, plot.getBottom() - 12.0f, 16.0f, 12.0f }, juce::Justification::right);

        const float drive = param (proc, CathodeDriftParams::drive);
        const float boost = param (proc, CathodeDriftParams::driveBoost);
        const float bias  = param (proc, CathodeDriftParams::bias);

        auto drawCurve = [&] (juce::Colour c, auto fn)
        {
            g.setColour (c);
            juce::Path path;
            const int steps = 200;
            for (int i = 0; i <= steps; ++i)
            {
                const float x = -2.0f + 4.0f * float (i) / float (steps);
                const float y = juce::jlimit (-2.0f, 2.0f, fn (x));
                const float px = midX + x * sx;
                const float py = midY - y * sy;
                if (i == 0) path.startNewSubPath (px, py); else path.lineTo (px, py);
            }
            g.strokePath (path, juce::PathStrokeType (1.4f));
        };

        drawCurve (amberColour, [&] (float x) { return TriodeStage::plotTransfer (x, drive, boost, bias); });

        const bool bOn = param (proc, CathodeDriftParams::trinnB) > 0.5f;
        const bool cOn = param (proc, CathodeDriftParams::trinnC) > 0.5f;
        const float bDrv = param (proc, CathodeDriftParams::trinnBDrive);
        const float cDrv = param (proc, CathodeDriftParams::trinnCDrive);
        const int bCrv = int (param (proc, CathodeDriftParams::trinnBCurve));
        const int cCrv = int (param (proc, CathodeDriftParams::trinnCCurve));

        drawCurve (bOn ? cyanColour : cyanColour.withAlpha (0.25f),
                   [&] (float x) { return WaveshaperStage::plotShape (x, bDrv, boost, bCrv); });
        drawCurve (cOn ? magentaColour : magentaColour.withAlpha (0.25f),
                   [&] (float x) { return WaveshaperStage::plotShape (x, cDrv, boost, cCrv); });
    }

private:
    CathodeDriftAudioProcessor& proc;
};

// --- MeterView: vertikale nivåmålere for inn/ut -----------------------------
class MeterView final : public juce::Component
{
public:
    explicit MeterView (CathodeDriftAudioProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.fillAll (panelColour);
        g.setColour (dimColour);
        g.drawRect (b, 1.0f);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        text (g, "NIVÅ dBFS", b.removeFromTop (14.0f), juce::Justification::centred);

        drawMeter (g, b.removeFromLeft (b.getWidth() * 0.5f).reduced (6.0f), proc.inputRmsDb.load(), "IN");
        drawMeter (g, b.reduced (6.0f), proc.outputRmsDb.load(), "UT");
    }

private:
    void drawMeter (juce::Graphics& g, juce::Rectangle<float> r, float db, const char* name)
    {
        const float frac = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        const float h = r.getHeight() * frac;
        auto fill = r.withY (r.getBottom() - h).withHeight (h);

        juce::ColourGradient grad (redColour, fill.getCentreX(), fill.getY(), greenColour, fill.getCentreX(), fill.getBottom(), false);
        grad.addColour (0.75, yellowColour);
        g.setGradientFill (grad);
        g.fillRect (fill);
        g.setColour (dimColour);
        g.drawRect (r, 1.0f);
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        text (g, name, { r.getX(), r.getBottom() + 2.0f, r.getWidth(), 12.0f }, juce::Justification::centred);
        text (g, juce::String (db, 1), { r.getX(), r.getY() - 13.0f, r.getWidth(), 12.0f }, juce::Justification::centred);
    }

    CathodeDriftAudioProcessor& proc;
};

// --- LedView: metnings-LEDs per trinn + ceiling ------------------------------
class LedView final : public juce::Component
{
public:
    explicit LedView (CathodeDriftAudioProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.fillAll (panelColour);
        g.setColour (dimColour);
        g.drawRect (b, 1.0f);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        text (g, "METNING / CEILING", b.removeFromTop (14.0f), juce::Justification::centred);

        auto row = b.reduced (6.0f);
        const char* names[4] = { "PREAMP", "TRINN B", "TRINN C", "CEILING" };
        const float sat[3] = { proc.stageSaturation[0].load(), proc.stageSaturation[1].load(), proc.stageSaturation[2].load() };
        const float ceilHit = proc.outputCeilingHit.load();

        for (int i = 0; i < 4; ++i)
        {
            auto cell = row.removeFromLeft (row.getWidth() / 4.0f).reduced (3.0f);
            const float v = i < 3 ? sat[i] : ceilHit;
            juce::Colour c = v < 0.4f ? greenColour : (v < 0.8f ? yellowColour : redColour);
            if (i == 3 && v < 0.02f)
                c = dimColour;
            g.setColour (c.withAlpha (0.25f + 0.75f * juce::jlimit (0.0f, 1.0f, v)));
            g.fillEllipse (cell.getCentreX() - 7.0f, cell.getY() + 2.0f, 14.0f, 14.0f);
            g.setColour (dimColour);
            g.setFont (juce::Font (juce::FontOptions (9.0f)));
            text (g, names[i], { cell.getX(), cell.getY() + 20.0f, cell.getWidth(), 12.0f }, juce::Justification::centred);
        }
    }

private:
    CathodeDriftAudioProcessor& proc;
};

// --- DriftView: strip-chart over drift-LFO -----------------------------------
class DriftView final : public juce::Component
{
public:
    explicit DriftView (CathodeDriftAudioProcessor& p) : proc (p) {}

    void pushSample()
    {
        history.push_back (proc.driftValue.load());
        if (history.size() > 240)
            history.pop_front();
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.fillAll (panelColour);
        g.setColour (dimColour);
        g.drawRect (b, 1.0f);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        auto title = b.removeFromTop (14.0f);
        text (g, "TERMISK DRIFT", title, juce::Justification::left);
        g.setFont (juce::Font (juce::FontOptions (10.0f)));
        text (g, juce::String (param (proc, CathodeDriftParams::driftRate), 2) + " Hz  "
           + juce::String (int (param (proc, CathodeDriftParams::driftDepth) * 100.0f)) + " %",
           title, juce::Justification::right);

        auto plot = b.reduced (4.0f);
        const float midY = plot.getCentreY();
        g.setColour (dimColour);
        g.drawHorizontalLine (juce::roundToInt (midY), plot.getX(), plot.getRight());

        g.setColour (amberColour);
        juce::Path path;
        for (size_t i = 0; i < history.size(); ++i)
        {
            const float x = plot.getX() + plot.getWidth() * float (i) / 239.0f;
            const float y = midY - juce::jlimit (-1.0f, 1.0f, history[i]) * plot.getHeight() * 0.45f;
            if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
        }
        g.strokePath (path, juce::PathStrokeType (1.2f));
    }

private:
    CathodeDriftAudioProcessor& proc;
    std::deque<float> history;
};

// --- BandView: multibånd — vekt (kontur) og energi (fylt) per bånd -----------
class BandView final : public juce::Component
{
public:
    explicit BandView (CathodeDriftAudioProcessor& p) : proc (p) {}

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.fillAll (panelColour);
        g.setColour (dimColour);
        g.drawRect (b, 1.0f);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        text (g, "MULTIBÅND  (200 Hz / 2 kHz)", b.removeFromTop (14.0f), juce::Justification::centred);

        auto row = b.reduced (6.0f);
        const char* names[3] = { "LOW", "MID", "HIGH" };
        const char* ids[3] = { CathodeDriftParams::bandLow, CathodeDriftParams::bandMid, CathodeDriftParams::bandHigh };
        const bool on = param (proc, CathodeDriftParams::multiband) > 0.5f;

        for (int i = 0; i < 3; ++i)
        {
            auto cell = row.removeFromLeft (row.getWidth() / 3.0f).reduced (4.0f);
            const float w = on ? param (proc, ids[i]) : 0.0f;
            const float e = juce::jlimit (0.0f, 1.0f, (proc.bandDb[i].load() + 60.0f) / 60.0f);

            g.setColour (dimColour);
            g.drawRect (cell, 1.0f);
            // energi (fylt, grønn->rød etter nivå)
            const float eh = cell.getHeight() * e;
            g.setColour (e > 0.85f ? redColour : (e > 0.6f ? yellowColour : greenColour));
            g.fillRect (cell.withY (cell.getBottom() - eh).withHeight (eh));
            // vekt (amber kontur)
            const float wh = cell.getHeight() * w;
            g.setColour (amberColour);
            g.drawRect (cell.withY (cell.getBottom() - wh).withHeight (wh), 2.0f);
            g.setFont (juce::Font (juce::FontOptions (9.0f)));
            text (g, names[i], { cell.getX(), cell.getBottom() + 2.0f, cell.getWidth(), 12.0f }, juce::Justification::centred);
        }
    }

private:
    CathodeDriftAudioProcessor& proc;
};
} // namespace

CathodeDriftEditor::CathodeDriftEditor (CathodeDriftAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    titleLabel.setText ("CATHODE DRIFT", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (juce::FontOptions (22.0f).withStyle ("Bold")));
    titleLabel.setColour (juce::Label::textColourId, amberColour);
    addAndMakeVisible (titleLabel);

    presetBox.addItemList ([&] { juce::StringArray names; for (int i = 0; i < proc.getNumPrograms(); ++i) names.add (proc.getProgramName (i)); return names; }(), 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [&] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    // visninger
    scopeView  = std::make_unique<ScopeView> (proc);
    curveView  = std::make_unique<CurveView> (proc);
    meterView  = std::make_unique<MeterView> (proc);
    ledView    = std::make_unique<LedView> (proc);
    driftView  = std::make_unique<DriftView> (proc);
    bandView   = std::make_unique<BandView> (proc);
    for (auto* v : { scopeView.get(), curveView.get(), meterView.get(), ledView.get(), driftView.get(), bandView.get() })
        addAndMakeVisible (v);

    // kontroller: 20 parametere
    addKnob (CathodeDriftParams::inputTrim, "Input Trim");
    addKnob (CathodeDriftParams::drive, "Drive");
    addKnob (CathodeDriftParams::driveBoost, "Boost");
    addKnob (CathodeDriftParams::bias, "Bias");
    addToggle (CathodeDriftParams::trinnB, "Trinn B");
    addKnob (CathodeDriftParams::trinnBDrive, "B Drive");
    addChoice (CathodeDriftParams::trinnBCurve, "B Kurve");
    addToggle (CathodeDriftParams::trinnC, "Trinn C");
    addKnob (CathodeDriftParams::trinnCDrive, "C Drive");
    addChoice (CathodeDriftParams::trinnCCurve, "C Kurve");
    addKnob (CathodeDriftParams::driftDepth, "Drift Dybde");
    addKnob (CathodeDriftParams::driftRate, "Drift Rate");
    addToggle (CathodeDriftParams::multiband, "Multiband");
    addKnob (CathodeDriftParams::bandLow, "Low");
    addKnob (CathodeDriftParams::bandMid, "Mid");
    addKnob (CathodeDriftParams::bandHigh, "High");
    addToggle (CathodeDriftParams::autoComp, "Auto Comp");
    addKnob (CathodeDriftParams::makeupManual, "Makeup");
    addKnob (CathodeDriftParams::outTrim, "Out Trim");
    addKnob (CathodeDriftParams::ceiling, "Ceiling");

    setSize (1120, 660); // til slutt: utløser resized() når alle komponenter finnes
    startTimerHz (30);
}

CathodeDriftEditor::~CathodeDriftEditor() { stopTimer(); }

void CathodeDriftEditor::addKnob (const char* paramId, const juce::String& labelText)
{
    auto slider = std::make_unique<juce::Slider> (juce::Slider::RotaryVerticalDrag, juce::Slider::TextBoxBelow);
    slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 64, 14);
    slider->setColour (juce::Slider::rotarySliderFillColourId, amberColour);
    slider->setColour (juce::Slider::thumbColourId, amberColour);
    sliderAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            proc.apvts, paramId, *slider));
    auto lbl = std::make_unique<juce::Label> (juce::String(), labelText);
    lbl->setJustificationType (juce::Justification::centred);
    lbl->setColour (juce::Label::textColourId, dimColour);
    lbl->setFont (juce::Font (juce::FontOptions (10.0f)));
    addAndMakeVisible (*slider);
    addAndMakeVisible (*lbl);
    controlCells.push_back ({ slider.get(), lbl.get() });
    sliders.push_back (std::move (slider));
    labels.push_back (std::move (lbl));
}

void CathodeDriftEditor::addToggle (const char* paramId, const juce::String& labelText)
{
    auto btn = std::make_unique<juce::ToggleButton> (labelText);
    btn->setColour (juce::ToggleButton::textColourId, dimColour);
    btn->setColour (juce::ToggleButton::tickColourId, amberColour);
    if (proc.apvts.getParameter (paramId) != nullptr)
        buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
            proc.apvts, paramId, *btn));
    addAndMakeVisible (*btn);
    controlCells.push_back ({ btn.get(), nullptr });
    toggles.push_back (std::move (btn));
}

void CathodeDriftEditor::addChoice (const char* paramId, const juce::String& labelText)
{
    auto combo = std::make_unique<juce::ComboBox>();
    if (auto* param = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
        combo->addItemList (param->choices, 1);
    combo->setColour (juce::ComboBox::backgroundColourId, panelColour);
    combo->setColour (juce::ComboBox::textColourId, amberColour);
    if (proc.apvts.getParameter (paramId) != nullptr)
        comboAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (
            proc.apvts, paramId, *combo));
    auto lbl = std::make_unique<juce::Label> (juce::String(), labelText);
    lbl->setJustificationType (juce::Justification::centred);
    lbl->setColour (juce::Label::textColourId, dimColour);
    lbl->setFont (juce::Font (juce::FontOptions (10.0f)));
    addAndMakeVisible (*combo);
    addAndMakeVisible (*lbl);
    controlCells.push_back ({ combo.get(), lbl.get() });
    combos.push_back (std::move (combo));
    labels.push_back (std::move (lbl));
}

void CathodeDriftEditor::paint (juce::Graphics& g)
{
    g.fillAll (bgColour);
}

void CathodeDriftEditor::resized()
{
    auto r = getLocalBounds().reduced (8);

    auto top = r.removeFromTop (34);
    titleLabel.setBounds (top.removeFromLeft (220));
    presetBox.setBounds (top.removeFromRight (200).reduced (4));

    // venstre kolonne: visninger
    auto left = r.removeFromLeft (330);
    scopeView->setBounds (left.removeFromTop (130));
    left.removeFromTop (4);
    curveView->setBounds (left.removeFromTop (150));
    left.removeFromTop (4);
    auto meterRow = left.removeFromTop (110);
    meterView->setBounds (meterRow.removeFromLeft (80));
    ledView->setBounds (meterRow);
    left.removeFromTop (4);
    driftView->setBounds (left.removeFromTop (70));
    left.removeFromTop (4);
    bandView->setBounds (left);

    // kontrollrutenett: 5 kolonner x 4 rader
    auto grid = r.reduced (4);
    const int cols = 5, rows = 4;
    const int cellW = grid.getWidth() / cols;
    const int cellH = grid.getHeight() / rows;

    auto place = [&] (juce::Component& c, juce::Component* lbl, int index)
    {
        auto cell = juce::Rectangle<int> (grid.getX() + cellW * (index % cols),
                                          grid.getY() + cellH * (index / cols), cellW, cellH).reduced (2);
        if (lbl != nullptr)
        {
            lbl->setBounds (cell.removeFromBottom (14));
            c.setBounds (cell);
        }
        else
        {
            c.setBounds (cell);
        }
    };

    int idx = 0;
    for (auto& cell : controlCells) { place (*cell.first, cell.second, idx); ++idx; }
}

void CathodeDriftEditor::timerCallback()
{
    if (auto* dv = dynamic_cast<DriftView*> (driftView.get()))
        dv->pushSample();

    const int hostProgram = proc.getCurrentProgram();
    if (presetBox.getSelectedId() != hostProgram + 1)
        presetBox.setSelectedId (hostProgram + 1, juce::dontSendNotification);

    for (auto* v : { scopeView.get(), curveView.get(), meterView.get(), ledView.get(), driftView.get(), bandView.get() })
        v->repaint();
}
