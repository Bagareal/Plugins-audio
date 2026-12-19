#include "PluginEditor.h"

namespace
{
constexpr int timerHz = 30;
} // namespace

GoldRackEditor::Root::Root()
{
    // Brushed metal: dark base with fine horizontal streaks (generated once).
    metal = juce::Image (juce::Image::RGB, baseWidth, baseHeight, true);
    juce::Graphics g (metal);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1a1b1f), 0.0f, 0.0f, juce::Colour (0xff111215), 0.0f, (float) baseHeight, false));
    g.fillAll();
    juce::Random rng (7);
    for (int i = 0; i < 2600; ++i)
    {
        const float y = rng.nextFloat() * baseHeight;
        const float x = rng.nextFloat() * baseWidth;
        const float len = 40.0f + rng.nextFloat() * 260.0f;
        g.setColour ((rng.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.015f + rng.nextFloat() * 0.025f));
        g.drawHorizontalLine ((int) y, x, x + len);
    }
}

void GoldRackEditor::Root::paint (juce::Graphics& g)
{
    g.drawImageAt (metal, 0, 0);

    // Top light edge and outer frame
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine (1, 0.0f, (float) getWidth());
    g.setColour (juce::Colours::black);
    g.drawRect (getLocalBounds(), 1);

    for (auto p : { juce::Point<float> (9.0f, 9.0f), juce::Point<float> ((float) getWidth() - 9.0f, 9.0f),
                    juce::Point<float> (9.0f, (float) getHeight() - 9.0f), juce::Point<float> ((float) getWidth() - 9.0f, (float) getHeight() - 9.0f) })
        theme::drawScrew (g, p, 4.5f);

    // Logo
    g.setColour (theme::accent);
    g.setFont (theme::font (24.0f, true));
    g.drawText ("goldRack", 24, 8, 160, 28, juce::Justification::centredLeft);
    g.setColour (theme::textFaint);
    g.setFont (theme::font (9.5f, true).withExtraKerningFactor (0.3f));
    g.drawText ("VOCAL CHANNEL", 25, 35, 160, 12, juce::Justification::centredLeft);
}

//==============================================================================
GoldRackEditor::GoldRackEditor (GoldRackProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      presetBar (p, [this] { markUserEdit(); }),
      hqButton (p.apvts, params::hq, "HQ"),
      display (p), chain (p),
      inKnob (p.apvts, params::inGain, "Input"), outKnob (p.apvts, params::outGain, "Output"),
      panel (p)
{
    setLookAndFeel (&lookAndFeel);

    hqButton.setTooltip ("HQ: the whole chain runs at twice the sample rate (cleaner saturation and high EQ bands, "
                         "a few samples of latency). Off = Eco: lower CPU, no latency. Switch it while the transport is stopped.");

    presetBar.afterStateJump = [this] { afterUndoRedo(); };
    display.onUserEdit = [this] { markUserEdit(); };
    chain.onUserEdit = [this] { markUserEdit(); };
    chain.onSelect = [this] (int m) { selectModule (m); };
    panel.beforeReset = [this] { markUserEdit(); };

    for (auto* c : std::initializer_list<juce::Component*> { &presetBar, &hqButton, &updateButton, &display, &vuIn, &vuGr,
                                                             &chain, &inKnob, &outKnob, &panel })
        root.addAndMakeVisible (c);
    addAndMakeVisible (root);
    addChildComponent (dialog);

    vuIn.setLabel ("VU IN");
    selectModule (params::Eq);

    // Any click inside the window counts as a user edit for undo.
    addMouseListener (this, true);
    setWantsKeyboardFocus (true);
    lastStable = processor.presets.captureValues();

    setResizable (true, true);
    setResizeLimits (baseWidth * 7 / 10, baseHeight * 7 / 10, baseWidth * 3 / 2, baseHeight * 3 / 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);
    startTimerHz (timerHz);
}

GoldRackEditor::~GoldRackEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void GoldRackEditor::selectModule (int module)
{
    panel.setModule (module);
    chain.setSelected (module);
    display.setModule (module);
}

void GoldRackEditor::mouseDown (const juce::MouseEvent&)
{
    markUserEdit();
}

void GoldRackEditor::afterUndoRedo()
{
    lastStable = processor.presets.captureValues();
    userTouched = false;
    presetBar.refresh();
}

bool GoldRackEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() && (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z'))
    {
        if (mods.isShiftDown() ? processor.redo() : processor.undo())
            afterUndoRedo();
        return true;
    }
    if (mods.isCommandDown() && (key.getKeyCode() == 'Y' || key.getKeyCode() == 'y'))
    {
        if (processor.redo())
            afterUndoRedo();
        return true;
    }
    return false; // everything else (space bar, transport keys...) goes to the host
}

void GoldRackEditor::timerCallback()
{
    display.tick();
    chain.refresh();
    vuIn.push (processor.getInputRms(), (float) timerHz);

    const int m = panel.getModule();
    const int grModule = (m == params::DeEss || m == params::DePlose) ? m : params::Comp;
    vuGr.setLabel (juce::String ("GR ") + juce::String (params::moduleName (grModule)).toUpperCase());
    vuGr.push (processor.getGainReduction (grModule), (float) timerHz);

    if (++timerTicks % 3 != 0)
        return;
    presetBar.refresh();
    panel.refreshState();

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

void GoldRackEditor::resized()
{
    const float scale = (float) getWidth() / (float) baseWidth;
    const auto t = juce::AffineTransform::scale (scale);
    root.setBounds (0, 0, baseWidth, baseHeight);
    root.setTransform (t);
    dialog.setBounds (0, 0, baseWidth, baseHeight);
    dialog.setTransform (t);

    presetBar.setBounds (236, 16, PresetBar::preferredWidth, 30);
    hqButton.setBounds (842, 16, 58, 30);
    updateButton.setBounds (baseWidth - 20 - UpdateButton::preferredWidth, 16, UpdateButton::preferredWidth, 30);

    display.setBounds (20, 60, 830, 302);
    vuIn.setBounds (862, 60, 178, 147);
    vuGr.setBounds (862, 215, 178, 147);

    chain.setBounds (20, 374, 830, 72);
    inKnob.setBounds (868, 364, 80, GoldKnob::preferredHeight);
    outKnob.setBounds (954, 364, 80, GoldKnob::preferredHeight);

    panel.setBounds (20, 462, baseWidth - 40, baseHeight - 462 - 18);
}
