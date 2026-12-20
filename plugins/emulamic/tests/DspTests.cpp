// Offline checks of the DSP and the processor. Build with -DBUILD_TESTS=ON and run EmulamicTests (ctest runs it).
// Optional argument: a path; the editor is then rendered to that PNG file instead (screenshot).
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DSP/MicEngine.h"
#include "DSP/Mics.h"
#include "DSP/Reference.h"
#include "DSP/TubeModel.h"
#include "DSP/VoicingDesign.h"
#include <cmath>
#include <complex>
#include <cstdio>

using namespace emulamic;


using namespace emulamic;

namespace
{
    constexpr double pi = juce::MathConstants<double>::pi;

    /** Amplitude of the component at `hz`, with a Hann window. */
    double toneAmplitude (const std::vector<float>& x, size_t start, size_t len, double hz, double sr)
    {
        std::complex<double> acc (0.0, 0.0);
        double wsum = 0.0;
        for (size_t i = 0; i < len; ++i)
        {
            const double w = 0.5 - 0.5 * std::cos (2.0 * pi * ((double) i + 0.5) / (double) len);
            acc += (double) x[start + i] * w * std::polar (1.0, -2.0 * pi * hz * (double) (start + i) / sr);
            wsum += w;
        }
        return 2.0 * std::abs (acc) / wsum;
    }

    std::vector<float> sine (double hz, double amp, double sr, size_t n)
    {
        std::vector<float> s (n);
        for (size_t i = 0; i < n; ++i)
            s[i] = (float) (amp * std::sin (2.0 * pi * hz * (double) i / sr));
        return s;
    }

    /** Engine plus the plumbing needed to run it block by block. */
    struct Rig
    {
        explicit Rig (double sampleRate = 48000.0, int channels = 1, const Params& initial = {})
            : sr (sampleRate), nch (channels), p (initial)
        {
            engine.setParams (p);
            engine.prepare (sr, block, nch);
        }

        bool apply (const Params& np)
        {
            p = np;
            engine.setParams (p);
            return engine.settle();
        }

        std::vector<float> run (const std::vector<float>& in)
        {
            std::vector<float> out (in.size());
            juce::AudioBuffer<float> b (nch, block);
            for (size_t pos = 0; pos < in.size(); pos += (size_t) block)
            {
                const int n = (int) std::min ((size_t) block, in.size() - pos);
                for (int ch = 0; ch < nch; ++ch)
                    std::copy (in.begin() + (long) pos, in.begin() + (long) pos + n, b.getWritePointer (ch));
                juce::AudioBuffer<float> view (b.getArrayOfWritePointers(), nch, n);
                engine.process (view);
                std::copy (b.getReadPointer (0), b.getReadPointer (0) + n, out.begin() + (long) pos);
            }
            return out;
        }

        double gainDb (double hz, double amp)
        {
            const size_t n = (size_t) (0.8 * sr);
            const auto out = run (sine (hz, amp, sr, n));
            const size_t len = (size_t) (0.2 * sr);
            return 20.0 * std::log10 (toneAmplitude (out, n - len, len, hz, sr) / amp);
        }

        /** THD in percent, harmonics 2..19 of 1 kHz. */
        double thdPercent (double amp)
        {
            const size_t n = (size_t) (0.8 * sr);
            const auto out = run (sine (1000.0, amp, sr, n));
            const size_t len = (size_t) (0.2 * sr);
            const double a1 = toneAmplitude (out, n - len, len, 1000.0, sr);
            double sum = 0.0;
            for (int h = 2; h <= 19; ++h)
            {
                const double a = toneAmplitude (out, n - len, len, 1000.0 * h, sr);
                sum += a * a;
            }
            return 100.0 * std::sqrt (sum) / a1;
        }

        MicEngine engine;
        double sr;
        int nch;
        int block = 512;
        Params p;
    };

    bool allFinite (const std::vector<float>& v, float limit = 8.0f)
    {
        for (float x : v)
            if (! std::isfinite (x) || std::abs (x) > limit)
                return false;
        return true;
    }
}

//==============================================================================
struct ReferenceTests : public juce::UnitTest
{
    ReferenceTests() : juce::UnitTest ("Reference data", "emulamic") {}

    void runTest() override
    {
        beginTest ("rated figures are consistent with each other");
        // Same electrical limit in both patterns: max SPL and sensitivity differ by the same 3 dB.
        expectWithinAbsoluteError (ref::maxSplDb[1] - ref::maxSplDb[0], ref::sensitivityDb[0] - ref::sensitivityDb[1], 1.0e-9);
        // Same electrical noise floor: self-noise differs by the same 3 dB.
        expectWithinAbsoluteError (ref::selfNoiseSplDb[1] - ref::selfNoiseSplDb[0], ref::sensitivityDb[0] - ref::sensitivityDb[1], 1.0e-9);
        // Rated dynamic range: 131 dB max against 18 dB noise is 113 dB.
        expectWithinAbsoluteError (ref::maxSplDb[0] - ref::selfNoiseSplDb[0], 113.0, 1.0e-9);
        expectWithinAbsoluteError (20.0 * std::log10 (ref::relativeSensitivity (ref::Omni)), -3.0, 1.0e-9);

        beginTest ("response curves");
        for (int pat = 0; pat < 2; ++pat)
        {
            expectWithinAbsoluteError (ref::axisResponseDb (pat, 1000.0), 0.0, 1.0e-9);
            for (int i = 0; i < ref::tableSize (pat); ++i)
            {
                double hz, db;
                ref::tablePoint (pat, i, hz, db);
                expectWithinAbsoluteError (ref::axisResponseDb (pat, hz), db, 1.0e-9);
                expect (std::abs (db) < 6.0, "response stays within +-6 dB of 1 kHz on axis");
            }
            // the rated range 20 Hz to 18 kHz stays within +-5 dB
            for (double f = 20.0; f <= 18000.0; f *= 1.05)
                expect (std::abs (ref::axisResponseDb (pat, f)) < 5.0);
        }

        beginTest ("A-weighting");
        expectWithinAbsoluteError (ref::aWeighting (1000.0), 1.0, 1.0e-9);
        expectWithinAbsoluteError (20.0 * std::log10 (ref::aWeighting (100.0)), -19.1, 0.2);
        expectWithinAbsoluteError (20.0 * std::log10 (ref::aWeighting (10000.0)), -2.5, 0.2);
    }
};

