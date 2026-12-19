#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "GUI/Theme.h"
#include "GUI/ResponseDisplay.h"
#include "GUI/BandTable.h"
#include "GUI/Panels.h"
#include "GUI/PresetBar.h"
#include "GUI/Dialog.h"
#include "GUI/UpdateButton.h"

class AirEqAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AirEqAudioProcessorEditor (AirEqAudioProcessor&);
    ~AirEqAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override; // from all children: marks a user edit

private:
    void timerCallback() override;
    void selectBand (int band);
    void markUserEdit() { userTouched = true; }
    void afterUndoRedo();

    AirEqAudioProcessor& processor;
    theme::LookAndFeel lookAndFeel;

    ResponseDisplay display;
    BandTable table;
    BandPanel bandPanel;
    AirPanel airPanel;
    PresetBar presetBar;
    UpdateButton updateButton;
    Dialog dialog; // last member: drawn on top of everything
    Knob output { "Output", theme::text };
    juce::TooltipWindow tooltips { this, 600 };

    // Undo: parameter changes made from this window become undo steps once the mouse is released.
    std::vector<float> lastStable;
    bool userTouched = false;
    int timerTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AirEqAudioProcessorEditor)
};
