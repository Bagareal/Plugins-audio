// Offline checks of the audio engine. Build with -DGOLDRACK_BUILD_TESTS=ON and run goldRackTests.
// Optional argument: a path; the editor is then rendered to that PNG file (one per module).
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <cstdio>
#include <chrono>
#include <set>

namespace
{
constexpr double fs = 48000.0;
constexpr int block = 512;
int failures = 0;

void check (bool ok, const char* name, double value)
{
    std::printf ("[%s] %-64s %9.2f\n", ok ? "PASS" : "FAIL", name, value);
    if (! ok) ++failures;
}

void set (GoldRackProcessor& p, const juce::String& id, float value)
{
    auto* param = p.apvts.getParameter (id);
    jassert (param != nullptr);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

void resetAll (GoldRackProcessor& p, bool hq = false)
{
    for (auto* param : p.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (param))
            r->setValueNotifyingHost (r->getDefaultValue());
    set (p, params::hq, hq ? 1.0f : 0.0f);
}

// Only the EQ (and optionally the saturator) on: measures filters without the dynamics.
void eqOnly (GoldRackProcessor& p)
{
    for (int m : { params::DeEss, params::DePlose, params::Comp, params::Sat })
        set (p, params::moduleOn (m), 0.0f);
}

void allModules (GoldRackProcessor& p, bool on)
{
    for (int m = 0; m < params::numModules; ++m)
        set (p, params::moduleOn (m), on ? 1.0f : 0.0f);
}

// Runs a sine through the processor; returns the output RMS (dB, left channel) of the last second.
// The output of the last second is stored in 'capture' if given.
double runSine (GoldRackProcessor& p, double freq, float amp, double seconds = 2.0, std::vector<float>* capture = nullptr)
{
    p.prepareToPlay (fs, block);
    juce::AudioBuffer<float> buf (p.getTotalNumInputChannels(), block);
    juce::MidiBuffer midi;
    const int total = (int) (seconds * fs), measureFrom = total - (int) fs;
    double sum = 0.0; int count = 0; double phase = 0.0;
    const double inc = 2.0 * juce::MathConstants<double>::pi * freq / fs;
    for (int pos = 0; pos < total; pos += block)
    {
        buf.clear();
        for (int i = 0; i < block; ++i)
        {
            const float s = (float) std::sin (phase) * amp;
            phase += inc;
            buf.setSample (0, i, s);
            buf.setSample (1, i, s);
        }
        p.processBlock (buf, midi);
        for (int i = 0; i < block; ++i)
        {
            const float v = buf.getSample (0, i);
            if (! std::isfinite (v)) return 999.0;
            if (pos + i >= measureFrom) { sum += (double) v * v; ++count; if (capture) capture->push_back (v); }
        }
    }
    return 10.0 * std::log10 (sum / std::max (1, count) + 1e-30);
}

double sineRmsDb (float amp) { return 20.0 * std::log10 (amp / std::sqrt (2.0)); }

// Level of one frequency (Goertzel), dB relative to a full-scale sine.
double toneLevelDb (const std::vector<float>& x, double freq)
{
    const double w = 2.0 * juce::MathConstants<double>::pi * freq / fs, c = 2.0 * std::cos (w);
    double s1 = 0, s2 = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double win = 0.5 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * (double) i / (double) (x.size() - 1));
        const double s0 = x[i] * win + c * s1 - s2;
        s2 = s1; s1 = s0;
    }
    const double power = s1 * s1 + s2 * s2 - c * s1 * s2;
    return 20.0 * std::log10 (std::sqrt (power) * 4.0 / (double) x.size() + 1e-30);
}