//==============================================================================
struct VoicingTests : public juce::UnitTest
{
    VoicingTests() : juce::UnitTest ("Voicing filter", "emulamic") {}

    static double responseDb (const std::vector<float>& ir, double hz, double sr)
    {
        std::complex<double> h (0.0, 0.0);
        for (size_t n = 0; n < ir.size(); ++n)
            h += (double) ir[n] * std::polar (1.0, -2.0 * pi * hz * (double) n / sr);
        return 20.0 * std::log10 (std::abs (h));
    }

    void runTest() override
    {
        for (double sr : { 44100.0, 48000.0, 96000.0 })
            for (int pat = 0; pat < 2; ++pat)
                for (int lin = 0; lin < 2; ++lin)
                {
                    beginTest ("matches the target: sr " + juce::String (sr) + ", " + (pat ? "omni" : "cardioid") + (lin ? ", linear phase" : ", minimum phase"));
                    const double prox = pat == 0 ? 0.6 : 0.0;
                    const auto ir = designVoicingIr (pat, 0.8, prox, sr, lin != 0);
                    expectEquals ((int) ir.size(), voicingTaps (sr));

                    double worst = 0.0;
                    for (double f = 40.0; f < 18000.0 && f < sr * 0.45; f *= 1.07)
                        worst = std::max (worst, std::abs (responseDb (ir, f, sr) - voicingTargetDb (pat, 0.8, prox, f)));
                    logMessage ("worst error " + juce::String (worst, 3) + " dB");
                    expect (worst < 0.35, "filter follows the target within 0.35 dB");
                }

        beginTest ("linear phase is symmetric and centred");
        {
            const auto ir = designVoicingIr (0, 1.0, 0.3, 48000.0, true);
            const int n = (int) ir.size();
            float maxAsym = 0.0f, peak = 0.0f;
            int peakAt = 0;
            for (int i = 1; i < n; ++i)
            {
                maxAsym = std::max (maxAsym, std::abs (ir[(size_t) i] - ir[(size_t) (n - i)]));
                if (std::abs (ir[(size_t) i]) > peak) { peak = std::abs (ir[(size_t) i]); peakAt = i; }
            }
            expect (maxAsym < 1.0e-4f * peak);
            expect (std::abs (peakAt - n / 2) <= 1);
        }

        beginTest ("minimum phase puts its energy at the start");
        {
            const auto ir = designVoicingIr (0, 1.0, 1.0, 48000.0, false);
            double early = 0.0, all = 0.0;
            for (size_t i = 0; i < ir.size(); ++i)
            {
                const double e = (double) ir[i] * ir[i];
                all += e;
                if (i < 256) early += e;
            }
            expect (early / all > 0.995, "99.5% of the energy in the first 256 taps");
        }

        beginTest ("voicing 0 and proximity 0 is a unit impulse");
        {
            const auto ir = designVoicingIr (0, 0.0, 0.0, 48000.0, false);
            expectWithinAbsoluteError (ir[0], 1.0f, 1.0e-3f);
            for (size_t i = 1; i < ir.size(); ++i)
                expect (std::abs (ir[i]) < 1.0e-3f);
        }
    }
};

//==============================================================================
struct TubeTests : public juce::UnitTest
{
    TubeTests() : juce::UnitTest ("Tube model", "emulamic") {}

    void runTest() override
    {
        beginTest ("operating point matches the schematic");
        TubeModel m;
        m.build (1.0);
        expectWithinAbsoluteError (m.ia0 * 1.0e3, 1.4, 0.02);    // mA
        expectWithinAbsoluteError (m.vk0, 1.4, 0.03);            // V at the cathode
        expectWithinAbsoluteError (m.va0, 90.0, 2.0);            // V at the plate

        beginTest ("small signals pass with unity gain and no offset");
        expectWithinAbsoluteError (m.shape (0.0f), 0.0f, 1.0e-6f);
        for (float u : { 0.002f, -0.002f, 0.01f, -0.01f })
            expectWithinAbsoluteError (m.shape (u) / u, 1.0f, 0.02f);

        beginTest ("calibrated to 1% distortion at the rated level");
        expectWithinAbsoluteError (m.thd (m.driveVolts), 0.01, 1.0e-4);

        beginTest ("both patterns reach the rated limit at their rated SPL");
        {
            // omni: 134 dB SPL against 131 dB SPL, with 3 dB less sensitivity
            const double omniGrid = m.driveVolts * ref::relativeSensitivity (ref::Omni) * std::pow (10.0, (ref::maxSplDb[1] - ref::maxSplDb[0]) / 20.0);
            expectWithinAbsoluteError (m.thd (omniGrid), 0.01, 1.0e-4);
        }

        beginTest ("distortion grows with level and is low at normal levels");
        {
            double last = 0.0;
            for (double db = -40.0; db <= 12.0; db += 4.0)
            {
                const double t = m.thd (m.driveVolts * std::pow (10.0, db / 20.0));
                logMessage (juce::String (db, 0) + " dB re rated: " + juce::String (100.0 * t, 3) + " %");
                expect (t >= last * 0.99, "monotonic");
                last = t;
            }
            expect (m.thd (m.driveVolts * 0.1) < 0.001, "under 0.1% at 20 dB below the rated level");
            expect (m.thd (m.driveVolts * 0.01) < 0.0002, "tiny at 40 dB below");
        }

        beginTest ("even harmonics dominate at moderate levels");
        {
            constexpr int N = 1024;
            std::vector<double> y (N);
            const double a = m.driveVolts * 0.5;
            for (int n = 0; n < N; ++n)
                y[(size_t) n] = (double) m.shape ((float) (a * std::sin (2.0 * pi * n / N)));
            auto bin = [&] (int h)
            {
                std::complex<double> s (0.0, 0.0);
                for (int n = 0; n < N; ++n) s += y[(size_t) n] * std::polar (1.0, -2.0 * pi * h * n / N);
                return std::abs (s);
            };
            expect (bin (2) > 3.0 * bin (3), "second harmonic well above the third");
        }

        beginTest ("emission changes the operating point sensibly");
        for (double e : { 0.6, 0.8, 1.0, 1.2, 1.4 })
        {
            TubeModel t;
            t.build (e);
            logMessage ("emission " + juce::String (e, 1) + ": " + juce::String (t.ia0 * 1.0e3, 3) + " mA, " + juce::String (t.driveVolts, 3) + " V");
            expect (t.ia0 > 1.0e-3 && t.ia0 < 2.0e-3);
            expectWithinAbsoluteError (t.thd (t.driveVolts), 0.01, 1.0e-4);
        }
    }
};

