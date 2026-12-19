#include "Panels.h"

//==============================================================================
Knob::Knob (const juce::String& name, juce::Colour colour)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    slider.setMouseDragSensitivity (220);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    slider.onValueChange = [this] { refreshValue(); };
    addAndMakeVisible (slider);

    nameLabel.setText (name.toUpperCase(), juce::dontSendNotification);
    nameLabel.setFont (theme::font (10.0f));
    nameLabel.setColour (juce::Label::textColourId, theme::textDim);
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (nameLabel);

    valueLabel.setFont (theme::mono (12.0f));
    valueLabel.setColour (juce::Label::textColourId, theme::text);
    valueLabel.setJustificationType (juce::Justification::centred);
    valueLabel.setEditable (false, true, false); // double-click to type a value
    valueLabel.onTextChange = [this]
    {
        slider.setValue (slider.getValueFromText (valueLabel.getText()), juce::sendNotificationSync);
        refreshValue();
    };
    addAndMakeVisible (valueLabel);
}

void Knob::attach (juce::AudioProcessorValueTreeState& apvts, const juce::String& paramId)
{
    attachment.reset();
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
    parameter = apvts.getParameter (paramId);
    if (auto* p = parameter)
    {
        slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.onAltClick = [p]
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->getDefaultValue());
            p->endChangeGesture();
        };
    }
    refreshValue();
}

void Knob::refreshValue()
{
    valueLabel.setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification);
}

void Knob::setEnabledLook (bool enabled)
{
    slider.setEnabled (enabled);
    valueLabel.setEnabled (enabled);
    setAlpha (enabled ? 1.0f : 0.4f);
}

void Knob::resized()
{
    auto area = getLocalBounds();
    if (compact)
    {
        slider.setBounds (area.removeFromLeft (area.getHeight()).reduced (4));
        nameLabel.setJustificationType (juce::Justification::bottomLeft);
        valueLabel.setJustificationType (juce::Justification::topLeft);
        nameLabel.setBounds (area.removeFromTop (area.getHeight() / 2));
        valueLabel.setBounds (area);
        return;
    }
    valueLabel.setBounds (area.removeFromBottom (18));
    nameLabel.setBounds (area.removeFromBottom (16));
    slider.setBounds (area.reduced (2));
}

//==============================================================================
static void setupCombo (juce::ComboBox& box, const juce::StringArray& items)
{
    box.addItemList (items, 1);
    box.setJustificationType (juce::Justification::centredLeft);
}

static void paintPanel (juce::Graphics& g, juce::Rectangle<float> area)
{
    g.setColour (theme::panel);
    g.fillRoundedRectangle (area, 10.0f);
    g.setColour (theme::panelEdge);
    g.drawRoundedRectangle (area.reduced (0.5f), 10.0f, 1.0f);
}

BandPanel::BandPanel (AirEqAudioProcessor& p) : processor (p)
{
    title.setFont (theme::font (14.0f, true));
    addAndMakeVisible (title);

    setupCombo (typeBox, params::typeNames);
    setupCombo (slopeBox, params::slopeNames);
    setupCombo (placeBox, params::placementNames);
    for (auto* c : { &typeBox, &slopeBox, &placeBox })
        addAndMakeVisible (c);

    onButton.setColour (juce::ToggleButton::tickColourId, theme::accent);
    dynButton.setColour (juce::ToggleButton::tickColourId, theme::dynamic);
    addAndMakeVisible (onButton);
    addAndMakeVisible (dynButton);
    scButton.setColour (juce::ToggleButton::tickColourId, theme::dynamic);
    scButton.setTooltip ("Detect this band's dynamics from the sidechain input instead of its own signal. "
                         "Choose the source track in the host (in Logic: the Side Chain menu in the plugin header).");
    addAndMakeVisible (scButton);

    // "On" shows whether the band is running. Clicking it bypasses / enables the band; it never deletes it.
    onButton.setTooltip ("Bypass or enable this band");
    onButton.onClick = [this]
    {
        if (beforeReset) beforeReset();
        const auto s = processor.readBandSettings (currentBand);
        auto set = [this] (const char* name, float v)
        {
            if (auto* par = processor.apvts.getParameter (params::bandId (currentBand, name)))
            {
                par->beginChangeGesture();
                par->setValueNotifyingHost (v);
                par->endChangeGesture();
            }
        };
        if (! s.on) { set ("act", 1.0f); set ("on", 1.0f); }
        else        set ("act", s.act ? 0.0f : 1.0f);
    };

    for (auto* k : { &freq, &gain, &q, &thresh, &range, &attack, &release })
        addAndMakeVisible (k);

    resetButton.setTooltip ("Reset this band to default");
    resetButton.onClick = [this]
    {
        if (beforeReset) beforeReset();
        juce::StringArray ids;
        for (auto* n : { "type", "freq", "gain", "q", "slope", "place", "dyn", "sc", "act", "thresh", "range", "attack", "release" })
            ids.add (params::bandId (currentBand, n));
        processor.presets.resetParameters (ids);
    };
    addAndMakeVisible (resetButton);

    setBand (0);
}

