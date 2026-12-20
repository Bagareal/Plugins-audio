#include "Mics.h"
#include "Reference.h"
#include <algorithm>
#include <cmath>

namespace emulamic::mics
{

namespace
{
#include "MicCurves.inc"

    static_assert (sizeof (curveDb) / sizeof (curveDb[0]) == Count, "one curve per microphone");

    // Large-diaphragm microphones share the generic model of the C-800G; the dynamic ones have a stronger
    // and slightly higher proximity boost. Both are assumptions, not measurements (docs/MODEL.md).
    const Info table[Count] = {
        { "C-800 G Tube",     true,  true,  9.0,  160.0 },
        { "Smooth Tube",      true,  false, 9.0,  160.0 },
        { "Round Tube",       true,  false, 9.0,  160.0 },
        { "Air Tube",         true,  false, 9.0,  160.0 },
        { "Dark Tube",        true,  false, 9.0,  160.0 },
        { "Punch Dynamic",    false, false, 12.0, 200.0 },
        { "Broadcast Dynamic", false, false, 12.0, 200.0 },
    };
}

int clampId (int mic) { return std::clamp (mic, 0, (int) Count - 1); }

const Info& info (int mic) { return table[clampId (mic)]; }

int effectivePattern (int mic, int pattern)
{
    return info (mic).hasOmni && pattern == ref::Omni ? ref::Omni : ref::Cardioid;
}

double deltaDb (int mic, double hz)
{
    const double* db = curveDb[clampId (mic)];

    if (hz <= curveHz[0])
        return db[0];
    if (hz >= curveHz[curveCount - 1])
        return db[curveCount - 1];

    int i = 0;
    while (i < curveCount - 2 && hz > curveHz[i + 1])
        ++i;

    const double a = (std::log2 (hz) - std::log2 (curveHz[i])) / (std::log2 (curveHz[i + 1]) - std::log2 (curveHz[i]));
    return db[i] + (db[i + 1] - db[i]) * a;
}

double proximityDb (int mic, double amount, double hz)
{
    const auto& m = info (mic);
    return m.proximityDb * amount / std::sqrt (1.0 + (hz / m.proximityHz) * (hz / m.proximityHz));
}

} // namespace emulamic::mics
