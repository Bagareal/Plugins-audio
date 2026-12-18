#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "Theme.h"

// Small flat button with an optional icon and text.
class IconButton : public juce::Button
{
public:
    enum class Icon { none, left, right, save, reset, label };

    IconButton (const juce::String& label, Icon icon, bool primary = false);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    Icon icon;
    bool primary;
};

// Preset browser: previous / name (menu) / next / Save / Reset.
class PresetBar : public juce::Component
{
public:
    PresetBar (AirEqAudioProcessor&, std::function<void()> beforeChange);

    void refresh();              // updates the name and the "modified" mark
    void resized() override;
    void paint (juce::Graphics&) override;

    static constexpr int preferredWidth = 500;

private:
    void showMenu();
    void save();
    void saveAs (const juce::String& suggestedName);
    void renameCurrent();
    void deleteCurrent();
    void confirmReset();
    void exportPresets();
    void importPresets();
    void askImportMode (const juce::File& file, const juce::StringArray& names);
    void runImport (const juce::File& file, PresetManager::ImportMode mode);
    void askForName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> onOk);

    AirEqAudioProcessor& processor;
    PresetManager& presets;
    std::function<void()> beforeChange; // records an undo point before presets change the parameters

    IconButton prevButton { {}, IconButton::Icon::left }, nextButton { {}, IconButton::Icon::right };
    IconButton nameButton { {}, IconButton::Icon::none };
    IconButton saveButton { "Save", IconButton::Icon::save, true }, resetButton { "Reset", IconButton::Icon::reset };

    std::unique_ptr<juce::FileChooser> chooser; // kept alive while the dialog is open

    juce::String shownName;
    bool shownDirty = false;
};
