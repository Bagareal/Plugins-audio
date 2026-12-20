#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Amber and brass rack look. The names are the ones the shared dialogs and the preset bar expect.
namespace theme
{
using Colour = juce::Colour;

inline const Colour background { 0xff100e0b };
inline const Colour panel      { 0xff1e1a16 };
inline const Colour panelDark  { 0xff12100d };
inline const Colour panelEdge  { 0xff3a2e1c };
inline const Colour display    { 0xff0a0806 };
inline const Colour text       { 0xfff2dcb5 };
inline const Colour textDim    { 0xffc9b08a };
inline const Colour textFaint  { 0xff6e5a3c };
inline const Colour accent     { 0xffff9d2e };   // amber
inline const Colour warm       { 0xffffd08a };
inline const Colour dynamic    { 0xffa9d8b8 };   // "update available"
inline const Colour danger     { 0xffd0603f };
inline const Colour lcdBg      { 0xff1a1005 };
inline const Colour lcdEdge    { 0xff3a2410 };
inline const Colour lcdText    { 0xffffbd5a };
inline const Colour ledOff     { 0xff4a3b28 };
inline const Colour muted = textDim;
inline const Colour green = dynamic;

inline juce::Font font (float size, bool bold = false)
{
    return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain));
}

inline juce::Font mono (float size)
{
    return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), size, juce::Font::plain));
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
    g.setColour (Colour (0x24ffc478));
    g.drawLine (r.getX() + corner, r.getBottom() + 0.5f, r.getRight() - corner, r.getBottom() + 0.5f, 1.0f);
}

