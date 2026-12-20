#pragma once

#include <array>
#include <cmath>

namespace emulamic
{

/** Static model of the microphone's single tube stage.

    From the service manual schematic: one 6AU6A, 100 k plate load, 1 k self-bias cathode
    resistor (bypassed by 330 uF), grid at 0 V through 500 M, about 1.4 mA, 1.4 V at the cathode
    and 90 V at the plate. The tube is treated as a triode (plate and screen together) following
    Child's law, Ia = K * (Vgk + Va / mu)^1.5, and the plate load line is solved exactly.

    The table holds the stage's output as a function of the grid voltage, scaled so the small
    signal gain is 1. `driveVolts` is the grid amplitude, for a cardioid-pattern signal of full
    scale (0 dBFS), that gives 1% total harmonic distortion at 1 kHz: the microphone's rated
    maximum SPL. */
struct TubeModel
{
    static constexpr int size = 2048;
    static constexpr float range = 6.0f;   // table covers -range..+range volts at the grid

    // supply and operating point
    double ia0 = 0.0, vk0 = 0.0, va0 = 0.0, gm = 0.0;
    double driveVolts = 0.5;

    // Table with one guard point before and two after, for the cubic interpolation.
    std::array<float, size + 4> table {};

    /** Builds the model. `emission` scales the tube's perveance: 1.0 is the nominal tube,
        below 1 a weak one, above 1 a hot one. */
    void build (double emission);

    /** Total harmonic distortion of a sine of `amplitudeVolts` at the grid (0..1). */
    double thd (double amplitudeVolts) const;

    /** Output for a grid voltage. Cubic (Catmull-Rom) interpolation keeps small signals free of
        the kinks that a linear table would add. */
    inline float shape (float u) const noexcept
    {
        float t = (u + range) * ((float) size / (2.0f * range));
        t = t < 0.0f ? 0.0f : (t > (float) size - 0.001f ? (float) size - 0.001f : t);
        const int i = (int) t;
        const float f = t - (float) i;
        const float* p = table.data() + i;   // p[0] is the guard point, p[1] the table value at i
        const float p0 = p[0], p1 = p[1], p2 = p[2], p3 = p[3];
        return p1 + 0.5f * f * (p2 - p0 + f * (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3 + f * (3.0f * (p1 - p2) + p3 - p0)));
    }
};

} // namespace emulamic
