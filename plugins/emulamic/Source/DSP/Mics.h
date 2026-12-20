#pragma once

// The microphones the plug-in can emulate. Index 0 is the C-800G the whole model is built on (service-manual curves,
// tube stage, rated data). The others are voiced as differences from it, measured on unprocessed vocal clips
// (tools/derive_mic_curves.py, docs/MEASUREMENTS.md). They have generic names on purpose.

namespace emulamic::mics
{

enum Id { C800G = 0, Smooth, Round, Air, Dark, Punch, Broadcast, Count };

struct Info
{
    const char* name;        // text of the parameter and of the menu in the window
    bool tube;               // false: no tube stage, no self-noise (dynamic microphones)
    bool hasOmni;            // only the C-800G has both patterns here
    double proximityDb;      // largest low-frequency boost of a close source
    double proximityHz;      // corner of that boost
};

int clampId (int mic);
const Info& info (int mic);

/** Pattern that is really used: omni only exists on microphones that have it. */
int effectivePattern (int mic, int pattern);

/** Response difference to the C-800G cardioid response, in dB, interpolated on a third-octave table
    (linear in dB over log frequency, held flat above the last point). */
double deltaDb (int mic, double hz);

/** Proximity boost in dB for this microphone. `amount` is 0 to 1. */
double proximityDb (int mic, double amount, double hz);

} // namespace emulamic::mics