//==============================================================================
struct EngineTests : public juce::UnitTest
{
    EngineTests() : juce::UnitTest ("Engine", "emulamic") {}

    void runTest() override
    {
        beginTest ("frequency response follows the voicing");
        for (int os : { 0, 2 })
        {
            Params p;
            p.oversampling = os;
            p.voicing = 1.0f;
            Rig rig (48000.0, 1, p);
            expect (rig.apply (p));
            for (double f : { 50.0, 100.0, 500.0, 1000.0, 3000.0, 6000.0, 10000.0, 14000.0, 17000.0 })
            {
                const double got = rig.gainDb (f, 0.003);
                const double want = voicingTargetDb (0, 1.0, 0.0, f);
                expect (std::abs (got - want) < 0.5, "os " + juce::String (os) + ", " + juce::String (f) + " Hz: " + juce::String (got, 2) + " vs " + juce::String (want, 2));
            }
        }

        beginTest ("distortion is 1% at the rated level, cardioid and omni");
        for (int os : { 0, 1, 2 })
        {
            Params p;
            p.oversampling = os;
            p.voicing = 0.0f;
            Rig rig (48000.0, 1, p);
            expect (rig.apply (p));
            const double cardioid = rig.thdPercent (1.0);
            logMessage ("os " + juce::String (os) + ": cardioid at 0 dBFS " + juce::String (cardioid, 3) + " %");
            expect (cardioid > 0.8 && cardioid < 1.15);

            p.pattern = ref::Omni;
            expect (rig.apply (p));
            const double omni = rig.thdPercent (std::pow (10.0, 3.0 / 20.0));
            logMessage ("os " + juce::String (os) + ": omni at +3 dB " + juce::String (omni, 3) + " %");
            expect (omni > 0.8 && omni < 1.15);
        }

        beginTest ("clean at normal levels");
        {
            Params p;
            p.voicing = 0.0f;
            Rig rig (48000.0, 1, p);
            expect (rig.apply (p));
            expect (rig.thdPercent (0.1) < 0.1, "under 0.1% at -20 dBFS");
        }

        beginTest ("input gain pushes the tube");
        {
            Params p;
            p.voicing = 0.0f;
            p.inputDb = 0.0f;
            Rig rig (48000.0, 1, p);
            expect (rig.apply (p));
            const double base = rig.thdPercent (0.3);
            p.inputDb = 12.0f;
            expect (rig.apply (p));
            const double driven = rig.thdPercent (0.3);
            logMessage ("0 dB: " + juce::String (base, 3) + " %, +12 dB: " + juce::String (driven, 3) + " %");
            expect (driven > 4.0 * base);
        }

        beginTest ("self-noise matches the rated A-weighted level");
        for (int pat = 0; pat < 2; ++pat)
        {
            Params p;
            p.voicing = 0.0f;
            p.noise = true;
            p.pattern = pat;
            Rig rig (48000.0, 1, p);
            expect (rig.apply (p));
            const auto out = rig.run (std::vector<float> (48000 * 4, 0.0f));

            // A-weighted RMS through a frequency-domain weighting of the output
            const int order = 15, N = 1 << order;
            juce::dsp::FFT fft (order);
            double sumW = 0.0, sumU = 0.0;
            int blocks = 0;
            for (size_t start = 4800; start + (size_t) N <= out.size(); start += (size_t) N)
            {
                std::vector<float> data ((size_t) N * 2, 0.0f);
                for (int i = 0; i < N; ++i)
                    data[(size_t) i] = out[start + (size_t) i];
                fft.performRealOnlyForwardTransform (data.data(), true);
                for (int k = 1; k < N / 2; ++k)
                {
                    const double re = data[(size_t) (2 * k)], im = data[(size_t) (2 * k + 1)];
                    const double p2 = (re * re + im * im) / ((double) N * N);   // two-sided power per bin
                    const double a = ref::aWeighting ((double) k * 48000.0 / N);
                    sumU += 2.0 * p2;
                    sumW += 2.0 * p2 * a * a;
                }
                ++blocks;
            }
            const double rmsW = std::sqrt (sumW / blocks), rmsU = std::sqrt (sumU / blocks);
            const double splW = 131.0 + 20.0 * std::log10 (rmsW / 0.70710678);
            logMessage ((pat ? "omni" : "cardioid") + juce::String (": A-weighted ") + juce::String (splW, 2) + " dB SPL, unweighted "
                        + juce::String (131.0 + 20.0 * std::log10 (rmsU / 0.70710678), 2) + " dB SPL");
            expectWithinAbsoluteError (splW, ref::selfNoiseSplDb[pat], 0.6);
        }

        beginTest ("no noise when switched off");
        {
            Params p;
            Rig rig (48000.0, 1, p);
            expect (rig.apply (p));
            const auto out = rig.run (std::vector<float> (48000, 0.0f));
            float peak = 0.0f;
            for (float v : out) peak = std::max (peak, std::abs (v));
            expect (peak < 1.0e-6f);
        }

        beginTest ("reported latency is the real delay");
        for (int mode = 0; mode < 2; ++mode)
            for (int os = 0; os < 4; ++os)
            {
                Params p;
                p.mode = mode;
                p.oversampling = os;
                Rig rig (48000.0, 1, p);
                expect (rig.apply (p));

                std::vector<float> in (16384, 0.0f);
                in[2000] = 0.001f;
                const auto out = rig.run (in);
                int at = 0;
                float pk = 0.0f;
                for (int i = 0; i < (int) out.size(); ++i)
                    if (std::abs (out[(size_t) i]) > pk) { pk = std::abs (out[(size_t) i]); at = i; }

                const int L = rig.engine.getLatencySamples();
                logMessage ("mode " + juce::String (mode) + ", os " + juce::String (os) + ": reported " + juce::String (L) + ", measured " + juce::String (at - 2000));
                expect (std::abs ((at - 2000) - L) <= 3);
                if (mode == 0 && os == 0)
                    expectEquals (L, 0);
                if (mode == 1)
                    expect (L >= voicingTaps (48000.0) / 2);
            }

        beginTest ("dry path is aligned with the processed path");
        for (int mode = 0; mode < 2; ++mode)
        {
            Params p;
            p.mode = mode;
            p.oversampling = 2;
            p.mix = 0.0f;
            Rig rig (48000.0, 1, p);
            expect (rig.apply (p));
            juce::Random rnd (7);
            std::vector<float> in (24000);
            for (auto& v : in) v = (rnd.nextFloat() - 0.5f) * 0.2f;
            const auto out = rig.run (in);
            const int L = rig.engine.getLatencySamples();
            float worst = 0.0f;
            for (size_t i = (size_t) L + 6000; i < in.size(); ++i)
                worst = std::max (worst, std::abs (out[i] - in[i - (size_t) L]));
            expect (worst < 1.0e-6f, "mix 0 returns the input delayed by the latency");
        }

        beginTest ("polarity inverts");
        {
            Params p;
            p.voicing = 0.0f;
            Rig a (48000.0, 1, p);
            p.invert = true;
            Rig b (48000.0, 1, p);
            const auto x = sine (440.0, 0.2, 48000.0, 24000);
            const auto ya = a.run (x), yb = b.run (x);
            float worst = 0.0f;
            for (size_t i = 12000; i < x.size(); ++i)
                worst = std::max (worst, std::abs (ya[i] + yb[i]));
            expect (worst < 1.0e-5f);
        }

        beginTest ("stays finite at extreme settings");
        for (int mode = 0; mode < 2; ++mode)
            for (int os = 0; os < 4; ++os)
            {
                Params p;
                p.mode = mode;
                p.oversampling = os;
                p.inputDb = 24.0f;
                p.outputDb = 12.0f;
                p.proximity = 1.0f;
                p.emission = 1.4f;
                p.noise = true;
                p.pattern = os & 1;
                Rig rig (96000.0, 2, p);
                expect (rig.apply (p));
                juce::Random rnd (3);
                std::vector<float> in (48000);
                for (auto& v : in) v = (rnd.nextFloat() * 2.0f - 1.0f);
                expect (allFinite (rig.run (in), 400.0f), "mode " + juce::String (mode) + ", os " + juce::String (os));
            }

        beginTest ("changing the tube and the pattern while running is smooth");
        {
            Params p;
            p.voicing = 1.0f;
            Rig rig (48000.0, 1, p);
            expect (rig.apply (p));
            const auto x = sine (220.0, 0.05, 48000.0, 48000);
            float worstStep = 0.0f;
            std::vector<float> all;
            for (int i = 0; i < 6; ++i)
            {
                p.emission = 0.6f + 0.15f * (float) i;
                p.pattern = i & 1;
                p.proximity = 0.2f * (float) i;
                rig.engine.setParams (p);
                const auto y = rig.run (std::vector<float> (x.begin() + i * 4000, x.begin() + (i + 1) * 4000));
                all.insert (all.end(), y.begin(), y.end());
                juce::Thread::sleep (30);
            }
            expect (allFinite (all, 1.0f));
            for (size_t i = 1; i < all.size(); ++i)
                worstStep = std::max (worstStep, std::abs (all[i] - all[i - 1]));
            logMessage ("largest sample step " + juce::String (worstStep, 4));
            expect (worstStep < 0.05f, "no clicks");
        }

        beginTest ("works at every sample rate and block size");
        for (double sr : { 44100.0, 48000.0, 88200.0, 96000.0, 192000.0 })
            for (int block : { 1, 32, 512, 4096 })
            {
                Params p;
                p.oversampling = 1;
                MicEngine e;
                e.setParams (p);
                e.prepare (sr, block, 2);
                juce::AudioBuffer<float> b (2, block);
                juce::Random rnd (1);
                bool ok = true;
                for (int rep = 0; rep < 4; ++rep)
                {
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < block; ++i)
                            b.setSample (ch, i, (rnd.nextFloat() - 0.5f) * 0.3f);
                    e.process (b);
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < block; ++i)
                            ok = ok && std::isfinite (b.getSample (ch, i));
                }
                expect (ok, juce::String (sr) + " Hz, block " + juce::String (block));
            }
    }
};

