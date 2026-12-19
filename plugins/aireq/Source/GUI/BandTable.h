#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "Theme.h"

// List of the 6 bands. Click selects a band, double-click turns it on/off.
class BandTable : public juce::Component
{
public:
    explicit BandTable (AirEqAudioProcessor&);

    std::function<void (int)> onSelect;
    void setSelected (int band) { selected = band; repaint(); }

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    int rowAt (juce::Point<int>) const;
    juce::Rectangle<int> rowBounds (int band) const;

    AirEqAudioProcessor& processor;
    int selected = 0;
    static constexpr int headerHeight = 34, rowHeight = 44;
};
