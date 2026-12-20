#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "GUI/Theme.h"
#include "GUI/PresetBar.h"
#include "Dialog.h"
#include "UpdateButton.h"

class EmulamicEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int baseWidth = 1000, baseHeight = 640;

    explicit EmulamicEditor (EmulamicProcessor&);
    ~EmulamicEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override; // from all children: marks a user edit

private:
    class Content;

    void timerCallback() override;
    void markUserEdit() { userTouched = true; }
    void afterUndoRedo();

    EmulamicProcessor& processor;
    theme::LookAndFeel lookAndFeel;
    std::unique_ptr<Content> content;
    Dialog dialog;
    juce::TooltipWindow tooltips { this, 700 };

    std::vector<float> lastStable;
    bool userTouched = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EmulamicEditor)
};