namespace
{
    void fillNoise (juce::AudioBuffer<float>& b, juce::Random& rnd, float amp)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
                b.setSample (ch, i, (rnd.nextFloat() * 2.0f - 1.0f) * amp);
    }

    bool finiteAndBounded (const juce::AudioBuffer<float>& b, float limit)
    {
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float v = b.getSample (ch, i);
                if (! std::isfinite (v) || std::abs (v) > limit)
                    return false;
            }
        return true;
    }

    float get (EmulamicProcessor& p, const char* id) { return *p.apvts.getRawParameterValue (id); }

    void set (EmulamicProcessor& p, const char* id, float v)
    {
        auto* prm = p.apvts.getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    }
}

struct PluginTests : public juce::UnitTest
{
    PluginTests() : juce::UnitTest ("Plugin processor", "emulamic") {}

    void runTest() override
    {
        beginTest ("state round trip");
        {
            EmulamicProcessor a;
            set (a, params::input, 7.5f);
            set (a, params::voicing, 0.4f);
            set (a, params::pattern, 1.0f);
            set (a, params::mode, 1.0f);
            set (a, params::oversampling, 3.0f);
            set (a, params::noise, 1.0f);
            set (a, params::tube, 0.8f);
            juce::MemoryBlock mb;
            a.getStateInformation (mb);

            EmulamicProcessor b;
            b.setStateInformation (mb.getData(), (int) mb.getSize());
            expectWithinAbsoluteError (get (b, params::input), 7.5f, 0.06f);
            expectWithinAbsoluteError (get (b, params::voicing), 0.4f, 0.002f);
            expectEquals ((int) get (b, params::pattern), 1);
            expectEquals ((int) get (b, params::mode), 1);
            expectEquals ((int) get (b, params::oversampling), 3);
            expect (get (b, params::noise) > 0.5f);
            expectWithinAbsoluteError (get (b, params::tube), 0.8f, 0.002f);

            b.setStateInformation ("garbage", 7);   // must not crash
        }

        beginTest ("defaults");
        {
            EmulamicProcessor p;
            expectWithinAbsoluteError (get (p, params::input), 0.0f, 1.0e-4f); // not exactly 0 after the normalised round trip on some CPUs
            expectWithinAbsoluteError (get (p, params::voicing), 1.0f, 1.0e-4f);
            expectWithinAbsoluteError (get (p, params::mix), 1.0f, 1.0e-4f);
            expectEquals ((int) get (p, params::pattern), 0);
            expectEquals ((int) get (p, params::mode), 0);
            expect (get (p, params::noise) < 0.5f);
        }

        beginTest ("every factory preset renders cleanly in both layouts");
        for (int layout = 0; layout < 2; ++layout)
        {
            EmulamicProcessor p;
            if (layout == 1)
            {
                juce::AudioProcessor::BusesLayout l;
                l.inputBuses.add (juce::AudioChannelSet::mono());
                l.outputBuses.add (juce::AudioChannelSet::mono());
                expect (p.setBusesLayout (l));
            }
            p.prepareToPlay (48000.0, 512);
            juce::Random rnd (9);

            for (int i = 0; i < p.presets.getFactoryNames().size(); ++i)
            {
                p.presets.loadFactory (i);
                bool ok = true;
                for (int blk = 0; blk < 60; ++blk)
                {
                    juce::AudioBuffer<float> buf (layout == 0 ? 2 : 1, 512);
                    fillNoise (buf, rnd, blk < 40 ? 0.6f : 0.0f);
                    juce::MidiBuffer midi;
                    p.processBlock (buf, midi);
                    ok = ok && finiteAndBounded (buf, 12.0f);
                }
                expect (ok, "preset " + p.presets.getFactoryNames()[i] + " must stay finite");
            }
        }

        beginTest ("mono in, stereo out");
        {
            EmulamicProcessor p;
            juce::AudioProcessor::BusesLayout l;
            l.inputBuses.add (juce::AudioChannelSet::mono());
            l.outputBuses.add (juce::AudioChannelSet::stereo());
            expect (p.setBusesLayout (l));
            p.prepareToPlay (48000.0, 256);
            juce::Random rnd (5);
            juce::AudioBuffer<float> buf (2, 256);
            for (int blk = 0; blk < 20; ++blk)
            {
                buf.clear();
                for (int i = 0; i < 256; ++i)
                    buf.setSample (0, i, (rnd.nextFloat() - 0.5f) * 0.2f);
                juce::MidiBuffer midi;
                p.processBlock (buf, midi);
            }
            float diff = 0.0f;
            for (int i = 0; i < 256; ++i)
                diff = std::max (diff, std::abs (buf.getSample (0, i) - buf.getSample (1, i)));
            expect (diff < 1.0e-6f, "both outputs carry the signal");
            expect (std::abs (buf.getSample (0, 100)) > 0.0f);
        }

        beginTest ("latency is reported to the host and follows the mode");
        {
            EmulamicProcessor p;
            p.prepareToPlay (48000.0, 512);
            set (p, params::oversampling, 0.0f);
            juce::AudioBuffer<float> buf (2, 512);
            buf.clear();
            juce::MidiBuffer midi;
            p.processBlock (buf, midi);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50); // the host is told asynchronously
            expectEquals (p.getLatencySamples(), 0);

            set (p, params::mode, 1.0f);
            p.processBlock (buf, midi);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50); // the host is told asynchronously
            expect (p.getLatencySamples() >= 1024);

