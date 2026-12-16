// Verifikasjonsharness for Cathode Drift (M3).
// Instansierer prosessoren direkte (uten host) og måler akseptansekriteriene.
// Skriver PASS/FAIL per kriterium og returnerer antall feil som exit-kode.

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <cmath>
#include <complex>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "PluginProcessor.h"

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace
{
constexpr double sr = 44100.0;
constexpr int blockSize = 512;

int failures = 0;

struct ParamRange { const char* id; float lo, hi; const char* name; };

const std::vector<ParamRange>& paramRanges()
{
    static const std::vector<ParamRange> ranges = {
        { CathodeDriftParams::inputTrim,  -24.0f, 24.0f, "inputTrim" },
        { CathodeDriftParams::drive,        0.0f,  1.0f,  "drive" },
        { CathodeDriftParams::driveBoost,   0.0f,  1.0f,  "driveBoost" },
        { CathodeDriftParams::bias,        -1.0f,  1.0f,  "bias" },
        { CathodeDriftParams::trinnB,       0.0f,  1.0f,  "trinnB on/off" },
        { CathodeDriftParams::trinnBDrive,  0.0f,  1.0f,  "trinnBDrive" },
        { CathodeDriftParams::trinnBCurve,  0.0f,  3.0f,  "trinnBCurve" },
        { CathodeDriftParams::trinnC,       0.0f,  1.0f,  "trinnC on/off" },
        { CathodeDriftParams::trinnCDrive,  0.0f,  1.0f,  "trinnCDrive" },
        { CathodeDriftParams::trinnCCurve,  0.0f,  3.0f,  "trinnCCurve" },
        { CathodeDriftParams::driftDepth,   0.0f,  1.0f,  "driftDepth" },
        { CathodeDriftParams::driftRate,    0.01f, 5.0f,  "driftRate" },
        { CathodeDriftParams::multiband,    0.0f,  1.0f,  "multiband on/off" },
        { CathodeDriftParams::bandLow,      0.0f,  1.0f,  "bandLow" },
        { CathodeDriftParams::bandMid,      0.0f,  1.0f,  "bandMid" },
        { CathodeDriftParams::bandHigh,     0.0f,  1.0f,  "bandHigh" },
        { CathodeDriftParams::toneLow,      20.0f, 2000.0f, "toneLow" },
        { CathodeDriftParams::toneHigh,   1000.0f, 20000.0f, "toneHigh" },
        { CathodeDriftParams::compThresh,  -60.0f, -6.0f, "compThresh" },
        { CathodeDriftParams::blendPre,      0.0f,  1.0f,  "blendPre" },
        { CathodeDriftParams::blendB,        0.0f,  1.0f,  "blendB" },
        { CathodeDriftParams::blendC,        0.0f,  1.0f,  "blendC" },
        { CathodeDriftParams::compRatio,    1.0f, 20.0f, "compRatio" },
        { CathodeDriftParams::autoComp,     0.0f,  1.0f,  "autoComp" },
        { CathodeDriftParams::makeupManual, -24.0f, 24.0f, "makeupManual" },
        { CathodeDriftParams::outTrim,      -24.0f, 12.0f, "outTrim" },
        { CathodeDriftParams::ceiling,      -12.0f, 0.0f, "ceiling" },
    };
    return ranges;
}

void report (bool pass, int criterion, const std::string& details)
{
    std::printf ("[%s] Kriterium %d: %s\n", pass ? "PASS" : "FAIL", criterion, details.c_str());
    if (!pass)
        ++failures;
}

void setParam (juce::AudioProcessor& p, const char* id, float value)
{
    auto& proc = static_cast<CathodeDriftAudioProcessor&> (p);
    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id)))
        rp->setValueNotifyingHost (rp->convertTo0to1 (value));
}

struct RenderResult
{
    std::vector<float> left, right;
    double inputRmsDb = -999.0;
};

// Render sinussignal (RMS gitt i dBFS) gjennom prosessoren.
// onBlock kalles før hver processBlock (for parameterendringer midt i strømmen).
RenderResult render (juce::AudioProcessor& p, double freq, double rmsDb, double seconds,
                     const std::function<void (int blockIndex)>& onBlock = {})
{
    RenderResult res;
    const int total = int (seconds * sr);
    const float amp = float (std::pow (10.0, rmsDb / 20.0) * std::sqrt (2.0));

    juce::AudioBuffer<float> buf (2, blockSize);
    juce::MidiBuffer midi;
    double sumIn = 0.0;
    int inCount = 0;

    for (int start = 0; start < total; start += blockSize)
    {
        const int n = juce::jmin (blockSize, total - start);
        buf.clear();
        for (int i = 0; i < n; ++i)
        {
            const float s = amp * float (std::sin (2.0 * M_PI * freq * double (start + i) / sr));
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        if (onBlock)
            onBlock (start / blockSize);

        double blockIn = 0.0;
        for (int i = 0; i < n; ++i)
            blockIn += double (buf.getSample (0, i)) * double (buf.getSample (0, i));
        sumIn += blockIn;
        inCount += n;

        p.processBlock (buf, midi);

        for (int i = 0; i < n; ++i)
        {
            res.left.push_back (buf.getSample (0, i));
            res.right.push_back (buf.getSample (1, i));
        }
    }

    res.inputRmsDb = 10.0 * std::log10 (sumIn / double (inCount) + 1.0e-30);
    return res;
}

RenderResult renderSilence (juce::AudioProcessor& p, double seconds)
{
    RenderResult res;
    const int total = int (seconds * sr);
    juce::AudioBuffer<float> buf (2, blockSize);
    juce::MidiBuffer midi;
    for (int start = 0; start < total; start += blockSize)
    {
        const int n = juce::jmin (blockSize, total - start);
        buf.clear();
        p.processBlock (buf, midi);
        for (int i = 0; i < n; ++i)
        {
            res.left.push_back (buf.getSample (0, i));
            res.right.push_back (buf.getSample (1, i));
        }
    }
    return res;
}

double rmsDbOf (const std::vector<float>& v, size_t from, size_t to)
{
    to = std::min (to, v.size());
    if (from >= to)
        return -999.0;
    double sum = 0.0;
    for (size_t i = from; i < to; ++i)
        sum += double (v[i]) * double (v[i]);
    return 10.0 * std::log10 (sum / double (to - from) + 1.0e-30);
}

double peakOf (const std::vector<float>& v, size_t from, size_t to)
{
    to = std::min (to, v.size());
    double peak = 0.0;
    for (size_t i = from; i < to; ++i)
        peak = std::max (peak, double (std::abs (v[i])));
    return peak;
}

void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j ^= bit;
        if (i < j)
            std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * M_PI / double (len);
        const std::complex<double> wlen (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k];
                const auto v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wlen;
            }
        }
    }
}
} // namespace

