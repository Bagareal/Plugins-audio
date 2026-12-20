#pragma once

// Reference data for the microphone this plug-in is modelled on, taken from the published
// specifications and the service manual (see docs/MODEL.md for the sources and caveats).

namespace emulamic::ref
{

enum Pattern { Cardioid = 0, Omni = 1 };

/** SPL (dB, RMS) represented by a sine wave at 0 dBFS. It is the rated maximum SPL of the
    cardioid pattern at 1% distortion, so a 0 dBFS sine sits exactly on the rated limit. */
inline constexpr double fullScaleSplDb = 131.0;

/** Rated sensitivity at 1 kHz in dB re 1 V/Pa. */
inline constexpr double sensitivityDb[2] = { -32.0, -35.0 };

/** Rated equivalent self-noise in dB SPL, A-weighted. */
inline constexpr double selfNoiseSplDb[2] = { 18.0, 21.0 };

/** Rated maximum SPL at 1% distortion, 1 kHz. */
inline constexpr double maxSplDb[2] = { 131.0, 134.0 };

/** Sensitivity of the pattern relative to the cardioid pattern, as a linear gain. */
double relativeSensitivity (int pattern);

/** On-axis (0 degrees) frequency response, in dB, relative to the response at 1 kHz.
    Digitised by eye from the service manual curves (about +-1 dB). Held flat below 20 Hz and
    rolled off above 20 kHz. */
double axisResponseDb (int pattern, double hz);

/** Number of points in the digitised table, and access to them (for the tests and the GUI). */
int tableSize (int pattern);
void tablePoint (int pattern, int index, double& hz, double& dbRelative1k);

/** Proximity effect model, in dB: the low-frequency boost of a pressure-gradient capsule as the
    source gets closer. `amount` is 0 to 1. This is a generic model, not a measurement. */
double proximityDb (double amount, double hz);

/** A-weighting magnitude (linear), normalised to 1 at 1 kHz. */
double aWeighting (double hz);

} // namespace emulamic::ref
