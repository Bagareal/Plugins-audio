#include "ChainStrip.h"

namespace
{
constexpr float gap = 8.0f;
juce::Rectangle<float> ledArea (juce::Rectangle<float> card) { return { card.getX() + 6.0f, card.getY() + 6.0f, 22.0f, 22.0f }; }
} // namespace

ChainStrip::ChainStrip (GoldRackProcessor& p) : processor (p)
{
    setTooltip ("Click: show the controls. LED: on/off. Drag left or right: change the processing order.");
    refresh();
}

void ChainStrip::refresh()
{
    if (! dragActive)
        order = params::decodeOrder ((int) processor.apvts.getRawParameterValue (params::order)->load());
    repaint();
}

juce::Rectangle<float> ChainStrip::cardBounds (int slot) const
{
    const float w = ((float) getWidth() - gap * (float) (params::numModules - 1)) / (float) params::numModules;
    return { (float) slot * (w + gap), 0.0f, w, (float) getHeight() };
}

int ChainStrip::slotAt (float x) const
{
    const float w = ((float) getWidth() + gap) / (float) params::numModules;
    return juce::jlimit (0, params::numModules - 1, (int) (x / w));
}

juce::String ChainStrip::subtitle (int module, const dsp::ChainSettings& s) const
{
    switch (module)
    {
        case params::Eq:      return params::colorNames[s.eq.color];
        case params::Sat:     return juce::String (s.sat.mode == params::Modern ? "Modern " : "Vintage ") + juce::String (s.sat.driveDb, 1) + " dB";
        case params::DeEss:   return juce::String (s.deEss.mode == params::Split ? "Split" : "Wide") + (s.deEss.listen ? "  LISTEN" : "");
        case params::DePlose: return s.dePlose.listen ? "LISTEN" : juce::String (juce::roundToInt (s.dePlose.freq)) + " Hz";
        case params::Comp:    return "Comp " + juce::String (s.comp.amount, 1) + (s.comp.gateDb >= params::gateOffBelow ? "  gate" : "");
        default:              return {};
    }
}

void ChainStrip::paintCard (juce::Graphics& g, int module, juce::Rectangle<float> r, bool lifted)
{
    const auto s = processor.readSettings();
    const bool on = s.on[(size_t) module];
    const bool sel = module == selected;

    if (lifted)
    {
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (r.translated (0.0f, 4.0f), 7.0f);
    }
    theme::drawPlate (g, r.reduced (0.5f), 7.0f, sel ? juce::Colour (0xff221f17) : theme::panel);
    if (sel)
    {
        g.setColour (theme::accent);
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.2f);
    }

    theme::drawLed (g, ledArea (r).getCentre(), 4.0f, on);
    g.setColour (on ? theme::text : theme::textDim);
    g.setFont (theme::font (14.0f, true));
    g.drawText (params::moduleName (module), r.withTrimmedLeft (32.0f).withHeight (34.0f), juce::Justification::centredLeft);

    // Grip
    g.setColour (theme::textFaint);
    for (int i = 0; i < 3; ++i)
        for (int j = 0; j < 2; ++j)
            g.fillEllipse (r.getRight() - 18.0f + j * 5.0f, r.getY() + 11.0f + i * 5.0f, 2.2f, 2.2f);

    g.setColour (theme::textDim);
    g.setFont (theme::font (11.5f));
    g.drawText (subtitle (module, s), r.withTrimmedLeft (10.0f).withTrimmedTop (32.0f).withHeight (16.0f), juce::Justification::centredLeft, true);

    // Gain reduction LEDs (dynamics) or a level-like strip for the others
    const bool dynamics = module == params::DeEss || module == params::DePlose || module == params::Comp;
    const float gr = on && dynamics ? processor.getGainReduction (module) : 0.0f;
    auto bar = r.reduced (10.0f, 0.0f).withTrimmedTop (r.getHeight() - 14.0f).withHeight (5.0f);
    constexpr int segments = 12;
    const float segW = (bar.getWidth() - (segments - 1) * 2.0f) / segments;
    for (int i = 0; i < segments; ++i)
    {
        const float threshold = (float) (i + 1); // 1 dB per segment
        const bool lit = dynamics && gr >= threshold - 0.5f;
        g.setColour (lit ? (i >= 9 ? theme::danger : theme::accent) : theme::ledOff.withAlpha (dynamics ? 0.8f : 0.3f));
        g.fillRoundedRectangle (bar.getX() + (float) i * (segW + 2.0f), bar.getY(), segW, bar.getHeight(), 1.0f);
    }
}

