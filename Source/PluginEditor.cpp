#include "PluginEditor.h"
#include "dsp/TriodeStage.h"
#include "dsp/WaveshaperStage.h"

namespace
{
const juce::Colour bgColour      { 26, 24, 22 };
const juce::Colour panelColour   { 38, 35, 32 };
const juce::Colour amberColour   { 255, 176, 66 };
const juce::Colour dimColour     { 130, 120, 110 };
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

// Lytter som viser tooltips i statuslinjen nederst
class HoverListenerImpl : public juce::MouseListener
{
public:
    explicit HoverListenerImpl (CathodeDriftEditor& e) : ed (e) {}
    void mouseEnter (const juce::MouseEvent& e) override
    {
        if (e.eventComponent != nullptr)
            ed.setStatus (e.eventComponent->getProperties()
                              .getWithDefault ("cathodeTip", juce::String()).toString());
    }
private:
    CathodeDriftEditor& ed;
};

// Større fonter overalt i plugin-vinduet
struct BigFonts final : juce::LookAndFeel_V4
{
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (14.0f)); }
    juce::Font getComboBoxFont (juce::ComboBox&) override         { return juce::Font (juce::FontOptions (14.0f)); }
    juce::Font getSliderPopupFont (juce::Slider&) override        { return juce::Font (juce::FontOptions (13.0f)); }
    juce::Font getPopupMenuFont() override                         { return juce::Font (juce::FontOptions (14.0f)); }
};

// Knapp som viser nåværende kurvevalg og blar videre ved klikk (tanh -> asym -> hard -> fold)
class CycleButton final : public juce::TextButton
{
public:
    CycleButton (CathodeDriftAudioProcessor& p, const char* id) : proc (p), paramId (id)
    {
        setColour (juce::TextButton::buttonColourId, bgColour);
        setColour (juce::TextButton::textColourOffId, amberColour);
        onClick = [this]
        {
            if (auto* cp = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
            {
                const int n = juce::jmax (1, cp->choices.size());
                const int next = (cp->getIndex() + 1) % n;
                cp->setValueNotifyingHost (cp->convertTo0to1 (float (next)));
            }
        };
        sync();
    }

    void sync()
    {
        if (auto* cp = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (paramId)))
            setButtonText (cp->choices[cp->getIndex()]);
    }

private:
    CathodeDriftAudioProcessor& proc;
    juce::String paramId;
};

} // midlertidig ut av anonymous namespace for StagePanel

// Panel for ett ledd i signalkjeden: ramme + overskrift + stablede kontroller
class StagePanel final : public juce::Component
{
public:
    StagePanel (juce::String titleText, juce::Colour accent) : title (std::move (titleText)), accentColour (accent) {}

    void addControl (juce::Component& c, juce::Label* lbl) { cells.push_back ({ &c, lbl }); }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds().toFloat();
        g.setColour (panelColour);
        g.fillRoundedRectangle (b, 8.0f);
        g.setColour (accentColour.withAlpha (0.6f));
        g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.5f);

        auto header = b.removeFromTop (26.0f).reduced (4.0f);
        g.setColour (accentColour);
        g.setFont (juce::Font (juce::FontOptions (13.0f).withStyle ("Bold")));
        text (g, title, header, juce::Justification::centred);
        g.setColour (accentColour.withAlpha (0.4f));
        g.drawHorizontalLine (juce::roundToInt (b.getY() + 26.0f), b.getX() + 6.0f, b.getRight() - 6.0f);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (4).withY (getLocalBounds().getY() + 28)
                                     .withHeight (getLocalBounds().getHeight() - 32);
        const int n = juce::jmax (1, (int) cells.size());
        const int cellH = juce::jmin (r.getHeight() / n, 120); // kompakt celle, gruppen sentreres
        const int y0 = r.getY() + (r.getHeight() - cellH * n) / 2;
        int idx = 0;
        for (auto& cell : cells)
        {
            auto c = juce::Rectangle<int> (r.getX(), y0 + cellH * idx, r.getWidth(), cellH).reduced (2);
            ++idx;
            if (cell.second != nullptr)
            {
                cell.second->setBounds (c.removeFromBottom (16));
                if (dynamic_cast<juce::Slider*> (cell.first) != nullptr)
                    cell.first->setBounds (c);
                else // kurve-knapp: kompakt
                    cell.first->setBounds (c.withSizeKeepingCentre (juce::jmin (c.getWidth(), 110),
                                                                    juce::jmin (c.getHeight(), 34)));
            }
            else // toggle: kompakt, sentrert
            {
                cell.first->setBounds (c.withSizeKeepingCentre (juce::jmin (c.getWidth(), 140),
                                                                juce::jmin (c.getHeight(), 32)));
            }
        }
    }

