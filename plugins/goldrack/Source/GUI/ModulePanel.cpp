#include "ModulePanel.h"

namespace
{
constexpr int leftWidth = 236;   // selector column
constexpr int margin = 14;
constexpr int titleHeight = 34;
} // namespace

ModulePanel::ModulePanel (GoldRackProcessor& p) : processor (p)
{
    buildPages();
    resetButton.setTooltip ("Reset this module to its default settings");
    resetButton.onClick = [this]
    {
        if (beforeReset) beforeReset();
        processor.presets.resetParameters (params::moduleParamIds (current));
    };
    addAndMakeVisible (resetButton);
    setModule (params::Eq);
}

void ModulePanel::buildPages()
{
    using namespace params;
    auto& s = processor.apvts;
    auto knob = [&s] (Page& pg, const char* id, const char* name) { return pg.knobs.add (new GoldKnob (s, id, name)); };
    auto toggle = [&s] (Page& pg, const char* id, const char* text) { pg.toggles.add (new ParamToggle (s, id, text)); };

    for (auto& pg : pages)
        pg = std::make_unique<Page>();

    { auto& pg = page (Eq);
      pg.caption = "COLOR";
      pg.choice = std::make_unique<ChoiceGroup> (s, eqColor, colorShortNames, 2);
      pg.extra = std::make_unique<GoldKnob> (s, eqSat, "Color sat");
      knob (pg, eqHpf, "HPF"); knob (pg, eqLow, "Low"); knob (pg, eqMid, "Mid");
      knob (pg, eqMidFreq, "Mid freq"); knob (pg, eqHigh, "High"); knob (pg, eqAir, "Air"); }

    { auto& pg = page (Sat);
      pg.caption = "MODE";
      pg.choice = std::make_unique<ChoiceGroup> (s, satMode, juce::StringArray { "Vintage", "Modern" }, 2);
      pg.extra = std::make_unique<GoldKnob> (s, satMix, "Mix");
      knob (pg, satDrive, "Drive"); knob (pg, satTone, "Tone"); knob (pg, satOut, "Output"); }

    { auto& pg = page (DeEss);
      pg.caption = "MODE";
      pg.choice = std::make_unique<ChoiceGroup> (s, desMode, juce::StringArray { "Split", "Wide" }, 2);
      toggle (pg, desListen, "Listen"); toggle (pg, desSc, "Sidechain");
      pg.extra = std::make_unique<GoldKnob> (s, desRange, "Range");
      knob (pg, desFreq, "Freq"); knob (pg, desThresh, "Thresh"); }

    { auto& pg = page (DePlose);
      pg.caption = "MONITOR";
      toggle (pg, dplListen, "Listen");
      pg.extra = std::make_unique<GoldKnob> (s, dplRange, "Range");
      knob (pg, dplFreq, "Freq"); knob (pg, dplThresh, "Thresh"); }

    { auto& pg = page (Comp);
      pg.caption = "OPTIONS";
      toggle (pg, cmpAuto, "Auto release"); toggle (pg, cmpSc, "Sidechain");
      auto* adv = new LedButton ("Advanced");
      adv->setClickingTogglesState (true);
      adv->setTooltip ("Show attack, release and ratio");
      pg.toggles.add (adv);
      pg.advancedButton = adv;
      pg.extra = std::make_unique<GoldKnob> (s, cmpGate, "Gate");
      knob (pg, cmpAmount, "Comp"); knob (pg, cmpOut, "Output");
      pg.advanced.add (knob (pg, cmpAttack, "Attack"));
      pg.advanced.add (knob (pg, cmpRelease, "Release"));
      pg.advanced.add (knob (pg, cmpRatio, "Ratio"));
      auto* pgPtr = &pg;
      adv->onClick = [pgPtr] { pgPtr->resized(); }; }

    for (auto& pg : pages)
    {
        if (pg->choice) pg->addAndMakeVisible (*pg->choice);
        for (auto* t : pg->toggles) pg->addAndMakeVisible (t);
        if (pg->extra) pg->addAndMakeVisible (*pg->extra);
        for (auto* k : pg->knobs) pg->addAndMakeVisible (k);
        addChildComponent (*pg);
    }
}

