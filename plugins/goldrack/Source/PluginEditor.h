#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "GUI/Theme.h"
#include "GUI/Widgets.h"
#include "GUI/Display.h"
#include "GUI/VuMeter.h"
#include "GUI/ChainStrip.h"
#include "GUI/ModulePanel.h"
#include "GUI/PresetBar.h"
#include "GUI/Dialog.h"
#include "GUI/UpdateButton.h"

class GoldRackEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int baseWidth = 1060, baseHeight = 640;

    explicit GoldRackEditor (GoldRackProcessor&);
    ~GoldRackEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override; // from all children: marks a user edit

private:
    // Everything is laid out at the base size inside this component, which is then scaled.
    struct Root : public juce::Component
    {
        Root();
        void paint (juce::Graphics&) override;
        juce::Image metal;
    };

    void timerCallback() override;
    void selectModule (int module);
    void markUserEdit() { userTouched = true; }
    void afterUndoRedo();

    GoldRackProcessor& processor;
    theme::LookAndFeel lookAndFeel;

    Root root;
    PresetBar presetBar;
    ParamToggle hqButton;
    UpdateButton updateButton;
    Display display;
    VuMeter vuIn { VuMeter::Mode::level }, vuGr { VuMeter::Mode::gainReduction };
    ChainStrip chain;
    GoldKnob inKnob, outKnob;
    ModulePanel panel;
    Dialog dialog; // direct child of the editor, drawn on top of everything
    juce::TooltipWindow tooltips { this, 700 };

    std::vector<float> lastStable;
    bool userTouched = false;
    int timerTicks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GoldRackEditor)
};