            set (p, params::mode, 0.0f);
            set (p, params::oversampling, 2.0f);
            p.processBlock (buf, midi);
            juce::MessageManager::getInstance()->runDispatchLoopUntil (50); // the host is told asynchronously
            expect (p.getLatencySamples() > 0 && p.getLatencySamples() < 32);
        }

        beginTest ("unusual block sizes and sample rates");
        for (double sr : { 44100.0, 96000.0, 192000.0 })
            for (int bs : { 1, 7, 64, 1024, 4096 })
            {
                EmulamicProcessor p;
                p.prepareToPlay (sr, bs);
                juce::Random rnd (3);
                bool ok = true;
                for (int blk = 0; blk < 12; ++blk)
                {
                    juce::AudioBuffer<float> buf (2, bs);
                    fillNoise (buf, rnd, 0.5f);
                    juce::MidiBuffer midi;
                    p.processBlock (buf, midi);
                    ok = ok && finiteAndBounded (buf, 12.0f);
                }
                expect (ok, "sr " + juce::String (sr) + " block " + juce::String (bs));
            }

        beginTest ("A/B switch keeps both settings");
        {
            EmulamicProcessor p;
            set (p, params::voicing, 0.2f);
            p.presets.switchAB();
            expectEquals (p.presets.getActiveSlot(), 1);
            set (p, params::voicing, 0.9f);
            p.presets.switchAB();
            expectWithinAbsoluteError (get (p, params::voicing), 0.2f, 0.01f);
            p.presets.switchAB();
            expectWithinAbsoluteError (get (p, params::voicing), 0.9f, 0.01f);
        }

        beginTest ("preset navigation wraps around");
        {
            EmulamicProcessor p;
            p.presets.loadFactory (0);
            const auto first = p.presets.getCurrentName();
            p.presets.loadNext (-1);
            expect (p.presets.getCurrentName() != first);
            p.presets.loadNext (1);
            expect (p.presets.getCurrentName() == first);
        }

        beginTest ("undo and redo restore parameter values");
        {
            EmulamicProcessor p;
            const auto before = p.presets.captureValues();
            set (p, params::input, 7.0f);
            p.pushUndoSnapshot (before);
            expect (p.canUndo());
            expect (p.undo());
            expectWithinAbsoluteError (get (p, params::input), 0.0f, 0.05f);
            expect (p.redo());
            expectWithinAbsoluteError (get (p, params::input), 7.0f, 0.05f);
        }

        beginTest ("editor opens and closes");
        {
            EmulamicProcessor p;
            p.prepareToPlay (48000.0, 512);
            std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());
            expect (ed != nullptr);
            ed.reset();
        }
    }
};