private:
    juce::String title;
    juce::Colour accentColour;
    std::vector<std::pair<juce::Component*, juce::Label*>> cells;
};

namespace
{
// --- Monitor-visninger (venstre kolonne) -------------------------------------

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
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        text (g, "IN / OUT", b.removeFromTop (18.0f), juce::Justification::left);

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

        drawWave (0, dimColour);
        drawWave (1, amberColour);
    }

private:
    CathodeDriftAudioProcessor& proc;
};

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
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        text (g, "CURVES (preamp/B/C)", b.removeFromTop (18.0f), juce::Justification::left);

        auto plot = b.reduced (6.0f);
        const float midX = plot.getCentreX();
        const float midY = plot.getCentreY();
        const float sx = plot.getWidth() * 0.5f / 2.0f;
        const float sy = plot.getHeight() * 0.5f / 2.0f;

        g.setColour (dimColour);
        g.drawHorizontalLine (juce::roundToInt (midY), plot.getX(), plot.getRight());
        g.drawVerticalLine (juce::roundToInt (midX), plot.getY(), plot.getBottom());
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        text (g, "-2", { plot.getX(), plot.getBottom() - 14.0f, 16.0f, 14.0f }, juce::Justification::left);
        text (g, "+2", { plot.getRight() - 18.0f, plot.getBottom() - 14.0f, 18.0f, 14.0f }, juce::Justification::right);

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

        // ghost-referanse: preamp-kurven ved bias=0 (stiplet) — viser tydelig hva bias flytter på
        drawCurve (amberColour.withAlpha (0.30f), [&] (float x) { return TriodeStage::plotTransfer (x, drive, boost, 0.0f); });
        drawCurve (amberColour, [&] (float x) { return TriodeStage::plotTransfer (x, drive, boost, bias); });

        // kne-markør: første x der kurven forlater det lineare området (der bias flytter kneet)
        {
            float maxY = 0.0f;
            for (int i = 0; i <= 200; ++i)
                maxY = std::max (maxY, std::abs (TriodeStage::plotTransfer (-2.0f + 4.0f * i / 200.0f, drive, boost, bias)));
            for (int i = 0; i <= 200; ++i)
            {
                const float x = -2.0f + 4.0f * i / 200.0f;
                if (std::abs (TriodeStage::plotTransfer (x, drive, boost, bias)) > 0.15f * maxY)
                {
                    g.setColour (amberColour.withAlpha (0.55f));
                    g.drawLine (midX + x * sx, plot.getY(), midX + x * sx, plot.getBottom(), 0.8f);
                    break;
                }
            }
        }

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
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        text (g, "LEVEL dB", b.removeFromTop (18.0f), juce::Justification::centred);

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
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
        text (g, name, { r.getX(), r.getBottom() + 2.0f, r.getWidth(), 14.0f }, juce::Justification::centred);
        text (g, juce::String (db, 1), { r.getX(), r.getY() - 2.0f, r.getWidth(), 14.0f }, juce::Justification::centred);
    }

    CathodeDriftAudioProcessor& proc;
};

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
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        text (g, "SAT / CEILING", b.removeFromTop (18.0f), juce::Justification::centred);

        auto row = b.reduced (6.0f);
        const char* names[4] = { "PRE", "B", "C", "CEIL" };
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
            const float ledSize = juce::jmin (16.0f, cell.getWidth() * 0.4f);
            g.fillEllipse (cell.getCentreX() - ledSize * 0.5f, cell.getY() + 2.0f, ledSize, ledSize);
            g.setColour (dimColour);
            g.setFont (juce::Font (juce::FontOptions (11.0f)));
            text (g, names[i], { cell.getX(), cell.getY() + 22.0f, cell.getWidth(), 14.0f }, juce::Justification::centred);
        }
    }

