#include "BandPopup.h"

namespace
{
juce::String formatFrequency (float hz)
{
    return hz >= 1000.0f ? juce::String (hz / 1000.0f, 2) + " kHz" : juce::String (hz, 2) + " Hz";
}

// First number in the text; NaN if there is none.
float parseNumber (const juce::String& text)
{
    const auto digits = text.retainCharacters ("0123456789.,-+").replaceCharacter (',', '.');
    if (! digits.containsAnyOf ("0123456789"))
        return std::numeric_limits<float>::quiet_NaN();
    return digits.getFloatValue();
}

float parseFrequency (const juce::String& text)
{
    const float v = parseNumber (text);
    return text.containsIgnoreCase ("k") ? v * 1000.0f : v;
}

juce::Path typeGlyph (int type, juce::Rectangle<float> r)
{
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), h = r.getHeight();
    juce::Path p;
    switch (type)
    {
        case params::Bell:
            p.startNewSubPath (x, y + h * 0.75f);
            p.cubicTo (x + w * 0.3f, y + h * 0.75f, x + w * 0.3f, y + h * 0.1f, x + w * 0.5f, y + h * 0.1f);
            p.cubicTo (x + w * 0.7f, y + h * 0.1f, x + w * 0.7f, y + h * 0.75f, x + w, y + h * 0.75f);
            break;
        case params::LowShelf:
            p.startNewSubPath (x, y + h * 0.1f);
            p.lineTo (x + w * 0.2f, y + h * 0.1f);
            p.cubicTo (x + w * 0.45f, y + h * 0.1f, x + w * 0.55f, y + h * 0.8f, x + w * 0.8f, y + h * 0.8f);
            p.lineTo (x + w, y + h * 0.8f);
            break;
        case params::HighShelf:
            p.startNewSubPath (x, y + h * 0.8f);
            p.lineTo (x + w * 0.2f, y + h * 0.8f);
            p.cubicTo (x + w * 0.45f, y + h * 0.8f, x + w * 0.55f, y + h * 0.1f, x + w * 0.8f, y + h * 0.1f);
            p.lineTo (x + w, y + h * 0.1f);
            break;
        case params::LowCut:
            p.startNewSubPath (x, y + h);
            p.cubicTo (x + w * 0.3f, y + h, x + w * 0.3f, y + h * 0.15f, x + w * 0.6f, y + h * 0.15f);
            p.lineTo (x + w, y + h * 0.15f);
            break;
        case params::HighCut:
            p.startNewSubPath (x, y + h * 0.15f);
            p.lineTo (x + w * 0.4f, y + h * 0.15f);
            p.cubicTo (x + w * 0.7f, y + h * 0.15f, x + w * 0.7f, y + h, x + w, y + h);
            break;
        case params::Notch:
        default:
            p.startNewSubPath (x, y + h * 0.2f);
            p.lineTo (x + w * 0.36f, y + h * 0.2f);
            p.cubicTo (x + w * 0.46f, y + h * 0.2f, x + w * 0.45f, y + h, x + w * 0.5f, y + h);
            p.cubicTo (x + w * 0.55f, y + h, x + w * 0.54f, y + h * 0.2f, x + w * 0.64f, y + h * 0.2f);
            p.lineTo (x + w, y + h * 0.2f);
            break;
    }
    return p;
}
} // namespace

//==============================================================================
// Row of filter type icons.
class BandPopup::TypeStrip : public juce::Component, public juce::TooltipClient
{
public:
    explicit TypeStrip (BandPopup& o) : owner (o) {}

