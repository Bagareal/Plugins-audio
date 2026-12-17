#include "PluginEditor.h"

AirEqAudioProcessorEditor::AirEqAudioProcessorEditor (AirEqAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), display (p), table (p), bandPanel (p), airPanel (p)
{
    setLookAndFeel (&lookAndFeel);

    display.onSelect = [this] (int b) { selectBand (b); };
    table.onSelect = [this] (int b) { selectBand (b); };

    addAndMakeVisible (display);
    addAndMakeVisible (table);
    addAndMakeVisible (bandPanel);
    addAndMakeVisible (airPanel);

    output.attach (processor.apvts, params::outGain);
    output.setCompact (true);
    addAndMakeVisible (output);

    // Start on the first band that is on, if any.
    for (int b = 0; b < params::numBands; ++b)
        if (processor.readBandSettings (b).on) { selectBand (b); break; }

    setSize (1200, 720);
    startTimerHz (30);
}

AirEqAudioProcessorEditor::~AirEqAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void AirEqAudioProcessorEditor::selectBand (int band)
{
    bandPanel.setBand (band);
    table.setSelected (band);
    display.setSelected (band);
}

void AirEqAudioProcessorEditor::timerCallback()
{
    display.updateAnalyzer();
    display.repaint();

    if (++timerTicks % 3 == 0)
    {
        table.repaint();
        bandPanel.refreshState();
        airPanel.refreshState();
    }
}

void AirEqAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (theme::background);

    g.setColour (theme::text);
    g.setFont (theme::font (17.0f, true));
    g.drawText ("AIR EQ", 20, 0, 90, 56, juce::Justification::centredLeft);
    g.setColour (theme::textDim);
    g.setFont (theme::font (10.0f));
    g.drawText ("DYNAMIC EQ + AIR SATURATION", 104, 0, 240, 56, juce::Justification::centredLeft);

    g.setFont (theme::font (11.0f));
    g.drawText ("Oversampling 2x", getWidth() - 330, 0, 120, 56, juce::Justification::centredRight);

    g.setColour (theme::panelEdge);
    g.fillRect (0, 56, getWidth(), 1);
}

void AirEqAudioProcessorEditor::resized()
{
    output.setBounds (getWidth() - 190, 2, 170, 52);
    table.setBounds (16, 72, 304, 400);
    display.setBounds (336, 72, 848, 400);
    bandPanel.setBounds (16, 488, 784, 216);
    airPanel.setBounds (816, 488, 368, 216);
}
