#include "VoicingDesign.h"
#include "Reference.h"
#include "Mics.h"
#include <algorithm>
#include <cmath>
#include <complex>

namespace emulamic
{

namespace
{
    constexpr double pi = 3.14159265358979323846;
    using Cx = std::complex<double>;

    // Radix-2 FFT. The inverse is scaled by 1/N.
    void fft (std::vector<Cx>& a, bool inverse)
    {
        const size_t n = a.size();
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1)
                j ^= bit;
            j ^= bit;
            if (i < j)
                std::swap (a[i], a[j]);
        }

        for (size_t len = 2; len <= n; len <<= 1)
        {
            const double ang = 2.0 * pi / (double) len * (inverse ? 1.0 : -1.0);
            const Cx wl (std::cos (ang), std::sin (ang));
            for (size_t i = 0; i < n; i += len)
            {
                Cx w (1.0, 0.0);
                for (size_t k = 0; k < len / 2; ++k)
                {
                    const Cx u = a[i + k], v = a[i + k + len / 2] * w;
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                    w *= wl;
                }
            }
        }

        if (inverse)
            for (auto& x : a)
                x /= (double) n;
    }
}

double voicingTargetDb (int pattern, double voicing, double proximity, double hz, int mic)
{
    pattern = mics::effectivePattern (mic, pattern);

    double db = ref::axisResponseDb (pattern, hz);
    if (pattern == ref::Cardioid && mic != mics::C800G)
        db += mics::deltaDb (mic, hz) - mics::deltaDb (mic, 1000.0);   // normalised on 1 kHz like the C-800G table

    db *= voicing;
    if (pattern == ref::Cardioid)
        db += mic == mics::C800G ? ref::proximityDb (proximity, hz) : mics::proximityDb (mic, proximity, hz);
    return db;
}

int voicingTaps (double sampleRate)
{
    if (sampleRate <= 50000.0)  return 2048;
    if (sampleRate <= 100000.0) return 4096;
    return 8192;
}

std::vector<float> designVoicingIr (int pattern, double voicing, double proximity,
                                    double sampleRate, bool linearPhase, int mic)
{
    const int taps = voicingTaps (sampleRate);
    const size_t M = (size_t) taps * 8;

    std::vector<Cx> spec (M);

    std::vector<double> db (M / 2 + 1);
    for (size_t k = 0; k <= M / 2; ++k)
        db[k] = voicingTargetDb (pattern, voicing, proximity, std::max (1.0, (double) k * sampleRate / (double) M), mic);

    std::vector<float> ir ((size_t) taps, 0.0f);

    if (linearPhase)
    {
        // zero-phase magnitude, then shift to the middle of the window
        for (size_t k = 0; k <= M / 2; ++k)
        {
            const double mag = std::pow (10.0, db[k] / 20.0);
            spec[k] = mag;
            if (k > 0 && k < M / 2)
                spec[M - k] = mag;
        }
        fft (spec, true);

        for (int n = 0; n < taps; ++n)
        {
            const long src = ((long) n - taps / 2 + (long) M) % (long) M;
            const double w = 0.42 - 0.5 * std::cos (2.0 * pi * (n + 0.5) / taps) + 0.08 * std::cos (4.0 * pi * (n + 0.5) / taps);
            ir[(size_t) n] = (float) (spec[(size_t) src].real() * w);
        }
        return ir;
    }

    // minimum phase through the real cepstrum
    for (size_t k = 0; k <= M / 2; ++k)
    {
        const double logMag = db[k] * std::log (10.0) / 20.0;
        spec[k] = logMag;
        if (k > 0 && k < M / 2)
            spec[M - k] = logMag;
    }
    fft (spec, true);   // real cepstrum

    std::vector<Cx> folded (M, Cx (0.0, 0.0));
    folded[0] = spec[0].real();
    for (size_t n = 1; n < M / 2; ++n)
        folded[n] = 2.0 * spec[n].real();
    folded[M / 2] = spec[M / 2].real();

    fft (folded, false);
    for (auto& v : folded)
        v = std::exp (v.real()) * Cx (std::cos (v.imag()), std::sin (v.imag()));
    fft (folded, true);

    const int fadeStart = taps * 3 / 4;
    for (int n = 0; n < taps; ++n)
    {
        double w = 1.0;
        if (n >= fadeStart)
            w = 0.5 + 0.5 * std::cos (pi * (double) (n - fadeStart) / (double) (taps - fadeStart));
        ir[(size_t) n] = (float) (folded[(size_t) n].real() * w);
    }
    return ir;
}

} // namespace emulamic
