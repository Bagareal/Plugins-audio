#include "Widgets.h"

GoldKnob::GoldKnob (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& n)
    : parameter (*apvts.getParameter (paramId)), name (n)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * -0.75f, juce::MathConstants<float>::pi * 0.75f, true);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    slider.setTooltip (parameter.getName (64) + "  (double-click or Alt-click: reset, Shift-drag: fine)");
    addAndMakeVisible (slider);
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
    slider.onReset = [this]
    {
        parameter.beginChangeGesture();
        parameter.setValueNotifyingHost (parameter.getDefaultValue());
        parameter.endChangeGesture();
    };
    parameter.addListener (this);
}

GoldKnob::~GoldKnob()
{
    parameter.removeListener (this);
    cancelPendingUpdate();
}

void GoldKnob::resized()
{
    auto r = getLocalBounds();
    const int knob = std::min (r.getWidth(), r.getHeight() - 36);
    slider.setBounds (r.removeFromTop (knob).withSizeKeepingCentre (knob, knob));
}

void GoldKnob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds();
    r.removeFromTop (slider.getBottom() + 2);

    g.setColour (isEnabled() ? theme::text.withAlpha (0.85f) : theme::textFaint);
    g.setFont (theme::font (12.0f));
    g.drawText (name, r.removeFromTop (15), juce::Justification::centred);

    const auto value = parameter.getCurrentValueAsText();
    g.setFont (theme::mono (12.0f));
    const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), value) + 12.0f;
    auto lcd = juce::Rectangle<float> (std::max (w, 44.0f), 16.0f).withCentre ({ (float) getWidth() * 0.5f, (float) r.getY() + 10.0f });
    g.setColour (theme::lcdBg);
    g.fillRoundedRectangle (lcd, 3.0f);
    g.setColour (theme::lcdEdge);
    g.drawRoundedRectangle (lcd, 3.0f, 1.0f);
    g.setColour (isEnabled() ? theme::lcdText : theme::lcdText.withAlpha (0.35f));
    g.drawText (value, lcd, juce::Justification::centred);
}

//==============================================================================
void LedButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    const bool on = getToggleState();
    auto area = getLocalBounds().toFloat().reduced (0.5f);
    theme::drawPlate (g, area, 4.0f, down ? theme::panel.darker (0.2f) : (highlighted ? theme::panel.brighter (0.12f) : theme::panel));
    if (on)
    {
        g.setColour (theme::accent.withAlpha (0.85f));
        g.drawRoundedRectangle (area, 4.0f, 1.0f);
    }
    theme::drawLed (g, { area.getX() + 11.0f, area.getCentreY() }, 3.2f, on);
    g.setColour (on ? theme::accent : (isEnabled() ? theme::text.withAlpha (0.8f) : theme::textFaint));
    g.setFont (theme::font (12.0f));
    g.drawText (getButtonText(), area.withTrimmedLeft (20.0f).withTrimmedRight (4.0f), juce::Justification::centredLeft, true);
}

//==============================================================================
ParamToggle::ParamToggle (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId, const juce::String& label)
    : LedButton (label)
{
    auto& param = *apvts.getParameter (paramId);
    attachment = std::make_unique<juce::ParameterAttachment> (param, [this] (float v)
    {
        setToggleState (v > 0.5f, juce::dontSendNotification);
    });
    onClick = [this] { attachment->setValueAsCompleteGesture (getToggleState() ? 0.0f : 1.0f); };
    attachment->sendInitialUpdate();
    setTooltip (param.getName (64));
}

//==============================================================================
ChoiceGroup::ChoiceGroup (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId,
                          const juce::StringArray& labels, int cols)
    : parameter (*apvts.getParameter (paramId)), columns (std::max (1, cols))
{
    for (int i = 0; i < labels.size(); ++i)
    {
        auto* b = buttons.add (new LedButton (labels[i]));
        b->onClick = [this, i] { select (i); };
        addAndMakeVisible (b);
    }
    attachment = std::make_unique<juce::ParameterAttachment> (parameter, [this] (float v) { update (v); });
    attachment->sendInitialUpdate();
}

void ChoiceGroup::select (int index)
{
    attachment->setValueAsCompleteGesture ((float) index);
}

void ChoiceGroup::update (float value)
{
    const int index = juce::roundToInt (value);
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setToggleState (i == index, juce::dontSendNotification);
}

int ChoiceGroup::preferredHeight (int rowHeight, int gap) const
{
    const int rows = (buttons.size() + columns - 1) / columns;
    return rows * rowHeight + (rows - 1) * gap;
}

void ChoiceGroup::resized()
{
    const int gap = 5;
    const int rows = (buttons.size() + columns - 1) / columns;
    const int w = (getWidth() - (columns - 1) * gap) / columns;
    const int h = rows > 0 ? (getHeight() - (rows - 1) * gap) / rows : 0;
    for (int i = 0; i < buttons.size(); ++i)
        buttons[i]->setBounds ((i % columns) * (w + gap), (i / columns) * (h + gap), w, h);
}
