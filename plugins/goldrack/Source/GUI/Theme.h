#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Colours, fonts and the look of the standard JUCE widgets (menus, tooltips, text fields).
namespace theme
{
using juce::Colour;

inline const Colour background { 0xff121317 };
inline const Colour panel      { 0xff1b1d22 };
inline const Colour panelDark  { 0xff15161a };
inline const Colour panelEdge  { 0xff2e3138 };
inline const Colour display    { 0xff0a0b0d };
inline const Colour grid       { 0xff1b1d22 };
inline const Colour gridZero   { 0xff30333b };
inline const Colour text       { 0xffe4e6ea };
inline const Colour textDim    { 0xff8b8f98 };
inline const Colour textFaint  { 0xff5d616a };
inline const Colour accent     { 0xffe9c25a }; // gold
inline const Colour accentDark { 0xff2b2410 };
inline const Colour dynamic    { 0xff7fcf8a }; // "update available"
inline const Colour danger     { 0xffd0603f };
inline const Colour lcdBg      { 0xff1a1407 };
inline const Colour lcdEdge    { 0xff3a2e12 };
inline const Colour lcdText    { 0xfff2b640 };
inline const Colour ledOff     { 0xff3a3d44 };
inline const Colour vuFace     { 0xffe8dcc0 };
inline const Colour vuInk      { 0xff4f4128 };
inline const Colour vuRed      { 0xffb5452e };

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font mono (float size)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain));
}

// Small round LED with a soft glow when lit.
inline void drawLed (juce::Graphics& g, juce::Point<float> c, float radius, bool on, Colour colour = accent)
{
    if (on)
    {
        juce::ColourGradient glow (colour.withAlpha (0.45f), c, colour.withAlpha (0.0f), c.translated (radius * 3.0f, 0.0f), true);
        g.setGradientFill (glow);
        g.fillEllipse (juce::Rectangle<float> (radius * 6.0f, radius * 6.0f).withCentre (c));
    }
    juce::ColourGradient body (on ? colour.brighter (0.6f) : ledOff.brighter (0.25f), c.translated (-radius * 0.4f, -radius * 0.4f),
                               on ? colour.darker (0.2f) : ledOff.darker (0.4f), c.translated (radius, radius), true);
    g.setGradientFill (body);
    g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.drawEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c), 0.8f);
}

// Screw head for the panel corners.
inline void drawScrew (juce::Graphics& g, juce::Point<float> c, float r)
{
    juce::ColourGradient grad (Colour (0xff4a4d55), c.translated (-r * 0.5f, -r * 0.6f), Colour (0xff1c1d21), c.translated (r, r), true);
    g.setGradientFill (grad);
    g.fillEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
    g.setColour (Colour (0xff0c0c0e));
    g.drawEllipse (juce::Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), 0.8f);
    juce::Path slot;
    slot.addRectangle (-r * 0.75f, -0.6f, r * 1.5f, 1.2f);
    g.fillPath (slot, juce::AffineTransform::rotation (0.6f).translated (c));
}

// Recessed panel: dark fill, inner shadow at the top, light edge at the bottom.
inline void drawInset (juce::Graphics& g, juce::Rectangle<float> r, float corner, Colour fill = display)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r, corner);
    juce::ColourGradient shade (juce::Colours::black.withAlpha (0.45f), r.getX(), r.getY(),
                                juce::Colours::transparentBlack, r.getX(), r.getY() + 10.0f, false);
    g.setGradientFill (shade);
    g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (r, corner, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.drawLine (r.getX() + corner, r.getBottom() + 0.5f, r.getRight() - corner, r.getBottom() + 0.5f, 1.0f);
}

