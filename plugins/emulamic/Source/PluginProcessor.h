#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "DSP/MicEngine.h"
#include "PresetManager.h"

class EmulamicProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    EmulamicProcessor();
    ~EmulamicProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }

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

    emulamic::MicEngine& getEngine() { return engine; }
    double getCurrentSampleRate() const noexcept { return currentSampleRate.load(); }

private:
    void handleAsyncUpdate() override { setLatencySamples (reportedLatency.load()); }
    emulamic::Params readParams() const;

    std::vector<std::vector<float>> undoStack, redoStack;
    static constexpr size_t maxUndo = 100;

    emulamic::MicEngine engine;
    std::atomic<int> reportedLatency { 0 };
    std::atomic<double> currentSampleRate { 44100.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EmulamicProcessor)
};
