#pragma once

#include "../PluginProcessor.h"
#include "Theme.h"

// The processing chain as a row of cards. Click a card to show its controls, click its LED to
// switch the module on or off, drag a card left or right to change the processing order.
class ChainStrip : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ChainStrip (GoldRackProcessor&);

    std::function<void (int module)> onSelect;
    std::function<void()> onUserEdit;

    void setSelected (int module) { if (module != selected) { selected = module; repaint(); } }
    void refresh(); // timer: order from the parameter, meters

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> cardBounds (int slot) const;
    int slotAt (float x) const;
    void paintCard (juce::Graphics&, int module, juce::Rectangle<float> r, bool lifted);
    juce::String subtitle (int module, const dsp::ChainSettings&) const;
    void toggleModule (int module);

    GoldRackProcessor& processor;
    params::Order order = params::decodeOrder (0);
    int selected = params::Eq;

    // Drag state
    int dragModule = -1;
    float dragOffset = 0.0f, dragX = 0.0f;
    bool dragActive = false;
    juce::Point<float> downPos;
};