void BandPanel::setBand (int band)
{
    if (band == currentBand)
        return;
    currentBand = band;

    auto& apvts = processor.apvts;
    auto id = [band] (const char* n) { return params::bandId (band, n); };

    scAtt.reset(); dynAtt.reset(); typeAtt.reset(); slopeAtt.reset(); placeAtt.reset();
    scAtt = std::make_unique<ButtonAtt> (apvts, id ("sc"), scButton);
    dynAtt = std::make_unique<ButtonAtt> (apvts, id ("dyn"), dynButton);
    typeAtt = std::make_unique<ComboAtt> (apvts, id ("type"), typeBox);
    slopeAtt = std::make_unique<ComboAtt> (apvts, id ("slope"), slopeBox);
    placeAtt = std::make_unique<ComboAtt> (apvts, id ("place"), placeBox);

    freq.attach (apvts, id ("freq"));
    gain.attach (apvts, id ("gain"));
    q.attach (apvts, id ("q"));
    thresh.attach (apvts, id ("thresh"));
    range.attach (apvts, id ("range"));
    attack.attach (apvts, id ("attack"));
    release.attach (apvts, id ("release"));

    const auto colour = theme::bandColour (band);
    title.setText ("BAND " + juce::String (band + 1), juce::dontSendNotification);
    title.setColour (juce::Label::textColourId, colour);
    for (auto* k : { &freq, &gain, &q })
        k->slider.setColour (juce::Slider::rotarySliderFillColourId, colour);
    onButton.setColour (juce::ToggleButton::tickColourId, colour);

    refreshState();
    repaint();
}

void BandPanel::refreshState()
{
    const auto s = processor.readBandSettings (currentBand);
    const bool gainType = params::isGainType (s.type);
    const bool cut = s.type == params::LowCut || s.type == params::HighCut;

    gain.setEnabledLook (gainType);
    slopeBox.setEnabled (cut);
    slopeBox.setAlpha (cut ? 1.0f : 0.4f);
    dynButton.setEnabled (gainType);
    dynButton.setAlpha (gainType ? 1.0f : 0.4f);

    onButton.setToggleState (s.running(), juce::dontSendNotification);
    scButton.setEnabled (gainType && s.dyn);
    scButton.setAlpha (gainType && s.dyn ? 1.0f : 0.4f);

    const bool dynControls = gainType && s.dyn;
    for (auto* k : { &thresh, &range, &attack, &release })
        k->setEnabledLook (dynControls);
}

void BandPanel::paint (juce::Graphics& g)
{
    paintPanel (g, getLocalBounds().toFloat());
    g.setColour (theme::panelEdge);
    g.fillRect (338, 62, 1, getHeight() - 80);
}