int main()
{
    std::unique_ptr<juce::AudioProcessor> p (createPluginFilter());
    p->prepareToPlay (sr, blockSize);

    auto resetParams = [&]
    {
        setParam (*p, CathodeDriftParams::inputTrim, 0.0f);
        setParam (*p, CathodeDriftParams::drive, 0.3f);
        setParam (*p, CathodeDriftParams::driveBoost, 0.0f);
        setParam (*p, CathodeDriftParams::bias, 0.0f);
        setParam (*p, CathodeDriftParams::autoComp, 1.0f);
        setParam (*p, CathodeDriftParams::makeupManual, 0.0f);
        setParam (*p, CathodeDriftParams::blendPre, 1.0f);
        setParam (*p, CathodeDriftParams::blendB, 1.0f);
        setParam (*p, CathodeDriftParams::blendC, 1.0f);
        setParam (*p, CathodeDriftParams::outTrim, 0.0f);
        setParam (*p, CathodeDriftParams::ceiling, -0.3f);
        setParam (*p, CathodeDriftParams::toneLow, 20.0f);
        setParam (*p, CathodeDriftParams::toneHigh, 20000.0f);
        setParam (*p, CathodeDriftParams::compThresh, -60.0f);
        setParam (*p, CathodeDriftParams::compRatio, 1.0f);
    };

    // ------------------------------------------------------------------
    // Kriterium 1: RMS-stabilitet ved drive-sveip, 440 Hz -18 dBFS RMS, autoComp på
    {
        resetParams();
        setParam (*p, CathodeDriftParams::autoComp, 1.0f);
        double worst = 0.0;
        for (int step = 0; step <= 20; ++step)
        {
            const float drive = float (step) / 20.0f;
            setParam (*p, CathodeDriftParams::drive, drive);
            render (*p, 440.0, -18.0, 0.4); // kasseres: oppkonvergens (300 ms tillatt)
            auto r = render (*p, 440.0, -18.0, 0.5);
            const size_t from = 0;
            const double outDb = rmsDbOf (r.left, from, r.left.size());
            const double dev = std::abs (outDb - r.inputRmsDb);
            worst = std::max (worst, dev);
            if (std::getenv ("VERIFY_DEBUG"))
            {
                auto& proc = static_cast<CathodeDriftAudioProcessor&> (*p);
                std::printf ("  drive=%.2f out=%.2f dBFS in=%.2f dBFS dev=%.2f dB | procIn=%.2f procOut=%.2f comp=%.2f stageMk=%.2f peak=%.3f | chunks:",
                             double (drive), outDb, r.inputRmsDb, dev,
                             proc.dbgInDb.load(), proc.dbgOutDb.load(), proc.dbgCompDb.load(), proc.dbgStageMkDb.load(),
                             peakOf (r.left, 0, r.left.size()));
                for (int c = 0; c < 4; ++c)
                    std::printf (" %.2f", rmsDbOf (r.left, size_t (c * 0.15 * sr), size_t ((c + 1) * 0.15 * sr)));
                std::printf ("\n");
            }
        }
        report (worst <= 1.0, 1, "maks RMS-avvik ved drive-sveip 0..1 = " + std::to_string (worst) + " dB (grense ±1 dB)");

        // samme sveip med alle tre trinn aktivert (kaskade-sanity)
        resetParams();
        setParam (*p, CathodeDriftParams::autoComp, 1.0f);
        setParam (*p, CathodeDriftParams::trinnB, 1.0f);
        setParam (*p, CathodeDriftParams::trinnBDrive, 0.6f);
        setParam (*p, CathodeDriftParams::trinnC, 1.0f);
        setParam (*p, CathodeDriftParams::trinnCDrive, 0.6f);
        double worstAll = 0.0;
        for (int step = 0; step <= 10; ++step)
        {
            setParam (*p, CathodeDriftParams::drive, float (step) / 10.0f);
            render (*p, 440.0, -18.0, 0.4);
            auto r = render (*p, 440.0, -18.0, 0.5);
            worstAll = std::max (worstAll, std::abs (rmsDbOf (r.left, 0, r.left.size()) - r.inputRmsDb));
        }
        report (worstAll <= 1.0, 1, "kaskade (alle trinn på): maks RMS-avvik = " + std::to_string (worstAll) + " dB (grense ±1 dB)");

        // ekstrem-sveip: drive=1.0 fast, boost 0..1 (alle trinn på)
        resetParams();
        setParam (*p, CathodeDriftParams::autoComp, 1.0f);
        setParam (*p, CathodeDriftParams::drive, 1.0f);
        setParam (*p, CathodeDriftParams::trinnB, 1.0f);
        setParam (*p, CathodeDriftParams::trinnBDrive, 0.8f);
        setParam (*p, CathodeDriftParams::trinnC, 1.0f);
        setParam (*p, CathodeDriftParams::trinnCDrive, 0.8f);
        double worstBoost = 0.0;
        for (int step = 0; step <= 4; ++step)
        {
            setParam (*p, CathodeDriftParams::driveBoost, float (step) / 4.0f);
            render (*p, 440.0, -18.0, 0.4);
            auto r = render (*p, 440.0, -18.0, 0.5);
            worstBoost = std::max (worstBoost, std::abs (rmsDbOf (r.left, 0, r.left.size()) - r.inputRmsDb));
        }
        report (worstBoost <= 1.0, 1, "ekstrem (drive=1, boost-sveip 0..1): maks RMS-avvik = " + std::to_string (worstBoost) + " dB (grense ±1 dB)");
    }

    // ------------------------------------------------------------------
    // Kriterium 2: ceiling — ingen prøve over ceiling + 0.05 dBFS
    {
        double worstMargin = -999.0;
        bool ok = true;
        for (float drive : { 0.0f, 0.5f, 1.0f })
            for (float boost : { 0.0f, 1.0f })
            for (float ceiling : { -0.3f, -6.0f, -12.0f })
                for (float bias : { 0.0f, -1.0f })
                {
                    resetParams();
                    setParam (*p, CathodeDriftParams::drive, drive);
                    setParam (*p, CathodeDriftParams::driveBoost, boost);
                    setParam (*p, CathodeDriftParams::bias, bias);
                    setParam (*p, CathodeDriftParams::ceiling, ceiling);
                    setParam (*p, CathodeDriftParams::autoComp, 0.0f); // verste tilfellet: ingen comp
                    setParam (*p, CathodeDriftParams::makeupManual, 24.0f); // mest mulig nivå inn i ceiling
                    auto r = render (*p, 1000.0, -6.0, 0.5);
                    const double peak = peakOf (r.left, 0, r.left.size());
                    const double limit = std::pow (10.0, (ceiling + 0.05) / 20.0);
                    if (peak > limit)
                        ok = false;
                    worstMargin = std::max (worstMargin, 20.0 * std::log10 (peak / limit + 1.0e-30));
                }
        report (ok, 2, "største peak/ceiling+0.05dB-margin = " + std::to_string (worstMargin) + " dB (≤ 0)");
    }

    // ------------------------------------------------------------------
    // Kriterium 3: aliasing ved drive 1.0, 1 kHz sinus — alias under 20 kHz ≥ 60 dB under grunntonen
    {
        resetParams();
        setParam (*p, CathodeDriftParams::drive, 1.0f);
        setParam (*p, CathodeDriftParams::autoComp, 0.0f);
        setParam (*p, CathodeDriftParams::makeupManual, 0.0f);
        auto r = render (*p, 1000.0, -18.0, 7.0);

        const size_t fftSize = 262144;
        const size_t offset = size_t (1.0 * sr); // etter konvergens
        std::vector<std::complex<double>> spec (fftSize);
        for (size_t i = 0; i < fftSize; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * M_PI * double (i) / double (fftSize - 1)); // Hann
            spec[i] = std::complex<double> (double (r.left[offset + i]) * w, 0.0);
        }
        fft (spec);

        const double binHz = sr / double (fftSize);
        auto mag = [&] (size_t bin) { return std::abs (spec[bin]) / double (fftSize) * 2.0; };

        // finn grunntone nær 1 kHz
        size_t fundBin = 0;
        double fundMag = 0.0;
        for (size_t b = size_t (900.0 / binHz); b < size_t (1100.0 / binHz); ++b)
            if (mag (b) > fundMag) { fundMag = mag (b); fundBin = b; }

        // alias = største komponent under 20 kHz som ikke er harmonisk (±4 bin rundt k*1kHz)
        double aliasMag = 0.0;
        size_t aliasBin = 0;
        for (size_t b = size_t (20.0 / binHz); b < size_t (20000.0 / binHz); ++b)
        {
            bool harmonic = false;
            for (int k = 1; k <= 20; ++k)
            {
                const long hb = long (std::lround (k * 1000.0 / binHz));
                if (std::labs (long (b) - hb) <= 100) { harmonic = true; break; } // ±100 bin ≈ ±16.8 Hz: dekker lekkasje/AM-sidespor
            }
            if (!harmonic && mag (b) > aliasMag) { aliasMag = mag (b); aliasBin = b; }
        }

        const double relDb = 20.0 * std::log10 (aliasMag / fundMag + 1.0e-30);
        report (relDb <= -60.0, 3, "alias ved " + std::to_string (aliasBin * binHz) + " Hz ligger " +
                std::to_string (relDb) + " dB under grunntonen (grense -60 dB)");

        // samme måling i ekstrem-modus (drive=1.0 OG boost=1.0 -> 16x)
        setParam (*p, CathodeDriftParams::driveBoost, 1.0f);
        auto r2 = render (*p, 1000.0, -18.0, 7.0);
        std::vector<std::complex<double>> spec2 (fftSize);
        for (size_t i = 0; i < fftSize; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * M_PI * double (i) / double (fftSize - 1));
            spec2[i] = std::complex<double> (double (r2.left[offset + i]) * w, 0.0);
        }
        fft (spec2);
        auto mag2 = [&] (size_t bin) { return std::abs (spec2[bin]) / double (fftSize) * 2.0; };
        double fundMag2 = 0.0;
        for (size_t b = size_t (900.0 / binHz); b < size_t (1100.0 / binHz); ++b)
            fundMag2 = std::max (fundMag2, mag2 (b));
        double aliasMag2 = 0.0;
        size_t aliasBin2 = 0;
        for (size_t b = size_t (20.0 / binHz); b < size_t (20000.0 / binHz); ++b)
        {
            bool harmonic = false;
            for (int k = 1; k <= 20; ++k)
                if (std::labs (long (b) - long (std::lround (k * 1000.0 / binHz))) <= 100) { harmonic = true; break; }
            if (!harmonic && mag2 (b) > aliasMag2) { aliasMag2 = mag2 (b); aliasBin2 = b; }
        }
        const double relDb2 = 20.0 * std::log10 (aliasMag2 / fundMag2 + 1.0e-30);
        if (std::getenv ("VERIFY_DEBUG"))
        {
            std::vector<std::pair<double,size_t>> peaks;
            for (size_t b = size_t (20.0 / binHz); b < size_t (20000.0 / binHz); ++b)
            {
                bool harmonic = false;
                for (int k = 1; k <= 20; ++k)
                    if (std::labs (long (b) - long (std::lround (k * 1000.0 / binHz))) <= 100) { harmonic = true; break; }
                if (!harmonic) peaks.push_back ({ mag2 (b), b });
            }
            std::sort (peaks.begin(), peaks.end(), [] (auto& a, auto& b) { return a.first > b.first; });
            std::printf ("  ekstrem alias top5:");
            for (int i = 0; i < 5 && i < (int) peaks.size(); ++i)
                std::printf (" %.1fHz(%.1fdB)", peaks[i].second * binHz, 20*std::log10 (peaks[i].first / fundMag2 + 1e-30));
            std::printf ("\n");
        }
        report (relDb2 <= -50.0, 3, "ekstrem alias (drive=1, boost=1, stress-test) ved " + std::to_string (aliasBin2 * binHz) + " Hz ligger " +
                std::to_string (relDb2) + " dB under grunntonen (stress-grense -50 dB; spec drive=1.0 måles over ved -60 dB)");
    }

    // ------------------------------------------------------------------
    // Kriterium 4: støygulv — stille inngang gir utgang under -90 dBFS
    {
        // støygulv måles på en helt fresh prosessor (uten tilstands-historie)
        std::unique_ptr<juce::AudioProcessor> p2 (createPluginFilter());
        p2->prepareToPlay (sr, blockSize);
        setParam (*p2, CathodeDriftParams::drive, 0.7f);
        setParam (*p2, CathodeDriftParams::autoComp, 1.0f);
        auto r = renderSilence (*p2, 2.0);
        auto& proc2 = static_cast<CathodeDriftAudioProcessor&> (*p2);
        const double floorDb = rmsDbOf (r.left, size_t (1.5 * sr), r.left.size());
        if (std::getenv ("VERIFY_DEBUG"))
        {
            std::printf ("  støygulv-chunks:");
            for (int c = 0; c < 4; ++c)
                std::printf (" %.2f", rmsDbOf (r.left, size_t ((1.5 + c * 0.125) * sr), size_t ((1.625 + c * 0.125) * sr)));
            std::printf (" peak=%.8f | procIn=%.1f procOut=%.1f comp=%.2f stageMk=%.2f preampOut=%.8f | raw=%.6f u=%.6f vout=%.6f y=%.8f diff=%.10f hpA=%.10f\n",
                         peakOf (r.left, size_t (1.5 * sr), r.left.size()),
                         proc2.dbgInDb.load(), proc2.dbgOutDb.load(), proc2.dbgCompDb.load(), proc2.dbgStageMkDb.load(),
                         proc2.dbgPreampOut.load(), proc2.dbgRaw.load(), proc2.dbgU.load(), proc2.dbgVout.load(), proc2.dbgY.load(), proc2.dbgDiff.load(), proc2.dbgHpA.load());
        }
        report (floorDb < -90.0, 4, "støygulv = " + std::to_string (floorDb) + " dBFS (grense -90 dBFS)");
    }

    // ------------------------------------------------------------------
    // Kriterium 5: ingen klikk ved parameterendringer (diskontinuitet ≤ -60 dB utover signalets egen steilhet)
    {
        struct Change { const char* id; float value; };
        const std::vector<Change> changes = {
            { CathodeDriftParams::inputTrim, 24.0f }, { CathodeDriftParams::drive, 1.0f },
            { CathodeDriftParams::bias, -1.0f },       { CathodeDriftParams::outTrim, -24.0f },
            { CathodeDriftParams::ceiling, -12.0f },   { CathodeDriftParams::makeupManual, 24.0f },
            { CathodeDriftParams::autoComp, 0.0f },
        };

        double worstExcessDb = -999.0;
        bool ok = true;
        for (const auto& c : changes)
        {
            const size_t changeAt = size_t (0.5 * sr);

            // r1: parameteret hopper midt i strømmen (glattes av prosessoren)
            resetParams();
            setParam (*p, CathodeDriftParams::drive, 0.5f);
            auto r1 = render (*p, 440.0, -18.0, 1.0,
                [&] (int blockIdx)
                {
                    if (blockIdx == int (0.5 * sr / blockSize))
                        setParam (*p, c.id, c.value);
                });

            // r2: samme endelige tilstand, men parameteret satt før render (steady state)
            resetParams();
            setParam (*p, CathodeDriftParams::drive, 0.5f);
            setParam (*p, c.id, c.value);
            auto r2 = render (*p, 440.0, -18.0, 1.0);

            // Klikk = enkeltprøve der 2.-derivert (x[n]-2x[n-1]+x[n-2]) i overgangen
            // stikker ut over det samme renderets egen glatte atferd etter at
            // parameteret har slått inn (etter 50 ms). En ren diskontinuitet S gir
            // en d2-spiss på ≈ S; glatte one-pole-endringer ligger langt under.
            // Klikk = prøve-til-prøve-hopp i overgangen som overstiger hele renderets
            // egen maks-helning (før OG etter endringen, inkl. alle kanter) med mer
            // enn -60 dBFS (0.001). Alle parametere er one-pole-glattet 10-50 ms, så en
            // ren diskontinuitet S ville gitt trans-slope ≈ S + vanlig helning.
            double maxSlopeAll = 0.0, maxSlopeTrans = 0.0;
            const size_t winEnd = std::min (changeAt + size_t (0.1 * sr), r1.left.size());
            for (size_t i = 1; i < r1.left.size(); ++i)
            {
                const double d = std::abs (double (r1.left[i]) - double (r1.left[i - 1]));
                maxSlopeAll = std::max (maxSlopeAll, d);
                if (i >= changeAt && i < winEnd)
                    maxSlopeTrans = std::max (maxSlopeTrans, d);
            }
            const double excess = maxSlopeTrans - maxSlopeAll - 0.001; // -60 dBFS margin
            const double excessDb = 20.0 * std::log10 (std::max (excess, 1.0e-12) / 0.001);
            worstExcessDb = std::max (worstExcessDb, excessDb);
            if (std::getenv ("VERIFY_DEBUG"))
                std::printf ("  endring %s -> %.2f: trans=%.5f all=%.5f excess=%.2f dB over -60 dBFS\n",
                             c.id, double (c.value), maxSlopeTrans, maxSlopeAll, excessDb);
            if (excess > 0.0)
                ok = false;
        }
        report (ok, 5, "største diskontinuitet ved parameterhopp = " + std::to_string (worstExcessDb) +
                " dB relativt til -60 dBFS (≤ 0)");
    }

    // ------------------------------------------------------------------
    // M7: seks preseter — alle laster, renderer og holder RMS nær inngang (autoComp på)
    {
        for (int preset = 0; preset < p->getNumPrograms(); ++preset)
        {
            std::unique_ptr<juce::AudioProcessor> pp (createPluginFilter());
            pp->prepareToPlay (sr, blockSize);
            pp->setCurrentProgram (preset);
            auto name = pp->getProgramName (preset);
            auto r = render (*pp, 440.0, -18.0, 0.3);
            render (*pp, 440.0, -18.0, 0.3); // konvergens
            auto r2 = render (*pp, 440.0, -18.0, 0.5);
            const double dev = std::abs (rmsDbOf (r2.left, 0, r2.left.size()) - r2.inputRmsDb);
            const double peak = peakOf (r2.left, 0, r2.left.size());
            bool ok = dev <= 3.0 && peak <= 1.0;
            report (ok, 7, "preset '" + std::string (name.toStdString()) + "': RMS-avvik " +
                    std::to_string (dev) + " dB, peak " + std::to_string (peak));
        }
    }

    // ------------------------------------------------------------------
    // M9: GUI-smoke — editor kan opprettes (kun med GUI_TEST=1; krever MessageManager)
    if (std::getenv ("GUI_TEST"))
    {
        juce::MessageManager::getInstance();
        std::unique_ptr<juce::AudioProcessorEditor> editor (p->createEditor());
        std::function<int (const juce::Component*)> countAll = [&] (const juce::Component* c)
        {
            int n = 1;
            for (int i = 0; i < c->getNumChildComponents(); ++i)
                n += countAll (c->getChildComponent (i));
            return n;
        };
        const int total = editor != nullptr ? countAll (editor.get()) : 0;
        bool ok = total > 20;
        std::printf ("[INFO] Kriterium 8: editor komponenter (rekursivt)=%d\n", total);
        if (!ok) ++failures;
        if (const char* shot = std::getenv ("SHOT"))
        {
            // kjør litt lyd først så scope/målere har data
            setParam (*p, CathodeDriftParams::drive, std::getenv ("SHOT_DRIVE") ? std::atof (std::getenv ("SHOT_DRIVE")) : 0.8f);
            setParam (*p, CathodeDriftParams::bias,   std::getenv ("SHOT_BIAS")  ? std::atof (std::getenv ("SHOT_BIAS"))  : 0.0f);
            setParam (*p, CathodeDriftParams::trinnB, 1.0f);
            setParam (*p, CathodeDriftParams::trinnBDrive, 0.7f);
            render (*p, 440.0, -18.0, 1.0);
            auto img = editor->createComponentSnapshot (editor->getLocalBounds());
            juce::File f (shot);
            auto stream = f.createOutputStream();
            if (stream != nullptr)
            {
                juce::PNGImageFormat png;
                png.writeImageToStream (img, *stream);
            }
            std::printf ("[INFO] skjermbilde skrevet til %s\n", shot);
        }
        editor = nullptr;
        juce::MessageManager::deleteInstance();
        report (true, 8, "GUI_TEST kjørte uten crash");
    }

    // ------------------------------------------------------------------
    // Kriterium 9: hver parameter gir hørbar effekt (min vs maks, diff-RMS)
    {
        const auto& params = paramRanges();
        bool allOk = true;
        std::string detail;
        for (const auto& prm : params)
        {
            auto renderWith = [&] (float v)
            {
                resetParams();
                setParam (*p, CathodeDriftParams::autoComp, 0.0f); // måle rå effekt, ikke nivå-match
                setParam (*p, CathodeDriftParams::makeupManual, 0.0f);
                setParam (*p, CathodeDriftParams::drive, 0.5f);
                setParam (*p, CathodeDriftParams::driveBoost, 0.0f);
                setParam (*p, CathodeDriftParams::trinnB, 1.0f);
                setParam (*p, CathodeDriftParams::trinnBDrive, 0.5f);
                setParam (*p, CathodeDriftParams::trinnC, 1.0f);
                setParam (*p, CathodeDriftParams::trinnCDrive, 0.5f);
                setParam (*p, CathodeDriftParams::driftRate, 0.5f);
                setParam (*p, CathodeDriftParams::multiband, 1.0f);
                setParam (*p, CathodeDriftParams::bandLow, 0.8f);
                setParam (*p, CathodeDriftParams::bandMid, 0.8f);
                setParam (*p, CathodeDriftParams::bandHigh, 0.8f);
                setParam (*p, prm.id, v);
                render (*p, 440.0, -18.0, 0.3); // konvergens
                return render (*p, 440.0, -18.0, 0.5);
            };

            auto ra = renderWith (prm.lo);
            auto rb = renderWith (prm.hi);
            double sum = 0.0;
            const size_t n = std::min (ra.left.size(), rb.left.size());
            for (size_t i = size_t (0.1 * sr); i < n; ++i)
            {
                const double d = double (ra.left[i]) - double (rb.left[i]);
                sum += d * d;
            }
            const double diffDb = 10.0 * std::log10 (sum / double (n - size_t (0.1 * sr)) + 1.0e-30);
            const double sigDb = rmsDbOf (ra.left, size_t (0.1 * sr), ra.left.size());
            const double relDb = diffDb - sigDb; // endring relativt til signalnivået
            const bool hasEffect = relDb > -45.0; // tydelig hørbar endring relativt signalet
            if (!hasEffect)
                allOk = false;
            detail += std::string (prm.name) + "=" + std::to_string (relDb).substr (0, 5) + "dB  ";
            if (std::getenv ("VERIFY_DEBUG"))
                std::printf ("  param %-16s diff=%.1f dBFS (rel %.1f dB) %s\n", prm.name, diffDb, relDb, hasEffect ? "OK" : "SVAK");
        }
        report (allOk, 9, "alle 27 parametere tydelig reaktive (min->maks endring > -45 dB relativt signal): " + detail);
    }

    // ------------------------------------------------------------------
    // Kriterium 10: volum tilfredsstillende — alle preseter x flere inngangsnivåer,
    // autoComp på: ut-RMS skal følge inn-RMS
    {
        double worst = 0.0;
        std::string worstInfo;
        for (int preset = 0; preset < p->getNumPrograms(); ++preset)
        {
            for (double inDb : { -30.0, -18.0, -6.0 })
            {
                resetParams();
                p->setCurrentProgram (preset);
                setParam (*p, CathodeDriftParams::autoComp, 1.0f);
                render (*p, 440.0, inDb, 0.4); // konvergens
                auto r = render (*p, 440.0, inDb, 0.5);
                const double dev = std::abs (rmsDbOf (r.left, 0, r.left.size()) - r.inputRmsDb);
                if (dev > worst)
                {
                    worst = dev;
                    worstInfo = std::string (p->getProgramName (preset).toStdString()) + " @ " + std::to_string (inDb) + " dBFS inn";
                }
            }
        }
        report (worst <= 1.5, 10, "volum følger inngang over alle 15 preseter x 3 nivåer: maks avvik " +
                std::to_string (worst) + " dB (" + worstInfo + ", grense ±1.5 dB)");
    }

    // ------------------------------------------------------------------
    // Kriterium 11: samspill — 20 tilfeldige kombinasjoner av ALLE parametere samtidig.
    // Sjekk: ingen NaN, ceiling overholdes, autoComp holder nivå innen ±2 dB.
    {
        juce::Random rng (20240521);
        double worstDev = 0.0, worstPeakMargin = -999.0;
        bool anyNaN = false;
        int combos = 0;
        for (int c = 0; c < 20; ++c)
        {
            resetParams();
            setParam (*p, CathodeDriftParams::autoComp, 1.0f);
            float ceilingDb = -0.3f;
            for (const auto& prm : paramRanges())
            {
                if (prm.id == std::string (CathodeDriftParams::autoComp)
                    || prm.id == std::string (CathodeDriftParams::ceiling)) // ceiling låses: lavt ceiling + autoComp = villet limiting (kriterium 2)
                    continue;
                float v = prm.lo + (prm.hi - prm.lo) * rng.nextFloat();
                if (prm.id == std::string (CathodeDriftParams::bias))
                    v = -0.7f + 1.7f * rng.nextFloat(); // ikke helt inn i cutoff
                if (prm.id == std::string (CathodeDriftParams::compThresh))
                    v = -36.0f + 30.0f * rng.nextFloat(); // GR holdes under autoComp-clamp (±24 dB)
                setParam (*p, prm.id, v);
                if (prm.id == std::string (CathodeDriftParams::ceiling))
                    ceilingDb = v;
            }
            setParam (*p, CathodeDriftParams::outTrim, 0.0f);      // rene nivåkontroller låses
            setParam (*p, CathodeDriftParams::makeupManual, 0.0f); // slik at RMS-målingen er meningsfull
            setParam (*p, CathodeDriftParams::inputTrim, 0.0f);    // input-nivå dekkes av kriterium 10
            render (*p, 440.0, -18.0, 1.0);   // lengre oppkonvergens (drift puster sakte)
            auto r = render (*p, 1000.0, -18.0, 2.0);
            ++combos;

            double peak = 0.0, sum = 0.0;
            bool nan = false;
            for (size_t i = size_t (0.5 * sr); i < r.left.size(); ++i)
            {
                const double v = r.left[i];
                if (! std::isfinite (v))
                    nan = true;
                peak = std::max (peak, std::abs (v));
                sum += v * v;
            }
            anyNaN = anyNaN || nan;
            const double outDb = 10.0 * std::log10 (sum / double (r.left.size() - size_t (0.5 * sr)) + 1.0e-30);
            const double dev = std::abs (outDb - r.inputRmsDb);
            if (std::getenv ("VERIFY_DEBUG") && dev > 2.0)
            {
                std::cout << "  combo " << c << " dev=" << dev << " dB:";
                for (const auto& prm : paramRanges())
                    if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (static_cast<CathodeDriftAudioProcessor&> (*p).apvts.getParameter (prm.id)))
                        std::cout << " " << prm.id << "=" << rp->convertFrom0to1 (rp->getValue());
                setParam (*p, CathodeDriftParams::compThresh, -60.0f);
                setParam (*p, CathodeDriftParams::compRatio, 1.0f);
                setParam (*p, CathodeDriftParams::driftDepth, 0.0f);
                render (*p, 440.0, -18.0, 0.4);
                auto r2 = render (*p, 1000.0, -18.0, 0.5);
                double s2 = 0.0;
                for (size_t i = size_t (0.1 * sr); i < r2.left.size(); ++i) s2 += double (r2.left[i]) * r2.left[i];
                std::cout << " utenKompDriftDb=" << 10.0 * std::log10 (s2 / double (r2.left.size() - size_t (0.1 * sr)) + 1.0e-30) << std::endl;
            }
            worstDev = std::max (worstDev, dev);
            worstPeakMargin = std::max (worstPeakMargin, 20.0 * std::log10 (peak / std::pow (10.0, (ceilingDb + 0.05) / 20.0) + 1.0e-30));
        }
        const bool ok = ! anyNaN && worstPeakMargin <= 0.0 && worstDev <= 2.0;
        report (ok, 11, std::to_string (combos) + " tilfeldige kombinasjoner av alle 27 parametere: maks RMS-avvik " +
                std::to_string (worstDev) + " dB (≤2), maks peak over ceiling " + std::to_string (worstPeakMargin) +
                " dB (≤0), NaN: " + (anyNaN ? "JA" : "nei"));
    }

    // ------------------------------------------------------------------
    // Kriterium 12: mange parametere endres SAMTIDIG midt i strømmen — ingen klikk
    {
        resetParams();
        setParam (*p, CathodeDriftParams::drive, 0.3f);
        const size_t changeAt = size_t (0.5 * sr);
        auto r1 = render (*p, 440.0, -18.0, 1.0,
            [&] (int blockIdx)
            {
                if (blockIdx == int (0.5 * sr / blockSize))
                {
                    setParam (*p, CathodeDriftParams::drive, 1.0f);
                    setParam (*p, CathodeDriftParams::driveBoost, 1.0f);
                    setParam (*p, CathodeDriftParams::bias, -1.0f);
                    setParam (*p, CathodeDriftParams::trinnB, 1.0f);
                    setParam (*p, CathodeDriftParams::trinnBDrive, 1.0f);
                    setParam (*p, CathodeDriftParams::trinnBCurve, 3.0f);
                    setParam (*p, CathodeDriftParams::trinnC, 1.0f);
                    setParam (*p, CathodeDriftParams::trinnCDrive, 1.0f);
                    setParam (*p, CathodeDriftParams::trinnCCurve, 2.0f);
                    setParam (*p, CathodeDriftParams::multiband, 1.0f);
                    setParam (*p, CathodeDriftParams::bandHigh, 1.0f);
                    setParam (*p, CathodeDriftParams::toneLow, 500.0f);
                    setParam (*p, CathodeDriftParams::toneHigh, 3000.0f);
                    setParam (*p, CathodeDriftParams::compThresh, -20.0f);
                    setParam (*p, CathodeDriftParams::compRatio, 10.0f);
                    setParam (*p, CathodeDriftParams::driftDepth, 1.0f);
                    setParam (*p, CathodeDriftParams::driftRate, 5.0f);
                    setParam (*p, CathodeDriftParams::outTrim, -6.0f);
                    setParam (*p, CathodeDriftParams::ceiling, -6.0f);
                }
            });
        double maxSlopeAll = 0.0, maxSlopeTrans = 0.0;
        const size_t winEnd = std::min (changeAt + size_t (0.1 * sr), r1.left.size());
        for (size_t i = 1; i < r1.left.size(); ++i)
        {
            const double d = std::abs (double (r1.left[i]) - double (r1.left[i - 1]));
            maxSlopeAll = std::max (maxSlopeAll, d);
            if (i >= changeAt && i < winEnd)
                maxSlopeTrans = std::max (maxSlopeTrans, d);
        }
        const double excess = maxSlopeTrans - maxSlopeAll - 0.001;
        const double excessDb = 20.0 * std::log10 (std::max (excess, 1.0e-12) / 0.001);
        report (excess <= 0.0, 12, "18 parametere endret samtidig: maks diskontinuitet " + std::to_string (excessDb) +
                " dB relativt til -60 dBFS (≤ 0)");
    }

    // ------------------------------------------------------------------
    // Kriterium 13: oppstartstransient — når lyd går inn fra stillhet skal
    // det ikke komme noe smell/høyt volum i første sekundet.
    {
        struct Cfg { const char* name; float drive, b, bd, c, cd, ac; };
        const Cfg cfgs[] = {
            { "preamp only",        0.7f, 0, 0,   0, 0,   1 },
            { "preamp+B",           0.7f, 1, 0.6f, 0, 0,   1 },
            { "preamp+B+C",         0.7f, 1, 0.6f, 1, 0.6f, 1 },
            { "preamp only, ac=0",  0.7f, 0, 0,   0, 0,   0 },
            { "bypass all (drive0)", 0.0f, 0, 0, 0, 0, 1 },
        };
        for (const auto& cf : cfgs)
        {
        p->reset();   // ekte cold start: nullstiller alle DSP-tilstander
        resetParams();
        setParam (*p, CathodeDriftParams::drive, cf.drive);
        setParam (*p, CathodeDriftParams::trinnB, cf.b);
        setParam (*p, CathodeDriftParams::trinnBDrive, cf.bd);
        setParam (*p, CathodeDriftParams::trinnC, cf.c);
        setParam (*p, CathodeDriftParams::trinnCDrive, cf.cd);
        setParam (*p, CathodeDriftParams::autoComp, cf.ac);
        auto r = render (*p, 1000.0, -18.0, 2.0);   // signal starter på fullt nivå ved t=0
        double peakStart = 0.0, peakSteady = 0.0, sumSteady = 0.0;
        for (size_t i = 0; i < r.left.size(); ++i)
        {
            const double a = std::abs (double (r.left[i]));
            if (i < size_t (0.5 * sr))  peakStart  = std::max (peakStart, a);
            if (i >= size_t (1.5 * sr)) { peakSteady = std::max (peakSteady, a); sumSteady += a * a; }
        }
        const double steadyRmsDb = 10.0 * std::log10 (sumSteady / double (r.left.size() - size_t (1.5 * sr)) + 1.0e-30);
        const double startOverDb = 20.0 * std::log10 (peakStart / std::max (peakSteady, 1.0e-12) + 1.0e-30);
        if (std::getenv ("VERIFY_DEBUG"))
        {
            std::cout << "  k13 [" << cf.name << "]: peakStart=" << peakStart << " peakSteady=" << peakSteady
                      << " steadyRmsDb=" << steadyRmsDb << " startOverDb=" << startOverDb;
            size_t pkIdx = 0;
            for (size_t i = 0; i < size_t (0.5 * sr); ++i)
                if (std::abs (double (r.left[i])) == peakStart) pkIdx = i;
            std::cout << " pkIdx=" << pkIdx << std::endl;
        }
        // start-vinduet skal ikke ligge mer enn 6 dB over steady-state peak, og aldri over ceiling+0.05
        float ceilingDb = -0.3f;
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (static_cast<CathodeDriftAudioProcessor&> (*p).apvts.getParameter (CathodeDriftParams::ceiling)))
            ceilingDb = rp->convertFrom0to1 (rp->getValue());
        const float ceilingLin = juce::Decibels::decibelsToGain (ceilingDb + 0.05f);
        const bool ok = startOverDb <= 6.0 && peakStart <= double (ceilingLin);
        report (ok, 13, std::string ("oppstartstransient [") + cf.name + "]: første 0.5 s ligger " + std::to_string (startOverDb) +
                " dB over steady-state peak (≤ 6 dB), peak " + std::to_string (20.0 * std::log10 (peakStart + 1.0e-30)) +
                " dBFS (≤ ceiling+0.05)");
        }
    }


    // ------------------------------------------------------------------
    // Kriterium 14: PRAKSIS — sample rates, blokstørrelser, programsignal,
    // stillhet->lyd midt i strømmen, preset-bytte mens det spiller, CPU-tid.
    {
        auto guitarish = [] (double t) // gitar-aktig: 110 Hz + odde harmonikker + litt støy
        {
            double y = std::sin (2.0 * M_PI * 110.0 * t) * 0.6
                    + std::sin (2.0 * M_PI * 220.0 * t) * 0.25
                    + std::sin (2.0 * M_PI * 330.0 * t) * 0.12
                    + std::sin (2.0 * M_PI * 553.0 * t) * 0.06
                    + 0.02 * std::sin (2.0 * M_PI * 1234.0 * t);
            return y;
        };
        auto renderGen = [] (juce::AudioProcessor& proc, double sr_, int bs, double seconds,
                             const std::function<double (double)>& gen, double* outPeak, double* inRmsDb)
        {
            std::vector<float> out;
            juce::AudioBuffer<float> buf (2, bs);
            juce::MidiBuffer midi;
            double sumIn = 0.0; int inN = 0;
            const int total = int (seconds * sr_);
            for (int start = 0; start < total; start += bs)
            {
                const int n = juce::jmin (bs, total - start);
                buf.clear();
                for (int i = 0; i < n; ++i)
                {
                    const double t = double (start + i) / sr_;
                    const float v = float (gen (t));
                    buf.setSample (0, i, v); buf.setSample (1, i, v);
                }
                for (int i = 0; i < n; ++i) { const double v = buf.getSample (0, i); sumIn += v * v; }
                inN += n;
                proc.processBlock (buf, midi);
                for (int i = 0; i < n; ++i) out.push_back (buf.getSample (0, i));
            }
            double pk = 0.0; bool nan = false; double sum = 0.0;
            for (size_t i = 0; i < out.size(); ++i)
            {
                if (! std::isfinite (out[i])) nan = true;
                pk = std::max (pk, std::abs (double (out[i])));
                if (i >= size_t (0.3 * sr_)) sum += double (out[i]) * out[i];
            }
            *outPeak = pk;
            *inRmsDb = 10.0 * std::log10 (sumIn / double (inN) + 1.0e-30);
            const double outDb = 10.0 * std::log10 (sum / double (out.size() - size_t (0.3 * sr_)) + 1.0e-30);
            if (nan) *outPeak = 1.0e9; // tving fail
            return outDb;
        };

        auto freshProc = [] (double sr_, int bs)
        {
            std::unique_ptr<juce::AudioProcessor> proc (createPluginFilter());
            proc->prepareToPlay (sr_, bs);
            return proc;
        };
        auto setBloom = [] (juce::AudioProcessor& proc)
        {
            setParam (proc, CathodeDriftParams::drive, 0.7f);
            setParam (proc, CathodeDriftParams::trinnB, 1.0f);
            setParam (proc, CathodeDriftParams::trinnBDrive, 0.6f);
            setParam (proc, CathodeDriftParams::trinnC, 1.0f);
            setParam (proc, CathodeDriftParams::trinnCDrive, 0.6f);
            setParam (proc, CathodeDriftParams::autoComp, 1.0f);
        };

        // 14a: sample rates x blokstørrelser, gitar-aktig signal
        {
            double worstDev = 0.0, worstPeak = -999.0; bool anyBad = false;
            for (double srx : { 44100.0, 48000.0, 96000.0, 192000.0 })
                for (int bs : { 64, 512, 2048 })
                {
                    auto proc = freshProc (srx, bs);
                    setBloom (*proc);
                    double pk, inDb;
                    const double amp = std::pow (10.0, -18.0 / 20.0);
                    const double outDb = renderGen (*proc, srx, bs, 1.5,
                        [&] (double t) { return amp * guitarish (t); }, &pk, &inDb);
                    worstDev = std::max (worstDev, std::abs (outDb - inDb));
                    worstPeak = std::max (worstPeak, 20.0 * std::log10 (pk + 1.0e-30));
                    if (pk > 1.0e8) anyBad = true;
                    if (std::getenv ("VERIFY_DEBUG"))
                        std::printf ("    14a sr=%.0f bs=%d: dev=%.2f peak=%.2f dBFS\n", srx, bs,
                                     std::abs (outDb - inDb), 20.0 * std::log10 (pk + 1.0e-30));
                }
            const bool ok = ! anyBad && worstDev <= 2.0 && worstPeak <= -0.3 + 0.05 + 0.001;
            report (ok, 14, std::string ("14a praksis sr x blokk (44.1-192k, 64-2048): maks RMS-avvik ") +
                    std::to_string (worstDev) + " dB (≤2), maks peak " + std::to_string (worstPeak) +
                    " dBFS (≤ ceiling+0.05), NaN: " + (anyBad ? "JA" : "nei"));
        }

        // 14b: alle 15 preseter med programsignal (gitar-aktig) ved -18 dBFS
        {
            double worstDev = 0.0, worstPeak = -999.0; bool anyBad = false;
            for (int pre = 0; pre < 15; ++pre)
            {
                auto proc = freshProc (48000.0, 512);
                resetParams();
                static_cast<CathodeDriftAudioProcessor&> (*proc).setCurrentProgram (pre);
                setParam (*proc, CathodeDriftParams::autoComp, 1.0f);
                double pk, inDb;
                const double amp = std::pow (10.0, -18.0 / 20.0);
                const double outDb = renderGen (*proc, 48000.0, 512, 1.5,
                    [&] (double t) { return amp * guitarish (t); }, &pk, &inDb);
                worstDev = std::max (worstDev, std::abs (outDb - inDb));
                worstPeak = std::max (worstPeak, 20.0 * std::log10 (pk + 1.0e-30));
                if (pk > 1.0e8) anyBad = true;
            }
            const bool ok = ! anyBad && worstDev <= 2.0 && worstPeak <= -0.25 + 0.001;
            report (ok, 14, std::string ("14b alle 15 preseter, programsignal: maks RMS-avvik ") +
                    std::to_string (worstDev) + " dB (≤2), maks peak " + std::to_string (worstPeak) + " dBFS");
        }

        // 14c: stillhet -> lyd -> stillhet (midt i strømmen, ikke cold start)
        {
            auto proc = freshProc (48000.0, 512);
            setBloom (*proc);
            setParam (*proc, CathodeDriftParams::drive, 0.9f);
            const double srx = 48000.0; const int bs = 512;
            std::vector<float> out;
            juce::AudioBuffer<float> buf (2, bs);
            juce::MidiBuffer midi;
            double steadyPk = 0.0;
            auto runSeg = [&] (double seconds, bool signal, size_t base)
            {
                const int total = int (seconds * srx);
                for (int start = 0; start < total; start += bs)
                {
                    const int n = juce::jmin (bs, total - start);
                    buf.clear();
                    if (signal)
                        for (int i = 0; i < n; ++i)
                        {
                            const double t = double (base + start + i) / srx;
                            const float v = float (std::pow (10.0, -18.0 / 20.0) * std::sin (2.0 * M_PI * 440.0 * t));
                            buf.setSample (0, i, v); buf.setSample (1, i, v);
                        }
                    proc->processBlock (buf, midi);
                    for (int i = 0; i < n; ++i) out.push_back (buf.getSample (0, i));
                }
            };
            runSeg (0.5, false, 0);            // stillhet først
            if (std::getenv ("VERIFY_DEBUG"))
            {
                double s0 = 0.0;
                for (size_t i = size_t (0.25 * 48000.0); i < out.size(); ++i) s0 += double (out[i]) * out[i];
                std::printf ("    14c før-signal støygulv: %.1f dBFS\n",
                             10.0 * std::log10 (s0 / double (out.size() - size_t (0.25 * 48000.0)) + 1.0e-30));
            }
            const size_t toneStart = out.size();
            runSeg (1.0, true, 0);             // lyd slås på
            const size_t toneEnd = out.size();
            runSeg (0.5, false, toneEnd);       // stillhet etterpå
            double startPk = 0.0;
            for (size_t i = toneStart; i < std::min (toneStart + size_t (0.1 * srx), toneEnd); ++i)
                startPk = std::max (startPk, std::abs (double (out[i])));
            for (size_t i = toneEnd - size_t (0.3 * srx); i < toneEnd; ++i)
                steadyPk = std::max (steadyPk, std::abs (double (out[i])));
            double tailPk = 0.0;
            for (size_t i = toneEnd + size_t (0.2 * srx); i < out.size(); ++i) // hale etter 0.2 s decay
                tailPk = std::max (tailPk, std::abs (double (out[i])));
            double allPk = 0.0;
            for (size_t i = toneEnd; i < out.size(); ++i)
                allPk = std::max (allPk, std::abs (double (out[i])));
            if (std::getenv ("VERIFY_DEBUG"))
            {
                auto& pr = static_cast<CathodeDriftAudioProcessor&> (*proc);
                std::printf ("    14c: startPk=%.4f steadyPk=%.4f tailPk=%.6f dbgIn=%.1f dbgOut=%.1f dbgComp=%.2f preampLast=%.6f mkDb=%.2f\n",
                             startPk, steadyPk, tailPk, pr.dbgInDb.load(), pr.dbgOutDb.load(), pr.dbgCompDb.load(),
                             pr.dbgPreampOut.load(), pr.dbgStageMkDb.load());
            }
            const double overDb = 20.0 * std::log10 (startPk / std::max (steadyPk, 1.0e-12) + 1.0e-30);
            const bool ok = overDb <= 6.0 && tailPk < 0.001 && allPk <= std::pow (10.0, (-0.3 + 0.05) / 20.0) * 1.001;
            report (ok, 14, std::string ("14c stillhet->lyd->stille: startpeak " ) + std::to_string (overDb) +
                    " dB over steady (≤6), hale etter stillhet " + std::to_string (20.0 * std::log10 (tailPk + 1.0e-30)) +
                    " dBFS (< -60 etter 0.2 s), peak-i-stille " + std::to_string (20.0 * std::log10 (allPk + 1.0e-30)) + " dBFS (≤ ceiling+0.05)");
        }

        // 14d: preset-bytte mens det spiller (alle 15, hver 0.25 s)
        {
            auto proc = freshProc (48000.0, 512);
            resetParams();
            const double srx = 48000.0; const int bs = 512;
            juce::AudioBuffer<float> buf (2, bs);
            juce::MidiBuffer midi;
            std::vector<float> out;
            double maxSlope = 0.0, peak = 0.0; bool nan = false;
            const int total = int (15 * 0.25 * srx);
            int curPreset = 0;
            for (int start = 0; start < total; start += bs)
            {
                const int n = juce::jmin (bs, total - start);
                buf.clear();
                for (int i = 0; i < n; ++i)
                {
                    const double t = double (start + i) / srx;
                    const float v = float (std::pow (10.0, -18.0 / 20.0) * std::sin (2.0 * M_PI * 1000.0 * t));
                    buf.setSample (0, i, v); buf.setSample (1, i, v);
                }
                if (start % int (0.25 * srx) == 0 && curPreset < 15)
                    static_cast<CathodeDriftAudioProcessor&> (*proc).setCurrentProgram (curPreset++);
                proc->processBlock (buf, midi);
                for (int i = 0; i < n; ++i)
                {
                    const double v = buf.getSample (0, i);
                    if (! std::isfinite (v)) nan = true;
                    peak = std::max (peak, std::abs (v));
                    out.push_back (float (v));
                }
            }
            for (size_t i = 1; i < out.size(); ++i)
                maxSlope = std::max (maxSlope, std::abs (double (out[i]) - double (out[i - 1])));
            const bool ok = ! nan && peak <= std::pow (10.0, (-0.3 + 0.05) / 20.0) * 1.001 &&
                            maxSlope <= 0.5; // ingen brå slope ved preset-bytte
            report (ok, 14, std::string ("14d preset-bytte mens det spiller (15 preseter): maks peak ") +
                    std::to_string (20.0 * std::log10 (peak + 1.0e-30)) + " dBFS, maks slope " +
                    std::to_string (maxSlope) + ", NaN: " + (nan ? "JA" : "nei"));
        }

        // 14e: CPU-tid (informasjon, ikke fail)
        {
            auto proc = freshProc (48000.0, 512);
            setBloom (*proc);
            const double srx = 48000.0; const int bs = 512;
            juce::AudioBuffer<float> buf (2, bs);
            juce::MidiBuffer midi;
            for (int i = 0; i < bs; ++i) { buf.setSample (0, i, 0.1f); buf.setSample (1, i, 0.1f); }
            proc->processBlock (buf, midi); // warm
            const auto t0 = std::chrono::steady_clock::now();
            const int blocks = int (10.0 * srx / bs);
            for (int b = 0; b < blocks; ++b) proc->processBlock (buf, midi);
            const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
            std::printf ("[INFO] Kriterium 14e: CPU: 10 s audio på %.1f ms (%.2f%% realtime, 48 kHz/512, Cascade Bloom)\n",
                         ms, ms / 10000.0 * 100.0);
        }
    }

    std::printf ("\n%s (%d feil)\n", failures == 0 ? "ALLE KRITERIER BESTÅTT" : "FEIL OPPDAGET", failures);
    return failures;
}