// Raised plate: subtle vertical gradient and a light top edge.
inline void drawPlate (juce::Graphics& g, juce::Rectangle<float> r, float corner, Colour base = panel)
{
    juce::ColourGradient grad (base.brighter (0.06f), r.getX(), r.getY(), base.darker (0.12f), r.getX(), r.getBottom(), false);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawRoundedRectangle (r, corner, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawLine (r.getX() + corner, r.getY() + 1.0f, r.getRight() - corner, r.getY() + 1.0f, 1.0f);
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::headerTextColourId, textDim);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, panelEdge);
        setColour (juce::PopupMenu::highlightedTextColourId, accent);
        setColour (juce::Label::textColourId, text);
        setColour (juce::TextEditor::backgroundColourId, panelDark);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.35f));
        setColour (juce::CaretComponent::caretColourId, accent);
        setColour (juce::TextEditor::outlineColourId, panelEdge);
        setColour (juce::TextEditor::focusedOutlineColourId, accent);
        setColour (juce::TooltipWindow::backgroundColourId, panel);
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, panelEdge);
        setColour (juce::Slider::textBoxTextColourId, lcdText);
        setColour (juce::Slider::textBoxBackgroundColourId, lcdBg);
        setColour (juce::Slider::textBoxOutlineColourId, lcdEdge);
        setColour (juce::Slider::textBoxHighlightColourId, accent.withAlpha (0.35f));
    }

    juce::Font getPopupMenuFont() override { return font (13.0f); }

    // Analog-style knob: tick scale lit up to the value, metal body, gold pointer.
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float pos,
                           float startAngle, float endAngle, juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat();
        const float size = std::min (bounds.getWidth(), bounds.getHeight());
        const auto c = bounds.getCentre();
        const float rTick = size * 0.5f - 1.0f;
        const float rBody = size * 0.5f * 0.72f;
        const bool enabled = slider.isEnabled();

        // Bipolar parameters light the scale from the centre.
        const auto& range = slider.getNormalisableRange();
        const bool bipolar = range.start < 0.0 && range.end > 0.0;
        const float from = bipolar ? (float) range.convertTo0to1 (0.0) : 0.0f;
        const float lo = std::min (from, pos), hi = std::max (from, pos);

        constexpr int ticks = 21;
        for (int i = 0; i < ticks; ++i)
        {
            const float t = (float) i / (float) (ticks - 1);
            const float a = startAngle + t * (endAngle - startAngle);
            const bool lit = enabled && t >= lo - 0.001f && t <= hi + 0.001f;
            const bool major = i % 5 == 0;
            const float r0 = rTick - (major ? 5.0f : 3.0f);
            g.setColour (lit ? accent : ledOff);
            g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a), c.x + rTick * std::sin (a), c.y - rTick * std::cos (a),
                        major ? 1.6f : 1.1f);
        }

        // Shadow, skirt, cap
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (juce::Rectangle<float> (rBody * 2.0f + 4.0f, rBody * 2.0f + 4.0f).withCentre (c.translated (0.0f, 2.0f)));
        juce::ColourGradient skirt (Colour (0xff3a3d44), c.translated (0.0f, -rBody), Colour (0xff141518), c.translated (0.0f, rBody), false);
        g.setGradientFill (skirt);
        g.fillEllipse (juce::Rectangle<float> (rBody * 2.0f, rBody * 2.0f).withCentre (c));
        const float rCap = rBody * 0.78f;
        juce::ColourGradient cap (Colour (0xff2c2e34), c.translated (-rCap * 0.5f, -rCap * 0.7f), Colour (0xff17181c), c.translated (rCap * 0.6f, rCap), true);
        g.setGradientFill (cap);
        g.fillEllipse (juce::Rectangle<float> (rCap * 2.0f, rCap * 2.0f).withCentre (c));
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawEllipse (juce::Rectangle<float> (rCap * 2.0f, rCap * 2.0f).withCentre (c), 1.0f);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (juce::Rectangle<float> (rBody * 2.0f, rBody * 2.0f).withCentre (c), 1.0f);

        const float a = startAngle + pos * (endAngle - startAngle);
        const juce::Point<float> p0 (c.x + rCap * 0.25f * std::sin (a), c.y - rCap * 0.25f * std::cos (a));
        const juce::Point<float> p1 (c.x + rBody * 0.92f * std::sin (a), c.y - rBody * 0.92f * std::cos (a));
        g.setColour (enabled ? accent : textFaint);
        g.drawLine ({ p0, p1 }, 2.4f);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (mono (12.0f));
        l->setJustificationType (juce::Justification::centred);
        return l;
    }
};
} // namespace theme
