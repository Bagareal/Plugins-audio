#pragma once

#include <array>
#include <atomic>
#include "Filters.h"
#include "../Parameters.h"

namespace dsp
{
// Peak envelope follower in the dB domain.
struct Envelope
{
    double attack = 0.0, release = 0.0, value = -120.0;
    void setTimes (double attackSec, double releaseSec, double fs)
    {
        attack = timeCoef (attackSec, fs);
        release = timeCoef (releaseSec, fs);
    }
    inline double process (double db) noexcept
    {
        const double c = db > value ? attack : release;
        value = db + c * (value - db);
        return value;
    }
    void reset() { value = -120.0; }
};

// Shared by the meters: the largest gain reduction of the last block, in dB (positive).
struct GrMeter
{
    std::atomic<float> value { 0.0f };
    float blockMax = 0.0f;
    void begin() { blockMax = 0.0f; }
    void add (double gr) { blockMax = std::max (blockMax, (float) gr); }
    void end() { value.store (blockMax); }
};

//==============================================================================
struct DeEssSettings
{
    int mode = params::Split;
    float freq = 6500.0f, threshDb = -20.0f, rangeDb = 10.0f;
    bool listen = false, sidechain = false;
};

// Sibilance reduction. The detector listens to the band above 'freq' (of the signal itself or of
// the external sidechain). Split mode turns down only that band, Wide mode the whole signal.
class DeEsser
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        env.setTimes (0.0004, 0.06, fs);
        grSmooth = timeCoef (0.0008, fs);
        lastFreq = -1.0f;
        reset();
    }
    void reset()
    {
        for (auto& x : split) x.reset();
        for (auto& x : detect) x.reset();
        env.reset();
        gr = 0.0;
    }
    void setSettings (const DeEssSettings& s) { set = s; }

    void process (double* const* ch, int numChannels, int n, const double* const* sc)
    {
        if (std::abs (set.freq - lastFreq) > 0.5f)
        {
            lastFreq = set.freq;
            for (auto& x : split) x.design (fs, set.freq);
            for (auto& x : detect) x.design (fs, set.freq);
        }
        const bool useSc = set.sidechain && sc != nullptr;
        const double ratio = 6.0, knee = 6.0;

        for (int i = 0; i < n; ++i)
        {
            double low[2] = {}, high[2] = {};
            double level = 0.0;
            for (int c = 0; c < numChannels; ++c)
            {
                split[(size_t) c].split (ch[c][i], low[c], high[c]);
                double dl, dh;
                if (useSc)
                {
                    detect[(size_t) c].split (sc[c] != nullptr ? sc[c][i] : sc[0][i], dl, dh);
                    level = std::max (level, std::abs (dh));
                }
                else
                    level = std::max (level, std::abs (high[c]));
            }
            const double e = env.process (gainToDb (level));
            const double target = std::min ((double) set.rangeDb, compressionDb (e, set.threshDb, ratio, knee));
            gr = target + grSmooth * (gr - target);
            meter.add (gr);
            const double g = dbToGain (-gr);

            for (int c = 0; c < numChannels; ++c)
            {
                if (set.listen)
                    ch[c][i] = high[c];
                else if (set.mode == params::Split)
                    ch[c][i] = low[c] + high[c] * g;
                else
                    ch[c][i] = (low[c] + high[c]) * g;
            }
        }
    }

    GrMeter meter;

private:
    double fs = 48000.0, grSmooth = 0.0, gr = 0.0;
    float lastFreq = -1.0f;
    DeEssSettings set;
    std::array<Crossover, 2> split, detect;
    Envelope env;
};

//==============================================================================
struct DePloseSettings
{
    float freq = 150.0f, threshDb = -20.0f, rangeDb = 12.0f;
    bool listen = false;
};

// Plosive reduction: fast, strong gain reduction of the low band only (below 'freq'),
// triggered when the low band jumps above the threshold.
class DePloser
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        env.setTimes (0.001, 0.08, fs);
        grSmooth = timeCoef (0.002, fs);
        lastFreq = -1.0f;
        reset();
    }
    void reset()
    {
        for (auto& x : split) x.reset();
        env.reset();
        gr = 0.0;
    }
    void setSettings (const DePloseSettings& s) { set = s; }

    void process (double* const* ch, int numChannels, int n)
    {
        if (std::abs (set.freq - lastFreq) > 0.5f)
        {
            lastFreq = set.freq;
            for (auto& x : split) x.design (fs, set.freq);
        }
        for (int i = 0; i < n; ++i)
        {
            double low[2] = {}, high[2] = {};
            double level = 0.0;
            for (int c = 0; c < numChannels; ++c)
            {
                split[(size_t) c].split (ch[c][i], low[c], high[c]);
                level = std::max (level, std::abs (low[c]));
            }
            const double e = env.process (gainToDb (level));
            const double target = std::min ((double) set.rangeDb, compressionDb (e, set.threshDb, 10.0, 4.0));
            gr = target + grSmooth * (gr - target);
            meter.add (gr);
            const double g = dbToGain (-gr);
            for (int c = 0; c < numChannels; ++c)
                ch[c][i] = set.listen ? low[c] : low[c] * g + high[c];
        }
    }

    GrMeter meter;

