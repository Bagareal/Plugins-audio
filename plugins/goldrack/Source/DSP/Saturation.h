#pragma once

#include <cmath>

namespace dsp
{
// Console colour waveshapers. Each has slope 1 at zero, so quiet signals pass unchanged and
// only the peaks get coloured.
//   1: soft symmetric curve (odd harmonics), British consoles
//   2: asymmetric curve (even + odd harmonics), class A transformer style
//   3: harder knee (punchy odd harmonics), American style
inline double colorShape (int type, double u, float amount)
{
    switch (type)
    {
        case 1: return std::tanh (u);
        case 2:
        {
            const double b = 0.12 + 0.18 * amount; // asymmetry grows with the amount
            const double t = std::tanh (b);
            return (std::tanh (u + b) - t) / (1.0 - t * t);
        }
        case 3:
        {
            const double a = std::abs (u);
            return u / std::pow (1.0 + std::pow (a, 3.0), 1.0 / 3.0);
        }
        default: return u;
    }
}

// Vocal saturator curves (input already multiplied by the drive).
// Vintage: warm tube-like asymmetric curve, mostly 2nd and 3rd harmonics.
inline double vintageShape (double u)
{
    constexpr double b = 0.35;
    const double t = std::tanh (b);
    return (std::tanh (u + b) - t) / (1.0 - t * t);
}

// Modern: hard, gritty clipping with a small asymmetry: dense upper harmonics.
inline double modernShape (double u)
{
    const double v = u + 0.12 * u * u / (1.0 + u * u); // bounded offset: asymmetry without fold-over
    const double a = std::abs (v);
    return v / std::pow (1.0 + a * a * a * a * a * a, 1.0 / 6.0);
}
} // namespace dsp
