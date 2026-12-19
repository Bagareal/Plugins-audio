#pragma once

#include <cmath>
#include <complex>
#include <algorithm>

namespace dsp
{
inline constexpr double pi = 3.14159265358979323846;

struct Coefs
{
    double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
};

// Transposed direct form II, double precision state.
struct Biquad
{
    double z1 = 0.0, z2 = 0.0;

    inline double process (const Coefs& c, double x) noexcept
    {
        const double y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return y;
    }
    void reset() noexcept { z1 = z2 = 0.0; }
};

// RBJ Audio EQ Cookbook.
inline Coefs normalise (double b0, double b1, double b2, double a0, double a1, double a2)
{
    return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
}

inline double clampFreq (double f, double fs) { return std::clamp (f, 10.0, fs * 0.45); }

inline Coefs makeBell (double fs, double f, double q, double gainDb)
{
    f = clampFreq (f, fs);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    return normalise (1.0 + alpha * A, -2.0 * cw, 1.0 - alpha * A, 1.0 + alpha / A, -2.0 * cw, 1.0 - alpha / A);
}

inline Coefs makeLowShelf (double fs, double f, double q, double gainDb)
{
    f = clampFreq (f, fs);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    const double s = 2.0 * std::sqrt (A) * alpha;
    return normalise (A * ((A + 1) - (A - 1) * cw + s), 2.0 * A * ((A - 1) - (A + 1) * cw), A * ((A + 1) - (A - 1) * cw - s),
                      (A + 1) + (A - 1) * cw + s, -2.0 * ((A - 1) + (A + 1) * cw), (A + 1) + (A - 1) * cw - s);
}

inline Coefs makeHighShelf (double fs, double f, double q, double gainDb)
{
    f = clampFreq (f, fs);
    const double A = std::pow (10.0, gainDb / 40.0);
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    const double s = 2.0 * std::sqrt (A) * alpha;
    return normalise (A * ((A + 1) + (A - 1) * cw + s), -2.0 * A * ((A - 1) + (A + 1) * cw), A * ((A + 1) + (A - 1) * cw - s),
                      (A + 1) - (A - 1) * cw + s, 2.0 * ((A - 1) - (A + 1) * cw), (A + 1) - (A - 1) * cw - s);
}

inline Coefs makeLowPass (double fs, double f, double q)
{
    f = clampFreq (f, fs);
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    return normalise ((1 - cw) / 2, 1 - cw, (1 - cw) / 2, 1 + alpha, -2 * cw, 1 - alpha);
}

inline Coefs makeHighPass (double fs, double f, double q)
{
    f = clampFreq (f, fs);
    const double w = 2.0 * pi * f / fs, cw = std::cos (w), alpha = std::sin (w) / (2.0 * q);
    return normalise ((1 + cw) / 2, -(1 + cw), (1 + cw) / 2, 1 + alpha, -2 * cw, 1 - alpha);
}

// First-order high pass written as a biquad (bilinear transform).
inline Coefs makeHighPass1 (double fs, double f)
{
    f = clampFreq (f, fs);
    const double k = std::tan (pi * f / fs);
    return normalise (1.0, -1.0, 0.0, 1.0 + k, k - 1.0, 0.0);
}

// First-order low pass written as a biquad.
inline Coefs makeLowPass1 (double fs, double f)
{
    f = clampFreq (f, fs);
    const double k = std::tan (pi * f / fs);
    return normalise (k, k, 0.0, 1.0 + k, k - 1.0, 0.0);
}

inline double magnitude (const Coefs& c, double f, double fs)
{
    const double w = 2.0 * pi * f / fs;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    return std::abs ((c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2));
}

// 4th-order Linkwitz-Riley crossover: low + high sums to an all-pass (flat magnitude).
struct Crossover
{
    Coefs lp, hp;
    Biquad l1, l2, h1, h2;

    void design (double fs, double f)
    {
        lp = makeLowPass (fs, f, 0.70710678);
        hp = makeHighPass (fs, f, 0.70710678);
    }
    void reset() { l1.reset(); l2.reset(); h1.reset(); h2.reset(); }

    inline void split (double x, double& low, double& high) noexcept
    {
        low = l2.process (lp, l1.process (lp, x));
        high = h2.process (hp, h1.process (hp, x));
    }
};

// One-pole smoothing coefficient for a time constant in seconds.
inline double timeCoef (double seconds, double fs)
{
    return seconds <= 0.0 ? 0.0 : std::exp (-1.0 / (seconds * fs));
}

inline double gainToDb (double g) { return g > 1.0e-9 ? 20.0 * std::log10 (g) : -180.0; }
inline double dbToGain (double db) { return std::pow (10.0, db * 0.05); }

// Soft-knee downward compression curve: gain reduction in dB (>= 0) for an input level.
inline double compressionDb (double levelDb, double threshDb, double ratio, double kneeDb)
{
    const double over = levelDb - threshDb;
    const double slope = 1.0 - 1.0 / ratio;
    if (kneeDb > 0.0 && std::abs (over) <= kneeDb * 0.5)
    {
        const double x = over + kneeDb * 0.5;
        return slope * x * x / (2.0 * kneeDb);
    }
    return over > 0.0 ? slope * over : 0.0;
}

// DC blocker (first-order high pass around 8 Hz), used after asymmetric saturation.
struct DcBlocker
{
    double x1 = 0.0, y1 = 0.0, r = 0.9995;
    void prepare (double fs) { r = std::exp (-2.0 * pi * 8.0 / fs); reset(); }
    void reset() { x1 = y1 = 0.0; }
    inline double process (double x) noexcept
    {
        const double y = x - x1 + r * y1;
        x1 = x; y1 = y;
        return y;
    }
};
} // namespace dsp
