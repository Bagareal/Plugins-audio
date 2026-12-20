#include "TubeModel.h"
#include <algorithm>
#include <vector>

namespace emulamic
{

namespace
{
    constexpr double pi = 3.14159265358979323846;

    // Schematic values
    constexpr double vSupply = 230.0;   // volts, after the power supply
    constexpr double rPlate  = 100.0e3;
    constexpr double rCath   = 1.0e3;
    // Assumed, not on the schematic: amplification factor of the triode-connected 6AU6A.
    constexpr double mu      = 30.0;
    // Nominal operating point to calibrate the perveance against (service manual voltages).
    constexpr double iaNominal = 1.4e-3;
    constexpr double vgkNominal = -1.4;

    // Grid current clamps the positive swing: the capsule cannot drive the grid above ~0 V.
    double gridLimit (double vgk)
    {
        constexpr double knee = -0.5, soft = 0.7;
        return vgk <= knee ? vgk : knee + soft * std::tanh ((vgk - knee) / soft);
    }

    double childCurrent (double K, double w)
    {
        return w <= 0.0 ? 0.0 : K * w * std::sqrt (w);
    }

    // Plate current with the load line, for a given (already limited) grid-cathode voltage.
    double solveCurrent (double K, double vgk, double va0, double ia0, double guess)
    {
        double ia = guess;
        for (int it = 0; it < 40; ++it)
        {
            const double w = vgk + (va0 - rPlate * (ia - ia0)) / mu;
            const double f = ia - childCurrent (K, w);
            const double df = 1.0 + (w > 0.0 ? 1.5 * K * std::sqrt (w) * (rPlate / mu) : 0.0);
            const double next = std::max (0.0, ia - f / df);
            if (std::abs (next - ia) < 1.0e-13)
                return next;
            ia = next;
        }
        return ia;
    }
}

void TubeModel::build (double emission)
{
    const double wNominal = vgkNominal + (vSupply - (rPlate + rCath) * iaNominal) / mu;
    const double K = (iaNominal / (wNominal * std::sqrt (wNominal))) * emission;

    // DC operating point with self-bias
    double ia = iaNominal;
    for (int it = 0; it < 60; ++it)
    {
        const double w = -rCath * ia + (vSupply - (rPlate + rCath) * ia) / mu;
        const double f = ia - childCurrent (K, w);
        const double df = 1.0 + (w > 0.0 ? 1.5 * K * std::sqrt (w) * ((rPlate + rCath + mu * rCath) / mu) : 0.0);
        ia = std::max (0.0, ia - f / df);
    }
    ia0 = ia;
    vk0 = rCath * ia0;
    va0 = vSupply - (rPlate + rCath) * ia0;

    auto current = [&] (double u, double guess)
    {
        return solveCurrent (K, gridLimit (-vk0 + u), va0, ia0, guess);
    };

    const double du = 1.0e-3;
    gm = (current (du, ia0) - current (-du, ia0)) / (2.0 * du);

    // table, with guard points
    const double step = 2.0 * (double) range / (double) size;
    double guess = ia0;
    std::vector<double> y ((size_t) size + 4);
    // fill from the centre outwards so each solve starts close to the answer
    const int mid = size / 2;
    guess = ia0;
    for (int i = mid; i <= size + 2; ++i)
    {
        const double u = ((double) i - (double) mid) * step;
        guess = current (u, guess);
        y[(size_t) i + 1] = (guess - ia0) / gm;
    }
    guess = ia0;
    for (int i = mid - 1; i >= -1; --i)
    {
        const double u = ((double) i - (double) mid) * step;
        guess = current (u, guess);
        y[(size_t) i + 1] = (guess - ia0) / gm;
    }
    y[(size_t) mid + 1] = 0.0;
    for (size_t i = 0; i < y.size(); ++i)
        table[i] = (float) y[i];

    // Calibrate the drive so that a full-scale cardioid sine gives 1% THD
    double lo = 1.0e-3, hi = 3.0;
    for (int it = 0; it < 50; ++it)
    {
        const double m = 0.5 * (lo + hi);
        if (thd (m) < 0.01) lo = m; else hi = m;
    }
    driveVolts = 0.5 * (lo + hi);
}

double TubeModel::thd (double amplitudeVolts) const
{
    constexpr int N = 1024, maxH = 40;

    static const std::vector<double> cosTable = []
    {
        std::vector<double> t ((size_t) N);
        for (int n = 0; n < N; ++n) t[(size_t) n] = std::cos (2.0 * pi * n / N);
        return t;
    }();
    static const std::vector<double> sinTable = []
    {
        std::vector<double> t ((size_t) N);
        for (int n = 0; n < N; ++n) t[(size_t) n] = std::sin (2.0 * pi * n / N);
        return t;
    }();

    std::vector<double> y ((size_t) N);
    for (int n = 0; n < N; ++n)
        y[(size_t) n] = (double) shape ((float) (amplitudeVolts * sinTable[(size_t) n]));

    auto bin = [&] (int h)
    {
        double re = 0.0, im = 0.0;
        for (int n = 0; n < N; ++n)
        {
            const size_t k = (size_t) ((h * n) % N);
            re += y[(size_t) n] * cosTable[k];
            im -= y[(size_t) n] * sinTable[k];
        }
        return std::sqrt (re * re + im * im);
    };

    const double fundamental = bin (1);
    if (fundamental <= 0.0)
        return 0.0;

    double sum = 0.0;
    for (int h = 2; h <= maxH; ++h)
    {
        const double b = bin (h);
        sum += b * b;
    }
    return std::sqrt (sum) / fundamental;
}

} // namespace emulamic