//==============================================================================
struct MicTests : public juce::UnitTest
{
    MicTests() : juce::UnitTest ("Microphones", "emulamic") {}

    void runTest() override
    {
        beginTest ("microphone table");
        {
            expectEquals ((int) mics::Count, 7);
            juce::StringArray names;
            for (int m = 0; m < mics::Count; ++m)
            {
                const juce::String n (mics::info (m).name);
                expect (n.isNotEmpty() && ! names.contains (n), "unique name " + n);
                names.add (n);
                expect (mics::info (m).hasOmni == (m == mics::C800G), "omni only on the C-800G");
                expectEquals (mics::effectivePattern (m, ref::Omni), m == mics::C800G ? (int) ref::Omni : (int) ref::Cardioid);
                expectEquals (mics::effectivePattern (m, ref::Cardioid), (int) ref::Cardioid);
            }
            expectEquals (mics::clampId (-3), 0);
            expectEquals (mics::clampId (99), (int) mics::Count - 1);
            expect (! mics::info (mics::Punch).tube && ! mics::info (mics::Broadcast).tube, "dynamic microphones have no tube");
            expect (mics::info (mics::Smooth).tube && mics::info (mics::Round).tube && mics::info (mics::Air).tube && mics::info (mics::Dark).tube);
        }

        beginTest ("curves are sane");
        for (int m = 0; m < mics::Count; ++m)
            for (double f = 20.0; f <= 20000.0; f *= 1.07)
            {
                const double d = mics::deltaDb (m, f);
                expect (std::isfinite (d) && d > -40.0 && d < 6.0, juce::String (mics::info (m).name) + " at " + juce::String (f, 0) + " Hz: " + juce::String (d, 1));
                if (m == mics::C800G)
                    expectWithinAbsoluteError (d, 0.0, 1.0e-12);
            }

        beginTest ("the C-800G voicing is unchanged");
        for (double f : { 30.0, 100.0, 1000.0, 5000.0, 10000.0, 18000.0 })
        {
            expectWithinAbsoluteError (voicingTargetDb (ref::Cardioid, 1.0, 0.0, f, mics::C800G), ref::axisResponseDb (ref::Cardioid, f), 1.0e-9);
            expectWithinAbsoluteError (voicingTargetDb (ref::Omni, 1.0, 0.0, f, mics::C800G), ref::axisResponseDb (ref::Omni, f), 1.0e-9);
            expectWithinAbsoluteError (voicingTargetDb (ref::Cardioid, 1.0, 0.7, f), voicingTargetDb (ref::Cardioid, 1.0, 0.7, f, mics::C800G), 1.0e-12);
            expectWithinAbsoluteError (voicingTargetDb (ref::Cardioid, 1.0, 0.7, f, mics::C800G),
                                       ref::axisResponseDb (ref::Cardioid, f) + ref::proximityDb (0.7, f), 1.0e-9);
        }

        beginTest ("each microphone has its own voicing");
        {
            for (int m = 1; m < mics::Count; ++m)
            {
                expectWithinAbsoluteError (voicingTargetDb (ref::Cardioid, 1.0, 0.0, 1000.0, m), 0.0, 1.0e-9);   // normalised on 1 kHz
                double worst = 0.0;
                for (double f = 100.0; f <= 16000.0; f *= 1.1)
                    worst = std::max (worst, std::abs (voicingTargetDb (ref::Cardioid, 1.0, 0.0, f, m) - voicingTargetDb (ref::Cardioid, 1.0, 0.0, f, 0)));
                expect (worst > 1.5, juce::String (mics::info (m).name) + " differs from the C-800G, worst " + juce::String (worst, 1) + " dB");

                for (double f : { 40.0, 1000.0, 9000.0 })
                    expectWithinAbsoluteError (voicingTargetDb (ref::Cardioid, 0.0, 0.0, f, m), 0.0, 1.0e-9);   // voicing 0 = flat
            }

            // the dynamic microphones roll off the lows, all of them are softer on top than the C-800G
            expect (voicingTargetDb (ref::Cardioid, 1.0, 0.0, 50.0, mics::Broadcast) < voicingTargetDb (ref::Cardioid, 1.0, 0.0, 50.0, 0) - 8.0);
            expect (voicingTargetDb (ref::Cardioid, 1.0, 0.0, 50.0, mics::Punch) < voicingTargetDb (ref::Cardioid, 1.0, 0.0, 50.0, 0) - 4.0);
            expect (voicingTargetDb (ref::Cardioid, 1.0, 0.0, 12500.0, mics::Broadcast) < voicingTargetDb (ref::Cardioid, 1.0, 0.0, 12500.0, 0) - 3.0);
            // the tube microphones leave the low end alone
            for (int m = mics::Smooth; m <= mics::Dark; ++m)
                expect (std::abs (voicingTargetDb (ref::Cardioid, 1.0, 0.0, 40.0, m) - voicingTargetDb (ref::Cardioid, 1.0, 0.0, 40.0, 0)) < 0.5,
                        juce::String (mics::info (m).name) + " keeps the C-800G low end");

            // omni on a microphone without it is the cardioid voicing
            expectWithinAbsoluteError (voicingTargetDb (ref::Omni, 1.0, 0.3, 5000.0, mics::Air), voicingTargetDb (ref::Cardioid, 1.0, 0.3, 5000.0, mics::Air), 1.0e-12);

            // proximity: the dynamic ones boost more
            const double tubeBoost = voicingTargetDb (ref::Cardioid, 0.0, 1.0, 30.0, mics::Smooth);
            const double dynBoost = voicingTargetDb (ref::Cardioid, 0.0, 1.0, 30.0, mics::Punch);
            expect (tubeBoost > 8.0 && tubeBoost < 9.01, "tube proximity " + juce::String (tubeBoost, 2));
            expect (dynBoost > tubeBoost, "dynamic proximity " + juce::String (dynBoost, 2));
        }

        beginTest ("the engine follows each voicing");
        for (int m = 0; m < mics::Count; ++m)
        {
            Params p;
            p.mic = m;
            p.oversampling = 0;
            Rig rig (48000.0, 1, p);
            expect (rig.apply (p));
            for (double f : { 60.0, 100.0, 500.0, 1000.0, 4000.0, 10000.0, 14000.0 })
            {
                const double got = rig.gainDb (f, 0.003);
                const double want = voicingTargetDb (0, 1.0, 0.0, f, m);
                expect (std::abs (got - want) < 0.7, juce::String (mics::info (m).name) + ", " + juce::String (f) + " Hz: " + juce::String (got, 2) + " vs " + juce::String (want, 2));
            }
        }

        beginTest ("dynamic microphones have no tube, no self-noise and no oversampling latency");
        {
            Params tube, dyn;
            tube.voicing = dyn.voicing = 0.0f;
            tube.oversampling = dyn.oversampling = 3;
            dyn.mic = mics::Punch;

            Rig a (48000.0, 1, tube), b (48000.0, 1, dyn);
            expect (a.apply (tube) && b.apply (dyn));
            const double thdTube = a.thdPercent (1.0), thdDyn = b.thdPercent (1.0);
            logMessage ("full scale THD: tube " + juce::String (thdTube, 3) + " %, dynamic " + juce::String (thdDyn, 4) + " %");
            expect (thdTube > 0.8);
            expect (thdDyn < 0.05, "a dynamic microphone adds no distortion");
            expect (a.engine.getLatencySamples() > 0 && b.engine.getLatencySamples() == 0, "latency of the oversampling is not reported when the tube is off");

            // with the mix at 50% the dry signal must stay aligned with the wet one: no comb filtering
            dyn.mix = 0.5f;
            dyn.voicing = 0.0f;
            expect (b.apply (dyn));
            expectWithinAbsoluteError (b.gainDb (3000.0, 0.01), 0.0, 0.2);

            // noise
            tube.noise = dyn.noise = true;
            expect (a.apply (tube) && b.apply (dyn));
            const std::vector<float> silence (48000, 0.0f);
            auto rms = [] (const std::vector<float>& x)
            {
                double acc = 0.0;
                for (size_t i = 24000; i < x.size(); ++i)
                    acc += (double) x[i] * x[i];
                return std::sqrt (acc / (double) (x.size() - 24000));
            };
            tube.mix = 1.0f;
            expect (a.apply (tube));
            expect (rms (a.run (silence)) > 1.0e-7, "tube microphone with self-noise");
            dyn.mix = 1.0f;
            expect (b.apply (dyn));
            expect (rms (b.run (silence)) < 1.0e-9, "no self-noise on a dynamic microphone");
        }

        beginTest ("changing microphone while running is smooth and stays finite");
        {
            Params p;
            p.voicing = 1.0f;
            Rig rig (48000.0, 1, p);
            expect (rig.apply (p));
            const auto x = sine (220.0, 0.05, 48000.0, 48000);
            std::vector<float> all;
            for (int i = 0; i < 12; ++i)
            {
                p.mic = (i * 5) % mics::Count;
                p.pattern = i & 1;                  // omni is ignored where it does not exist
                p.oversampling = i % 4;
                rig.engine.setParams (p);
                const auto y = rig.run (std::vector<float> (x.begin() + i * 3000, x.begin() + (i + 1) * 3000));
                all.insert (all.end(), y.begin(), y.end());
                juce::Thread::sleep (30);
            }
            expect (allFinite (all, 1.0f));
            float worstStep = 0.0f;
            for (size_t i = 1; i < all.size(); ++i)
                worstStep = std::max (worstStep, std::abs (all[i] - all[i - 1]));
            logMessage ("largest sample step " + juce::String (worstStep, 4));
            expect (worstStep < 0.06f, "no clicks");
        }

        beginTest ("the processor handles the microphone parameter");
        {
            EmulamicProcessor a;
            expectEquals ((int) get (a, params::mic), 0);
            set (a, params::mic, (float) mics::Dark);
            set (a, params::pattern, 1.0f);   // omni selected on a microphone that has none
            juce::MemoryBlock mb;
            a.getStateInformation (mb);

            EmulamicProcessor b;
            b.setStateInformation (mb.getData(), (int) mb.getSize());
            expectEquals ((int) get (b, params::mic), (int) mics::Dark);

            b.prepareToPlay (48000.0, 512);
            juce::Random rnd (3);
            for (int blk = 0; blk < 30; ++blk)
            {
                juce::AudioBuffer<float> buf (2, 512);
                fillNoise (buf, rnd, 0.5f);
                juce::MidiBuffer midi;
                b.processBlock (buf, midi);
                expect (finiteAndBounded (buf, 12.0f));
            }

            // a state saved before the parameter existed loads as the C-800G
            if (auto xml = juce::AudioProcessor::getXmlFromBinary (mb.getData(), (int) mb.getSize()))
            {
                for (auto* child = xml->getFirstChildElement(); child != nullptr; child = child->getNextElement())
                    if (child->getStringAttribute ("id") == params::mic)
                    {
                        xml->removeChildElement (child, true);
                        break;
                    }
                juce::MemoryBlock old;
                juce::AudioProcessor::copyXmlToBinary (*xml, old);
                EmulamicProcessor c;
                set (c, params::mic, (float) mics::Air);
                c.setStateInformation (old.getData(), (int) old.getSize());
                expectEquals ((int) get (c, params::mic), 0);
            }
            else
                expect (false, "state could not be read back");

            // factory presets and "Default" start on the C-800G
            EmulamicProcessor d;
            set (d, params::mic, (float) mics::Broadcast);
            d.presets.loadFactory (1);
            expectEquals ((int) get (d, params::mic), 0);
        }
    }
};

