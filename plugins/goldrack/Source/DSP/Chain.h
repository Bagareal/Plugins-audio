#pragma once

#include "EqModule.h"
#include "SatModule.h"
#include "Dynamics.h"

namespace dsp
{
struct ChainSettings
{
    params::Order order = params::decodeOrder (0);
    std::array<bool, params::numModules> on { true, true, true, true, false };
    EqSettings eq;
    SatSettings sat;
    DeEssSettings deEss;
    DePloseSettings dePlose;
    CompSettings comp;
};

// The five modules in a user-defined order. Audio is processed in sub-blocks of 32 samples in
// double precision; switching a module on or off crossfades over 10 ms.
class Chain
{
public:
    static constexpr int sub = 32;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        eq.prepare (fs); sat.prepare (fs); deEss.prepare (fs); dePlose.prepare (fs); comp.prepare (fs);
        fadeStep = 1.0 / (0.01 * fs);
        for (int m = 0; m < params::numModules; ++m)
            fade[(size_t) m] = settings.on[(size_t) m] ? 1.0 : 0.0;
    }

    void reset()
    {
        eq.reset(); sat.reset(); deEss.reset(); dePlose.reset(); comp.reset();
    }

    void setSettings (const ChainSettings& s)
    {
        settings = s;
        eq.setSettings (s.eq); sat.setSettings (s.sat); deEss.setSettings (s.deEss);
        dePlose.setSettings (s.dePlose); comp.setSettings (s.comp);
    }

    // sc: external sidechain (1 or 2 channels, second may be null) or null.
    void process (float* const* ch, int numChannels, int numSamples, const float* const* sc)
    {
        numChannels = std::clamp (numChannels, 1, 2);
        deEss.meter.begin(); dePlose.meter.begin(); comp.meter.begin();

        for (int pos = 0; pos < numSamples; pos += sub)
        {
            const int n = std::min (sub, numSamples - pos);
            for (int c = 0; c < numChannels; ++c)
                for (int i = 0; i < n; ++i)
                    buf[(size_t) c][(size_t) i] = ch[c][pos + i];

            const double* scp[2] = { nullptr, nullptr };
            if (sc != nullptr && sc[0] != nullptr)
                for (int c = 0; c < 2; ++c)
                {
                    const float* src = sc[c] != nullptr ? sc[c] : sc[0];
                    for (int i = 0; i < n; ++i)
                        scBuf[(size_t) c][(size_t) i] = src[pos + i];
                    scp[c] = scBuf[(size_t) c].data();
                }

            double* p[2] = { buf[0].data(), buf[1].data() };
            for (int m : settings.order)
                runModule (m, p, numChannels, n, scp[0] != nullptr ? scp : nullptr);

            for (int c = 0; c < numChannels; ++c)
                for (int i = 0; i < n; ++i)
                    ch[c][pos + i] = (float) buf[(size_t) c][(size_t) i];
        }

        deEss.meter.end(); dePlose.meter.end(); comp.meter.end();
    }

    EqModule eq;
    SatModule sat;
    DeEsser deEss;
    DePloser dePlose;
    Compressor comp;

private:
    void runOne (int m, double* const* p, int numChannels, int n, const double* const* sc)
    {
        switch (m)
        {
            case params::Eq:      eq.process (p, numChannels, n); break;
            case params::Sat:     sat.process (p, numChannels, n); break;
            case params::DeEss:   deEss.process (p, numChannels, n, sc); break;
            case params::DePlose: dePlose.process (p, numChannels, n); break;
            case params::Comp:    comp.process (p, numChannels, n, sc); break;
            default: break;
        }
    }

    void resetOne (int m)
    {
        switch (m)
        {
            case params::Eq:      eq.reset(); break;
            case params::Sat:     sat.reset(); break;
            case params::DeEss:   deEss.reset(); break;
            case params::DePlose: dePlose.reset(); break;
            case params::Comp:    comp.reset(); break;
            default: break;
        }
    }

    void runModule (int m, double* const* p, int numChannels, int n, const double* const* sc)
    {
        auto& f = fade[(size_t) m];
        const double target = settings.on[(size_t) m] ? 1.0 : 0.0;
        if (juce::exactlyEqual (f, target))
        {
            if (target > 0.5)
                runOne (m, p, numChannels, n, sc);
            return;
        }
        if (juce::exactlyEqual (f, 0.0))
            resetOne (m); // was fully off: start from a clean state

        for (int c = 0; c < numChannels; ++c)
            std::copy_n (p[c], n, dry[(size_t) c].data());
        runOne (m, p, numChannels, n, sc);
        for (int i = 0; i < n; ++i)
        {
            f = target > f ? std::min (1.0, f + fadeStep) : std::max (0.0, f - fadeStep);
            for (int c = 0; c < numChannels; ++c)
                p[c][i] = dry[(size_t) c][(size_t) i] + (p[c][i] - dry[(size_t) c][(size_t) i]) * f;
        }
    }

    double fs = 48000.0, fadeStep = 0.01;
    ChainSettings settings;
    std::array<double, params::numModules> fade {};
    std::array<std::array<double, sub>, 2> buf {}, scBuf {}, dry {};
};
} // namespace dsp
