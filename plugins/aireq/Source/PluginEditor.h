#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "GUI/Theme.h"
#include "GUI/ResponseDisplay.h"
#include "GUI/BandTable.h"
#include "GUI/Panels.h"

class AirEqAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AirEqAudioProcessorEditor (AirEqAudioProcessor&);
    ~AirEqAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void selectBand (int band);

    AirEqAudioProcessor& processor;
    theme::LookAndFeel lookAndFeel;

    ResponseDisplay display;
    BandTable table;
    BandPanel bandPanel;
    AirPanel airPanel;
    Knob output { "Output", theme::text };

    int timerTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirEqAudioProcessorEditor)
};
