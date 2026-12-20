#include "Reference.h"
#include <algorithm>
#include <cmath>

namespace emulamic::ref
{

namespace
{
    struct Pt { double hz, db; };

    // On-axis response, cardioid pattern. Read from the service manual's frequency response plot, then raised
    // above 8 kHz after comparing raw recordings of a vintage C-800G with a U67 and a C12 (docs/MEASUREMENTS.md):
    // +0.7 dB at 8 kHz, +1.0 dB from 9 to 13 kHz, +1.2 to +1.5 dB above 14 kHz.
    const Pt cardioidTable[] = {
        {    20,  1.7 }, {    30,  1.4 }, {    40,  1.0 }, {    50,  0.7 }, {    70,  0.3 },
        {   100,  0.2 }, {   200,  0.2 }, {   500,  0.4 }, {  1000,  0.7 }, {  2000,  0.8 },
        {  3000,  1.5 }, {  4000,  1.3 }, {  5000,  0.8 }, {  6000,  0.5 }, {  7000,  1.2 },
        {  8000,  2.9 }, {  9000,  4.2 }, { 10000,  5.0 }, { 11000,  5.2 }, { 12000,  5.0 },
        { 13000,  4.0 }, { 14000,  3.0 }, { 15000,  1.5 }, { 16000, -0.7 }, { 17000, -2.5 },
        { 18000, -2.7 }, { 20000, -1.8 }
    };

    // Omni pattern. Above 3 kHz several curves overlap in the original plot, so the top end of
    // this one is the least certain part of the table.
    const Pt omniTable[] = {
        {    20,  3.3 }, {    30,  2.7 }, {    50,  2.3 }, {    70,  2.1 }, {   100,  1.8 },
        {   150,  1.5 }, {   200,  1.2 }, {   300,  0.9 }, {   500,  0.5 }, {   700,  0.3 },
        {  1000,  0.1 }, {  1500,  0.4 }, {  2000,  0.8 }, {  3000,  1.3 }, {  4000,  1.2 },
        {  5000,  0.8 }, {  6000,  1.0 }, {  7000,  1.8 }, {  8000,  2.2 }, {  9000,  2.2 },
        { 10000,  1.5 }, { 12000,  0.0 }, { 14000, -1.5 }, { 16000, -3.0 }, { 18000, -4.0 },
        { 20000, -4.7 }
    };

    const Pt* table (int pattern) { return pattern == Omni ? omniTable : cardioidTable; }

    int count (int pattern)
    {
        return pattern == Omni ? (int) (sizeof (omniTable) / sizeof (Pt))
                               : (int) (sizeof (cardioidTable) / sizeof (Pt));
    }

    double rawDb (int pattern, double hz)
    {
        const Pt* t = table (pattern);
        const int n = count (pattern);

        if (hz <= t[0].hz)
            return t[0].db;

        if (hz >= t[n - 1].hz)
            return t[n - 1].db - 24.0 * std::log2 (hz / t[n - 1].hz);   // roll-off above the measured range

        int i = 0;
        while (i < n - 2 && hz > t[i + 1].hz)
            ++i;

        const double a = (std::log2 (hz) - std::log2 (t[i].hz)) / (std::log2 (t[i + 1].hz) - std::log2 (t[i].hz));
        return t[i].db + (t[i + 1].db - t[i].db) * a;   // linear in dB over log-frequency
    }
}

double relativeSensitivity (int pattern)
{
    return std::pow (10.0, (sensitivityDb[pattern == Omni ? 1 : 0] - sensitivityDb[0]) / 20.0);
}

double axisResponseDb (int pattern, double hz)
{
    return rawDb (pattern, std::max (hz, 1.0)) - rawDb (pattern, 1000.0);
}

int tableSize (int pattern) { return count (pattern); }

void tablePoint (int pattern, int index, double& hz, double& dbRelative1k)
{
    hz = table (pattern)[index].hz;
    dbRelative1k = table (pattern)[index].db - rawDb (pattern, 1000.0);
}

double proximityDb (double amount, double hz)
{
    // Up to +9 dB at the bottom, with a first-order roll-off around 160 Hz.
    const double fc = 160.0;
    return 9.0 * amount / std::sqrt (1.0 + (hz / fc) * (hz / fc));
}

double aWeighting (double hz)
{
    auto ra = [] (double f)
    {
        const double f2 = f * f;
        const double c1 = 20.6 * 20.6, c2 = 107.7 * 107.7, c3 = 737.9 * 737.9, c4 = 12194.0 * 12194.0;
        return c4 * f2 * f2 / ((f2 + c1) * std::sqrt ((f2 + c2) * (f2 + c3)) * (f2 + c4));
    };
    return ra (std::max (hz, 1.0)) / ra (1000.0);
}

} // namespace emulamic::ref
