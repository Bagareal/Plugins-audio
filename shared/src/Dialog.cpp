#include "Dialog.h"
#include "GUI/PresetBar.h"   // provided by each plugin: defines IconButton

Dialog::Dialog()
{
    setVisible (false);
    setWantsKeyboardFocus (true);
    setInterceptsMouseClicks (true, true);

    editor.setFont (theme::font (13.0f));
    editor.setMultiLine (false);
    editor.setSelectAllWhenFocused (true);
    editor.onReturnKey = [this] { activateDefault(); };
    editor.onEscapeKey = [this] { close (0); };
    addChildComponent (editor);
}

Dialog::~Dialog() = default;

Dialog* Dialog::find (juce::Component& from)
{
    auto* ed = dynamic_cast<juce::AudioProcessorEditor*> (&from);
    if (ed == nullptr)
        ed = from.findParentComponentOfClass<juce::AudioProcessorEditor>();
    if (ed != nullptr)
        for (auto* c : ed->getChildren())
            if (auto* d = dynamic_cast<Dialog*> (c))
                return d;
    return nullptr;
}

void Dialog::show (const juce::String& t, const juce::String& m, std::vector<Choice> c,
                   Callback cb, const juce::String& editorText, bool withEditor)
{
    title = t;
    message = m;
    choices = std::move (c);
    onClose = std::move (cb);
    hasEditor = withEditor;
    closing = false;

    editor.setText (editorText, false);
    editor.setVisible (withEditor);

    buttons.clear();
    for (auto& choice : choices)
    {
        auto b = std::make_unique<IconButton> (choice.text, IconButton::Icon::label, choice.isDefault);
        const int result = choice.result;
        b->onClick = [this, result] { close (result); };
        addAndMakeVisible (*b);
        buttons.push_back (std::move (b));
    }

    if (auto* parent = getParentComponent())
        setBounds (parent->getLocalBounds());
    layoutPanel();
    setVisible (true);
    toFront (true);
    if (withEditor)
    {
        editor.grabKeyboardFocus();
        editor.selectAll();
    }
    else
        grabKeyboardFocus();
    repaint();
}

void Dialog::layoutPanel()
{
    const float pad = 22.0f;
    const float panelW = (float) std::min (440, std::max (260, getWidth() - 40));
    const float innerW = panelW - 2.0f * pad;

    juce::AttributedString text;
    text.setJustification (juce::Justification::topLeft);
    text.setWordWrap (juce::AttributedString::byWord);
    text.append (message, theme::font (13.0f), theme::text);
    messageLayout.createLayout (text, innerW);

    const float titleH = title.isNotEmpty() ? 24.0f : 0.0f;
    const float msgH = message.isNotEmpty() ? messageLayout.getHeight() + 2.0f : 0.0f;
    const float editH = hasEditor ? 30.0f : 0.0f;
    const float gap1 = (title.isNotEmpty() && (message.isNotEmpty() || hasEditor)) ? 6.0f : 0.0f;
    const float gap2 = (hasEditor && message.isNotEmpty()) ? 12.0f : 0.0f;
    const float buttonsH = buttons.empty() ? 0.0f : 30.0f;
    const float gap3 = buttonsH > 0.0f ? 20.0f : 0.0f;

    const float panelH = pad + titleH + gap1 + msgH + gap2 + editH + gap3 + buttonsH + pad;
    panelArea = juce::Rectangle<float> (panelW, panelH).withCentre (getLocalBounds().toFloat().getCentre());

    float y = panelArea.getY() + pad;
    const float x = panelArea.getX() + pad;
    titleArea = { x, y, innerW, titleH };
    y += titleH + gap1;
    messageArea = { x, y, innerW, msgH };
    y += msgH + gap2;
    if (hasEditor)
    {
        editor.setBounds (juce::Rectangle<float> (x, y, innerW, editH).toNearestInt());
        y += editH;
    }
    y += gap3;

    float right = x + innerW;
    for (size_t i = buttons.size(); i-- > 0;)
    {
        const int w = std::max (84, (int) juce::GlyphArrangement::getStringWidth (theme::font (12.5f, true), buttons[i]->getButtonText()) + 34);
        buttons[i]->setBounds (juce::Rectangle<float> (right - (float) w, y, (float) w, buttonsH).toNearestInt());
        right -= (float) w + 10.0f;
    }
}

void Dialog::resized()
{
    layoutPanel();
}

void Dialog::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.55f));
    g.setColour (theme::panel);
    g.fillRoundedRectangle (panelArea, 8.0f);
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (panelArea.reduced (0.5f), 8.0f, 1.0f);

    if (title.isNotEmpty())
    {
        g.setColour (theme::text);
        g.setFont (theme::font (15.0f, true));
        g.drawText (title, titleArea, juce::Justification::centredLeft);
    }
    if (message.isNotEmpty())
        messageLayout.draw (g, messageArea);
}

void Dialog::activateDefault()
{
    for (auto& c : choices)
        if (c.isDefault)
        {
            close (c.result);
            return;
        }
    close (0);
}

bool Dialog::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey) { close (0); return true; }
    if (key == juce::KeyPress::returnKey) { activateDefault(); return true; }
    return true; // while a dialog is open, keys must not reach the editor shortcuts
}

void Dialog::close (int result)
{
    if (closing)
        return;
    closing = true;

    auto cb = std::move (onClose);
    onClose = nullptr;
    const auto text = editor.getText();

    // Deferred: the button that was clicked is part of this dialog.
    juce::Component::SafePointer<Dialog> safe (this);
    juce::MessageManager::callAsync ([safe, cb, result, text]
    {
        if (safe == nullptr)
            return;
        safe->setVisible (false);
        safe->buttons.clear();
        if (cb)
            cb (result, text);
    });
}