private:
    double fs = 48000.0, grSmooth = 0.0, gr = 0.0;
    float lastFreq = -1.0f;
    DePloseSettings set;
    std::array<Crossover, 2> split;
    Envelope env;
};

//==============================================================================
struct CompSettings
{
    float amount = 0.0f;        // 0..10: lowers the threshold and adds make-up gain together
    float gateDb = -80.0f;      // below params::gateOffBelow = off
    float outDb = 0.0f;
    float attackMs = 8.0f, releaseMs = 150.0f, ratio = 4.0f;
    bool autoRelease = true, sidechain = false;
};

// One-knob vocal compressor: the Comp control lowers the threshold (0 to -30 dB) and adds about
// half of the resulting gain reduction back as make-up gain. A gate/expander removes noise and
// breaths between phrases and a fast peak limiter at -1 dBFS stops overs.
class Compressor
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        grFast = grSlow = limGr = 0.0;
        gateGain = 1.0;
        gateHold = 0;
        rms = 0.0;
        limRelease = timeCoef (0.06, fs);
        rmsCoef = timeCoef (0.004, fs);
        slowAttack = timeCoef (0.4, fs);
        slowRelease = timeCoef (1.6, fs);
        gateOpen = timeCoef (0.0008, fs);
        gateClose = timeCoef (0.12, fs);
        makeupS = dbToGain (makeupDb (set.amount, set.ratio) + set.outDb);
    }
    void reset() { prepare (fs); }
    void setSettings (const CompSettings& s) { set = s; }

    static double thresholdDb (float amount) { return -3.0 * amount; }
    static double makeupDb (float amount, float ratio) { return -thresholdDb (amount) * (1.0 - 1.0 / ratio) * 0.5; }

    void process (double* const* ch, int numChannels, int n, const double* const* sc)
    {
        const double att = timeCoef (set.attackMs * 0.001, fs);
        const double rel = timeCoef ((set.autoRelease ? 50.0 : set.releaseMs) * 0.001, fs);
        const double thr = thresholdDb (set.amount);
        const bool gateOn = set.gateDb >= params::gateOffBelow;
        const bool useSc = set.sidechain && sc != nullptr;
        const double makeupTarget = dbToGain (makeupDb (set.amount, set.ratio) + set.outDb);
        const double mk = 1.0 - std::exp (-(double) n / (0.03 * fs));
        const int holdSamples = (int) (0.03 * fs);
        constexpr double ceiling = 0.891; // -1 dBFS

        for (int i = 0; i < n; ++i)
        {
            double peak = 0.0;
            for (int c = 0; c < numChannels; ++c)
            {
                const double d = useSc ? (sc[c] != nullptr ? sc[c][i] : sc[0][i]) : ch[c][i];
                peak = std::max (peak, std::abs (d));
            }
            const double levelDb = gainToDb (peak);

            // Compressor: fast branch plus, in auto mode, a slow branch that holds the average
            // reduction (program-dependent release).
            const double target = compressionDb (levelDb, thr, set.ratio, 8.0);
            grFast = target + (target > grFast ? att : rel) * (grFast - target);
            double gr = grFast;
            if (set.autoRelease)
            {
                grSlow = grFast + (grFast > grSlow ? slowAttack : slowRelease) * (grSlow - grFast);
                gr = std::max (grFast, grSlow * 0.7);
            }

            // Gate / expander (1:4 below the threshold, at most -40 dB), with hold.
            double gateTarget = 1.0;
            if (gateOn)
            {
                rms = peak * peak + rmsCoef * (rms - peak * peak);
                const double rmsDb = gainToDb (std::sqrt (rms) * 1.41421356);
                if (rmsDb >= set.gateDb) gateHold = holdSamples;
                if (gateHold > 0) { --gateHold; gateTarget = 1.0; }
                else gateTarget = dbToGain (std::max (-40.0, (rmsDb - set.gateDb) * 3.0));
            }
            gateGain = gateTarget + (gateTarget > gateGain ? gateOpen : gateClose) * (gateGain - gateTarget);

            makeupS += (makeupTarget - makeupS) * (mk / (double) n);
            const double g = dbToGain (-gr) * gateGain * makeupS;
            meter.add (gr);

            // Limiter after the make-up gain (instant attack, 60 ms release).
            double outPeak = 0.0;
            for (int c = 0; c < numChannels; ++c)
                outPeak = std::max (outPeak, std::abs (ch[c][i] * g));
            const double needed = outPeak > ceiling ? gainToDb (outPeak / ceiling) : 0.0;
            limGr = needed > limGr ? needed : needed + limRelease * (limGr - needed);
            const double lg = dbToGain (-limGr);

            for (int c = 0; c < numChannels; ++c)
                ch[c][i] *= g * lg;
        }
    }

    GrMeter meter;

private:
    double fs = 48000.0;
    CompSettings set;
    double grFast = 0.0, grSlow = 0.0, limGr = 0.0, gateGain = 1.0, rms = 0.0, makeupS = 1.0;
    double limRelease = 0.0, rmsCoef = 0.0, slowAttack = 0.0, slowRelease = 0.0, gateOpen = 0.0, gateClose = 0.0;
    int gateHold = 0;
};
} // namespace dsp
