#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "Theme.h"
#include "PresetBar.h"

// Slider with Alt/Option-click reset and Shift-drag fine adjustment.
class FineSlider : public juce::Slider
{
public:
    std::function<void()> onAltClick;

    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isAltDown() && onAltClick)
        {
            onAltClick();
            return;
        }
        setMouseDragSensitivity (e.mods.isShiftDown() ? 1500 : 220);
        juce::Slider::mouseDown (e);
    }

    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! e.mods.isAltDown())
            juce::Slider::mouseDrag (e);
    }
};

// Rotary knob with a name and a value label under it.
class Knob : public juce::Component
{
public:
    Knob (const juce::String& name, juce::Colour colour);

    void attach (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId);
    void detach() { attachment.reset(); }
    void resized() override;
    void setEnabledLook (bool enabled);
    void setCompact (bool c) { compact = c; resized(); } // knob on the left, labels on the right

    FineSlider slider;

private:
    void refreshValue();
    bool compact = false;
    juce::RangedAudioParameter* parameter = nullptr;

    juce::Label nameLabel, valueLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

// Controls of the selected band.
class BandPanel : public juce::Component
{
public:
    explicit BandPanel (AirEqAudioProcessor&);
    std::function<void()> beforeReset;

    void setBand (int band);
    int getBand() const noexcept { return currentBand; }
    void refreshState(); // enable/disable controls that do not apply to the current type

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    AirEqAudioProcessor& processor;
    int currentBand = -1;

    juce::Label title;
    IconButton resetButton { {}, IconButton::Icon::reset };
    juce::ToggleButton onButton { "On" }, dynButton { "Dynamic" }, scButton { "Sidechain" };
    juce::ComboBox typeBox, slopeBox, placeBox;
    Knob freq { "Freq", theme::accent }, gain { "Gain", theme::accent }, q { "Q", theme::accent };
    Knob thresh { "Thresh", theme::dynamic }, range { "Range", theme::dynamic },
         attack { "Attack", theme::dynamic }, release { "Release", theme::dynamic };

    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<ButtonAtt> scAtt, dynAtt;
    std::unique_ptr<ComboAtt> typeAtt, slopeAtt, placeAtt;
};

// Controls of the high-frequency saturator.
class AirPanel : public juce::Component
{
public:
    explicit AirPanel (AirEqAudioProcessor&);
    std::function<void()> beforeReset;
    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshState();

private:
    AirEqAudioProcessor& processor;
    juce::Label title;
    juce::ToggleButton onButton;
    IconButton resetButton { {}, IconButton::Icon::reset };
    juce::ComboBox characterBox, oversamplingBox;
    juce::Label oversamplingLabel;
    Knob freq { "Freq", theme::air }, drive { "Drive", theme::air }, tone { "Tone", theme::air }, mix { "Mix", theme::air };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> onAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> charAtt, osAtt;
};