void ModulePanel::setModule (int module)
{
    current = juce::jlimit (0, params::numModules - 1, module);
    for (int m = 0; m < params::numModules; ++m)
        page (m).setVisible (m == current);
    refreshState();
    repaint();
}

void ModulePanel::refreshState()
{
    auto& comp = page (params::Comp);
    const bool autoRel = processor.apvts.getRawParameterValue (params::cmpAuto)->load() > 0.5f;
    if (comp.advanced.size() > 1)
        comp.advanced[1]->setEnabled (! autoRel);
    const bool clean = (int) processor.apvts.getRawParameterValue (params::eqColor)->load() == params::Clean;
    if (auto* sat = page (params::Eq).extra.get())
        sat->setEnabled (! clean);
}

void ModulePanel::paint (juce::Graphics& g)
{
    theme::drawPlate (g, getLocalBounds().toFloat().reduced (0.5f), 8.0f);

    // divider between the selector column and the knobs
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRect (leftWidth, 12, 1, getHeight() - 24);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.fillRect (leftWidth + 1, 12, 1, getHeight() - 24);

    g.setColour (theme::accent);
    g.setFont (theme::font (14.0f, true));
    g.drawText (juce::String (params::moduleName (current)).toUpperCase(), leftWidth + 20, 8, 300, 22, juce::Justification::centredLeft);
}

void ModulePanel::resized()
{
    for (auto& pg : pages)
        pg->setBounds (getLocalBounds());
    resetButton.setBounds (getWidth() - 40, 9, 28, 24);
    resetButton.toFront (false);
}

//==============================================================================
void ModulePanel::Page::paint (juce::Graphics& g)
{
    g.setColour (theme::textFaint);
    g.setFont (theme::font (11.0f, true));
    g.drawText (caption, margin, 10, leftWidth - 2 * margin, 16, juce::Justification::centredLeft);
}

void ModulePanel::Page::resized()
{
    // Left column
    auto left = juce::Rectangle<int> (margin, 30, leftWidth - 2 * margin, getHeight() - 30 - 8);
    if (choice)
        choice->setBounds (left.removeFromTop (choice->preferredHeight()));
    if (! toggles.isEmpty())
    {
        if (choice) left.removeFromTop (8);
        const int cols = 2, gap = 5, rowH = 26;
        const int w = (left.getWidth() - gap) / cols;
        const int rows = (toggles.size() + cols - 1) / cols;
        auto area = left.removeFromTop (rows * rowH + (rows - 1) * gap);
        for (int i = 0; i < toggles.size(); ++i)
            toggles[i]->setBounds (area.getX() + (i % cols) * (w + gap), area.getY() + (i / cols) * (rowH + gap), w, rowH);
    }
    if (extra)
        extra->setBounds (left.getX(), getHeight() - 8 - GoldKnob::preferredHeight, GoldKnob::preferredWidth + 8, GoldKnob::preferredHeight);

    // Right: main knobs in one row
    const bool showAdvanced = advancedButton == nullptr || advancedButton->getToggleState();
    auto right = juce::Rectangle<int> (leftWidth + 16, titleHeight + 6, getWidth() - leftWidth - 32, getHeight() - titleHeight - 14);
    int count = 0;
    for (auto* k : knobs)
        if (showAdvanced || ! advanced.contains (k)) ++count;
    const int cell = juce::jlimit (90, 122, count > 0 ? right.getWidth() / std::max (count, 6) : 100);
    int x = right.getX();
    const int y = right.getCentreY() - GoldKnob::preferredHeight / 2;
    for (auto* k : knobs)
    {
        const bool visible = showAdvanced || ! advanced.contains (k);
        k->setVisible (visible);
        if (! visible) continue;
        k->setBounds (x + (cell - GoldKnob::preferredWidth - 8) / 2, y, GoldKnob::preferredWidth + 8, GoldKnob::preferredHeight);
        x += cell;
    }
}
