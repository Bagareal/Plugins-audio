#pragma once

#include <array>
#include "Filters.h"
#include "Saturation.h"
#include "../Parameters.h"

namespace dsp
{
struct SatSettings
{
    int mode = params::Vintage;
    float driveDb = 6.0f;
    float tone = 0.0f;   // -1..1, tilt after the saturation
    float mix = 1.0f;    // 0..1
    float outDb = 0.0f;
};

// Level used for the automatic gain compensation: a peak at -12 dBFS comes out at about the same level.
inline constexpr double satReference = 0.25;

inline double satShape (int mode, double u) { return mode == params::Modern ? modernShape (u) : vintageShape (u); }

// Average of both half-waves, so the asymmetric Vintage curve is not over-compensated.
inline double satCompensation (int mode, double drive)
{
    const double up = std::abs (satShape (mode, drive * satReference));
    const double down = std::abs (satShape (mode, -drive * satReference));
    return satReference / (0.5 * (up + down));
}

class SatModule
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        cur = target;
        compensation = satCompensation (cur.mode, dbToGain (cur.driveDb));
        lastMode = cur.mode;
        lastTone = -9.0f;
        // Modern: presence boost before the clipper and the inverse after it, so the clipping
        // bites on the upper mids (grit) while the tonal balance stays about the same.
        preBell = makeBell (fs, 3000.0, 0.8, 6.0);
        postBell = makeBell (fs, 3000.0, 0.8, -6.0);
        preShelf = makeHighShelf (fs, 8000.0, 0.7, 3.0);
        postShelf = makeHighShelf (fs, 8000.0, 0.7, -3.0);
        warm = makeLowPass1 (fs, 15000.0);
        for (auto& d : dc) d.prepare (fs);
        reset();
    }

    void reset()
    {
        for (auto& f : filters)
            for (auto& b : f) b.reset();
        for (auto& d : dc) d.reset();
    }

    void setSettings (const SatSettings& s) { target = s; }

    void process (double* const* ch, int numChannels, int n)
    {
        const float k = (float) (1.0 - std::exp (-(double) n / (0.02 * fs)));
        cur.mode = target.mode;
        cur.driveDb += (target.driveDb - cur.driveDb) * k;
        cur.mix += (target.mix - cur.mix) * k;
        cur.outDb += (target.outDb - cur.outDb) * k;
        cur.tone += (target.tone - cur.tone) * k;

        const double drive = dbToGain (cur.driveDb);
        compensation = satCompensation (cur.mode, drive);
        if (cur.mode != lastMode) { reset(); lastMode = cur.mode; }
        if (std::abs (cur.tone - lastTone) > 0.001f)
        {
            lastTone = cur.tone;
            tiltLow = makeLowShelf (fs, 1200.0, 0.5, -4.0 * cur.tone);
            tiltHigh = makeHighShelf (fs, 1200.0, 0.5, 4.0 * cur.tone);
        }
        const double wet = cur.mix, dry = 1.0 - wet, out = dbToGain (cur.outDb);
        const bool modern = cur.mode == params::Modern;

        for (int c = 0; c < numChannels; ++c)
        {
            auto* x = ch[c];
            auto& f = filters[(size_t) c];
            for (int i = 0; i < n; ++i)
            {
                const double in = x[i];
                double v = in;
                if (modern)
                    v = f[1].process (preShelf, f[0].process (preBell, v));
                v = satShape (cur.mode, v * drive) * compensation;
                if (modern)
                    v = f[3].process (postShelf, f[2].process (postBell, v));
                else
                    v = f[4].process (warm, v);
                v = dc[(size_t) c].process (v);
                v = f[6].process (tiltHigh, f[5].process (tiltLow, v));
                x[i] = (dry * in + wet * v) * out;
            }
        }
    }

private:
    double fs = 48000.0, compensation = 1.0;
    SatSettings target, cur;
    int lastMode = -1;
    float lastTone = -9.0f;
    Coefs preBell, postBell, preShelf, postShelf, warm, tiltLow, tiltHigh;
    std::array<std::array<Biquad, 7>, 2> filters;
    std::array<DcBlocker, 2> dc;
};
} // namespace dsp