private:
    CathodeDriftAudioProcessor& proc;
};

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
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        auto title = b.removeFromTop (18.0f);
        text (g, "DRIFT", title, juce::Justification::left);
        g.setFont (juce::Font (juce::FontOptions (11.0f)));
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
        g.setFont (juce::Font (juce::FontOptions (13.0f)));
        text (g, "BANDS 200Hz/2kHz", b.removeFromTop (18.0f), juce::Justification::centred);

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
            const float eh = cell.getHeight() * e;
            g.setColour (e > 0.85f ? redColour : (e > 0.6f ? yellowColour : greenColour));
            g.fillRect (cell.withY (cell.getBottom() - eh).withHeight (eh));
            const float wh = cell.getHeight() * w;
            g.setColour (amberColour);
            g.drawRect (cell.withY (cell.getBottom() - wh).withHeight (wh), 2.0f);
            g.setFont (juce::Font (juce::FontOptions (11.0f)));
            text (g, names[i], { cell.getX(), cell.getBottom() + 2.0f, cell.getWidth(), 14.0f }, juce::Justification::centred);
        }
    }

private:
    CathodeDriftAudioProcessor& proc;
};
} // namespace

CathodeDriftEditor::CathodeDriftEditor (CathodeDriftAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    laf = std::make_unique<BigFonts>();
    setLookAndFeel (laf.get());

    hoverListener = std::make_unique<HoverListenerImpl> (*this);

    statusLabel.setText ("Hover a control for a short explanation.", juce::dontSendNotification);
    statusLabel.setColour (juce::Label::textColourId, dimColour);
    statusLabel.setFont (juce::Font (juce::FontOptions (12.0f)));
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (statusLabel);

    titleLabel.setText ("CATHODE DRIFT", juce::dontSendNotification);
    titleLabel.setFont (juce::Font (juce::FontOptions (26.0f).withStyle ("Bold")));
    titleLabel.setColour (juce::Label::textColourId, amberColour);
    addAndMakeVisible (titleLabel);

    juce::StringArray names;
    for (int i = 0; i < proc.getNumPrograms(); ++i)
        names.add (proc.getProgramName (i));
    presetBox.addItemList (names, 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [&] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    presetBox.setColour (juce::ComboBox::backgroundColourId, panelColour);
    presetBox.setColour (juce::ComboBox::textColourId, amberColour);
    addAndMakeVisible (presetBox);
    watch (presetBox, "Factory presets. The first six are the original starters; Meltdown, Foldback and Iron Wall are extreme.");

    // monitor-visninger (venstre kolonne)
    scopeView  = std::make_unique<ScopeView> (proc);
    curveView  = std::make_unique<CurveView> (proc);
    meterView  = std::make_unique<MeterView> (proc);
    ledView    = std::make_unique<LedView> (proc);
    driftView  = std::make_unique<DriftView> (proc);
    bandView   = std::make_unique<BandView> (proc);
    for (auto* v : { scopeView.get(), curveView.get(), meterView.get(), ledView.get(), driftView.get(), bandView.get() })
        addAndMakeVisible (v);
    watch (*scopeView,  "Waveform: input (grey) vs output (amber).");
    watch (*curveView,  "Transfer curves: preamp (amber), stage B (cyan), stage C (magenta). Updates live with drive/boost/bias/curve.");
    watch (*meterView,  "Input / output RMS level in dBFS.");
    watch (*ledView,    "Saturation per stage (green/yellow/red) and ceiling activity.");
    watch (*driftView,  "Thermal drift: slow bias modulation LFO over time.");
    watch (*bandView,   "Band weights (amber outline) and band energy (fill). Crossovers at 200 Hz / 2 kHz.");

    // signalkjede-paneler, venstre -> høyre i signalflytens rekkefølge
    auto makePanel = [&] (const char* title, juce::Colour accent)
    {
        auto panel = std::make_unique<StagePanel> (title, accent);
        auto* raw = panel.get();
        addAndMakeVisible (*raw);
        panels.push_back (std::move (panel));
        return raw;
    };

    auto* pIn   = makePanel ("IN",       dimColour);
    auto* pPre  = makePanel ("PREAMP",   amberColour);
    auto* pB    = makePanel ("STAGE B",  cyanColour);
    auto* pC    = makePanel ("STAGE C",  magentaColour);
    auto* pDrift= makePanel ("DRIFT",    amberColour);
    auto* pMb   = makePanel ("BANDS",    greenColour);
    auto* pTone = makePanel ("TONE",     yellowColour);
    auto* pComp = makePanel ("COMP",     redColour);
    auto* pOut  = makePanel ("OUT",      dimColour);

    addKnob   (*pIn,    CathodeDriftParams::inputTrim, "Trim",
              "Input gain, -24..+24 dB. Reference level is -18 dBFS RMS.");
    addKnob   (*pPre,   CathodeDriftParams::drive, "Drive",
              "Preamp drive 0..1 (= 0..+36 dB). Pure tone shaping - output level is auto-compensated.");
    addKnob   (*pPre,   CathodeDriftParams::driveBoost, "Boost",
              "EXTREME: +0..+24 dB extra drive on all stages (up to +60 dB total). Level stays matched.");
    addKnob   (*pPre,   CathodeDriftParams::blendPre, "Blend",
              "Preamp wet/dry mix: 1 = full tube saturation, 0 = dry. Lower values keep pick attack/transients through heavy drive.");
    addKnob   (*pPre,   CathodeDriftParams::bias, "Bias",
              "Grid bias -1..+1 (over-physical negative values allowed). Shifts the operating point and asymmetry.");
    addToggle (*pB,     CathodeDriftParams::trinnB, "ON",
              "Enable waveshaper stage B.");
    addKnob   (*pB,     CathodeDriftParams::trinnBDrive, "Drive",
              "Stage B drive 0..1 (= 0..+24 dB).");
    addKnob   (*pB,     CathodeDriftParams::blendB, "Blend",
              "Stage B wet/dry mix: 1 = full waveshaper, lower keeps transients.");
    addCycle  (*pB,     CathodeDriftParams::trinnBCurve, "Curve",
              "Stage B curve - click to cycle: tanh / asym / hard / fold / rect / diode.");
    addToggle (*pC,     CathodeDriftParams::trinnC, "ON",
              "Enable waveshaper stage C.");
    addKnob   (*pC,     CathodeDriftParams::trinnCDrive, "Drive",
              "Stage C drive 0..1 (= 0..+24 dB).");
    addKnob   (*pC,     CathodeDriftParams::blendC, "Blend",
              "Stage C wet/dry mix: 1 = full waveshaper, lower keeps transients.");
    addCycle  (*pC,     CathodeDriftParams::trinnCCurve, "Curve",
              "Stage C curve - click to cycle: tanh / asym / hard / fold / rect / diode.");
    addKnob   (*pDrift, CathodeDriftParams::driftDepth, "Depth",
              "Thermal drift depth 0-100%: each active stage's bias/drive slowly wobbles (tube 'warming up'). Full depth = full bias swing.");
    addKnob   (*pDrift, CathodeDriftParams::driftRate, "Rate",
              "Drift speed 0.01-5 Hz.");
    addToggle (*pMb,    CathodeDriftParams::multiband, "ON",
              "Enable 3-band saturation (Linkwitz-Riley crossovers at 200 Hz / 2 kHz).");
    addKnob   (*pMb,    CathodeDriftParams::bandLow, "Low",
              "Saturation weight for the low band (below 200 Hz).");
    addKnob   (*pMb,    CathodeDriftParams::bandMid, "Mid",
              "Saturation weight for the mid band (200 Hz - 2 kHz).");
    addKnob   (*pMb,    CathodeDriftParams::bandHigh, "High",
              "Saturation weight for the high band (above 2 kHz).");
    addToggle (*pOut,   CathodeDriftParams::autoComp, "Auto",
              "Auto gain compensation: matches output short-term RMS to input (~300 ms). Drive stays a pure tone parameter.");
    addKnob   (*pOut,   CathodeDriftParams::makeupManual, "Makeup",
              "Manual makeup gain -24..+24 dB, used when Auto is off.");
    addKnob   (*pTone,  CathodeDriftParams::toneLow, "LowCut",
              "High-pass filter after saturation, 20 Hz - 2 kHz. Tightens the low end of extreme settings. Default 20 Hz = off.");
    addKnob   (*pTone,  CathodeDriftParams::toneHigh, "HighCut",
              "Low-pass filter after saturation, 1 - 20 kHz. Tames harshness/fizz in the top. Default 20 kHz = off.");
    addKnob   (*pComp,  CathodeDriftParams::compThresh, "Thresh",
              "Compressor threshold -60..-6 dBFS. Above it, the signal is pulled down. Default -60 = off.");
    addKnob   (*pComp,  CathodeDriftParams::compRatio, "Ratio",
              "Compressor ratio 1:1 - 20:1. Default 1 = off (transparent).");
    addKnob   (*pOut,   CathodeDriftParams::outTrim, "Trim",
              "Output trim -24..+12 dB (after the ceiling limiter).");
    addKnob   (*pOut,   CathodeDriftParams::ceiling, "Ceiling",
              "Output ceiling, always-on soft-knee limiter ending exactly at the ceiling (default -0.3 dBFS).");

    setSize (1300, 744); // til slutt: utløser resized() når alle komponenter finnes
    startTimerHz (30);
}

CathodeDriftEditor::~CathodeDriftEditor() { stopTimer(); setLookAndFeel (nullptr); }

void CathodeDriftEditor::addKnob (StagePanel& panel, const char* paramId, const juce::String& labelText, const juce::String& tip)
{
    auto slider = std::make_unique<juce::Slider> (juce::Slider::RotaryVerticalDrag, juce::Slider::TextBoxBelow);
    slider->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 18);
    slider->setColour (juce::Slider::rotarySliderFillColourId, amberColour);
    slider->setColour (juce::Slider::thumbColourId, amberColour);
    slider->setColour (juce::Slider::textBoxTextColourId, amberColour);
    slider->setColour (juce::Slider::textBoxBackgroundColourId, bgColour);
    slider->setColour (juce::Slider::textBoxOutlineColourId, dimColour);
    sliderAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        proc.apvts, paramId, *slider));
    auto lbl = std::make_unique<juce::Label> (juce::String(), labelText);
    lbl->setJustificationType (juce::Justification::centred);
    lbl->setColour (juce::Label::textColourId, dimColour);
    lbl->setFont (juce::Font (juce::FontOptions (11.0f)));
    panel.addAndMakeVisible (*slider);
    panel.addAndMakeVisible (*lbl);
    panel.addControl (*slider, lbl.get());
    watch (*slider, tip);
    watch (*lbl, tip);
    sliders.push_back (std::move (slider));
    labels.push_back (std::move (lbl));
}

