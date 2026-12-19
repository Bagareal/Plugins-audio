#pragma once

#include "Theme.h"

// Analog VU meter: cream face, scale with red zone, needle with VU ballistics (about 300 ms).
// Level mode (RMS input): 0 VU = -18 dBFS RMS, scale -20..+3. Gain reduction mode: 0..20 dB, needle rests at the right.
class VuMeter : public juce::Component
{
public:
    enum class Mode { level, gainReduction };

    explicit VuMeter (Mode m) : mode (m), needle (m == Mode::gainReduction ? 1.0f : 0.0f) {}

    void setLabel (const juce::String& l) { if (l != label) { label = l; repaint(); } }

    // value: linear peak (level mode) or dB of reduction (gain reduction mode). Call at the timer rate.
    void push (float value, float timerHz)
    {
        float target;
        if (mode == Mode::level)
        {
            const float vu = juce::Decibels::gainToDecibels (value, -60.0f) + 18.0f; // dBFS RMS -> VU
            target = vuToPos (vu);
        }
        else
            target = grToPos (value);
        const float coef = 1.0f - std::exp (-1.0f / (0.3f * timerHz / 2.2f)); // 99 % in ~300 ms
        needle += (target - needle) * coef;
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto area = getLocalBounds().toFloat().reduced (1.0f);
        // Bezel
        theme::drawInset (g, area, 6.0f, juce::Colour (0xff0e0f12));
        auto face = area.reduced (5.0f);
        juce::ColourGradient paper (theme::vuFace.brighter (0.08f), face.getCentreX(), face.getY(),
                                    theme::vuFace.darker (0.12f), face.getCentreX(), face.getBottom(), false);
        g.setGradientFill (paper);
        g.fillRoundedRectangle (face, 4.0f);

        g.saveState();
        g.reduceClipRegion (face.toNearestInt());
        const float span = 0.62f; // radians each side of vertical
        // The arc and its numbers must fit the width; the arc top sits near the top of the face.
        const float radius = std::min (face.getHeight() * 0.9f, (face.getWidth() * 0.5f - 18.0f) / std::sin (span) - 15.0f);
        const auto pivot = juce::Point<float> (face.getCentreX(), face.getY() + 28.0f + radius);

        auto pointAt = [&] (float pos, float r)
        {
            const float a = -span + 2.0f * span * pos;
            return juce::Point<float> (pivot.x + r * std::sin (a), pivot.y - r * std::cos (a));
        };

        // Arc and red zone
        juce::Path arc;
        arc.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, -span, span, true);
        g.setColour (theme::vuInk);
        g.strokePath (arc, juce::PathStrokeType (1.0f));
        if (mode == Mode::level)
        {
            const float r0 = vuToPos (0.0f);
            juce::Path red;
            red.addCentredArc (pivot.x, pivot.y, radius + 2.0f, radius + 2.0f, 0.0f, -span + 2.0f * span * r0, span, true);
            g.setColour (theme::vuRed);
            g.strokePath (red, juce::PathStrokeType (3.5f));
        }

        // Ticks and numbers
        g.setFont (theme::font (10.5f));
        auto tick = [&] (float pos, bool major, const juce::String& text, bool red)
        {
            g.setColour (red ? theme::vuRed : theme::vuInk);
            g.drawLine ({ pointAt (pos, radius), pointAt (pos, radius + (major ? 7.0f : 4.0f)) }, major ? 1.3f : 1.0f);
            if (text.isNotEmpty())
            {
                const auto p = pointAt (pos, radius + 15.0f);
                g.drawText (text, juce::Rectangle<float> (30.0f, 12.0f).withCentre (p), juce::Justification::centred);
            }
        };
        if (mode == Mode::level)
        {
            const int marks[] = { -20, -10, -7, -5, -3, -2, -1, 0, 1, 2, 3 };
            for (int m : marks)
            {
                const bool labelled = m == -20 || m == -10 || m == -5 || m == 0 || m == 3;
                tick (vuToPos ((float) m), labelled, labelled ? (m > 0 ? "+" : "") + juce::String (m) : juce::String(), m > 0);
            }
        }
        else
        {
            const int marks[] = { 20, 15, 10, 6, 3, 1, 0 };
            for (int m : marks)
            {
                const bool labelled = m == 20 || m == 10 || m == 6 || m == 3 || m == 0;
                tick (grToPos ((float) m), labelled, labelled ? juce::String (m) : juce::String(), false);
            }
        }

        // Label
        g.setColour (theme::vuInk);
        g.setFont (theme::font (11.0f, true));
        g.drawText (label, juce::Rectangle<float> (face.getWidth(), 16.0f).withCentre ({ pivot.x, pivot.y - radius * 0.55f }), juce::Justification::centred);

        // Needle
        const auto tip = pointAt (juce::jlimit (-0.02f, 1.02f, needle), radius + 6.0f);
        g.setColour (juce::Colours::black.withAlpha (0.18f));
        g.drawLine ({ pivot.translated (2.0f, 1.0f), tip.translated (2.0f, 1.0f) }, 1.6f);
        g.setColour (juce::Colour (0xff1b1b1b));
        g.drawLine ({ pivot, tip }, 1.4f);
        g.fillEllipse (juce::Rectangle<float> (12.0f, 12.0f).withCentre (pivot)); // needle cap
        g.restoreState();

        // Glass reflection
        juce::Path glass;
        glass.addRoundedRectangle (face.withHeight (face.getHeight() * 0.42f), 4.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f), face.getX(), face.getY(),
                                                 juce::Colours::white.withAlpha (0.0f), face.getX(), face.getY() + face.getHeight() * 0.42f, false));
        g.fillPath (glass);
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (face, 4.0f, 1.0f);
    }

private:
    // VU scale: -20..+3 VU, non-linear like a real meter (position follows the voltage).
    static float vuToPos (float vu)
    {
        const float lin = std::pow (10.0f, juce::jlimit (-26.0f, 6.0f, vu) / 20.0f);
        const float lo = std::pow (10.0f, -20.0f / 20.0f), hi = std::pow (10.0f, 3.0f / 20.0f);
        return (lin - lo) / (hi - lo);
    }
    // Gain reduction: 0 dB at the right, 20 dB at the left (dB-linear).
    static float grToPos (float gr) { return 1.0f - juce::jlimit (0.0f, 22.0f, gr) / 20.0f; }

    Mode mode;
    juce::String label;
    float needle = 0.0f;
};
