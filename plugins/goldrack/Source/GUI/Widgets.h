#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Theme.h"

// Slider with Alt/Option-click (or double-click) reset and Shift-drag fine adjustment.
class FineSlider : public juce::Slider
{
public:
    std::function<void()> onReset;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isAltDown() && onReset)
        {
            onReset();
            return;
        }
        setMouseDragSensitivity (e.mods.isShiftDown() ? 1200 : 200);
        juce::Slider::mouseDown (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! e.mods.isAltDown())
            juce::Slider::mouseDrag (e);
    }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        if (onReset) onReset();
    }
};

// Knob with its name and an LCD value read-out under it.
class GoldKnob : public juce::Component, private juce::AudioProcessorParameter::Listener, private juce::AsyncUpdater
{
public:
    GoldKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& name);
    ~GoldKnob() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }

    static constexpr int preferredWidth = 76, preferredHeight = 92;

    FineSlider slider;

private:
    void parameterValueChanged (int, float) override { triggerAsyncUpdate(); }
    void parameterGestureChanged (int, bool) override {}
    void handleAsyncUpdate() override { repaint(); }

    juce::RangedAudioParameter& parameter;
    juce::String name;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Rectangular button with an LED and a label. Toggle look (LED lit and gold edge when on).
class LedButton : public juce::Button
{
public:
    explicit LedButton (const juce::String& label) : juce::Button (label) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;
};

// LedButton bound to a bool parameter.
class ParamToggle : public LedButton
{
public:
    ParamToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);

private:
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// Row/grid of LedButtons that selects one value of a choice parameter.
class ChoiceGroup : public juce::Component
{
public:
    ChoiceGroup (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::StringArray& labels, int columns);

    void resized() override;
    int preferredHeight (int rowHeight = 26, int gap = 5) const;

private:
    void select (int index);
    void update (float value);

    juce::RangedAudioParameter& parameter;
    juce::OwnedArray<LedButton> buttons;
    int columns;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};