/** Brushed-brass knobs, pill buttons and amber popup menus. */
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff222226));
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff3a3b40));
        setColour (juce::PopupMenu::highlightedTextColourId, text);
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff222226));
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, panelEdge);
        setColour (juce::PopupMenu::headerTextColourId, textDim);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ComboBox::textColourId, lcdText);
        setColour (juce::ComboBox::arrowColourId, accent);
        setColour (juce::TextEditor::backgroundColourId, panelDark);
        setColour (juce::TextEditor::textColourId, text);
        setColour (juce::TextEditor::highlightColourId, accent.withAlpha (0.35f));
        setColour (juce::CaretComponent::caretColourId, accent);
        setColour (juce::TextEditor::outlineColourId, panelEdge);
        setColour (juce::TextEditor::focusedOutlineColourId, accent);
    }

    juce::Font getPopupMenuFont() override { return font (13.0f); }

    // The microphone menu on the plate under the picture of the microphone: no box of its own, the plate is drawn behind it.
    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return juce::Font (juce::FontOptions (13.0f, juce::Font::bold).withKerningFactor (0.3f));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (26, 1, box.getWidth() - 52, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
        label.setJustificationType (juce::Justification::centred);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float> (0.0f, 0.0f, (float) w, (float) h).reduced (0.5f);
        if (box.isMouseOver (true) || down)
        {
            g.setColour (juce::Colours::white.withAlpha (down ? 0.10f : 0.06f));
            g.fillRoundedRectangle (r, 4.0f);
        }

        const float cx = (float) w - 15.0f, cy = (float) h * 0.5f;
        juce::Path arrow;
        arrow.addTriangle (cx - 4.5f, cy - 2.5f, cx + 4.5f, cy - 2.5f, cx, cy + 3.0f);
        g.setColour (accent.withAlpha (box.isEnabled() ? 1.0f : 0.35f));
        g.fillPath (arrow);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using juce::Colour;

        // A knob that cannot be changed is drawn in grey: render it normally, then remove the colour.
        if (! s.isEnabled() && ! drawingGrey)
        {
            const float scale = g.getInternalContext().getPhysicalPixelScaleFactor();
            juce::Image img (juce::Image::ARGB, juce::jmax (1, (int) std::ceil ((float) s.getWidth() * scale)),
                             juce::jmax (1, (int) std::ceil ((float) s.getHeight() * scale)), true);
            {
                juce::Graphics ig (img);
                ig.addTransform (juce::AffineTransform::scale (scale));
                drawingGrey = true;
                drawRotarySlider (ig, x, y, w, h, pos, startAngle, endAngle, s);
                drawingGrey = false;
            }
            img.desaturate();
            g.setOpacity (0.5f);
            g.drawImageTransformed (img, juce::AffineTransform::scale (1.0f / scale));
            return;
        }

        const auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const auto c = b.getCentre();
        const float R = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
        const float angle = startAngle + pos * (endAngle - startAngle);
        const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);

        auto dir = [&] (float a, float r) { return juce::Point<float> (c.x + std::sin (a) * r, c.y - std::cos (a) * r); };
        auto line = [&] (juce::Point<float> p1, juce::Point<float> p2, float t)
        {
            g.drawLine (juce::Line<float> (p1, p2), t);
        };

        // scale ticks, lit up to the value
        for (int i = 0; i <= 10; ++i)
        {
            const float f = (float) i / 10.0f;
            const float a = startAngle + f * (endAngle - startAngle);
            const bool lit = f <= pos + 0.001f;
            if (lit) { g.setColour (col.withAlpha (0.3f)); line (dir (a, R - 1.0f), dir (a, R - 9.0f), 5.0f); }
            g.setColour (lit ? col : Colour (0xff4a3b28));
            line (dir (a, R - 1.0f), dir (a, R - (i % 5 == 0 ? 9.0f : 7.0f)), i % 5 == 0 ? 2.4f : 1.6f);
        }

        // contact shadow and well
        const float rs = R * 0.68f;
        juce::Path body;
        body.addEllipse (c.x - rs, c.y - rs, rs * 2.0f, rs * 2.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.85f), 12, { 0, 6 }).drawForPath (g, body);
        g.setColour (Colour (0xff050403));
        g.fillEllipse (c.x - rs - 2.5f, c.y - rs - 2.5f, rs * 2.0f + 5.0f, rs * 2.0f + 5.0f);

        // knurled brass skirt (conic look from many thin wedges)
        for (int i = 0; i < 90; ++i)
        {
            const float a0 = (float) i * juce::MathConstants<float>::twoPi / 90.0f;
            const float a1 = (float) (i + 1) * juce::MathConstants<float>::twoPi / 90.0f;
            const float t = 0.5f + 0.5f * std::cos (a0 * 2.0f - 0.9f);
            juce::Path w;
            w.addPieSegment (c.x - rs, c.y - rs, rs * 2.0f, rs * 2.0f, a0, a1, 0.0f);
            g.setColour (Colour (0xff6f5220).interpolatedWith (Colour (0xffe6c27a), t * (i % 2 == 0 ? 1.0f : 0.8f)));
            g.fillPath (w);
        }
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        for (int i = 0; i < 72; ++i)
        {
            const float a = (float) i * juce::MathConstants<float>::twoPi / 72.0f;
            line (dir (a, rs * 0.88f), dir (a, rs - 0.5f), 1.0f);
        }
        g.setColour (juce::Colour (0xfffff0c8).withAlpha (0.55f));
        g.drawEllipse (c.x - rs, c.y - rs, rs * 2.0f, rs * 2.0f, 1.0f);

        // brass cap with a lathe-turned face
        const float rc = rs * 0.66f;
        juce::ColourGradient cap (Colour (0xffffe7ae), c.x - rc * 0.4f, c.y - rc * 0.55f,
                                  Colour (0xff5d4318), c.x + rc * 0.9f, c.y + rc * 1.1f, true);
        cap.addColour (0.45, Colour (0xffc79a45));
        cap.addColour (0.75, Colour (0xff8a6522));
        g.setGradientFill (cap);
        g.fillEllipse (c.x - rc, c.y - rc, rc * 2.0f, rc * 2.0f);

        g.setColour (juce::Colours::black.withAlpha (0.10f));
        for (float r = rc * 0.18f; r < rc; r += rc * 0.12f)
            g.drawEllipse (c.x - r, c.y - r, r * 2.0f, r * 2.0f, 0.7f);

        g.setColour (juce::Colour (0xfffff0c8).withAlpha (0.45f));
        juce::Path rim;
        rim.addCentredArc (c.x, c.y, rc, rc, 0.0f, -2.2f, 0.9f, true);
        g.strokePath (rim, juce::PathStrokeType (1.1f));
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawEllipse (c.x - rc - 0.5f, c.y - rc - 0.5f, rc * 2.0f + 1.0f, rc * 2.0f + 1.0f, 1.0f);

        // pointer inlay
        juce::Path ptr;
        ptr.startNewSubPath (dir (angle, rs * 0.28f));
        ptr.lineTo (dir (angle, rs * 0.97f));
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.strokePath (ptr, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation (0.0f, 1.0f));
        g.setColour (Colour (0xff1a1005));
        g.strokePath (ptr, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                           juce::Slider::SliderStyle, juce::Slider& s) override
    {
        const auto col = s.findColour (juce::Slider::trackColourId);
        const float cy = (float) y + (float) h * 0.5f;
        const juce::Rectangle<float> track ((float) x, cy - 3.0f, (float) w, 6.0f);

        g.setColour (juce::Colour (0xff0c0c0e));
        g.fillRoundedRectangle (track, 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawRoundedRectangle (track, 3.0f, 1.0f);

        g.setColour (col);
        g.fillRoundedRectangle (track.withRight (juce::jmax (track.getX() + 6.0f, pos)), 3.0f);

        juce::ColourGradient thumb (juce::Colour (0xffd4d6dc), pos - 3.0f, cy - 6.0f,
                                    juce::Colour (0xff6a6c74), pos + 3.0f, cy + 6.0f, false);
        g.setGradientFill (thumb);
        g.fillEllipse (pos - 6.5f, cy - 6.5f, 13.0f, 13.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawEllipse (pos - 6.5f, cy - 6.5f, 13.0f, 13.0f, 1.0f);
    }

    juce::Font getTextButtonFont (juce::TextButton&, int) override { return font (13.0f, true); }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        const auto style = b.getProperties()["style"].toString();
        const bool on = b.getToggleState();
        const bool avail = (bool) b.getProperties()["avail"];
        const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const float rad = style == "pill" ? r.getHeight() * 0.5f : 10.0f;
        const auto line = juce::Colours::white.withAlpha (0.16f);

        juce::Colour fill = juce::Colours::transparentBlack, border = line;

        if (style == "pill")        { if (on) fill = border = accent; else fill = juce::Colour (0xff221d17); border = on ? accent : juce::Colour (0xff000000); }
        else if (style == "outline"){ if (on) { border = accent; fill = accent.withAlpha (0.12f); } }
        else if (style == "update") { if (avail) { fill = green; border = green; } }
        else if (style == "warm")   { if (on) { border = warm; fill = warm.withAlpha (0.14f); } }
        else if (style == "round")  { border = juce::Colours::transparentBlack; }

        g.setColour (fill);
        g.fillRoundedRectangle (r, rad);
        if (over) { g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (r, rad); }
        if (down) { g.setColour (juce::Colours::black.withAlpha (0.15f)); g.fillRoundedRectangle (r, rad); }
        g.setColour (border);
        g.drawRoundedRectangle (r, rad, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const auto style = b.getProperties()["style"].toString();
        const bool on = b.getToggleState();
        const bool avail = (bool) b.getProperties()["avail"];

        juce::Colour c = text;
        if (style == "pill")         c = on ? juce::Colour (0xff1a1005) : text;
        else if (style == "outline") c = on ? accent : muted;
        else if (style == "warm")    c = on ? warm : muted;
        else if (style == "update")  c = avail ? juce::Colour (0xff14261b) : muted;

        if (! b.isEnabled())
            c = c.withAlpha (0.35f);

        g.setColour (c);
        g.setFont (font (style == "round" ? 18.0f : 13.0f, style != "round"));
        g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, true);
    }

private:
    bool drawingGrey = false;
};
} // namespace theme
