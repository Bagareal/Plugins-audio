#pragma once

#include "Biquad.h"

namespace dsp
{
// The "listen" filter of a band (the headphones button, as in FabFilter Pro-Q).
// Two cascaded second-order sections per channel, on the signal before the band chain:
//  - Bell, Notch:          band pass around the band frequency, as wide as the band's Q
//  - Low Shelf, Low Cut:   low pass at the band frequency (the part the band works on)
//  - High Shelf, High Cut: high pass at the band frequency
class SoloFilter
{
public:
    void reset()
    {
        for (auto& ch : state)
            for (auto& s : ch)
                s.reset();
    }

    void design (int type, double fs, double f, double q)
    {
        f = std::clamp (f, 10.0, fs * 0.49);
        q = std::clamp (q, 0.05, 40.0);

        switch (type)
        {
            case params::LowShelf:
            case params::LowCut:
                coefs[0] = makeLowPass (fs, f, 0.5412);
                coefs[1] = makeLowPass (fs, f, 1.3066);
                break;
            case params::HighShelf:
            case params::HighCut:
                coefs[0] = makeHighPass (fs, f, 0.5412);
                coefs[1] = makeHighPass (fs, f, 1.3066);
                break;
            case params::Bell:
            case params::Notch:
            default:
                // Two identical band passes are narrower than one: 1.553 brings the -3 dB width back to the band's Q.
                coefs[0] = coefs[1] = makeBandPass (fs, f, std::min (q * 1.553, 60.0));
                break;
        }
    }

    float process (int channel, float x) noexcept
    {
        return state[channel][1].process (coefs[1], state[channel][0].process (coefs[0], x));
    }

private:
    Coefs coefs[2];
    BiquadState state[2][2];
};
} // namespace dsp