void renderEditor (GoldRackProcessor& p, const juce::File& file, int module)
{
    resetAll (p, true);
    p.presets.loadFactory (1); // Lead Vocal Clean
    std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
    auto* gold = dynamic_cast<GoldRackEditor*> (ed.get());
    p.prepareToPlay (fs, block);

    // Feed a voice-like signal (harmonics + noise bursts) so meters and analyzer move.
    juce::AudioBuffer<float> buf (p.getTotalNumInputChannels(), block);
    juce::MidiBuffer midi;
    juce::Random rng (3);
    double phase = 0.0;
    for (int b = 0; b < 200; ++b)
    {
        buf.clear();
        for (int i = 0; i < block; ++i)
        {
            const double t = (double) (b * block + i) / fs;
            const double env = 0.5 + 0.5 * std::sin (2.0 * juce::MathConstants<double>::pi * 2.0 * t);
            double s = 0.0;
            for (int h = 1; h <= 12; ++h) s += std::sin (phase * h) / h;
            phase += 2.0 * juce::MathConstants<double>::pi * 180.0 / fs;
            s = 0.25 * env * s + 0.06 * env * (rng.nextFloat() * 2.0f - 1.0f);
            buf.setSample (0, i, (float) s);
            buf.setSample (1, i, (float) s);
        }
        p.processBlock (buf, midi);
        if (b % 4 == 0)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (34);
    }
    (void) gold;
    // Select the module by clicking its card in the chain strip.
    if (auto* strip = [&]() -> ChainStrip* {
            std::function<ChainStrip* (juce::Component*)> find = [&] (juce::Component* c) -> ChainStrip* {
                if (auto* s = dynamic_cast<ChainStrip*> (c)) return s;
                for (auto* child : c->getChildren()) if (auto* r = find (child)) return r;
                return nullptr; };
            return find (ed.get()); }())
    {
        const auto order = params::decodeOrder ((int) p.apvts.getRawParameterValue (params::order)->load());
        int slot = 0;
        while (order[(size_t) slot] != module) ++slot;
        const float w = (float) strip->getWidth() / (float) params::numModules;
        const juce::Point<float> pos ((float) slot * w + w * 0.6f, (float) strip->getHeight() * 0.7f);
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        juce::MouseEvent e (src, pos, juce::ModifierKeys(), 1.0f, 0, 0, 0, 0, strip, strip, juce::Time::getCurrentTime(), pos,
                            juce::Time::getCurrentTime(), 1, false);
        strip->mouseDown (e);
        strip->mouseUp (e);
    }
    for (int i = 0; i < 20; ++i)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (34);
    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    file.deleteFile();
    juce::FileOutputStream os (file);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("Saved %s\n", file.getFullPathName().toRawUTF8());
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    GoldRackProcessor p;
    p.presets.setDirectory (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("goldRackTestPresets"));

    if (argc > 1)
    {
        const juce::File base { juce::String (argv[1]) };
        const int modules[] = { params::Eq, params::Sat, params::DeEss, params::Comp };
        const char* names[] = { "eq", "sat", "deess", "comp" };
        for (int i = 0; i < 4; ++i)
            renderEditor (p, base.getSiblingFile (base.getFileNameWithoutExtension() + "-" + names[i] + ".png"), modules[i]);
        return 0;
    }

    // --- Order encoding ---
    {
        bool ok = true;
        std::set<params::Order> seen;
        for (int i = 0; i < params::numOrders; ++i)
        {
            const auto o = params::decodeOrder (i);
            ok = ok && params::encodeOrder (o) == i;
            seen.insert (o);
        }
        check (ok && seen.size() == 120, "order: 120 permutations, encode(decode(i)) == i", (double) seen.size());
        const auto def = params::decodeOrder (0);
        check (def[0] == params::DePlose && def[1] == params::Eq && def[4] == params::Sat, "order: default De-plose, EQ, Comp, De-ess, Sat", 0);
    }

    // --- Transparency ---
    for (int hq = 0; hq < 2; ++hq)
    {
        resetAll (p, hq == 1);
        const double out = runSine (p, 1000.0, 0.25f) - sineRmsDb (0.25f);
        check (std::abs (out) < 0.3, hq ? "default settings, HQ: 1 kHz at -12 dBFS unchanged (dB)" : "default settings, Eco: 1 kHz at -12 dBFS unchanged (dB)", out);
    }
    {
        resetAll (p);
        allModules (p, false);
        p.prepareToPlay (fs, block);
        juce::AudioBuffer<float> buf (p.getTotalNumInputChannels(), block), ref (2, block);
        juce::MidiBuffer midi;
        juce::Random rng (1);
        double maxDiff = 0.0;
        for (int b = 0; b < 50; ++b)
        {
            buf.clear();
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i)
                {
                    const float v = rng.nextFloat() - 0.5f;
                    buf.setSample (c, i, v);
                    ref.setSample (c, i, v);
                }
            p.processBlock (buf, midi);
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i)
                    maxDiff = std::max (maxDiff, (double) std::abs (buf.getSample (c, i) - ref.getSample (c, i)));
        }
        check (maxDiff < 1.0e-6, "all modules off, Eco: output identical to input (max diff)", maxDiff);
    }
    {
        resetAll (p, true); p.prepareToPlay (fs, block);
        const int hqLat = p.getLatencySamples();
        resetAll (p, false); p.prepareToPlay (fs, block);
        const int ecoLat = p.getLatencySamples();
        check (ecoLat == 0 && hqLat > 0 && hqLat < 64, "latency: Eco 0 samples, HQ small (HQ samples)", hqLat);
    }

    // --- EQ ---
    for (int hq = 0; hq < 2; ++hq)
    {
        resetAll (p, hq == 1);
        set (p, params::eqMid, 6.0f); set (p, params::eqMidFreq, 1000.0f);
        const double out = runSine (p, 1000.0, 0.1f) - sineRmsDb (0.1f);
        check (std::abs (out - 6.0) < 0.3, hq ? "EQ mid +6 dB at 1 kHz, HQ (dB)" : "EQ mid +6 dB at 1 kHz, Eco (dB)", out);
    }
    {
        resetAll (p);
        set (p, params::eqLow, 6.0f);
        const double out = runSine (p, 40.0, 0.1f) - sineRmsDb (0.1f);
        check (out > 5.0 && out < 7.0, "EQ low shelf +6 dB measured at 40 Hz (dB)", out);
        resetAll (p); eqOnly (p);
        set (p, params::eqAir, 6.0f);
        const double air = runSine (p, 16000.0, 0.1f) - sineRmsDb (0.1f);
        check (air > 4.0 && air < 7.0, "EQ air +6 dB measured at 16 kHz (dB)", air);
        resetAll (p);
        set (p, params::eqHpf, 200.0f);
        const double hp = runSine (p, 50.0, 0.1f) - sineRmsDb (0.1f);
        check (hp < -18.0, "EQ HPF 200 Hz: 50 Hz attenuated (dB)", hp);
    }
    for (int c = 0; c < params::numColors; ++c)
    {
        resetAll (p);
        set (p, params::eqColor, (float) c); set (p, params::eqSat, 0.0f);
        set (p, params::eqMid, 6.0f); set (p, params::eqMidFreq, 1000.0f);
        const double out = runSine (p, 1000.0, 0.1f) - sineRmsDb (0.1f);
        const auto name = "EQ colour " + params::colorNames[c] + ": mid +6 dB at 1 kHz (dB)";
        check (std::abs (out - 6.0) < 0.5, name.toRawUTF8(), out);
    }
    {
        double thd[params::numColors] {};
        for (int c = 0; c < params::numColors; ++c)
        {
            resetAll (p, true); eqOnly (p);
            set (p, params::eqColor, (float) c); set (p, params::eqSat, 100.0f);
            std::vector<float> cap;
            runSine (p, 200.0, 0.7f, 2.0, &cap);
            const double f0 = toneLevelDb (cap, 200.0);
            thd[c] = std::max (toneLevelDb (cap, 400.0), toneLevelDb (cap, 600.0)) - f0;
        }
        check (thd[params::Clean] < -90.0, "EQ colour Clean adds no harmonics (dBc)", thd[params::Clean]);
        check (thd[params::BritishE] > -45.0, "EQ colour British E at 100% sat adds harmonics (dBc)", thd[params::BritishE]);
        check (thd[params::ClassA] > -40.0, "EQ colour Class A at 100% sat adds harmonics (dBc)", thd[params::ClassA]);
        check (thd[params::American] > -45.0, "EQ colour American at 100% sat adds harmonics (dBc)", thd[params::American]);
    }

    // --- Saturation ---
    {
        for (int mode = 0; mode < 2; ++mode)
        {
            resetAll (p, true);
            set (p, params::moduleOn (params::Sat), 1.0f);
            set (p, params::satMode, (float) mode); set (p, params::satDrive, 12.0f);
            std::vector<float> cap;
            const double out = runSine (p, 220.0, 0.25f, 2.0, &cap) - sineRmsDb (0.25f);
            const double h2 = toneLevelDb (cap, 440.0) - toneLevelDb (cap, 220.0);
            const double h3 = toneLevelDb (cap, 660.0) - toneLevelDb (cap, 220.0);
            check (std::abs (out) < 3.0, mode ? "Saturate Modern 12 dB: level about the same at -12 dBFS (dB)" : "Saturate Vintage 12 dB: level about the same at -12 dBFS (dB)", out);
            if (mode == 0)
                check (h2 > -40.0, "Saturate Vintage: 2nd harmonic present (dBc)", h2);
            else
                check (h3 > -30.0, "Saturate Modern: strong 3rd harmonic (dBc)", h3);
        }
        resetAll (p);
        set (p, params::moduleOn (params::Sat), 1.0f); set (p, params::satDrive, 18.0f); set (p, params::satMix, 0.0f);
        const double dry = runSine (p, 1000.0, 0.25f) - sineRmsDb (0.25f);
        check (std::abs (dry) < 0.1, "Saturate mix 0%: unchanged (dB)", dry);
    }

    // --- De-esser ---
    {
        resetAll (p);
        set (p, params::desThresh, -30.0f); set (p, params::desRange, 10.0f);
        const double ess = runSine (p, 9000.0, 0.3f) - sineRmsDb (0.3f);
        check (ess < -6.0 && ess > -10.6, "De-ess split: 9 kHz at -10 dBFS reduced by up to the range (dB)", ess);
        const double gr = p.getGainReduction (params::DeEss);
        check (gr > 6.0 && gr < 10.6, "De-ess gain reduction meter (dB)", gr);
        const double low = runSine (p, 500.0, 0.3f) - sineRmsDb (0.3f);
        check (std::abs (low) < 0.5, "De-ess: 500 Hz untouched (dB)", low);
        set (p, params::desListen, 1.0f);
        const double listen = runSine (p, 500.0, 0.3f) - sineRmsDb (0.3f);
        check (listen < -20.0, "De-ess listen: only the sibilance band is heard (500 Hz, dB)", listen);
    }
    // --- De-ploser ---
    {
        resetAll (p);
        set (p, params::dplThresh, -30.0f); set (p, params::dplRange, 12.0f);
        const double pop = runSine (p, 50.0, 0.5f) - sineRmsDb (0.5f);
        check (pop < -6.0 && pop > -12.6, "De-plose: 50 Hz at -6 dBFS reduced (dB)", pop);
        const double mid = runSine (p, 2000.0, 0.5f) - sineRmsDb (0.5f);
        check (std::abs (mid) < 0.5, "De-plose: 2 kHz untouched (dB)", mid);
    }
    // --- Compressor ---
    {
        resetAll (p);
        set (p, params::cmpAmount, 6.0f); set (p, params::cmpRatio, 4.0f);
        const double out = runSine (p, 1000.0, 0.5f) - sineRmsDb (0.5f);
        // threshold -18, input peak -6: 12 dB over, ratio 4 -> 9 dB reduction, make-up +6.75 dB
        check (out > -3.8 && out < -0.8, "Comp 6 (thr -18, 4:1), 1 kHz at -6 dBFS: net level change (dB)", out);
        const double gr = p.getGainReduction (params::Comp);
        check (gr > 7.0 && gr < 10.5, "Comp gain reduction meter (dB)", gr);

        resetAll (p);
        set (p, params::cmpGate, -40.0f);
        const double gated = runSine (p, 1000.0, 0.001f) - sineRmsDb (0.001f);
        check (gated < -20.0, "Gate -40 dB: signal at -60 dBFS closed (dB)", gated);
        const double open = runSine (p, 1000.0, 0.1f) - sineRmsDb (0.1f);
        check (std::abs (open) < 0.3, "Gate -40 dB: signal at -20 dBFS passes (dB)", open);

        resetAll (p);
        set (p, params::cmpOut, 12.0f);
        std::vector<float> cap;
        runSine (p, 1000.0, 0.5f, 2.0, &cap);
        float peak = 0.0f;
        for (float v : cap) peak = std::max (peak, std::abs (v));
        check (peak < 0.9f, "Comp limiter: +12 dB output never exceeds -1 dBFS (peak)", peak);
    }

    // --- Order and module switching ---
    {
        resetAll (p);
        set (p, params::moduleOn (params::Sat), 1.0f); set (p, params::satDrive, 12.0f);
        set (p, params::eqMid, 12.0f); set (p, params::eqMidFreq, 1000.0f);
        set (p, params::order, (float) params::encodeOrder ({ params::Sat, params::Eq, params::DePlose, params::Comp, params::DeEss }));
        std::vector<float> a, b;
        runSine (p, 1000.0, 0.25f, 2.0, &a);
        set (p, params::order, (float) params::encodeOrder ({ params::Eq, params::Sat, params::DePlose, params::Comp, params::DeEss }));
        runSine (p, 1000.0, 0.25f, 2.0, &b);
        const double hA = toneLevelDb (a, 3000.0) - toneLevelDb (a, 1000.0);
        const double hB = toneLevelDb (b, 3000.0) - toneLevelDb (b, 1000.0);
        check (hB > hA + 3.0, "order: EQ boost before the saturator drives it harder (3rd harm. diff dB)", hB - hA);
    }

    // --- Presets, state ---
    {
        bool ok = true;
        for (int i = 0; i < p.presets.getFactoryNames().size(); ++i)
        {
            resetAll (p, true);
            p.presets.loadFactory (i);
            const double out = runSine (p, 1000.0, 0.25f, 1.5) - sineRmsDb (0.25f);
            std::printf ("       preset %-24s level change %6.2f dB\n", p.presets.getFactoryNames()[i].toRawUTF8(), out);
            ok = ok && std::isfinite (out) && std::abs (out) < 12.0;
        }
        check (ok, "factory presets: all process a 1 kHz sine with a sane level", 0);

        resetAll (p);
        p.presets.loadFactory (2);
        const auto before = p.presets.captureValues();
        juce::MemoryBlock mb;
        p.getStateInformation (mb);
        resetAll (p);
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        check (p.presets.captureValues() == before, "state save / restore round trip", 0);
    }

    // --- CPU ---
    {
        for (int hq = 0; hq < 2; ++hq)
        {
            resetAll (p, hq == 1);
            allModules (p, true);
            p.presets.loadFactory (2); // all modules active
            set (p, params::hq, hq ? 1.0f : 0.0f);
            p.prepareToPlay (fs, block);
            juce::AudioBuffer<float> buf (p.getTotalNumInputChannels(), block);
            juce::MidiBuffer midi;
            juce::Random rng (2);
            const int blocks = (int) (20.0 * fs / block);
            const auto t0 = std::chrono::steady_clock::now();
            for (int b = 0; b < blocks; ++b)
            {
                for (int c = 0; c < 2; ++c)
                    for (int i = 0; i < block; ++i)
                        buf.setSample (c, i, (rng.nextFloat() - 0.5f) * 0.5f);
                p.processBlock (buf, midi);
            }
            const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
            const double percent = 100.0 * secs / 20.0;
            check (percent < (hq ? 6.0 : 3.0), hq ? "CPU, stereo 48 kHz, all modules, HQ (% of one core)" : "CPU, stereo 48 kHz, all modules, Eco (% of one core)", percent);
        }
    }

    std::printf ("\n%s (%d failure%s)\n", failures == 0 ? "ALL PASSED" : "SOME TESTS FAILED", failures, failures == 1 ? "" : "s");
    return failures == 0 ? 0 : 1;
}