void CathodeDriftEditor::addToggle (StagePanel& panel, const char* paramId, const juce::String& labelText, const juce::String& tip)
{
    auto btn = std::make_unique<juce::ToggleButton> (labelText);
    btn->setColour (juce::ToggleButton::textColourId, dimColour);
    btn->setColour (juce::ToggleButton::tickColourId, amberColour);
    buttonAttachments.push_back (std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (
        proc.apvts, paramId, *btn));
    panel.addAndMakeVisible (*btn);
    panel.addControl (*btn, nullptr);
    watch (*btn, tip);
    toggles.push_back (std::move (btn));
}

void CathodeDriftEditor::addCycle (StagePanel& panel, const char* paramId, const juce::String& labelText, const juce::String& tip)
{
    auto btn = std::make_unique<CycleButton> (proc, paramId);
    auto lbl = std::make_unique<juce::Label> (juce::String(), labelText);
    lbl->setJustificationType (juce::Justification::centred);
    lbl->setColour (juce::Label::textColourId, dimColour);
    lbl->setFont (juce::Font (juce::FontOptions (11.0f)));
    panel.addAndMakeVisible (*btn);
    panel.addAndMakeVisible (*lbl);
    panel.addControl (*btn, lbl.get());
    watch (*btn, tip);
    watch (*lbl, tip);
    cycles.push_back (std::move (btn));
    labels.push_back (std::move (lbl));
}