void ChainStrip::paint (juce::Graphics& g)
{
    for (int slot = 0; slot < params::numModules; ++slot)
    {
        const int m = order[(size_t) slot];
        if (dragActive && m == dragModule)
        {
            // placeholder where the card will land
            g.setColour (theme::accent.withAlpha (0.25f));
            g.drawRoundedRectangle (cardBounds (slot).reduced (1.0f), 7.0f, 1.0f);
            continue;
        }
        paintCard (g, m, cardBounds (slot), false);
    }
    if (dragActive)
    {
        auto r = cardBounds (0).withX (dragX - dragOffset);
        paintCard (g, dragModule, r, true);
    }

    // arrows between cards show the signal direction
    g.setColour (theme::textFaint);
    for (int slot = 0; slot < params::numModules - 1; ++slot)
    {
        const auto r = cardBounds (slot);
        const float x = r.getRight() + gap * 0.5f, y = r.getCentreY();
        juce::Path arrow;
        arrow.addTriangle (x - 2.5f, y - 4.0f, x - 2.5f, y + 4.0f, x + 3.0f, y);
        g.fillPath (arrow);
    }
}

void ChainStrip::toggleModule (int module)
{
    if (onUserEdit) onUserEdit();
    if (auto* p = processor.apvts.getParameter (params::moduleOn (module)))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f);
        p->endChangeGesture();
    }
}

void ChainStrip::mouseDown (const juce::MouseEvent& e)
{
    const int slot = slotAt (e.position.x);
    const int m = order[(size_t) slot];
    const auto card = cardBounds (slot);
    if (ledArea (card).expanded (4.0f).contains (e.position))
    {
        toggleModule (m);
        return;
    }
    selected = m;
    if (onSelect) onSelect (m);
    dragModule = m;
    dragOffset = e.position.x - card.getX();
    dragX = e.position.x;
    downPos = e.position;
    repaint();
}

void ChainStrip::mouseDrag (const juce::MouseEvent& e)
{
    if (dragModule < 0) return;
    if (! dragActive && e.position.getDistanceFrom (downPos) > 5.0f)
        dragActive = true;
    if (! dragActive) return;

    dragX = juce::jlimit (dragOffset, (float) getWidth() - cardBounds (0).getWidth() + dragOffset, e.position.x);
    const int target = slotAt (dragX - dragOffset + cardBounds (0).getWidth() * 0.5f);
    int current = 0;
    while (order[(size_t) current] != dragModule) ++current;
    if (target != current)
    {
        // move dragModule from 'current' to 'target'
        const int m = order[(size_t) current];
        if (target > current)
            for (int i = current; i < target; ++i) order[(size_t) i] = order[(size_t) i + 1];
        else
            for (int i = current; i > target; --i) order[(size_t) i] = order[(size_t) i - 1];
        order[(size_t) target] = m;
    }
    repaint();
}

void ChainStrip::mouseUp (const juce::MouseEvent&)
{
    if (dragActive)
    {
        const int index = params::encodeOrder (order);
        auto* p = processor.apvts.getParameter (params::order);
        if (p != nullptr && juce::roundToInt (p->convertFrom0to1 (p->getValue())) != index)
        {
            if (onUserEdit) onUserEdit();
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 ((float) index));
            p->endChangeGesture();
        }
    }
    dragActive = false;
    dragModule = -1;
    refresh();
}
