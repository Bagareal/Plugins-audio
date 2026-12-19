#pragma once

#include <cmath>
#include <complex>
#include <algorithm>
#include "../Parameters.h"

namespace dsp
{
struct Coefs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

// Transposed direct form II, double precision state.
struct BiquadState
{
    double z1 = 0.0, z2 = 0.0;

    inline float process (const Coefs& c, float xf) noexcept
    {
        const double x = xf;
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return (float) y;
    }

    void reset() noexcept { z1 = z2 = 0.0; }
};

inline constexpr double pi = 3.14159265358979323846;

// RBJ Audio EQ Cookbook formulas.
inline Coefs normalise (double b0, double b1, double b2, double a0, double a1, double a2)
{
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

inline Coefs makeBell (double fs, double f, double q, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    return normalise (1.0 + alpha * A, -2.0 * cw, 1.0 - alpha * A, 1.0 + alpha / A, -2.0 * cw, 1.0 - alpha / A);
}

inline Coefs makeLowShelf (double fs, double f, double q, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    const double s = 2.0 * std::sqrt (A) * alpha;
    return normalise (A * ((A + 1) - (A - 1) * cw + s),
                      2.0 * A * ((A - 1) - (A + 1) * cw),
                      A * ((A + 1) - (A - 1) * cw - s),
                      (A + 1) + (A - 1) * cw + s,
                      -2.0 * ((A - 1) + (A + 1) * cw),
                      (A + 1) + (A - 1) * cw - s);
}

inline Coefs makeHighShelf (double fs, double f, double q, double gainDb)
{
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    const double s = 2.0 * std::sqrt (A) * alpha;
    return normalise (A * ((A + 1) + (A - 1) * cw + s),
                      -2.0 * A * ((A - 1) + (A + 1) * cw),
                      A * ((A + 1) + (A - 1) * cw - s),
                      (A + 1) - (A - 1) * cw + s,
                      2.0 * ((A - 1) - (A + 1) * cw),
                      (A + 1) - (A - 1) * cw - s);
}

inline Coefs makeLowPass (double fs, double f, double q)
{
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    return normalise ((1 - cw) / 2, 1 - cw, (1 - cw) / 2, 1 + alpha, -2 * cw, 1 - alpha);
}

inline Coefs makeHighPass (double fs, double f, double q)
{
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    return normalise ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + alpha, -2 * cw, 1 - alpha);
}

inline Coefs makeNotch (double fs, double f, double q)
{
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    return normalise (1, -2 * cw, 1, 1 + alpha, -2 * cw, 1 - alpha);
}

// Band pass with 0 dB peak gain, used as the detector of dynamic bands.
inline Coefs makeBandPass (double fs, double f, double q)
{
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    return normalise (alpha, 0, -alpha, 1 + alpha, -2 * cw, 1 - alpha);
}

inline double magnitude (const Coefs& c, double f, double fs)
{
    const double w = 2.0 * pi * f / fs;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    const auto num = c.b0 + c.b1 * z1 + c.b2 * z2;
    const auto den = 1.0 + c.a1 * z1 + c.a2 * z2;
    return std::abs (num / den);
}

constexpr int maxSections = 4;

// Builds the cascade of second-order sections for one band.
// Returns the number of sections written to 'out'.
inline int designBand (int type, double fs, double f, double q, double gainDb, int slopeIndex, Coefs* out)
{
    f = std::clamp (f, 10.0, fs * 0.49);
    q = std::clamp (q, 0.05, 40.0);

    switch (type)
    {
        case params::Bell:      out[0] = makeBell (fs, f, q, gainDb);      return 1;
        // Shelves: Q above ~2 only adds a large resonant bump, so it is limited.
        case params::LowShelf:  out[0] = makeLowShelf (fs, f, std::min (q, 2.0), gainDb);  return 1;
        case params::HighShelf: out[0] = makeHighShelf (fs, f, std::min (q, 2.0), gainDb); return 1;
        case params::Notch:     out[0] = makeNotch (fs, f, q);             return 1;
        case params::LowCut:
        case params::HighCut:
        {
            // n sections of a Butterworth filter of order 2n; Q shapes the resonance
            // of the section closest to the cutoff.
            const int n = std::clamp (slopeIndex + 1, 1, maxSections);
            const double resonance = q / 0.70710678;
            for (int k = 0; k < n; ++k)
            {
                double qk = 1.0 / (2.0 * std::cos (pi * (2.0 * (k + 1) - 1.0) / (4.0 * n)));
                if (k == n - 1)
                    qk *= resonance;
                out[k] = type == params::LowCut ? makeHighPass (fs, f, qk) : makeLowPass (fs, f, qk);
            }
            return n;
        }
        default: break;
    }
    out[0] = {};
    return 1;
}
} // namespace dsp