namespace
{
void renderEditor (EmulamicProcessor& proc, const juce::File& out)
{
    proc.prepareToPlay (48000.0, 512);
    proc.presets.loadFactory (1);

    // push some audio through so the meters show a live level
    juce::AudioBuffer<float> buf (2, 512);
    juce::Random rnd (1);
    for (int b = 0; b < 40; ++b)
    {
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
                buf.setSample (ch, i, (rnd.nextFloat() - 0.5f) * 1.2f);
        juce::MidiBuffer midi;
        proc.processBlock (buf, midi);
    }

    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    ed->setBounds (0, 0, EmulamicEditor::baseWidth, EmulamicEditor::baseHeight);
    for (int i = 0; i < 20; ++i)
        juce::MessageManager::getInstance()->runDispatchLoopUntil (20);

    auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
    out.deleteFile();
    juce::FileOutputStream os (out);
    juce::PNGImageFormat().writeImageToStream (img, os);
}

void check (bool ok, const juce::String& name, double value)
{
    std::printf ("[%s] %-64s %9.2f\n", ok ? "PASS" : "FAIL", name.toRawUTF8(), value);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;

    if (argc > 1 && juce::String (argv[1]) == "--cpu")
    {
        // CPU of one stereo instance at 48 kHz, 512-sample blocks, as a percentage of one core.
        for (int mode = 0; mode < 2; ++mode)
            for (int os : { 0, 1, 2, 3 })
            {
                EmulamicProcessor p;
                p.prepareToPlay (48000.0, 512);
                p.apvts.getParameter (params::mode)->setValueNotifyingHost (mode == 1 ? 1.0f : 0.0f);
                auto* o = p.apvts.getParameter (params::oversampling);
                o->setValueNotifyingHost (o->convertTo0to1 ((float) os));
                juce::AudioBuffer<float> buf (2, 512);
                juce::Random rnd (1);
                juce::MidiBuffer midi;
                const int blocks = 48000 * 20 / 512;
                const auto t0 = juce::Time::getMillisecondCounterHiRes();
                for (int b = 0; b < blocks; ++b)
                {
                    for (int ch = 0; ch < 2; ++ch)
                        for (int i = 0; i < 512; ++i)
                            buf.setSample (ch, i, (rnd.nextFloat() - 0.5f) * 0.3f);
                    p.processBlock (buf, midi);
                }
                const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
                std::printf ("%s, %dx: %.2f %% CPU\n", mode ? "linear phase" : "low latency", 1 << os, 100.0 * ms / (blocks * 512.0 / 48.0));
            }
        return 0;
    }

    if (argc > 1)
    {
        EmulamicProcessor p;
        p.presets.setDirectory (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("emulamicTestPresets"));
        renderEditor (p, juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]));
        return 0;
    }

    ReferenceTests r;
    VoicingTests vo;
    TubeTests t;
    EngineTests e;
    PluginTests pt;
    MicTests mt;

    juce::UnitTestRunner runner;
    runner.setAssertOnFailure (false);
    runner.runAllTests();

    int failures = 0, sections = 0;
    for (int i = 0; i < runner.getNumResults(); ++i)
    {
        const auto* res = runner.getResult (i);
        failures += res->failures;
        ++sections;
        check (res->failures == 0, res->unitTestName + ": " + res->subcategoryName, (double) res->passes);
    }
    check (failures == 0 && sections > 0, "all sections", (double) sections);
    return failures == 0 ? 0 : 1;
}
