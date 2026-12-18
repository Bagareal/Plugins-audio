#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "../PluginProcessor.h"
#include "Theme.h"

// Small flat button with an optional icon and text.
class IconButton : public juce::Button
{
public:
    enum class Icon { none, left, right, save, reset, undo, redo, label };

    IconButton (const juce::String& label, Icon icon, bool primary = false);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

    // Label buttons only: draw "A/B" with the active letter (0 = A, 1 = B) in the accent colour.
    void setActiveLetter (int letter) { if (letter != activeLetter) { activeLetter = letter; repaint(); } }

private:
    Icon icon;
    bool primary;
    int activeLetter = -1;
};

// Preset browser: previous / name (menu) / next / Save / Reset.
class PresetBar : public juce::Component
{
public:
    PresetBar (AirEqAudioProcessor&, std::function<void()> beforeChange);

    void refresh();              // updates the name and the "modified" mark
    void resized() override;
    void paint (juce::Graphics&) override;

    static constexpr int preferredWidth = 596;

    std::function<void()> afterStateJump; // undo / redo / A-B switch changed the parameters: editor re-syncs its undo bookkeeping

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
    IconButton undoButton { {}, IconButton::Icon::undo }, redoButton { {}, IconButton::Icon::redo };
    IconButton abButton { "A/B", IconButton::Icon::label }, copyButton { "Copy", IconButton::Icon::label };
    IconButton saveButton { "Save", IconButton::Icon::save, true }, resetButton { "Reset", IconButton::Icon::reset };

    std::unique_ptr<juce::FileChooser> chooser; // kept alive while the dialog is open

    juce::String shownName;
    bool shownDirty = false;
};