    void paint (juce::Graphics& g) override
    {
        const int current = (int) owner.processor.apvts.getRawParameterValue (params::bandId (owner.band, "type"))->load();
        const float cellW = (float) getWidth() / (float) params::typeNames.size();
        for (int t = 0; t < params::typeNames.size(); ++t)
        {
            auto cell = juce::Rectangle<float> (cellW * (float) t, 0.0f, cellW, (float) getHeight()).reduced (2.0f);
            const bool active = t == current;
            if (active || t == hovered)
            {
                g.setColour (active ? theme::bandColour (owner.band).withAlpha (0.18f) : theme::panelEdge);
                g.fillRoundedRectangle (cell, 5.0f);
            }
            g.setColour (active ? theme::bandColour (owner.band) : (t == hovered ? theme::text : theme::textDim));
            g.strokePath (typeGlyph (t, cell.withSizeKeepingCentre (22.0f, 11.0f)),
                          juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHovered (typeAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHovered (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const int t = typeAt (e.position);
        if (t >= 0)
        {
            if (owner.onUserEdit) owner.onUserEdit();
            owner.setReal ("type", (float) t);
            owner.refresh();
        }
    }

    juce::String getTooltip() override { return hovered >= 0 ? params::typeNames[hovered] : juce::String(); }

private:
    int typeAt (juce::Point<float> p) const
    {
        const int t = (int) (p.x / ((float) getWidth() / (float) params::typeNames.size()));
        return juce::isPositiveAndBelow (t, params::typeNames.size()) ? t : -1;
    }
    void setHovered (int t) { if (t != hovered) { hovered = t; repaint(); } }

    BandPopup& owner;
    int hovered = -1;
};

//==============================================================================
// Small flat icon button: power (toggle) or close.
class BandPopup::IconToggle : public juce::Button
{
public:
    enum class Kind { power, solo, close };
    IconToggle (Kind k) : juce::Button ({}), kind (k) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    juce::Colour onColour = theme::accent;

    void paintButton (juce::Graphics& g, bool highlighted, bool) override
    {
        auto area = getLocalBounds().toFloat().reduced (1.0f);
        if (highlighted)
        {
            g.setColour (theme::panelEdge);
            g.fillRoundedRectangle (area, 5.0f);
        }
        const bool on = kind != Kind::close && getToggleState();
        g.setColour (on ? onColour : (highlighted ? theme::text : theme::textDim));

        const auto c = area.getCentre();
        juce::Path p;
        if (kind == Kind::close)
        {
            p.startNewSubPath (c.x - 4.5f, c.y - 4.5f); p.lineTo (c.x + 4.5f, c.y + 4.5f);
            p.startNewSubPath (c.x + 4.5f, c.y - 4.5f); p.lineTo (c.x - 4.5f, c.y + 4.5f);
        }
        else if (kind == Kind::solo)
        {
            // headphones: head band and two ear cups
            p.addCentredArc (c.x, c.y + 1.0f, 6.0f, 6.0f, 0.0f, -juce::MathConstants<float>::halfPi, juce::MathConstants<float>::halfPi, true);
            p.addRoundedRectangle (c.x - 8.0f, c.y + 1.0f, 4.0f, 6.5f, 1.5f);
            p.addRoundedRectangle (c.x + 4.0f, c.y + 1.0f, 4.0f, 6.5f, 1.5f);
        }
        else
        {
            p.addCentredArc (c.x, c.y + 0.5f, 6.0f, 6.0f, 0.0f, 0.6f, juce::MathConstants<float>::twoPi - 0.6f, true);
            p.startNewSubPath (c.x, c.y - 7.0f); p.lineTo (c.x, c.y - 0.5f);
        }
        g.strokePath (p, juce::PathStrokeType (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

private:
    Kind kind;
};

//==============================================================================
BandPopup::BandPopup (AirEqAudioProcessor& p) : processor (p)
{
    powerButton = std::make_unique<IconToggle> (IconToggle::Kind::power);
    soloButton = std::make_unique<IconToggle> (IconToggle::Kind::solo);
    closeButton = std::make_unique<IconToggle> (IconToggle::Kind::close);
    typeStrip = std::make_unique<TypeStrip> (*this);

    powerButton->setTooltip ("Bypass this band (it stays in place, just switched off)");
    soloButton->setTooltip ("Listen to this band only (the frequencies it works on)");
    closeButton->setTooltip ("Delete this band");
    powerButton->onClick = [this]
    {
        if (onUserEdit) onUserEdit();
        setReal ("act", powerButton->getToggleState() ? 0.0f : 1.0f);
        refresh();
    };
    soloButton->onClick = [this]
    {
        processor.soloBand.store (processor.soloBand.load() == band ? -1 : band);
        refresh();
    };
    closeButton->onClick = [this]
    {
        if (onUserEdit) onUserEdit();
        setReal ("on", 0.0f); // delete the band; the display hides the popup
        if (onClose) onClose();
    };

    styleField (freqField);
    styleField (gainField);
    styleField (qField);

    freqField.setFont (theme::mono (14.0f));
    freqField.setTooltip ("Frequency (click to type, e.g. 2.5k)");
    gainField.setTooltip ("Gain in dB (click to type)");
    qField.setTooltip ("Q (click to type)");

    freqField.onEditorShow = [this]
    {
        if (auto* e = freqField.getCurrentTextEditor())
        {
            e->setText (juce::String (processor.apvts.getRawParameterValue (params::bandId (band, "freq"))->load(), 2), false);
            e->selectAll();
        }
    };
    gainField.onEditorShow = [this]
    {
        if (auto* e = gainField.getCurrentTextEditor())
        {
            e->setText (juce::String (processor.apvts.getRawParameterValue (params::bandId (band, "gain"))->load(), 2), false);
            e->selectAll();
        }
    };
    qField.onEditorShow = [this]
    {
        if (auto* e = qField.getCurrentTextEditor())
        {
            e->setText (juce::String (processor.apvts.getRawParameterValue (params::bandId (band, "q"))->load(), 3), false);
            e->selectAll();
        }
    };
    freqField.onTextChange = [this] { commitFrequency(); };
    gainField.onTextChange = [this] { commitGain(); };
    qField.onTextChange = [this] { commitQ(); };

    slopeBox.addItemList (params::slopeNames, 1);
    slopeBox.setJustificationType (juce::Justification::centredLeft);

    addAndMakeVisible (*powerButton);
    addAndMakeVisible (*soloButton);
    addAndMakeVisible (*closeButton);
    addAndMakeVisible (freqField);
    addAndMakeVisible (gainField);
    addAndMakeVisible (slopeBox);
    addAndMakeVisible (qField);
    addAndMakeVisible (*typeStrip);

    setSize (popupWidth, popupHeight);
    setBand (0);
}

BandPopup::~BandPopup()
{
    processor.soloBand.store (-1);
    slopeAttachment.reset();
}

void BandPopup::styleField (juce::Label& l)
{
    l.setEditable (true, true, false);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (theme::mono (12.5f));
    l.setColour (juce::Label::textColourId, theme::text);
    l.setColour (juce::Label::backgroundColourId, theme::background);
    l.setColour (juce::Label::outlineColourId, theme::panelEdge);
    l.setColour (juce::Label::backgroundWhenEditingColourId, theme::background);
    l.setColour (juce::Label::outlineWhenEditingColourId, theme::accent);
    l.setMouseCursor (juce::MouseCursor::IBeamCursor);
}

void BandPopup::setBand (int b)
{
    band = juce::jlimit (0, params::numBands - 1, b);
    if (processor.soloBand.load() != band)
        processor.soloBand.store (-1); // one band at a time: another band takes the solo off
    slopeAttachment.reset();
    slopeAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (processor.apvts, params::bandId (band, "slope"), slopeBox);
    powerButton->onColour = soloButton->onColour = theme::bandColour (band);
    refresh();
    repaint();
}

void BandPopup::setReal (const char* name, float value)
{
    if (auto* p = processor.apvts.getParameter (params::bandId (band, name)))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }
}

void BandPopup::commitFrequency()
{
    const float v = parseFrequency (freqField.getText());
    if (std::isfinite (v) && v > 0.0f)
    {
        if (onUserEdit) onUserEdit();
        setReal ("freq", v);
    }
    refresh();
}

void BandPopup::commitGain()
{
    const float v = parseNumber (gainField.getText());
    if (std::isfinite (v))
    {
        if (onUserEdit) onUserEdit();
        setReal ("gain", v);
    }
    refresh();
}

void BandPopup::commitQ()
{
    const float v = parseNumber (qField.getText());
    if (std::isfinite (v) && v > 0.0f)
    {
        if (onUserEdit) onUserEdit();
        setReal ("q", v);
    }
    refresh();
}

void BandPopup::refresh()
{
    auto get = [this] (const char* name) { return processor.apvts.getRawParameterValue (params::bandId (band, name))->load(); };

    const int type = (int) get ("type");
    powerButton->setToggleState (get ("act") > 0.5f, juce::dontSendNotification);
    soloButton->setToggleState (processor.soloBand.load() == band, juce::dontSendNotification);

    if (! freqField.isBeingEdited()) freqField.setText (formatFrequency (get ("freq")), juce::dontSendNotification);
    if (! gainField.isBeingEdited()) gainField.setText (juce::String::formatted ("%+.2f dB", (double) get ("gain")), juce::dontSendNotification);
    if (! qField.isBeingEdited())    qField.setText ("Q " + juce::String (get ("q"), 3), juce::dontSendNotification);

    const bool hasGain = params::isGainType (type);
    const bool isCut = type == params::LowCut || type == params::HighCut;
    gainField.setVisible (hasGain);
    slopeBox.setVisible (isCut);

    typeStrip->repaint();
    repaint();
}

void BandPopup::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().reduced (1.0f);
    juce::DropShadow (juce::Colours::black.withAlpha (0.45f), 10, { 0, 3 }).drawForRectangle (g, getLocalBounds().reduced (4));
    g.setColour (theme::panel);
    g.fillRoundedRectangle (area, 8.0f);
    g.setColour (theme::bandColour (band).withAlpha (0.55f));
    g.drawRoundedRectangle (area, 8.0f, 1.0f);
}

void BandPopup::visibilityChanged()
{
    if (! isVisible())
        processor.soloBand.store (-1); // popup closed (or band deleted): the solo goes off with it
}

void BandPopup::resized()
{
    auto r = getLocalBounds().reduced (10, 10);
    auto row1 = r.removeFromTop (24);
    powerButton->setBounds (row1.removeFromLeft (24));
    closeButton->setBounds (row1.removeFromRight (24));
    soloButton->setBounds (row1.removeFromRight (24));
    row1.reduce (6, 0);
    freqField.setBounds (row1);

    r.removeFromTop (6);
    auto row2 = r.removeFromTop (24);
    const int half = (row2.getWidth() - 8) / 2;
    auto left = row2.removeFromLeft (half);
    gainField.setBounds (left);
    slopeBox.setBounds (left);
    row2.removeFromLeft (8);
    qField.setBounds (row2);

    r.removeFromTop (6);
    typeStrip->setBounds (r.removeFromTop (30));
}