void CathodeDriftEditor::watch (juce::Component& c, const juce::String& tip)
{
    c.getProperties().set ("cathodeTip", tip);
    c.addMouseListener (hoverListener.get(), false);
}

void CathodeDriftEditor::setStatus (const juce::String& s)
{
    if (s.isNotEmpty())
        statusLabel.setText (s, juce::dontSendNotification);
}

void CathodeDriftEditor::paint (juce::Graphics& g)
{
    g.fillAll (bgColour);
}

void CathodeDriftEditor::resized()
{
    auto r = getLocalBounds().reduced (8);

    statusLabel.setBounds (r.removeFromBottom (24).reduced (6, 2));

    auto top = r.removeFromTop (40);
    titleLabel.setBounds (top.removeFromLeft (260));
    presetBox.setBounds (top.removeFromRight (220).reduced (5));

    // venstre: monitor-kolonne
    auto left = r.removeFromLeft (340);
    scopeView->setBounds (left.removeFromTop (130));
    left.removeFromTop (4);
    curveView->setBounds (left.removeFromTop (150));
    left.removeFromTop (4);
    auto meterRow = left.removeFromTop (120);
    meterView->setBounds (meterRow.removeFromLeft (90));
    ledView->setBounds (meterRow);
    left.removeFromTop (4);
    driftView->setBounds (left.removeFromTop (80));
    left.removeFromTop (4);
    bandView->setBounds (left);

    // høyre: signalkjede-paneler i rekkefølge
    auto chain = r.reduced (2);
    const int n = (int) panels.size();
    const int gap = 6;
    const int pw = (chain.getWidth() - gap * (n - 1)) / n;
    for (int i = 0; i < n; ++i)
        panels[size_t (i)]->setBounds (chain.withX (chain.getX() + i * (pw + gap)).withWidth (pw));
}

void CathodeDriftEditor::timerCallback()
{
    if (auto* dv = dynamic_cast<DriftView*> (driftView.get()))
        dv->pushSample();

    for (auto& c : cycles)
        if (auto* cb = dynamic_cast<CycleButton*> (c.get()))
            cb->sync();

    const int hostProgram = proc.getCurrentProgram();
    if (presetBox.getSelectedId() != hostProgram + 1)
        presetBox.setSelectedId (hostProgram + 1, juce::dontSendNotification);

    for (auto* v : { scopeView.get(), curveView.get(), meterView.get(), ledView.get(), driftView.get(), bandView.get() })
        v->repaint();
}
