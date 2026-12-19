#pragma once

#include "../PluginProcessor.h"
#include "Widgets.h"
#include "PresetBar.h"

// Controls of the selected module. Every module uses the same layout: on the left the
// selector (colour / mode), the switches and one extra knob; on the right the main knobs.
class ModulePanel : public juce::Component
{
public:
    explicit ModulePanel (GoldRackProcessor&);

    void setModule (int module);
    int getModule() const noexcept { return current; }
    void refreshState(); // enables/disables controls that do not apply right now

    std::function<void()> beforeReset;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Page : public juce::Component
    {
        juce::String caption;
        std::unique_ptr<ChoiceGroup> choice;
        juce::OwnedArray<juce::Button> toggles;
        std::unique_ptr<GoldKnob> extra;
        juce::OwnedArray<GoldKnob> knobs;
        juce::Array<GoldKnob*> advanced;   // shown only with "Advanced" on (compressor)
        LedButton* advancedButton = nullptr;
        void resized() override;
        void paint (juce::Graphics&) override;
    };

    void buildPages();
    Page& page (int m) { return *pages[(size_t) m]; }

    GoldRackProcessor& processor;
    std::array<std::unique_ptr<Page>, params::numModules> pages;
    IconButton resetButton { {}, IconButton::Icon::reset };
    int current = params::Eq;
};
