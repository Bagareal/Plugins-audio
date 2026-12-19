#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "Theme.h"

// Floating details of one band, shown next to its node on the graph: on/off, frequency,
// gain (or slope for cut filters), Q, filter type, close. Values can be typed in.
class BandPopup : public juce::Component
{
public:
    static constexpr int popupWidth = 264, popupHeight = 108;

    explicit BandPopup (AirEqAudioProcessor&);
    ~BandPopup() override;

    std::function<void()> onUserEdit; // before a change: records an undo point
    std::function<void()> onClose;

    void setBand (int band);
    int getBand() const noexcept { return band; }
    void refresh();                   // copies the parameter values into the fields

    void paint (juce::Graphics&) override;
    void visibilityChanged() override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override {} // clicks stay inside the popup

private:
    class TypeStrip;
    class IconToggle;

    void setReal (const char* name, float realValue);
    void commitFrequency();
    void commitGain();
    void commitQ();
    void styleField (juce::Label&);

    AirEqAudioProcessor& processor;
    int band = 0;

    std::unique_ptr<IconToggle> powerButton, soloButton, closeButton;
    juce::Label freqField, gainField, qField;
    juce::ComboBox slopeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> slopeAttachment;
    std::unique_ptr<TypeStrip> typeStrip;
};
