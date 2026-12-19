#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Parameters.h"
#include "DSP/Chain.h"
#include "PresetManager.h"

class GoldRackProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    GoldRackProcessor();
    ~GoldRackProcessor() override { cancelPendingUpdate(); }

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

    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets { apvts };

    // Undo/redo of edits made in the plugin window (snapshots of all parameter values).
    void pushUndoSnapshot (std::vector<float> before);
    bool undo();
    bool redo();
    bool canUndo() const { return ! undoStack.empty(); }
    bool canRedo() const { return ! redoStack.empty(); }

    // Current settings read from the parameters (also used by the GUI for the curves).
    dsp::ChainSettings readSettings() const;

    // Meters for the GUI
    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(); }
    float getInputLevel() const noexcept { return inputLevel.load(); }   // peak of the last block, linear
    float getOutputLevel() const noexcept { return outputLevel.load(); }
    float getInputRms() const noexcept { return inputRms.load(); }        // RMS of the last block, linear
    float getGainReduction (int module) const noexcept;                   // dB, positive

    // Post-processing mono signal for the spectrum analyzer (written by the audio thread).
    static constexpr int analyzerFifoSize = 32768;
    int pullAnalyzerSamples (float* dest, int maxSamples);

private:
    void handleAsyncUpdate() override { setLatencySamples (reportedLatency.load()); }
    void prepareEngine();
    static void applyGain (juce::SmoothedValue<float>& gain, float* const* ch, int numChannels, int numSamples);

    std::vector<std::vector<float>> undoStack, redoStack;
    static constexpr size_t maxUndo = 100;

    std::atomic<float>* p (const char* id) const { return apvts.getRawParameterValue (id); }

    // Two copies of the chain: one at the host rate (Eco), one at twice the rate (HQ).
    // Only the active one runs; switching resets the other.
    dsp::Chain chains[2];
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler, scOversampler;
    std::atomic<int> activeHq { -1 };
    int maxBlock = 512;

    std::atomic<int> reportedLatency { 0 };
    juce::SmoothedValue<float> inputGain { 1.0f }, outputGain { 1.0f };
    juce::AudioBuffer<float> sidechainScratch;

    std::atomic<double> currentSampleRate { 44100.0 };
    std::atomic<float> inputLevel { 0.0f }, outputLevel { 0.0f }, inputRms { 0.0f };

    juce::AbstractFifo analyzerFifo { analyzerFifoSize };
    std::vector<float> analyzerBuffer = std::vector<float> ((size_t) analyzerFifoSize, 0.0f);
    std::vector<float> monoScratch;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoldRackProcessor)
};
