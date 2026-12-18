#pragma once

#include <juce_dsp/juce_dsp.h>
#include "Biquad.h"

namespace dsp
{
// High-frequency saturator: isolates the band above 'freq' with a 4th-order
// Linkwitz-Riley high pass, drives it through a waveshaper (optionally oversampled
// 2x, 4x or 8x) and adds only the generated harmonics back to the full-band signal.
class AirSaturator
{
public:
    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        channels = juce::jlimit (1, 2, numChannels);
        for (int s = 0; s < maxStages; ++s)
        {
            oversamplers[(size_t) s] = std::make_unique<juce::dsp::Oversampling<float>> (
                (size_t) channels, (size_t) (s + 1), juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
            oversamplers[(size_t) s]->initProcessing ((size_t) maxBlockSize);
        }
        baseFs = sampleRate;
        stages = requestedStages;
        osFs = baseFs * (double) (1 << stages);

        driveS.reset (osFs, 0.05);
        mixS.reset (osFs, 0.05);
        toneS.reset (osFs, 0.05);
        driveS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (driveDb));
        mixS.setCurrentAndTargetValue (on ? mix : 0.0f);
        toneS.setCurrentAndTargetValue (tone);
        reset();
        updateFilters();
    }

    void reset()
    {
        for (auto& o : oversamplers)
            if (o) o->reset();
        for (int c = 0; c < 2; ++c)
        {
            hp1[c].reset(); hp2[c].reset();
            dcX[c] = dcY[c] = lp[c] = 0.0f;
        }
    }

    // Latency of the oversampling currently in use (0 when it is off).
    float getLatencyInSamples() const
    {
        return stages > 0 && oversamplers[(size_t) (stages - 1)] ? oversamplers[(size_t) (stages - 1)]->getLatencyInSamples() : 0.0f;
    }

    // 0 = off, 1 = 2x, 2 = 4x, 3 = 8x. Takes effect at the start of the next block.
    void setOversamplingStages (int numStages) { requestedStages = juce::jlimit (0, maxStages, numStages); }

    void setParameters (bool isOn, float frequency, float drive, float toneAmount, float mixPercent, int characterIndex)
    {
        on = isOn;
        if (std::abs (frequency - freq) > 0.01f) { freq = frequency; updateFilters(); }
        driveDb = drive;
        tone = toneAmount;
        mix = mixPercent * 0.01f;
        character = characterIndex;
        driveS.setTargetValue (juce::Decibels::decibelsToGain (driveDb));
        mixS.setTargetValue (on ? mix : 0.0f);
        toneS.setTargetValue (tone);
    }

    void process (juce::dsp::AudioBlock<float>& block)
    {
        if (requestedStages != stages)
            switchStages (requestedStages);

        auto up = stages > 0 ? oversamplers[(size_t) (stages - 1)]->processSamplesUp (block) : block;
        const int n = (int) up.getNumSamples();
        const int nc = std::min ((int) up.getNumChannels(), channels);

        const bool idle = ! on && ! mixS.isSmoothing() && mixS.getCurrentValue() <= 0.0f;
        if (! idle)
        {
            for (int i = 0; i < n; ++i)
            {
                const float g = driveS.getNextValue();
                const float m = mixS.getNextValue();
                const float t = toneS.getNextValue();

                for (int c = 0; c < nc; ++c)
                {
                    float* d = up.getChannelPointer ((size_t) c);
                    const float x = d[i];
                    const float hf = hp2[c].process (hpCoefs, hp1[c].process (hpCoefs, x));
                    float harm = shape (g * hf) / g - hf;

                    // DC blocker (the asymmetric "Tube" curve creates DC)
                    const float dc = harm - dcX[c] + dcR * dcY[c];
                    dcX[c] = harm; dcY[c] = dc; harm = dc;

                    // Tone: -1 = darker harmonics, +1 = brighter harmonics
                    lp[c] += lpCoef * (harm - lp[c]);
                    harm += t * (harm - lp[c]);

                    d[i] = x + m * harm;
                }
            }
        }

        if (stages > 0)
            oversamplers[(size_t) (stages - 1)]->processSamplesDown (block);
    }

private:
    static constexpr int maxStages = 3;

    // Called on the audio thread at a block boundary: new sample rate for the inner filters.
    void switchStages (int newStages)
    {
        stages = newStages;
        osFs = baseFs * (double) (1 << stages);
        driveS.reset (osFs, 0.05);
        mixS.reset (osFs, 0.05);
        toneS.reset (osFs, 0.05);
        driveS.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (driveDb));
        mixS.setCurrentAndTargetValue (on ? mix : 0.0f);
        toneS.setCurrentAndTargetValue (tone);
        reset();
        updateFilters();
    }

    float shape (float x) const noexcept
    {
        switch (character)
        {
            case params::Tube: return std::tanh (x + 0.35f) - tubeBias;
            case params::Soft: return 0.63661977f * std::atan (1.5707963f * x);
            default:           return std::tanh (x);
        }
    }

    void updateFilters()
    {
        const double f = juce::jlimit (200.0, osFs * 0.45, (double) freq);
        hpCoefs = makeHighPass (osFs, f, 0.70710678);
        lpCoef = (float) (1.0 - std::exp (-2.0 * pi * std::min (f * 1.5, osFs * 0.4) / osFs));
        dcR = (float) std::exp (-2.0 * pi * 10.0 / osFs);
    }

    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, (size_t) maxStages> oversamplers;
    int channels = 2;
    int stages = 1, requestedStages = 1;
    double baseFs = 44100.0, osFs = 88200.0;

    bool on = false;
    float freq = 8000.0f, driveDb = 6.0f, tone = 0.0f, mix = 0.5f;
    int character = params::Tape;
    const float tubeBias = std::tanh (0.35f);

    juce::SmoothedValue<float> driveS { 1.0f }, mixS, toneS;
    Coefs hpCoefs;
    BiquadState hp1[2], hp2[2];
    float lpCoef = 0.1f, dcR = 0.999f;
    float dcX[2] {}, dcY[2] {}, lp[2] {};
};
} // namespace dsp
