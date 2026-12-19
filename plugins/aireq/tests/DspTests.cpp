// Offline checks of the audio engine. Build with -DAIREQ_BUILD_TESTS=ON and run AirEQTests.
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include "Dialog.h"
#include "Updater.h"
#include "UpdateButton.h"
#include "GUI/ResponseDisplay.h"
#include <cstdio>

namespace
{
constexpr double fs = 48000.0;
constexpr int block = 512;
int failures = 0;

void check (bool ok, const char* name, double value)
{
    std::printf ("[%s] %-58s %8.2f\n", ok ? "PASS" : "FAIL", name, value);
    if (! ok) ++failures;
}

void set (AirEqAudioProcessor& p, const juce::String& id, float value)
{
    auto* param = p.apvts.getParameter (id);
    jassert (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

void resetAll (AirEqAudioProcessor& p)
{
    for (auto* param : p.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
            r->setValueNotifyingHost (r->getDefaultValue());
}

// Runs a sine (L, R amplitudes) through the processor, returns output RMS in dB of
// the left channel (or right if useRight) measured over the last second.
double runSine (AirEqAudioProcessor& p, double freq, float ampL, float ampR, double seconds = 2.0, bool useRight = false,
                std::vector<float>* capture = nullptr)
{
    p.prepareToPlay (fs, block);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    const int total = (int) (seconds * fs), measureFrom = total - (int) fs;
    double sum = 0.0; int count = 0; double phase = 0.0;
    const double inc = 2.0 * juce::MathConstants<double>::pi * freq / fs;

    for (int pos = 0; pos < total; pos += block)
    {
        for (int i = 0; i < block; ++i)
        {
            const float s = (float) std::sin (phase);
            phase += inc;
            buf.setSample (0, i, s * ampL);
            buf.setSample (1, i, s * ampR);
        }
        p.processBlock (buf, midi);
        for (int i = 0; i < block; ++i)
        {
            const float v = buf.getSample (useRight ? 1 : 0, i);
            if (! std::isfinite (v)) return 999.0;
            if (pos + i >= measureFrom) { sum += (double) v * v; ++count; if (capture) capture->push_back (v); }
        }
    }
    return 10.0 * std::log10 (sum / std::max (1, count) + 1e-30);
}

double sineRmsDb (float amp) { return 20.0 * std::log10 (amp / std::sqrt (2.0)); }


// Main input: 1 kHz at mainAmp (both channels). Sidechain input (if the bus is enabled): 1 kHz at scAmp.
// Returns the output level in dB relative to the main input level.
double runWithSidechain (AirEqAudioProcessor& p, float mainAmp, float scAmp, bool enableBus)
{
    if (auto* bus = p.getBus (true, 1))
    {
        if (enableBus) { bus->setCurrentLayout (juce::AudioChannelSet::stereo()); bus->enable (true); }
        else bus->enable (false);
    }
    p.prepareToPlay (fs, block);
    const int numCh = p.getTotalNumInputChannels();
    juce::AudioBuffer<float> buf (std::max (numCh, 2), block);
    juce::MidiBuffer midi;
    const int total = (int) (2.0 * fs);
    double sum = 0.0; int count = 0; double phase = 0.0;
    const double inc = 2.0 * juce::MathConstants<double>::pi * 1000.0 / fs;
    for (int pos = 0; pos < total; pos += block)
    {
        for (int i = 0; i < block; ++i)
        {
            const float sn = (float) std::sin (phase);
            phase += inc;
            for (int c = 0; c < buf.getNumChannels(); ++c)
                buf.setSample (c, i, sn * (c < 2 ? mainAmp : scAmp));
        }
        p.processBlock (buf, midi);
        for (int i = 0; i < block; ++i)
            if (pos + i >= total - (int) fs) { sum += (double) buf.getSample (0, i) * buf.getSample (0, i); ++count; }
    }
    return 10.0 * std::log10 (sum / count + 1e-30) - sineRmsDb (mainAmp);
}

// Level of one frequency in a signal (Goertzel), in dB relative to a full-scale sine.
double toneLevelDb (const std::vector<float>& x, double freq)
{
    const double w = 2.0 * juce::MathConstants<double>::pi * freq / fs, c = 2.0 * std::cos (w);
    double s1 = 0, s2 = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double hann = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * (double) i / (double) (x.size() - 1));
        const double s0 = x[i] * hann + c * s1 - s2; s2 = s1; s1 = s0;
    }
    const double mag = std::sqrt (s1 * s1 + s2 * s2 - c * s1 * s2);
    return 20.0 * std::log10 (mag / (x.size() * 0.25) + 1e-30);
}
} // namespace

// Renders the editor with some bands on and pink-ish noise in the analyzer, saves a PNG.
static int snapshot (const char* path, const juce::String& mode, float scale)
{
    AirEqAudioProcessor p;
    p.setPlayConfigDetails (2, 2, fs, block);
    auto b = [&] (int i, const char* n, float v) { set (p, params::bandId (i, n), v); };
    b (0, "on", 1); b (0, "type", params::LowCut); b (0, "freq", 35); b (0, "slope", 2);
    b (1, "on", 1); b (1, "type", params::LowShelf); b (1, "freq", 110); b (1, "gain", 2.5f);
    b (2, "on", 1); b (2, "type", params::Bell); b (2, "freq", 320); b (2, "gain", -4); b (2, "q", 1.6f);
    b (2, "dyn", 1); b (2, "thresh", -40); b (2, "range", -6);
    b (3, "on", 1); b (3, "type", params::Bell); b (3, "freq", 2400); b (3, "gain", 2); b (3, "q", 1.2f);
    b (5, "on", 1); b (5, "type", params::HighShelf); b (5, "freq", 9000); b (5, "gain", 3);
    set (p, params::airOn, 1); set (p, params::airFreq, 8000);

    p.prepareToPlay (fs, block);
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    juce::Random rng (3);
    float lp1 = 0, lp2 = 0;
    for (int n = 0; n < 40; ++n)
    {
        for (int i = 0; i < block; ++i)
        {
            const float w = rng.nextFloat() * 2.0f - 1.0f;
            lp1 = 0.97f * lp1 + 0.03f * w; lp2 = 0.6f * lp2 + 0.4f * w;
            const float v = 0.25f * (lp1 * 6.0f + lp2 + 0.3f * w);
            buf.setSample (0, i, v); buf.setSample (1, i, v * 0.9f);
        }
        p.processBlock (buf, midi);
        juce::MessageManager::getInstance()->runDispatchLoopUntil (35);
    }
    if (mode == "update" || mode == "updatedialog")
        for (auto* c : ed->getChildren())
            if (auto* ub = dynamic_cast<UpdateButton*> (c))
            {
                updater::Release r;
                r.valid = true; r.version = "9.9.9"; r.pageUrl = updater::releasesPage;
                r.assetName = "AirEQ-9.9.9-macos.pkg"; r.assetUrl = "https://github.com/Bagareal/Plugins-audio/releases/download/aireq-v9.9.9/AirEQ-9.9.9-macos.pkg";
                ub->onCheckResult (mode == "updatedialog", true, r);
            }
    if (mode.startsWith ("popup"))
        for (auto* c : ed->getChildren())
            if (auto* rd = dynamic_cast<ResponseDisplay*> (c))
            {
                const int band = mode.substring (5).getIntValue();
                rd->showPopup (band);
                rd->setSelected (band);
                rd->refreshPopup();
            }
    if (auto* d = Dialog::find (*ed))
    {
        if (mode == "reset")
            d->show ({}, "Reset all bands and knobs to default?", { { "Cancel", 0 }, { "Reset", 1, true } });
        else if (mode == "save")
            d->show ("Save preset", {}, { { "Cancel", 0 }, { "Save", 1, true } }, {}, "My Vocal", true);
        else if (mode == "import")
            d->show ({}, "2 presets in this file have the same name as one you already have. What should happen to them?",
                     { { "Cancel", 0 }, { "Skip them", 3 }, { "Keep both", 2, true }, { "Replace", 1 } });
        juce::MessageManager::getInstance()->runDispatchLoopUntil (60);
    }
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, scale);
    juce::File (path).deleteFile();
    juce::FileOutputStream os { juce::File (path) };
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("snapshot written: %s\n", path);
    return 0;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc > 2 && juce::String (argv[1]) == "--snapshot")
        return snapshot (argv[2], argc > 3 ? argv[3] : "", argc > 4 ? (float) std::atof (argv[4]) : 1.0f);

    AirEqAudioProcessor p;
    p.setPlayConfigDetails (2, 2, fs, block);

    // 1. Everything off: unity gain
    resetAll (p);
    {
        const double d = runSine (p, 1000.0, 0.5f, 0.5f) - sineRmsDb (0.5f);
        check (std::abs (d) < 0.05, "bypass-like: all bands off, 1 kHz gain (dB)", d);
    }

    // 2. Bell +6 dB at 1 kHz
    resetAll (p);
    set (p, params::bandId (2, "on"), 1); set (p, params::bandId (2, "type"), params::Bell);
    set (p, params::bandId (2, "freq"), 1000); set (p, params::bandId (2, "gain"), 6); set (p, params::bandId (2, "q"), 1);
    {
        const double d = runSine (p, 1000.0, 0.25f, 0.25f) - sineRmsDb (0.25f);
        check (std::abs (d - 6.0) < 0.2, "bell +6 dB @1k: gain at 1 kHz (dB)", d);
        const double d2 = runSine (p, 100.0, 0.25f, 0.25f) - sineRmsDb (0.25f);
        check (std::abs (d2) < 0.3, "bell +6 dB @1k: gain at 100 Hz (dB)", d2);
    }

    // 3. Low cut 200 Hz, 24 dB/oct
    resetAll (p);
    set (p, params::bandId (0, "on"), 1); set (p, params::bandId (0, "type"), params::LowCut);
    set (p, params::bandId (0, "freq"), 200); set (p, params::bandId (0, "slope"), 1);
    {
        const double d = runSine (p, 50.0, 0.5f, 0.5f) - sineRmsDb (0.5f);
        check (d < -40.0, "low cut 200 Hz 24 dB/oct: gain at 50 Hz (dB)", d);
        const double d2 = runSine (p, 200.0, 0.5f, 0.5f) - sineRmsDb (0.5f);
        check (std::abs (d2 + 3.0) < 0.5, "low cut 200 Hz 24 dB/oct: gain at cutoff (dB)", d2);
        const double d3 = runSine (p, 2000.0, 0.5f, 0.5f) - sineRmsDb (0.5f);
        check (std::abs (d3) < 0.1, "low cut 200 Hz 24 dB/oct: gain at 2 kHz (dB)", d3);
    }
    set (p, params::bandId (0, "slope"), 3);
    {
        const double d = runSine (p, 50.0, 0.5f, 0.5f) - sineRmsDb (0.5f);
        check (d < -80.0, "low cut 200 Hz 48 dB/oct: gain at 50 Hz (dB)", d);
    }

    // 4. Dynamic band: cut only when loud
    resetAll (p);
    set (p, params::bandId (3, "on"), 1); set (p, params::bandId (3, "type"), params::Bell);
    set (p, params::bandId (3, "freq"), 1000); set (p, params::bandId (3, "gain"), 0); set (p, params::bandId (3, "q"), 1);
    set (p, params::bandId (3, "dyn"), 1); set (p, params::bandId (3, "thresh"), -30); set (p, params::bandId (3, "range"), -12);
    {
        const double loud = runSine (p, 1000.0, 0.5f, 0.5f) - sineRmsDb (0.5f);
        check (loud < -8.0 && loud > -12.5, "dynamic: loud 1 kHz (-6 dBFS) is reduced (dB)", loud);
        const double quiet = runSine (p, 1000.0, 0.003f, 0.003f) - sineRmsDb (0.003f);
        check (std::abs (quiet) < 0.3, "dynamic: quiet 1 kHz (-50 dBFS) unchanged (dB)", quiet);
        const double other = runSine (p, 100.0, 0.5f, 0.5f) - sineRmsDb (0.5f);
        check (std::abs (other) < 1.0, "dynamic: loud 100 Hz outside band unchanged (dB)", other);
    }

    // 4b. Bypass: a bypassed band keeps its settings but does nothing
    resetAll (p);
    set (p, params::bandId (2, "on"), 1); set (p, params::bandId (2, "type"), params::Bell);
    set (p, params::bandId (2, "freq"), 1000); set (p, params::bandId (2, "gain"), 9); set (p, params::bandId (2, "q"), 1);
    {
        const double on = runSine (p, 1000.0, 0.1f, 0.1f) - sineRmsDb (0.1f);
        check (std::abs (on - 9.0) < 0.5, "bypass test: active +9 dB band (dB)", on);
        set (p, params::bandId (2, "act"), 0);
        const double off = runSine (p, 1000.0, 0.1f, 0.1f) - sineRmsDb (0.1f);
        check (std::abs (off) < 0.05, "bypass: bypassed band does nothing (dB)", off);
        check (p.readBandSettings (2).on && ! p.readBandSettings (2).act, "bypass: band still exists", 0);
    }

    // 4c. Sidechain: dynamics follow the sidechain input when "sc" is on
    resetAll (p);
    set (p, params::bandId (3, "on"), 1); set (p, params::bandId (3, "type"), params::Bell);
    set (p, params::bandId (3, "freq"), 1000); set (p, params::bandId (3, "gain"), 0); set (p, params::bandId (3, "q"), 1);
    set (p, params::bandId (3, "dyn"), 1); set (p, params::bandId (3, "thresh"), -30); set (p, params::bandId (3, "range"), -12);
    {
        set (p, params::bandId (3, "sc"), 0);
        const double own = runWithSidechain (p, 0.003f, 0.5f, true);
        check (std::abs (own) < 0.4, "sidechain off: quiet main, loud sidechain, band stays open (dB)", own);
        set (p, params::bandId (3, "sc"), 1);
        const double ducked = runWithSidechain (p, 0.003f, 0.5f, true);
        check (ducked < -8.0 && ducked > -12.6, "sidechain on: loud sidechain reduces the quiet main (dB)", ducked);
        const double silent = runWithSidechain (p, 0.003f, 0.0f, true);
        check (std::abs (silent) < 0.4, "sidechain on, silent sidechain: band stays open (dB)", silent);
        const double fallback = runWithSidechain (p, 0.5f, 0.0f, false);
        check (fallback < -8.0, "sidechain on but no bus connected: band uses its own signal (dB)", fallback);
    }

    // 4d. A/B compare
    resetAll (p);
    set (p, params::bandId (4, "on"), 1); set (p, params::bandId (4, "gain"), 5);
    {
        auto& pm = p.presets;
        pm.switchAB();                      // to B (first visit: same as A)
        set (p, params::bandId (4, "gain"), -6);
        pm.switchAB();                      // back to A
        check (std::abs (p.apvts.getRawParameterValue (params::bandId (4, "gain"))->load() - 5.0f) < 0.01f, "A/B: A kept its value", 0);
        pm.switchAB();                      // B again
        check (std::abs (p.apvts.getRawParameterValue (params::bandId (4, "gain"))->load() + 6.0f) < 0.01f, "A/B: B kept its value", 0);
        pm.copyToOtherSlot();
        pm.switchAB();
        check (std::abs (p.apvts.getRawParameterValue (params::bandId (4, "gain"))->load() + 6.0f) < 0.01f, "A/B: copy B to A", 0);
    }

    // 5. Mid/Side: a band on Side does nothing to a mono (L = R) signal
    resetAll (p);
    set (p, params::bandId (1, "on"), 1); set (p, params::bandId (1, "type"), params::Bell);
    set (p, params::bandId (1, "freq"), 1000); set (p, params::bandId (1, "gain"), 12); set (p, params::bandId (1, "place"), params::Side);
    {
        const double d = runSine (p, 1000.0, 0.25f, 0.25f) - sineRmsDb (0.25f);
        check (std::abs (d) < 0.05, "side-only +12 dB band on mono signal (dB)", d);
        const double d2 = runSine (p, 1000.0, 0.25f, -0.25f) - sineRmsDb (0.25f);
        check (std::abs (d2 - 12.0) < 0.3, "side-only +12 dB band on pure side signal (dB)", d2);
    }

    // 6. Air saturation adds harmonics above its frequency, nothing below
    resetAll (p);
    set (p, params::airOn, 1); set (p, params::airFreq, 3000); set (p, params::airDrive, 18); set (p, params::airMix, 100);
    {
        std::vector<float> out;
        runSine (p, 5000.0, 0.5f, 0.5f, 2.0, false, &out);
        const double h3 = toneLevelDb (out, 15000.0);
        check (h3 > -50.0, "air on: 3rd harmonic of 5 kHz present (dBFS)", h3);

        std::vector<float> outLow;
        const double low = runSine (p, 200.0, 0.5f, 0.5f, 2.0, false, &outLow) - sineRmsDb (0.5f);
        check (std::abs (low) < 0.1, "air on: 200 Hz level unchanged (dB)", low);
        const double h3low = toneLevelDb (outLow, 600.0);
        check (h3low < -90.0, "air on: no harmonics from 200 Hz (dBFS)", h3low);
    }
    set (p, params::airChar, params::Tube);
    {
        std::vector<float> out;
        runSine (p, 5000.0, 0.5f, 0.5f, 2.0, false, &out);
        const double h2 = toneLevelDb (out, 10000.0);
        check (h2 > -50.0, "air tube: 2nd harmonic of 5 kHz present (dBFS)", h2);
    }
    set (p, params::airOn, 0);
    {
        std::vector<float> out;
        runSine (p, 5000.0, 0.5f, 0.5f, 2.0, false, &out);
        const double h3 = toneLevelDb (out, 15000.0);
        check (h3 < -100.0, "air off: no harmonics (dBFS)", h3);
    }

    // 7. Stress: extreme settings with noise, no NaN / Inf / runaway
    resetAll (p);
    juce::Random rng (1);
    for (int b = 0; b < params::numBands; ++b)
    {
        set (p, params::bandId (b, "on"), 1);
        set (p, params::bandId (b, "type"), (float) (b % 6));
        set (p, params::bandId (b, "freq"), b % 2 ? 20000.0f : 20.0f);
        set (p, params::bandId (b, "gain"), b % 2 ? 24.0f : -24.0f);
        set (p, params::bandId (b, "q"), b % 3 ? 18.0f : 0.1f);
        set (p, params::bandId (b, "slope"), 3);
        set (p, params::bandId (b, "dyn"), 1);
        set (p, params::bandId (b, "attack"), 0.1f);
        set (p, params::bandId (b, "release"), 5.0f);
    }
    set (p, params::airOn, 1); set (p, params::airDrive, 24); set (p, params::airMix, 100);
    {
        p.prepareToPlay (fs, block);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        bool finite = true; float peak = 0.0f;
        for (int n = 0; n < 400; ++n)
        {
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i)
                    buf.setSample (c, i, rng.nextFloat() * 2.0f - 1.0f);
            // move parameters while running
            set (p, params::bandId (n % 6, "freq"), 20.0f + 19980.0f * rng.nextFloat());
            set (p, params::bandId (n % 6, "type"), (float) rng.nextInt (6));
            p.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i)
                {
                    const float v = buf.getSample (c, i);
                    finite &= std::isfinite (v);
                    peak = std::max (peak, std::abs (v));
                }
        }
        check (finite, "stress: extreme settings + noise stay finite (peak)", peak);

        // Stability: after the input stops, the output must die out.
        float tail = 0.0f;
        for (int n = 0; n < 200; ++n)
        {
            buf.clear();
            p.processBlock (buf, midi);
            if (n >= 190)
                for (int c = 0; c < 2; ++c)
                    tail = std::max (tail, buf.getMagnitude (c, 0, block));
        }
        check (std::isfinite (tail) && tail < 1.0e-4f, "stress: output decays to silence after input stops", tail);
    }

    // 8. State save / restore
    resetAll (p);
    set (p, params::bandId (4, "freq"), 3333.0f);
    {
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        set (p, params::bandId (4, "freq"), 100.0f);
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        const float f = p.apvts.getRawParameterValue (params::bandId (4, "freq"))->load();
        check (std::abs (f - 3333.0f) < 1.0f, "state save/restore keeps band 5 freq (Hz)", f);
    }

    // 8b. Selectable oversampling: Off / 2x / 4x / 8x
    {
        resetAll (p);
        set (p, params::airOn, 1); set (p, params::airFreq, 3000); set (p, params::airDrive, 24); set (p, params::airMix, 100);
        double alias[4] {}; int latency[4] {};
        for (int os = 0; os < 4; ++os)
        {
            set (p, params::airOs, (float) os);
            std::vector<float> out;
            runSine (p, 9000.0, 0.5f, 0.5f, 2.0, false, &out);
            alias[os] = toneLevelDb (out, 21000.0); // 3rd harmonic of 9 kHz folds back to 21 kHz
            latency[os] = p.getLatencySamples();
            std::printf ("        oversampling %dx: latency %d samples, alias at 21 kHz %.1f dBFS\n", os == 0 ? 1 : 1 << os, latency[os], alias[os]);

            const double low = runSine (p, 1000.0, 0.25f, 0.25f) - sineRmsDb (0.25f);
            check (std::abs (low) < 0.1, "oversampling: 1 kHz level unchanged (dB)", low);
        }
        check (latency[0] == 0, "oversampling off: no latency", latency[0]);
        check (latency[1] > 0 && latency[2] > latency[1] && latency[3] > latency[2], "oversampling: latency grows with the factor", latency[3]);
        check (alias[0] > -70.0, "oversampling off: aliasing is audible in the test (dBFS)", alias[0]);
        check (alias[3] < alias[0] - 30.0, "oversampling 8x: aliasing much lower than off (dB)", alias[0] - alias[3]);

        // Switching while audio runs must stay finite and click-free enough to recover
        set (p, params::airOs, 1);
        p.prepareToPlay (fs, block);
        juce::AudioBuffer<float> buf (2, block);
        juce::MidiBuffer midi;
        bool finite = true; double phase = 0.0;
        for (int n = 0; n < 80; ++n)
        {
            if (n % 10 == 0) set (p, params::airOs, (float) ((n / 10) % 4));
            for (int i = 0; i < block; ++i)
            {
                const float v = 0.5f * (float) std::sin (phase); phase += 0.13;
                buf.setSample (0, i, v); buf.setSample (1, i, v);
            }
            p.processBlock (buf, midi);
            for (int i = 0; i < block; ++i)
                if (! std::isfinite (buf.getSample (0, i)) || std::abs (buf.getSample (0, i)) > 4.0f) finite = false;
        }
        check (finite, "oversampling: switching during playback stays finite", finite ? 1 : 0);
    }

    // 8c. Update check logic (no network): version comparison and GitHub release parsing
    {
        check (updater::isNewer ("0.3.1", "0.3.0") && updater::isNewer ("v0.10.0", "0.9.9") && updater::isNewer ("1.0.0", "0.99.99"),
               "updater: newer versions are detected (incl. 0.10 > 0.9)", 1);
        check (! updater::isNewer ("0.3.0", "0.3.0") && ! updater::isNewer ("0.2.9", "0.3.0") && ! updater::isNewer ("0.3", "0.3.0"),
               "updater: same or older versions are not updates", 1);
        check (updater::currentVersion().isNotEmpty() && updater::currentVersion() != "0.0.0", "updater: build knows its version", 1);

        const juce::String json = R"([
            {"tag_name":"installer","draft":false,"prerelease":false,"html_url":"https://github.com/Bagareal/Plugins-audio/releases/tag/installer","assets":[
              {"name":"Plugins-audio-installer-macos.pkg","browser_download_url":"https://github.com/Bagareal/Plugins-audio/releases/download/installer/Plugins-audio-installer-macos.pkg"}]},
            {"tag_name":"goldrack-v5.0.0","draft":false,"prerelease":false,"html_url":"https://github.com/Bagareal/Plugins-audio/releases/tag/goldrack-v5.0.0","assets":[
              {"name":"goldRack-5.0.0-macos.pkg","browser_download_url":"https://github.com/Bagareal/Plugins-audio/releases/download/goldrack-v5.0.0/goldRack-5.0.0-macos.pkg"}]},
            {"tag_name":"aireq-v0.8.0","draft":false,"prerelease":false,"html_url":"https://github.com/Bagareal/Plugins-audio/releases/tag/aireq-v0.8.0","assets":[
              {"name":"AirEQ-0.8.0-macos.pkg","browser_download_url":"https://github.com/Bagareal/Plugins-audio/releases/download/aireq-v0.8.0/AirEQ-0.8.0-macos.pkg"}]},
            {"tag_name":"aireq-v0.9.0","draft":false,"prerelease":false,
             "html_url":"https://github.com/Bagareal/Plugins-audio/releases/tag/aireq-v0.9.0","assets":[
              {"name":"AirEQ-0.9.0-linux-x64.tar.gz","browser_download_url":"https://github.com/Bagareal/Plugins-audio/releases/download/aireq-v0.9.0/AirEQ-0.9.0-linux-x64.tar.gz","digest":"sha256:AAAA"},
              {"name":"AirEQ-0.9.0-macos.pkg","browser_download_url":"https://github.com/Bagareal/Plugins-audio/releases/download/aireq-v0.9.0/AirEQ-0.9.0-macos.pkg","digest":"sha256:26eabd810291cd7cd32dd4e9c4c5d7070f4ca31d0abc7243b043612976cb7ecf"},
              {"name":"AirEQ-0.9.0-windows-setup.exe","browser_download_url":"https://github.com/Bagareal/Plugins-audio/releases/download/aireq-v0.9.0/AirEQ-0.9.0-windows-setup.exe"}]}
        ])";
        const juce::String prefix = updater::tagPrefix();
        check (prefix == "aireq-v", "updater: release tags of this plug-in start with its id", 1);
        const auto mac = updater::parseLatestRelease (json, prefix, "macos.pkg");
        check (mac.valid && mac.version == "0.9.0" && mac.assetName == "AirEQ-0.9.0-macos.pkg"
                   && mac.sha256 == "26eabd810291cd7cd32dd4e9c4c5d7070f4ca31d0abc7243b043612976cb7ecf",
               "updater: newest release of this plug-in only (not goldRack 5.0.0, not the installer release, not 0.8.0)", 1);
        const auto win = updater::parseLatestRelease (json, prefix, "windows-setup.exe");
        check (win.valid && win.assetName.endsWith ("windows-setup.exe") && win.sha256.isEmpty(), "updater: Windows installer found, no checksum is fine", 1);
        check (updater::parseLatestRelease (json, prefix, "nothing.zip").assetUrl.isEmpty(), "updater: no installer for an unknown system", 1);
        check (! updater::parseLatestRelease ("not json", prefix, "macos.pkg").valid, "updater: garbage is rejected", 1);
        check (! updater::parseLatestRelease ("[]", prefix, "macos.pkg").valid && ! updater::parseLatestRelease (json, "other-v", "macos.pkg").valid,
               "updater: no release with this tag prefix means no update", 1);
        check (updater::parseLatestRelease (json.replace ("\"tag_name\":\"aireq-v0.9.0\",\"draft\":false,\"prerelease\":false", "\"tag_name\":\"aireq-v0.9.0\",\"draft\":false,\"prerelease\":true"),
                                            prefix, "macos.pkg").version == "0.8.0",
               "updater: pre-releases are ignored", 1);
        check (! updater::isTrustedDownloadUrl ("https://evil.example.com/Bagareal/Plugins-audio/releases/download/v1/x.pkg")
                   && ! updater::isTrustedDownloadUrl ("http://github.com/Bagareal/Plugins-audio/releases/download/v1/x.pkg")
                   && updater::isTrustedDownloadUrl ("https://github.com/Bagareal/Plugins-audio/releases/download/aireq-v1/x.pkg"),
               "updater: only HTTPS downloads from the project's releases are accepted", 1);
        const auto evil = updater::parseLatestRelease (json.replace ("https://github.com/Bagareal/Plugins-audio/releases/download/aireq-v0.9.0/AirEQ-0.9.0-macos.pkg",
                                                                     "https://evil.example.com/AirEQ-0.9.0-macos.pkg"), prefix, "macos.pkg");
        check (evil.valid && evil.assetUrl.isEmpty(), "updater: an installer from another host is dropped", 1);
    }

    // 9. Presets: factory load, user save/load/rename/delete, dirty flag, reset, next/prev
    {
        auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("AirEQPresetTest");
        dir.deleteRecursively();
        auto& pm = p.presets;
        pm.setDirectory (dir);

        pm.resetAll();
        check (! pm.isDirty() && pm.getCurrentName() == "Default", "presets: reset gives clean Default", 0);

        const int deEsser = pm.getFactoryNames().indexOf ("De-esser");
        pm.loadFactory (deEsser);
        const float f = p.apvts.getRawParameterValue (params::bandId (2, "freq"))->load();
        const bool dyn = p.apvts.getRawParameterValue (params::bandId (2, "dyn"))->load() > 0.5f;
        check (std::abs (f - 6500.0f) < 1.0f && dyn && pm.getCurrentName() == "De-esser", "presets: factory De-esser loads band 3 at 6.5 kHz (Hz)", f);

        set (p, params::bandId (2, "gain"), 3.0f);
        check (pm.isDirty(), "presets: editing marks the preset modified", 1);

        check (pm.saveUser ("My Vocal") && dir.getChildFile ("My Vocal.aireqpreset").existsAsFile(), "presets: user preset saved to file", 1);
        check (! pm.isDirty() && pm.isCurrentUserPreset(), "presets: after save the preset is clean and user", 1);

        pm.resetAll();
        pm.loadUser ("My Vocal");
        const float g = p.apvts.getRawParameterValue (params::bandId (2, "gain"))->load();
        check (std::abs (g - 3.0f) < 0.01f && pm.getCurrentName() == "My Vocal", "presets: user preset loads back (gain dB)", g);

        check (pm.renameUser ("My Vocal", "Vocal 2") && pm.getUserNames().contains ("Vocal 2") && pm.getCurrentName() == "Vocal 2",
               "presets: rename", 1);

        pm.loadFactory (0);
        pm.loadNext (-1); // wraps from the first factory preset to the last user preset
        check (pm.getCurrentName() == "Vocal 2", "presets: previous from first factory goes to last user", 1);
        pm.loadNext (1);
        check (pm.getCurrentName() == "Default", "presets: next wraps back to Default", 1);

        check (pm.deleteUser ("Vocal 2") && pm.getUserNames().isEmpty(), "presets: delete", 1);

        // Backup: export all user presets, wipe them, import them back
        {
            pm.resetAll();
            set (p, params::bandId (1, "gain"), -4.0f);
            pm.saveUser ("Backup A");
            set (p, params::bandId (1, "gain"), 5.0f);
            pm.saveUser ("Backup B");

            auto bank = dir.getChildFile ("backup.aireqbank");
            check (pm.exportBank (bank) == 2 && bank.existsAsFile(), "backup: export writes one file with 2 presets", 2);
            check (pm.readBankNames (bank).size() == 2, "backup: bank lists its 2 presets", 2);

            pm.deleteUser ("Backup A");
            pm.deleteUser ("Backup B");
            check (pm.getUserNames().isEmpty(), "backup: presets removed before import", 0);

            auto r = pm.importBank (bank, PresetManager::ImportMode::keepBoth);
            check (r.added == 2 && pm.getUserNames().size() == 2, "backup: import restores both presets", r.added);
            pm.resetAll();
            pm.loadUser ("Backup A");
            const float ga = p.apvts.getRawParameterValue (params::bandId (1, "gain"))->load();
            pm.loadUser ("Backup B");
            const float gb = p.apvts.getRawParameterValue (params::bandId (1, "gain"))->load();
            check (std::abs (ga + 4.0f) < 0.01f && std::abs (gb - 5.0f) < 0.01f, "backup: imported presets keep their values (gain dB)", gb);

            r = pm.importBank (bank, PresetManager::ImportMode::keepBoth);
            check (r.added == 2 && pm.getUserNames().size() == 4 && pm.getUserNames().contains ("Backup A (2)"),
                   "backup: keep both renames clashes to 'Name (2)'", pm.getUserNames().size());
            r = pm.importBank (bank, PresetManager::ImportMode::skipExisting);
            check (r.skipped == 2 && pm.getUserNames().size() == 4, "backup: skip leaves existing presets alone", r.skipped);
            r = pm.importBank (bank, PresetManager::ImportMode::replace);
            check (r.replaced == 2 && pm.getUserNames().size() == 4, "backup: replace overwrites in place", r.replaced);

            // A single preset file is importable too; garbage is rejected
            auto single = dir.getChildFile ("Backup A.aireqpreset");
            auto copy = dir.getChildFile ("elsewhere").getChildFile ("Shared Preset.aireqpreset");
            copy.getParentDirectory().createDirectory();
            single.copyFileTo (copy);
            check (pm.readBankNames (copy).contains ("Shared Preset"), "backup: single preset file is recognised", 1);
            pm.importBank (copy, PresetManager::ImportMode::keepBoth);
            check (pm.getUserNames().contains ("Shared Preset"), "backup: single preset file imports", 1);

            auto junk = dir.getChildFile ("junk.aireqbank");
            junk.replaceWithText ("this is not xml");
            check (pm.readBankNames (junk).isEmpty() && pm.importBank (junk, PresetManager::ImportMode::keepBoth).added == 0,
                   "backup: invalid file is rejected", 0);

            for (auto& n : pm.getUserNames())
                pm.deleteUser (n);
        }

        // Undo / redo
        pm.resetAll();
        auto before = pm.captureValues();
        set (p, params::bandId (0, "freq"), 500.0f);
        p.pushUndoSnapshot (before);
        p.undo();
        const float u = p.apvts.getRawParameterValue (params::bandId (0, "freq"))->load();
        p.redo();
        const float r = p.apvts.getRawParameterValue (params::bandId (0, "freq"))->load();
        check (std::abs (u - 40.0f) < 0.5f && std::abs (r - 500.0f) < 0.5f, "undo/redo restores band 1 freq (undo Hz)", u);

        dir.deleteRecursively();
    }

    // Solo (headphones button): only the band's own frequencies are heard, the band's gain is not applied
    resetAll (p);
    set (p, params::bandId (2, "on"), 1); set (p, params::bandId (2, "type"), params::Bell);
    set (p, params::bandId (2, "freq"), 1000); set (p, params::bandId (2, "gain"), 12); set (p, params::bandId (2, "q"), 2);
    p.soloBand.store (2);
    {
        const double inBand = runSine (p, 1000.0, 0.25f, 0.25f) - sineRmsDb (0.25f);
        check (std::abs (inBand) < 0.6, "solo bell @1k: level of 1 kHz (dB, no band gain)", inBand);
        const double lo = runSine (p, 100.0, 0.25f, 0.25f) - sineRmsDb (0.25f);
        check (lo < -30.0, "solo bell @1k: level of 100 Hz (dB)", lo);
        const double hi = runSine (p, 10000.0, 0.25f, 0.25f) - sineRmsDb (0.25f);
        check (hi < -30.0, "solo bell @1k: level of 10 kHz (dB)", hi);
    }
    set (p, params::bandId (2, "type"), params::LowCut); set (p, params::bandId (2, "freq"), 200);
    {
        const double lo = runSine (p, 50.0, 0.25f, 0.25f) - sineRmsDb (0.25f);
        const double hi = runSine (p, 2000.0, 0.25f, 0.25f) - sineRmsDb (0.25f);
        check (std::abs (lo) < 0.6, "solo low cut @200: level of 50 Hz (the cut part, dB)", lo);
        check (hi < -30.0, "solo low cut @200: level of 2 kHz (dB)", hi);
    }
    p.soloBand.store (-1);
    {
        const double d = runSine (p, 2000.0, 0.25f, 0.25f) - sineRmsDb (0.25f);
        check (std::abs (d) < 0.3, "solo off: 2 kHz back to normal (dB)", d);
    }

    std::printf ("\nLatency: %d samples\n%s\n", p.getLatencySamples(), failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED");
    return failures == 0 ? 0 : 1;
}
