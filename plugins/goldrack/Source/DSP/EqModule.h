#pragma once

#include <array>
#include "Filters.h"
#include "Saturation.h"
#include "../Parameters.h"

namespace dsp
{
// Fixed bands: HPF, Low shelf, Mid bell (sweepable), High, Air shelf.
// Each colour changes the band frequencies, the curve shapes (Q, proportional Q, shelf bumps)
// and the saturation added by the "Color sat" control.
struct EqSettings
{
    int color = params::Clean;
    float hpf = 16.0f;        // Hz, below params::hpfOffBelow = off
    float low = 0.0f, mid = 0.0f, high = 0.0f, air = 0.0f; // dB
    float midFreq = 1500.0f;  // Hz
    float sat = 0.0f;         // 0..1
};

struct ColorSpec
{
    double lowFreq, lowQ;
    double lowDip;            // Class A style shelf: dip above the boost, as a fraction of the low gain
    double midQ, midPropQ;    // Q = midQ + midPropQ * |gain dB|
    bool highShelf;
    double highFreq, highQ, highPropQ;
    double airFreq, airQ;
    int hpfOrder;             // 2 = 12 dB/oct, 3 = 18 dB/oct
    int satType;              // see colorShape()
    double satDrive;          // drive at 100 % Color sat
};

inline const ColorSpec& colorSpec (int color)
{
    static const ColorSpec specs[] = {
        // Clean: transparent, no saturation
        { 100.0, 0.70, 0.00, 1.00, 0.00, false, 5000.0, 0.80, 0.00, 12000.0, 0.70, 2, 0, 0.0 },
        // British E: fixed (constant) Q, bright bell high band, soft odd-harmonic console colour
        { 100.0, 0.80, 0.00, 1.40, 0.00, false, 4500.0, 0.85, 0.00, 13000.0, 0.70, 3, 1, 2.2 },
        // British G: proportional Q (narrower with more gain), slightly cleaner
        { 110.0, 0.90, 0.00, 0.70, 0.12, false, 5500.0, 0.70, 0.08, 14000.0, 0.70, 3, 1, 1.6 },
        // Class A: broad curves, shelf with the dip above the boost, transformer even harmonics
        { 110.0, 1.10, 0.28, 0.60, 0.00, false, 4800.0, 0.55, 0.00, 12000.0, 0.60, 3, 2, 3.0 },
        // American: strongly proportional Q, punchy odd-harmonic colour
        { 100.0, 0.90, 0.00, 0.50, 0.22, false, 7000.0, 0.50, 0.18, 12500.0, 0.70, 2, 3, 2.6 },
    };
    return specs[std::clamp (color, 0, (int) params::numColors - 1)];
}

// Fixed slots, so a band crossing 0 dB never moves the other filters to another state.
struct EqDesign
{
    enum Slot { hpf2, hpf1, lowShelf, lowDip, midBell, highBand, airShelf, numSlots };
    static constexpr int maxSections = numSlots;
    std::array<Coefs, maxSections> c {};
    std::array<bool, maxSections> active {};
};

inline EqDesign designEq (const EqSettings& s, double fs)
{
    const auto& spec = colorSpec (s.color);
    EqDesign d;
    auto set = [&d] (int slot, const Coefs& c) { d.c[(size_t) slot] = c; d.active[(size_t) slot] = true; };

    if (s.hpf >= params::hpfOffBelow)
    {
        if (spec.hpfOrder == 3)
        {
            set (EqDesign::hpf2, makeHighPass (fs, s.hpf, 1.0));
            set (EqDesign::hpf1, makeHighPass1 (fs, s.hpf));
        }
        else
            set (EqDesign::hpf2, makeHighPass (fs, s.hpf, 0.70710678));
    }
    if (std::abs (s.low) > 1.0e-4f)
    {
        set (EqDesign::lowShelf, makeLowShelf (fs, spec.lowFreq, spec.lowQ, s.low));
        if (spec.lowDip > 0.0)
            set (EqDesign::lowDip, makeBell (fs, spec.lowFreq * 2.8, 1.0, -s.low * spec.lowDip));
    }
    if (std::abs (s.mid) > 1.0e-4f)
        set (EqDesign::midBell, makeBell (fs, s.midFreq, spec.midQ + spec.midPropQ * std::abs (s.mid), s.mid));
    if (std::abs (s.high) > 1.0e-4f)
    {
        if (spec.highShelf)
            set (EqDesign::highBand, makeHighShelf (fs, spec.highFreq, spec.highQ, s.high));
        else
            set (EqDesign::highBand, makeBell (fs, spec.highFreq, spec.highQ + spec.highPropQ * std::abs (s.high), s.high));
    }
    if (std::abs (s.air) > 1.0e-4f)
        set (EqDesign::airShelf, makeHighShelf (fs, spec.airFreq, spec.airQ, s.air));
    return d;
}

// Magnitude of the whole EQ in dB (for the display).
inline double eqResponseDb (const EqDesign& d, double f, double fs)
{
    double m = 1.0;
    for (int i = 0; i < EqDesign::maxSections; ++i)
        if (d.active[(size_t) i])
            m *= magnitude (d.c[(size_t) i], f, fs);
    return gainToDb (m);
}

class EqModule
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        smoothed = target;
        design = designEq (smoothed, fs);
        satAmount = target.sat;
        for (auto& dc : dcBlock) dc.prepare (fs);
        reset();
    }

    void reset()
    {
        for (auto& ch : state)
            for (auto& b : ch) b.reset();
        for (auto& dc : dcBlock) dc.reset();
    }

    void setSettings (const EqSettings& s) { target = s; }

    // Called once per sub-block (32 samples): moves the values towards the target and
    // re-designs the filters when something changed.
    void process (double* const* ch, int numChannels, int n)
    {
        const double k = 1.0 - std::exp (-(double) n / (0.025 * fs));
        bool changed = smoothed.color != target.color || std::abs (smoothed.hpf - target.hpf) > 0.0f;
        auto glide = [&] (float& v, float t, float eps)
        {
            if (std::abs (t - v) > eps) { v += (float) ((t - v) * k); changed = true; }
            else if (! juce::exactlyEqual (v, t)) { v = t; changed = true; }
        };
        smoothed.color = target.color;
        // The HPF jumps between "off" and "on": no glide across the off threshold.
        if ((smoothed.hpf < params::hpfOffBelow) != (target.hpf < params::hpfOffBelow))
            smoothed.hpf = target.hpf;
        glide (smoothed.hpf, target.hpf, 0.05f);
        glide (smoothed.low, target.low, 0.005f);
        glide (smoothed.mid, target.mid, 0.005f);
        glide (smoothed.high, target.high, 0.005f);
        glide (smoothed.air, target.air, 0.005f);
        glide (smoothed.midFreq, target.midFreq, 0.5f);
        if (changed)
        {
            const auto before = design.active;
            design = designEq (smoothed, fs);
            for (int i = 0; i < EqDesign::maxSections; ++i)
                if (design.active[(size_t) i] && ! before[(size_t) i]) // a filter that was off starts from rest
                    for (auto& c : state) c[(size_t) i].reset();
        }

        for (int c = 0; c < numChannels; ++c)
        {
            auto* x = ch[c];
            auto& st = state[(size_t) c];
            for (int i = 0; i < n; ++i)
            {
                double v = x[i];
                for (int s = 0; s < EqDesign::maxSections; ++s)
                    if (design.active[(size_t) s])
                        v = st[(size_t) s].process (design.c[(size_t) s], v);
                x[i] = v;
            }
        }

        // Colour saturation after the filters, as in a console channel.
        const auto& spec = colorSpec (target.color);
        satAmount += (target.sat - satAmount) * (float) k;
        if (spec.satType != 0 && satAmount > 0.001f)
        {
            const double drive = 1.0 + spec.satDrive * satAmount;
            for (int c = 0; c < numChannels; ++c)
            {
                auto* x = ch[c];
                for (int i = 0; i < n; ++i)
                {
                    double v = colorShape (spec.satType, x[i] * drive, satAmount) / drive;
                    if (spec.satType == 2) v = dcBlock[(size_t) c].process (v);
                    x[i] = v;
                }
            }
        }
    }

    const EqDesign& currentDesign() const { return design; }

private:
    double fs = 48000.0;
    EqSettings target, smoothed;
    float satAmount = 0.0f;
    EqDesign design;
    std::array<std::array<Biquad, EqDesign::maxSections>, 2> state;
    std::array<DcBlocker, 2> dcBlock;
};
} // namespace dsp
