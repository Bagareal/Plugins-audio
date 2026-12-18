#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace theme
{
using juce::Colour;

inline const Colour background { 0xff121417 };
inline const Colour panel      { 0xff1b1e22 };
inline const Colour panelEdge  { 0xff2a2e34 };
inline const Colour display    { 0xff16191d };
inline const Colour grid       { 0xff23272c };
inline const Colour gridZero   { 0xff353a42 };
inline const Colour text       { 0xffe6e6e6 };
inline const Colour textDim    { 0xff8a9099 };
inline const Colour textFaint  { 0xff6b717a };
inline const Colour accent     { 0xfff2a33a }; // EQ curve
inline const Colour dynamic    { 0xff5fd4a8 }; // dynamic EQ
inline const Colour air        { 0xffff8a3d }; // air saturation
inline const Colour knobBody   { 0xff1f2226 };
inline const Colour knobTrack  { 0xff2c3036 };

inline Colour bandColour (int band)
{
    static const Colour c[] = { Colour (0xff7aa2ff), Colour (0xff5fd4a8), Colour (0xfff2a33a),
                                Colour (0xffe46fd0), Colour (0xffffd166), Colour (0xff9b8cff) };
    return c[band % 6];
}

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font mono (float size)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain));
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, background);
        setColour (juce::ComboBox::outlineColourId, panelEdge);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::arrowColourId, textDim);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, panelEdge);
        setColour (juce::PopupMenu::highlightedTextColourId, text);
        setColour (juce::Label::textColourId, text);
        setColour (juce::TextEditor::backgroundColourId, background);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.4f));
        setColour (juce::CaretComponent::caretColourId, text);
        setColour (juce::TextEditor::outlineColourId, panelEdge);
        setColour (juce::TextEditor::focusedOutlineColourId, accent);
        setColour (juce::AlertWindow::backgroundColourId, panel);
        setColour (juce::AlertWindow::textColourId, text);
        setColour (juce::AlertWindow::outlineColourId, panelEdge);
        setColour (juce::TextButton::buttonColourId, panelEdge);
        setColour (juce::TextButton::buttonOnColourId, accent);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, background);
        setColour (juce::TooltipWindow::backgroundColourId, panelEdge);
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, panelEdge);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
        const float size = std::min (bounds.getWidth(), bounds.getHeight());
        const auto centre = bounds.getCentre();
        const float radius = size * 0.5f - 3.0f;
        const float stroke = std::max (2.5f, size * 0.06f);
        const auto colour = slider.findColour (juce::Slider::rotarySliderFillColourId);

        juce::Path track;
        track.addCentredArc (centre.x, centre.y, radius, radius, 0.0f, startAngle, endAngle, true);
        g.setColour (knobTrack);
        g.strokePath (track, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Bipolar parameters (gain, range, tone) fill from the centre.
        const auto& r = slider.getNormalisableRange();
        const bool bipolar = r.start < 0.0 && r.end > 0.0;
        const float fromAngle = bipolar ? startAngle + (float) r.convertTo0to1 (0.0) * (endAngle - startAngle) : startAngle;
        const float toAngle = startAngle + pos * (endAngle - startAngle);
        if (std::abs (toAngle - fromAngle) > 0.01f)
        {
            juce::Path value;
            value.addCentredArc (centre.x, centre.y, radius, radius, 0.0f,
                                 std::min (fromAngle, toAngle), std::max (fromAngle, toAngle), true);
            g.setColour (slider.isEnabled() ? colour : colour.withAlpha (0.3f));
            g.strokePath (value, juce::PathStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        const float bodyR = radius - stroke - 3.0f;
        g.setColour (knobBody);
        g.fillEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f);
        g.setColour (juce::Colour (0xff30343b));
        g.drawEllipse (centre.x - bodyR, centre.y - bodyR, bodyR * 2.0f, bodyR * 2.0f, 1.0f);

        const float ind = bodyR * 0.8f;
        const juce::Point<float> tip (centre.x + ind * std::sin (toAngle), centre.y - ind * std::cos (toAngle));
        g.setColour (slider.isEnabled() ? text : textFaint);
        g.drawLine ({ centre, tip }, 2.5f);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool) override
    {
        const auto area = b.getLocalBounds().toFloat();
        const auto pill = juce::Rectangle<float> (34.0f, 20.0f).withCentre ({ area.getRight() - 19.0f, area.getCentreY() });
        const auto colour = b.findColour (juce::ToggleButton::tickColourId);
        const bool on = b.getToggleState();

        g.setColour (on ? colour : knobTrack);
        g.fillRoundedRectangle (pill, 10.0f);
        g.setColour (on ? background : textDim);
        const float knobX = on ? pill.getRight() - 17.0f : pill.getX() + 3.0f;
        g.fillEllipse (knobX, pill.getY() + 3.0f, 14.0f, 14.0f);

        if (b.getButtonText().isNotEmpty())
        {
            g.setColour (on ? colour : textDim);
            g.setFont (font (11.0f, true));
            g.drawText (b.getButtonText().toUpperCase(), area.withRight (pill.getX() - 8.0f), juce::Justification::centredLeft);
        }
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return font (12.0f); }
    juce::Font getPopupMenuFont() override { return font (13.0f); }

    void drawComboBox (juce::Graphics& g, int width, int height, bool, int, int, int, int, juce::ComboBox& box) override
    {
        const auto area = juce::Rectangle<float> (0, 0, (float) width, (float) height).reduced (0.5f);
        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (area, 6.0f);
        g.setColour (box.findColour (juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (area, 6.0f, 1.0f);

        juce::Path arrow;
        const float ax = (float) width - 14.0f, ay = (float) height * 0.5f;
        arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
        arrow.lineTo (ax, ay + 2.0f);
        arrow.lineTo (ax + 4.0f, ay - 2.0f);
        g.setColour (textDim);
        g.strokePath (arrow, juce::PathStrokeType (1.5f));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (8, 1, box.getWidth() - 26, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }
};
} // namespace theme
