#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"
#include "DSP/EqBand.h"
#include "DSP/AirSaturator.h"
#include "DSP/SoloFilter.h"
#include "PresetManager.h"

class AirEqAudioProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    AirEqAudioProcessor();
    ~AirEqAudioProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Reads the current settings of one band from the parameters.
    dsp::BandSettings readBandSettings (int band) const;

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { apvts };

    // Undo/redo of edits made in the plugin window (snapshots of all parameter values).
    void pushUndoSnapshot (std::vector<float> before);
    bool undo();
    bool redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }

    // Band listened to alone (headphones button of the band popup), -1 = none. Not saved with the project.
    std::atomic<int> soloBand { -1 };

    // GUI helpers
    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(); }
    float getDynamicOffsetDb (int band) const noexcept { return bands[(size_t) band].getDynamicOffsetDb(); }

    // Post-processing mono signal for the spectrum analyzer (written by the audio thread).
    static constexpr int analyzerFifoSize = 32768;
    int pullAnalyzerSamples (float* dest, int maxSamples);

private:
    bool renderSolo (float* const* ch, int numChannels, int numSamples); // fills soloScratch from the Mid/Side input
    void handleAsyncUpdate() override { setLatencySamples (reportedLatency.load()); }

    struct BandParamPointers
    {
        std::atomic<float>* on {}; std::atomic<float>* type {}; std::atomic<float>* freq {};
        std::atomic<float>* gain {}; std::atomic<float>* q {}; std::atomic<float>* slope {};
        std::atomic<float>* place {}; std::atomic<float>* dyn {}; std::atomic<float>* thresh {};
        std::atomic<float>* range {}; std::atomic<float>* attack {}; std::atomic<float>* release {};
        std::atomic<float>* act {}; std::atomic<float>* sc {};
    };

    std::vector<std::vector<float>> undoStack, redoStack;
    static constexpr size_t maxUndo = 100;

    std::array<BandParamPointers, params::numBands> bandParams;
    std::array<dsp::EqBand, params::numBands> bands;
    dsp::AirSaturator air;
    std::atomic<int> reportedLatency { 0 }; // changes when the oversampling setting changes
    juce::SmoothedValue<float> outputGain { 1.0f };
    dsp::SoloFilter soloFilter;
    juce::SmoothedValue<float> soloMix { 0.0f };
    int soloActiveBand = -1;                   // audio thread only
    juce::AudioBuffer<float> soloScratch;      // the soloed signal (L/R)
    juce::AudioBuffer<float> sidechainScratch; // copy of the sidechain input (the detector may run on Mid/Side)

    std::atomic<double> currentSampleRate { 44100.0 };

    juce::AbstractFifo analyzerFifo { analyzerFifoSize };
    std::vector<float> analyzerBuffer = std::vector<float> ((size_t) analyzerFifoSize, 0.0f);
    std::vector<float> monoScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirEqAudioProcessor)
};