void BandPanel::resized()
{
    auto top = getLocalBounds().reduced (18, 14).removeFromTop (28);
    title.setBounds (top.removeFromLeft (80));
    typeBox.setBounds (top.removeFromLeft (120).reduced (0, 1));
    top.removeFromLeft (8);
    slopeBox.setBounds (top.removeFromLeft (110).reduced (0, 1));
    top.removeFromLeft (8);
    placeBox.setBounds (top.removeFromLeft (96).reduced (0, 1));
    onButton.setBounds (top.removeFromRight (80));
    top.removeFromRight (10);
    resetButton.setBounds (top.removeFromRight (28).withSizeKeepingCentre (28, 28));

    const int kw = 80, kh = 112, ky = 70;
    int x = 18;
    for (auto* k : { &freq, &gain, &q })
    {
        k->setBounds (x, ky, kw, kh);
        x += kw + 24;
    }

    dynButton.setBounds (360, 62 - 4, 110, 24);
    scButton.setBounds (474, 62 - 4, 110, 24);
    x = 352;
    for (auto* k : { &thresh, &range, &attack, &release })
    {
        k->setBounds (x, ky + 14, kw - 6, kh - 14);
        x += kw + 26;
    }
}

//==============================================================================
AirPanel::AirPanel (AirEqAudioProcessor& p) : processor (p)
{
    title.setText ("AIR SATURATION", juce::dontSendNotification);
    title.setFont (theme::font (13.0f, true));
    title.setColour (juce::Label::textColourId, theme::air);
    addAndMakeVisible (title);

    onButton.setColour (juce::ToggleButton::tickColourId, theme::air);
    addAndMakeVisible (onButton);

    setupCombo (characterBox, params::characterNames);
    addAndMakeVisible (characterBox);

    setupCombo (oversamplingBox, params::oversamplingNames);
    oversamplingBox.setTooltip ("Oversampling of the saturator. Higher = fewer aliasing artefacts, more CPU and more latency. "
                                "Change it while the transport is stopped.");
    addAndMakeVisible (oversamplingBox);
    oversamplingLabel.setText ("OVERSAMPLING", juce::dontSendNotification);
    oversamplingLabel.setFont (theme::font (10.0f));
    oversamplingLabel.setColour (juce::Label::textColourId, theme::textDim);
    addAndMakeVisible (oversamplingLabel);

    auto& apvts = processor.apvts;
    osAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, params::airOs, oversamplingBox);
    onAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, params::airOn, onButton);
    charAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, params::airChar, characterBox);

    resetButton.setTooltip ("Reset air saturation to default");
    resetButton.onClick = [this]
    {
        if (beforeReset) beforeReset();
        processor.presets.resetParameters ({ params::airFreq, params::airDrive, params::airTone, params::airMix, params::airChar, params::airOs });
    };
    addAndMakeVisible (resetButton);

    freq.attach (apvts, params::airFreq);
    drive.attach (apvts, params::airDrive);
    tone.attach (apvts, params::airTone);
    mix.attach (apvts, params::airMix);
    for (auto* k : { &freq, &drive, &tone, &mix })
        addAndMakeVisible (k);

    refreshState();
}

void AirPanel::refreshState()
{
    const bool on = processor.apvts.getRawParameterValue (params::airOn)->load() > 0.5f;
    for (auto* k : { &freq, &drive, &tone, &mix })
        k->setAlpha (on ? 1.0f : 0.5f);
}

void AirPanel::paint (juce::Graphics& g)
{
    paintPanel (g, getLocalBounds().toFloat());
}

void AirPanel::resized()
{
    auto top = getLocalBounds().reduced (18, 14).removeFromTop (28);
    title.setBounds (top.removeFromLeft (150));
    onButton.setBounds (top.removeFromRight (44));
    top.removeFromRight (10);
    resetButton.setBounds (top.removeFromRight (28).withSizeKeepingCentre (28, 28));
    top.removeFromRight (10);
    characterBox.setBounds (top.removeFromRight (96).reduced (0, 1));

    auto bottom = getLocalBounds().reduced (18, 0).removeFromBottom (32).withTrimmedBottom (6);
    oversamplingLabel.setBounds (bottom.removeFromLeft (92));
    oversamplingBox.setBounds (bottom.removeFromLeft (84).reduced (0, 2));

    const int kw = 76, kh = 108, ky = 66;
    int x = 18;
    for (auto* k : { &freq, &drive, &tone, &mix })
    {
        k->setBounds (x, ky, kw, kh);
        x += kw + 8;
    }
}
