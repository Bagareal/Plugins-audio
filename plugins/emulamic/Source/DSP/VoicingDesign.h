#pragma once

#include <vector>

namespace emulamic
{

/** Target magnitude of the capsule voicing in dB: the microphone's on-axis response (scaled by
    `voicing`, 0 to 1) plus the proximity boost (cardioid only, scaled by `proximity`, 0 to 1). */
double voicingTargetDb (int pattern, double voicing, double proximity, double hz);

/** Number of taps used at a given sample rate. */
int voicingTaps (double sampleRate);

/** Designs an FIR for the voicing. `linearPhase` gives a symmetric filter with a delay of
    taps / 2 samples; otherwise a minimum-phase filter with no added delay. */
std::vector<float> designVoicingIr (int pattern, double voicing, double proximity,
                                    double sampleRate, bool linearPhase);

} // namespace emulamic
