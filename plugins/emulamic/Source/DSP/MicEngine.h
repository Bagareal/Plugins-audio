#pragma once

#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <array>
#include <memory>
#include <vector>
#include "Reference.h"
#include "Mics.h"
#include "TubeModel.h"
#include "VoicingDesign.h"

namespace emulamic
{

struct Params
{
    float inputDb = 0.0f;
    float outputDb = 0.0f;
    int   mic = mics::C800G;         // which microphone is emulated (Mics.h)
    int   pattern = ref::Cardioid;   // 0 cardioid, 1 omni (only the C-800G has it, see mics::effectivePattern)
    float voicing = 1.0f;            // 0..1, how much of the capsule response is applied
    float proximity = 0.0f;          // 0..1, cardioid only
    float emission = 1.0f;           // tube emission, 0.6..1.4
    bool  noise = false;             // adds the rated self-noise
    float mix = 1.0f;                // 0..1
    bool  invert = false;            // polarity
    int   mode = 0;                  // 0 low latency (minimum phase), 1 linear phase
    int   oversampling = 1;          // 0..3 => 1x, 2x, 4x, 8x
};

/** The whole signal path: capsule voicing, tube stage, self-noise, level and mix.

    Everything the audio thread needs is pre-allocated. Parameter changes that need heavy work
    (a new voicing filter, a new tube table) are done by a background thread and swapped in
    without clicks. */
class MicEngine : private juce::Thread
{
public:
    MicEngine();
    ~MicEngine() override;

    /** Call from a non-realtime thread. */
    void prepare (double sampleRate, int maxBlockSize, int numChannels);

    /** Safe to call from the audio thread. */
    void setParams (const Params& p) noexcept;

    /** In place, 1 or 2 channels. */
    void process (juce::AudioBuffer<float>& buffer) noexcept;

    int getLatencySamples() const noexcept { return latency.load(); }

    // Peaks since the last call (the first two as linear sample values, the drive relative to the
    // rated 1% distortion point).
    float takeInputPeak() noexcept  { return inPeak.exchange (0.0f); }
    float takeDrivePeak() noexcept  { return drivePeak.exchange (0.0f); }
    float takeOutputPeak() noexcept { return outPeak.exchange (0.0f); }

    /** Waits until the background work for the current parameters has been applied. Only for
        tests and offline use, from the thread that also calls process(). */
    bool settle (int timeoutMs = 4000);

    double getSampleRate() const noexcept { return sr; }

private:
    void run() override;
    void serviceDesign();
    void updateLatency (bool resetState);
    int effectiveOversampling() const noexcept;   // the tube stage (and its oversampling) is off for dynamic microphones
    void processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int nc) noexcept;

    double sr = 48000.0;
    int maxBlock = 512;
    int nch = 2;
    Params cur;

    juce::dsp::Convolution convolution;
    juce::AudioBuffer<float> work;
    std::vector<float> rampIn, rampOut, rampMix;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Linear> smIn, smOut, smMix;

    // [filter type: 0 polyphase IIR, 1 equiripple FIR][factor 2x, 4x, 8x]
    std::array<std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 3>, 2> oversamplers;
    int lastOs = -1, lastType = -1;

    std::array<std::vector<float>, 2> dry;
    size_t dryMask = 0, dryPos = 0;

    std::array<float, 2> dcX {}, dcY {};
    float dcR = 0.999f;
    std::array<uint32_t, 2> noiseState { 0x1234567u, 0x7654321u };
    std::array<float, 2> noiseSigma {};

    // tube tables, double buffered
    std::array<TubeModel, 2> models;
    std::atomic<int> activeModel { 0 };
    std::atomic<uint32_t> processCount { 0 };
    uint32_t flipCount = 0;

    // design requests (written by the audio thread, read by the worker)
    std::atomic<int> reqPattern { 0 }, reqMode { 0 }, reqMic { 0 };
    std::atomic<float> reqVoicing { 1.0f }, reqProx { 0.0f }, reqEmission { 1.0f };
    std::atomic<uint32_t> reqVersion { 1 };
    std::atomic<uint32_t> doneVersion { 0 };
    std::atomic<int> irLoadedTaps { 0 };
    int builtPattern = -1, builtMode = -1, builtMic = -1;
    float builtVoicing = -1.0f, builtProx = -1.0f, builtEmission = -1.0f;
    int sentPattern = -1, sentMode = -1, sentMic = -1;
    float sentVoicing = -1.0f, sentProx = -1.0f, sentEmission = -1.0f;

    std::atomic<int> latency { 0 };
    std::atomic<float> inPeak { 0.0f }, drivePeak { 0.0f }, outPeak { 0.0f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MicEngine)
};

} // namespace emulamic
