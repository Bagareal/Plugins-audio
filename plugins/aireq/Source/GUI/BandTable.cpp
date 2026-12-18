#include "BandTable.h"

BandTable::BandTable (AirEqAudioProcessor& p) : processor (p) {}

juce::Rectangle<int> BandTable::rowBounds (int band) const
{
    return { 10, headerHeight + band * rowHeight, getWidth() - 20, rowHeight - 4 };
}

int BandTable::rowAt (juce::Point<int> pos) const
{
    for (int b = 0; b < params::numBands; ++b)
        if (rowBounds (b).contains (pos))
            return b;
    return -1;
}

void BandTable::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setColour (theme::panel);
    g.fillRoundedRectangle (area, 10.0f);
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (area.reduced (0.5f), 10.0f, 1.0f);

    // Column layout: dot | type | freq | gain
    const int cType = 46, cFreq = 160, cGain = getWidth() - 20;

    g.setColour (theme::textDim);
    g.setFont (theme::font (10.0f));
    g.drawText ("#", 22, 10, 20, 16, juce::Justification::centredLeft);
    g.drawText ("TYPE", cType, 10, 100, 16, juce::Justification::centredLeft);
    g.drawText ("FREQ", cFreq, 10, 80, 16, juce::Justification::centredLeft);
    g.drawText ("GAIN", cGain - 70, 10, 60, 16, juce::Justification::centredRight);

    for (int b = 0; b < params::numBands; ++b)
    {
        const auto s = processor.readBandSettings (b);
        const auto row = rowBounds (b);
        const auto colour = theme::bandColour (b);

        if (b == selected)
        {
            g.setColour (theme::panelEdge);
            g.fillRoundedRectangle (row.toFloat(), 6.0f);
        }

        const float alpha = s.running() ? 1.0f : (s.on ? 0.55f : 0.35f);

        g.setColour (colour.withAlpha (alpha));
        g.fillEllipse ((float) row.getX() + 8.0f, (float) row.getCentreY() - 9.0f, 18.0f, 18.0f);
        g.setColour (theme::background);
        g.setFont (theme::font (10.0f, true));
        g.drawText (juce::String (b + 1), row.getX() + 8, row.getCentreY() - 9, 18, 18, juce::Justification::centred);

        auto typeText = params::typeNames[s.type];
        g.setColour (theme::text.withAlpha (alpha));
        g.setFont (theme::font (13.0f));
        g.drawText (typeText, cType, row.getY(), 110, row.getHeight(), juce::Justification::centredLeft);

        if (s.on && s.dyn && params::isGainType (s.type))
        {
            const auto tagX = cType + (int) juce::GlyphArrangement::getStringWidth (theme::font (13.0f), typeText) + 8;
            g.setColour (theme::dynamic);
            g.setFont (theme::font (9.0f, true));
            g.drawText ("DYN", tagX, row.getY(), 30, row.getHeight(), juce::Justification::centredLeft);
        }

        g.setFont (theme::mono (12.0f));
        g.setColour (theme::text.withAlpha (alpha));
        g.drawText (params::formatFreq (s.freq), cFreq, row.getY(), 90, row.getHeight(), juce::Justification::centredLeft);

        const auto gainText = params::isGainType (s.type) ? params::formatDb (s.gain).upToFirstOccurrenceOf (" ", false, false)
                                                          : juce::String (s.type == params::Notch ? "Q " + juce::String (s.q, 1)
                                                                                                  : params::slopeNames[s.slope].upToFirstOccurrenceOf (" ", false, false) + " dB");
        g.drawText (gainText, cGain - 80, row.getY(), 72, row.getHeight(), juce::Justification::centredRight);
    }

    g.setColour (theme::textFaint);
    g.setFont (theme::font (11.0f));
    g.drawText ("Double-click a row to add or bypass a band",
                getLocalBounds().removeFromBottom (34).reduced (14, 0), juce::Justification::centredLeft);
}

void BandTable::mouseDown (const juce::MouseEvent& e)
{
    const int b = rowAt (e.getPosition());
    if (b >= 0 && onSelect)
        onSelect (b);
}

void BandTable::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int b = rowAt (e.getPosition());
    if (b < 0)
        return;
    auto set = [this, b] (const char* name, float v)
    {
        if (auto* p = processor.apvts.getParameter (params::bandId (b, name)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (v);
            p->endChangeGesture();
        }
    };
    const auto s = processor.readBandSettings (b);
    if (! s.on)
    {
        set ("act", 1.0f);
        set ("on", 1.0f);
    }
    else
        set ("act", s.act ? 0.0f : 1.0f); // bypass, do not delete
}
