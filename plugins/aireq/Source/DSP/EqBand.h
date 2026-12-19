#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>
#include "Biquad.h"

namespace dsp
{
struct BandSettings
{
    bool on = false;      // the band exists
    bool act = true;      // not bypassed
    bool sc = false;      // dynamics detect from the sidechain input
    bool running() const noexcept { return on && act; }
    int type = params::Bell;
    float freq = 1000.0f, gain = 0.0f, q = 0.707f;
    int slope = 1;
    int place = params::Stereo;
    bool dyn = false;
    float thresh = -24.0f, range = -6.0f, attackMs = 10.0f, releaseMs = 120.0f;
};

// One EQ band: up to 4 biquad sections per channel, optional dynamic gain.
// Works on two channels (Mid/Side or L/R) or one channel (mono).
class EqBand
{
public:
    static constexpr int subBlock = 32;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const double ramp = 0.05;
        freqS.reset (fs, ramp);
        qS.reset (fs, ramp);
        gainS.reset (fs, ramp);
        onS.reset (fs, 0.02);
        freqS.setCurrentAndTargetValue (settings.freq);
        qS.setCurrentAndTargetValue (settings.q);
        gainS.setCurrentAndTargetValue (settings.gain);
        onS.setCurrentAndTargetValue (settings.running() ? 1.0f : 0.0f);
        reset();
        updateCoefs();
    }

    void reset()
    {
        for (auto& ch : state)
            for (auto& s : ch)
                s.reset();
        for (auto& d : detState)
            d.reset();
        envelope = 0.0;
        dynOffsetDb = 0.0f;
        dynOffsetForGui.store (0.0f);
    }

    void setSettings (const BandSettings& s)
    {
        if (s.type != settings.type || s.slope != settings.slope)
            for (auto& ch : state)
                for (auto& st : ch)
                    st.reset();

        settings = s;
        freqS.setTargetValue (s.freq);
        qS.setTargetValue (s.q);
        gainS.setTargetValue (s.gain);
        onS.setTargetValue (s.running() ? 1.0f : 0.0f);
    }

    float getDynamicOffsetDb() const noexcept { return dynOffsetForGui.load(); }

    // ch[0] = Mid (or mono), ch[1] = Side. 'sidechain' (same layout, may be null) is the external
    // signal used by the dynamics of bands that have "sc" set.
    void process (float* const* ch, int numChannels, int numSamples, const float* const* sidechain = nullptr)
    {
        if (! settings.running() && ! onS.isSmoothing())
        {
            freqS.setCurrentAndTargetValue (freqS.getTargetValue());
            qS.setCurrentAndTargetValue (qS.getTargetValue());
            gainS.setCurrentAndTargetValue (gainS.getTargetValue());
            if (std::abs (dynOffsetDb) > 0.0f) { envelope = 0.0; dynOffsetDb = 0.0f; dynOffsetForGui.store (0.0f); }
            return;
        }

        bool active[2] = { false, false };
        if (settings.place == params::Stereo) { active[0] = true; active[1] = numChannels > 1; }
        else if (settings.place == params::Mid) active[0] = true;
        else if (settings.place == params::Side) active[1] = numChannels > 1;

        const bool dynamic = settings.dyn && params::isGainType (settings.type);
        if (! dynamic && std::abs (dynOffsetDb) > 0.0f) { envelope = 0.0; dynOffsetDb = 0.0f; dynOffsetForGui.store (0.0f); }

        const double atk = std::exp (-1.0 / (0.001 * settings.attackMs * fs));
        const double rel = std::exp (-1.0 / (0.001 * settings.releaseMs * fs));

        for (int start = 0; start < numSamples; start += subBlock)
        {
            const int len = std::min (subBlock, numSamples - start);

            freqS.skip (len);
            qS.skip (len);
            gainS.skip (len);

            if (dynamic)
            {
                const bool useSc = settings.sc && sidechain != nullptr;
                const auto det = makeBandPass (fs, juce::jlimit (10.0, fs * 0.49, (double) freqS.getCurrentValue()), qS.getCurrentValue());
                for (int i = 0; i < len; ++i)
                {
                    double level = 0.0;
                    for (int c = 0; c < 2; ++c)
                        if (active[c])
                        {
                            const double v = detState[c].process (det, useSc ? (sidechain[c] != nullptr ? sidechain[c][start + i] : 0.0f)
                                                                           : ch[c][start + i]);
                            level = std::max (level, v * v);
                        }
                    const double coef = level > envelope ? atk : rel;
                    envelope = level + coef * (envelope - level);
                }
                const double envDb = 10.0 * std::log10 (envelope + 1.0e-12) + 3.01; // sine RMS -> peak-ish
                const double over = std::max (0.0, envDb - settings.thresh);
                const double amount = std::min ((double) std::abs (settings.range), over * 0.5);
                dynOffsetDb = (float) (settings.range < 0.0f ? -amount : amount);
                dynOffsetForGui.store (dynOffsetDb);
            }

            updateCoefs();

            const bool fading = onS.isSmoothing();
            float fade[subBlock];
            for (int i = 0; i < len; ++i)
                fade[i] = onS.getNextValue();

            for (int c = 0; c < numChannels && c < 2; ++c)
            {
                if (! active[c])
                    continue;

                auto* x = ch[c] + start;
                for (int i = 0; i < len; ++i)
                {
                    const float dry = x[i];
                    float y = dry;
                    for (int s = 0; s < numSections; ++s)
                        y = state[c][s].process (coefs[s], y);
                    x[i] = fading ? dry + fade[i] * (y - dry) : y;
                }
            }
        }
    }

private:
    void updateCoefs()
    {
        numSections = designBand (settings.type, fs, freqS.getCurrentValue(), qS.getCurrentValue(),
                                  gainS.getCurrentValue() + dynOffsetDb, settings.slope, coefs);
    }

    double fs = 44100.0;
    BandSettings settings;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> freqS { 1000.0f }, qS { 0.707f };
    juce::SmoothedValue<float> gainS, onS;

    Coefs coefs[maxSections];
    int numSections = 1;
    BiquadState state[2][maxSections];
    BiquadState detState[2];

    double envelope = 0.0;
    float dynOffsetDb = 0.0f;
    std::atomic<float> dynOffsetForGui { 0.0f };
};
} // namespace dsp
