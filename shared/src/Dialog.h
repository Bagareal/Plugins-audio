#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "GUI/Theme.h"   // provided by each plugin: namespace theme { background, panel, panelEdge, text, textDim, dynamic, font() }

class IconButton;

// In-window dialog (message, optional text field, buttons) drawn over the whole editor.
// The editor owns one instance; use Dialog::find() from any child to reach it.
class Dialog : public juce::Component
{
public:
    struct Choice
    {
        juce::String text;
        int result = 0;           // passed to the callback; 0 is also used for Escape
        bool isDefault = false;   // highlighted, triggered by Return
    };
    using Callback = std::function<void (int result, const juce::String& text)>;

    Dialog();
    ~Dialog() override;

    static Dialog* find (juce::Component& from);

    // Buttons are listed left to right and aligned to the right edge.
    void show (const juce::String& title, const juce::String& message, std::vector<Choice> choices,
               Callback onClose = {}, const juce::String& editorText = {}, bool withEditor = false);

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void mouseDown (const juce::MouseEvent&) override {} // blocks clicks on what is underneath

private:
    void layoutPanel();
    void close (int result);
    void activateDefault();

    juce::String title, message;
    std::vector<Choice> choices;
    std::vector<std::unique_ptr<IconButton>> buttons;
    juce::TextEditor editor;
    bool hasEditor = false, closing = false;
    Callback onClose;

    juce::TextLayout messageLayout;
    juce::Rectangle<float> panelArea, titleArea, messageArea;
};
