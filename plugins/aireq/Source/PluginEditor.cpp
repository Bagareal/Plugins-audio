#include "PluginEditor.h"

AirEqAudioProcessorEditor::AirEqAudioProcessorEditor (AirEqAudioProcessor& p)
    : AudioProcessorEditor (&p), processor (p), display (p), table (p), bandPanel (p), airPanel (p),
      presetBar (p, [this] { markUserEdit(); })
{
    setLookAndFeel (&lookAndFeel);

    display.onSelect = [this] (int b) { selectBand (b); };
    display.onUserEdit = [this] { markUserEdit(); };
    presetBar.afterStateJump = [this] { afterUndoRedo(); };
    table.onSelect = [this] (int b) { selectBand (b); };
    bandPanel.beforeReset = [this] { markUserEdit(); };
    airPanel.beforeReset = [this] { markUserEdit(); };

    addAndMakeVisible (display);
    addAndMakeVisible (table);
    addAndMakeVisible (bandPanel);
    addAndMakeVisible (airPanel);
    addAndMakeVisible (presetBar);
    addAndMakeVisible (updateButton);

    output.attach (processor.apvts, params::outGain);
    output.setCompact (true);
    addAndMakeVisible (output);

    // Any click inside the window counts as a user edit for undo.
    addMouseListener (this, true);
    setWantsKeyboardFocus (true);

    for (int b = 0; b < params::numBands; ++b)
        if (processor.readBandSettings (b).on) { selectBand (b); break; }

    lastStable = processor.presets.captureValues();

    addChildComponent (dialog);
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

void AirEqAudioProcessorEditor::mouseDown (const juce::MouseEvent&)
{
    markUserEdit();
}

void AirEqAudioProcessorEditor::afterUndoRedo()
{
    lastStable = processor.presets.captureValues();
    userTouched = false;
    presetBar.refresh();
}

bool AirEqAudioProcessorEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    const bool cmd = mods.isCommandDown();

    if (cmd && (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z'))
    {
        if (mods.isShiftDown() ? processor.redo() : processor.undo())
            afterUndoRedo();
        return true;
    }
    if (cmd && (key.getKeyCode() == 'Y' || key.getKeyCode() == 'y'))
    {
        if (processor.redo())
            afterUndoRedo();
        return true;
    }
    if (key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
    {
        markUserEdit();
        if (auto* on = processor.apvts.getParameter (params::bandId (bandPanel.getBand(), "on")))
        {
            on->beginChangeGesture();
            on->setValueNotifyingHost (0.0f);
            on->endChangeGesture();
        }
        return true;
    }
    return false; // everything else (space bar, transport keys...) goes to the host
}

void AirEqAudioProcessorEditor::timerCallback()
{
    display.updateAnalyzer();
    display.refreshPopup();
    display.repaint();

    if (++timerTicks % 3 != 0)
        return;

    table.repaint();
    bandPanel.refreshState();
    airPanel.refreshState();
    presetBar.refresh();

    // Commit an undo step when a user edit is finished (mouse released).
    if (juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        return;
    auto now = processor.presets.captureValues();
    if (now != lastStable)
    {
        if (userTouched)
            processor.pushUndoSnapshot (lastStable);
        userTouched = false;
        lastStable = std::move (now);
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
    g.drawText ("DYNAMIC EQ + AIR SATURATION", 98, 0, 220, 56, juce::Justification::centredLeft);

    g.setColour (theme::panelEdge);
    g.fillRect (0, 56, getWidth(), 1);
}

void AirEqAudioProcessorEditor::resized()
{
    presetBar.setBounds (262, 13, PresetBar::preferredWidth, 30);
    output.setBounds (getWidth() - 180, 2, 170, 52);
    updateButton.setBounds (getWidth() - 180 - 12 - UpdateButton::preferredWidth, 13, UpdateButton::preferredWidth, 30);
    table.setBounds (16, 72, 304, 400);
    display.setBounds (336, 72, 848, 400);
    bandPanel.setBounds (16, 488, 784, 216);
    airPanel.setBounds (816, 488, 368, 216);
    dialog.setBounds (getLocalBounds());
}
