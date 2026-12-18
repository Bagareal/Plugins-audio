#include "ResponseDisplay.h"

ResponseDisplay::ResponseDisplay (AirEqAudioProcessor& p) : processor (p), popup (p)
{
    setOpaque (true);
    popup.onUserEdit = [this] { if (onUserEdit) onUserEdit(); };
    popup.onClose = [this] { popup.setVisible (false); };
    addChildComponent (popup);
}

void ResponseDisplay::setSelected (int band)
{
    selected = band;
    if (popup.isVisible())
    {
        popup.setBand (band);
        refreshPopup();
    }
    repaint();
}

void ResponseDisplay::showPopup (int band)
{
    popup.setBand (band);
    popup.setVisible (true);
    popup.toFront (false);
    refreshPopup();
}

void ResponseDisplay::refreshPopup()
{
    if (! popup.isVisible())
        return;

    const int band = popup.getBand();
    const auto s = processor.readBandSettings (band);
    if (! s.on) // band was removed or switched off elsewhere
    {
        popup.setVisible (false);
        return;
    }

    popup.refresh();
    const auto node = nodePosition (band, s);
    const int w = BandPopup::popupWidth, h = BandPopup::popupHeight;
    float x = juce::jlimit (4.0f, (float) getWidth() - (float) w - 4.0f, node.x - (float) w * 0.5f);
    float y = node.y - (float) h - 18.0f;
    if (y < 4.0f)
        y = node.y + 18.0f;
    y = std::min (y, (float) getHeight() - (float) h - 4.0f);
    popup.setTopLeftPosition (juce::roundToInt (x), juce::roundToInt (y));
}

void ResponseDisplay::resized() {}

//==============================================================================
juce::Rectangle<float> ResponseDisplay::plotArea() const
{
    return getLocalBounds().toFloat();
}

float ResponseDisplay::xForFreq (float f) const
{
    const auto a = plotArea();
    return a.getX() + a.getWidth() * std::log (f / minFreq) / std::log (maxFreq / minFreq);
}

float ResponseDisplay::freqForX (float x) const
{
    const auto a = plotArea();
    const float n = juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth());
    return minFreq * std::pow (maxFreq / minFreq, n);
}

float ResponseDisplay::yForDb (float db) const
{
    const auto a = plotArea().reduced (0.0f, 18.0f);
    return a.getCentreY() - db * (a.getHeight() * 0.5f) / dbRange;
}

float ResponseDisplay::dbForY (float y) const
{
    const auto a = plotArea().reduced (0.0f, 18.0f);
    return (a.getCentreY() - y) * dbRange / (a.getHeight() * 0.5f);
}

double ResponseDisplay::bandResponseDb (const dsp::BandSettings& s, double f, double fs, float extraGainDb) const
{
    dsp::Coefs c[dsp::maxSections];
    const int n = dsp::designBand (s.type, fs, s.freq, s.q, s.gain + extraGainDb, s.slope, c);
    double mag = 1.0;
    for (int i = 0; i < n; ++i)
        mag *= dsp::magnitude (c[i], f, fs);
    return 20.0 * std::log10 (std::max (mag, 1.0e-9));
}

juce::Point<float> ResponseDisplay::nodePosition (int, const dsp::BandSettings& s) const
{
    float db = 0.0f;
    if (params::isGainType (s.type))
        db = s.gain;
    else if (s.type == params::LowCut || s.type == params::HighCut)
        db = (float) bandResponseDb (s, s.freq, processor.getCurrentSampleRate(), 0.0f);
    db = juce::jlimit (-dbRange, dbRange, db);
    return { xForFreq (s.freq), yForDb (db) };
}

int ResponseDisplay::nodeAt (juce::Point<float> pos) const
{
    // Selected band first, so overlapping nodes stay reachable.
    for (int i = -1; i < params::numBands; ++i)
    {
        const int b = i < 0 ? selected : i;
        const auto s = processor.readBandSettings (b);
        if (s.on && nodePosition (b, s).getDistanceFrom (pos) <= 12.0f)
            return b;
    }
    return -1;
}

bool ResponseDisplay::nearAirLine (juce::Point<float> pos) const
{
    const float f = processor.apvts.getRawParameterValue (params::airFreq)->load();
    return std::abs (pos.x - xForFreq (f)) <= 6.0f;
}

void ResponseDisplay::setParam (const juce::String& id, float value)
{
    if (auto* p = processor.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void ResponseDisplay::beginGesture (const juce::String& id)
{
    if (auto* p = processor.apvts.getParameter (id)) p->beginChangeGesture();
}

void ResponseDisplay::endGesture (const juce::String& id)
{
    if (auto* p = processor.apvts.getParameter (id)) p->endChangeGesture();
}

//==============================================================================
void ResponseDisplay::updateAnalyzer()
{
    const int n = processor.pullAnalyzerSamples (incoming.data(), (int) incoming.size());
    if (n <= 0)
    {
        for (auto& v : spectrumDb)
            v = std::max (-120.0f, v - 2.0f);
        return;
    }

    if (n >= fftSize)
        std::copy (incoming.begin() + (n - fftSize), incoming.begin() + n, history.begin());
    else
    {
        std::move (history.begin() + n, history.end(), history.begin());
        std::copy (incoming.begin(), incoming.begin() + n, history.end() - n);
    }

    std::fill (fftData.begin(), fftData.end(), 0.0f);
    std::copy (history.begin(), history.end(), fftData.begin());
    window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
    fft.performFrequencyOnlyForwardTransform (fftData.data());

    const float norm = 4.0f / (float) fftSize; // Hann window: sine of amplitude A -> peak bin ~ A
    for (size_t k = 0; k < spectrumDb.size(); ++k)
    {
        const float db = juce::Decibels::gainToDecibels (fftData[k] * norm, -120.0f);
        auto& v = spectrumDb[k];
        v = db > v ? db : v + 0.25f * (db - v);
    }
}

//==============================================================================
void ResponseDisplay::paint (juce::Graphics& g)
{
    g.fillAll (theme::display);
    drawGrid (g);
    drawSpectrum (g);
    drawAirZone (g);
    drawCurves (g);
    drawNodes (g);

    g.setColour (theme::panelEdge);
    g.drawRect (getLocalBounds(), 1);
}

void ResponseDisplay::drawGrid (juce::Graphics& g)
{
    const auto a = plotArea();
    g.setFont (theme::font (10.0f));

    const std::pair<float, const char*> freqs[] = { { 50.f, "50" }, { 100.f, "100" }, { 200.f, "200" }, { 500.f, "500" },
                                                   { 1000.f, "1k" }, { 2000.f, "2k" }, { 5000.f, "5k" }, { 10000.f, "10k" } };
    for (auto& [f, label] : freqs)
    {
        const float x = xForFreq (f);
        g.setColour (theme::grid);
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (theme::textFaint);
        g.drawText (label, (int) x + 4, (int) a.getBottom() - 16, 40, 14, juce::Justification::centredLeft);
    }

    for (int db = -12; db <= 12; db += 6)
    {
        const float y = yForDb ((float) db);
        g.setColour (db == 0 ? theme::gridZero : theme::grid);
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
        g.setColour (theme::textFaint);
        g.drawText ((db > 0 ? "+" : "") + juce::String (db), (int) a.getRight() - 34, (int) y - 15, 28, 14, juce::Justification::centredRight);
    }
}

void ResponseDisplay::drawSpectrum (juce::Graphics& g)
{
    const auto a = plotArea();
    const double fs = processor.getCurrentSampleRate();
    const float binHz = (float) fs / (float) fftSize;
    constexpr float floorDb = -90.0f, tiltPerOct = 3.0f;

    juce::Path p;
    p.startNewSubPath (a.getX(), a.getBottom());
    for (float x = a.getX(); x <= a.getRight(); x += 2.0f)
    {
        const float f0 = freqForX (x), f1 = freqForX (x + 2.0f);
        const int k0 = juce::jlimit (1, (int) spectrumDb.size() - 1, (int) (f0 / binHz));
        const int k1 = juce::jlimit (k0, (int) spectrumDb.size() - 1, (int) (f1 / binHz));
        float db = -120.0f;
        if (k1 == k0)
        {
            const float frac = juce::jlimit (0.0f, 1.0f, f0 / binHz - (float) k0);
            const int kn = std::min (k0 + 1, (int) spectrumDb.size() - 1);
            db = spectrumDb[(size_t) k0] + frac * (spectrumDb[(size_t) kn] - spectrumDb[(size_t) k0]);
        }
        else
            for (int k = k0; k <= k1; ++k)
                db = std::max (db, spectrumDb[(size_t) k]);

        db += tiltPerOct * std::log2 (std::max (f0, 20.0f) / 1000.0f);
        const float norm = juce::jlimit (0.0f, 1.0f, (db - floorDb) / -floorDb);
        p.lineTo (x, a.getBottom() - norm * a.getHeight() * 0.92f);
    }
    p.lineTo (a.getRight(), a.getBottom());
    p.closeSubPath();

    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillPath (p);
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.strokePath (p, juce::PathStrokeType (1.0f));
}

void ResponseDisplay::drawAirZone (juce::Graphics& g)
{
    const auto a = plotArea();
    auto& apvts = processor.apvts;
    const bool on = apvts.getRawParameterValue (params::airOn)->load() > 0.5f;
    const float f = apvts.getRawParameterValue (params::airFreq)->load();
    const float x = xForFreq (f);

    g.setColour (theme::air.withAlpha (on ? 0.07f : 0.025f));
    g.fillRect (juce::Rectangle<float> (x, a.getY(), a.getRight() - x, a.getHeight()));

    const float dashes[] = { 4.0f, 4.0f };
    g.setColour (theme::air.withAlpha (on ? 0.8f : 0.3f));
    g.drawDashedLine ({ x, a.getY(), x, a.getBottom() }, dashes, 2, 1.2f);

    g.setFont (theme::font (10.0f, true));
    g.drawText ("AIR " + params::formatFreq (f).replace (" kHz", "k"), (int) x + 6, (int) a.getY() + 6, 80, 14,
                juce::Justification::centredLeft);
}

void ResponseDisplay::drawCurves (juce::Graphics& g)
{
    const auto a = plotArea();
    const double fs = processor.getCurrentSampleRate();

    dsp::BandSettings s[params::numBands];
    float dynOffset[params::numBands];
    bool anyOn = false, anyDyn = false;
    for (int b = 0; b < params::numBands; ++b)
    {
        s[b] = processor.readBandSettings (b);
        dynOffset[b] = (s[b].dyn && params::isGainType (s[b].type)) ? processor.getDynamicOffsetDb (b) : 0.0f;
        anyOn |= s[b].running();
        anyDyn |= s[b].running() && std::abs (dynOffset[b]) > 0.01f;
    }

    const auto& sel = s[selected];
    const bool selDynamic = sel.running() && sel.dyn && params::isGainType (sel.type);

    juce::Path total, live, selBand, dynUpper;
    const float zeroY = yForDb (0.0f);
    bool first = true;

    for (float x = a.getX(); x <= a.getRight() + 1.0f; x += 2.0f)
    {
        const double f = freqForX (x);
        double sum = 0.0, liveSum = 0.0, selDb = 0.0, dynSum = 0.0;
        for (int b = 0; b < params::numBands; ++b)
        {
            if (! s[b].running())
                continue;
            const double r = bandResponseDb (s[b], f, fs, 0.0f);
            sum += r;
            liveSum += std::abs (dynOffset[b]) > 0.01f ? bandResponseDb (s[b], f, fs, dynOffset[b]) : r;
            dynSum += (b == selected && selDynamic) ? bandResponseDb (s[b], f, fs, sel.range) : r;
            if (b == selected)
                selDb = r;
        }

        auto y = [this] (double db) { return yForDb ((float) juce::jlimit (-40.0, 40.0, db)); };
        if (first)
        {
            total.startNewSubPath (x, y (sum));
            live.startNewSubPath (x, y (liveSum));
            selBand.startNewSubPath (x, zeroY);
            selBand.lineTo (x, y (selDb));
            dynUpper.startNewSubPath (x, y (sum));
            first = false;
        }
        else
        {
            total.lineTo (x, y (sum));
            live.lineTo (x, y (liveSum));
            selBand.lineTo (x, y (selDb));
        }
        dynUpper.lineTo (x, y (dynSum));
    }

    // Dynamic range of the selected band: area between static curve and static + range.
    if (selDynamic)
    {
        juce::Path area = dynUpper;
        for (float x = a.getRight() + 1.0f; x >= a.getX(); x -= 2.0f)
        {
            double sum = 0.0;
            for (int b = 0; b < params::numBands; ++b)
                if (s[b].running())
                    sum += bandResponseDb (s[b], freqForX (x), fs, 0.0f);
            area.lineTo (x, yForDb ((float) juce::jlimit (-40.0, 40.0, sum)));
        }
        area.closeSubPath();
        g.setColour (theme::dynamic.withAlpha (0.16f));
        g.fillPath (area);
    }

    if (sel.running())
    {
        selBand.lineTo (a.getRight() + 1.0f, zeroY);
        selBand.closeSubPath();
        g.setColour (theme::bandColour (selected).withAlpha (0.12f));
        g.fillPath (selBand);
    }

    if (! anyOn)
        return;

    juce::Path fill = total;
    fill.lineTo (a.getRight() + 1.0f, zeroY);
    fill.lineTo (a.getX(), zeroY);
    fill.closeSubPath();
    g.setColour (theme::accent.withAlpha (0.08f));
    g.fillPath (fill);

    g.setColour (theme::accent);
    g.strokePath (total, juce::PathStrokeType (2.5f));

    if (anyDyn)
    {
        g.setColour (theme::dynamic);
        g.strokePath (live, juce::PathStrokeType (1.5f));
    }
}

void ResponseDisplay::drawNodes (juce::Graphics& g)
{
    for (int i = 0; i <= params::numBands; ++i)
    {
        // draw the selected node last so it sits on top
        const int b = i < params::numBands ? i : selected;
        if (i < params::numBands && b == selected)
            continue;

        const auto s = processor.readBandSettings (b);
        if (! s.on)
            continue;

        const auto pos = nodePosition (b, s);
        const auto colour = theme::bandColour (b);

        if (b == selected)
        {
            g.setColour (colour.withAlpha (0.45f));
            g.drawEllipse (pos.x - 15.0f, pos.y - 15.0f, 30.0f, 30.0f, 2.0f);
        }

        g.setColour (s.act ? colour : theme::textDim.withAlpha (0.55f));
        g.fillEllipse (pos.x - 9.0f, pos.y - 9.0f, 18.0f, 18.0f);
        g.setColour (theme::background);
        g.setFont (theme::font (10.0f, true));
        g.drawText (juce::String (b + 1), juce::Rectangle<float> (pos.x - 9.0f, pos.y - 9.0f, 18.0f, 18.0f), juce::Justification::centred);

        if (b == selected && s.act && s.dyn && params::isGainType (s.type))
        {
            g.setColour (theme::dynamic);
            g.setFont (theme::mono (10.0f));
            g.drawText ("GR " + params::formatDb (processor.getDynamicOffsetDb (b)),
                        juce::Rectangle<float> (pos.x + 18.0f, pos.y + 6.0f, 90.0f, 14.0f), juce::Justification::centredLeft);
        }
    }
}

//==============================================================================
void ResponseDisplay::mouseMove (const juce::MouseEvent& e)
{
    const auto pos = e.position;
    if (nodeAt (pos) >= 0)
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    else if (nearAirLine (pos))
        setMouseCursor (juce::MouseCursor::LeftRightResizeCursor);
    else
        setMouseCursor (juce::MouseCursor::NormalCursor);
}

void ResponseDisplay::mouseDown (const juce::MouseEvent& e)
{
    dragMode = Drag::none;
    if (onUserEdit) onUserEdit();
    const int b = nodeAt (e.position);
    if (b >= 0 && e.mods.isPopupMenu())
    {
        // The menu opens on mouse-up (see mouseUp): opening it while the button is still down made it
        // close again as soon as the button was released over its first item.
        if (onSelect) onSelect (b);
        pendingMenuBand = b;
        return;
    }
    if (b >= 0)
    {
        dragMode = Drag::node;
        lastDragPos = e.position;
        dragNodePos = nodePosition (b, processor.readBandSettings (b));
        dragBand = b;
        if (onSelect) onSelect (b);
        showPopup (b);
        beginGesture (params::bandId (b, "freq"));
        beginGesture (params::bandId (b, "gain"));
        return;
    }

    popup.setVisible (false); // click on empty space or on the air line

    if (nearAirLine (e.position))
    {
        dragMode = Drag::air;
        lastDragPos = e.position;
        dragNodePos = { xForFreq (processor.apvts.getRawParameterValue (params::airFreq)->load()), e.position.y };
        beginGesture (params::airFreq);
    }
}

void ResponseDisplay::mouseDrag (const juce::MouseEvent& e)
{
    const float scale = e.mods.isShiftDown() ? 0.15f : 1.0f;
    dragNodePos += (e.position - lastDragPos) * scale;
    lastDragPos = e.position;
    const auto pos = dragNodePos;
    if (dragMode == Drag::node)
    {
        const auto s = processor.readBandSettings (dragBand);
        setParam (params::bandId (dragBand, "freq"), freqForX (pos.x));
        if (params::isGainType (s.type))
            setParam (params::bandId (dragBand, "gain"), juce::jlimit (-dbRange, dbRange, dbForY (pos.y)));
        repaint();
    }
    else if (dragMode == Drag::air)
    {
        setParam (params::airFreq, juce::jlimit (1000.0f, 16000.0f, freqForX (pos.x)));
        repaint();
    }
}

void ResponseDisplay::mouseUp (const juce::MouseEvent& e)
{
    if (pendingMenuBand >= 0)
    {
        const int band = pendingMenuBand;
        pendingMenuBand = -1;
        if (e.mods.isPopupMenu() || e.mouseWasClicked())
        {
            const auto mouse = juce::Desktop::getInstance().getMousePosition();
            showNodeMenu (band, juce::Rectangle<int> (mouse.x + 6, mouse.y + 6, 1, 1));
        }
        return;
    }

    if (dragMode == Drag::node)
    {
        endGesture (params::bandId (dragBand, "freq"));
        endGesture (params::bandId (dragBand, "gain"));
    }
    else if (dragMode == Drag::air)
        endGesture (params::airFreq);
    dragMode = Drag::none;
}

void ResponseDisplay::showNodeMenu (int band, juce::Rectangle<int> screenTarget)
{
    const auto s = processor.readBandSettings (band);
    juce::PopupMenu menu;
    for (int t = 0; t < params::typeNames.size(); ++t)
        menu.addItem (1 + t, params::typeNames[t], true, s.type == t);
    menu.addSeparator();
    menu.addItem (100, "Reset band");
    menu.addItem (102, s.act ? "Bypass band" : "Enable band");
    menu.addItem (101, "Remove band");

    juce::Component::SafePointer<ResponseDisplay> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea (screenTarget).withParentComponent (nullptr), [safe, band] (int result)
    {
        if (safe == nullptr || result <= 0) return;
        if (safe->onUserEdit) safe->onUserEdit();
        auto setOne = [&] (const char* name, float v)
        {
            const auto id = params::bandId (band, name);
            safe->beginGesture (id); safe->setParam (id, v); safe->endGesture (id);
        };
        if (result <= params::typeNames.size())
            setOne ("type", (float) (result - 1));
        else if (result == 100)
        {
            juce::StringArray ids;
            for (auto* n : { "type", "freq", "gain", "q", "slope", "place", "dyn", "sc", "act", "thresh", "range", "attack", "release" })
                ids.add (params::bandId (band, n));
            safe->processor.presets.resetParameters (ids);
        }
        else if (result == 101)
            setOne ("on", 0.0f);
        else if (result == 102)
            setOne ("act", safe->processor.readBandSettings (band).act ? 0.0f : 1.0f);
        safe->repaint();
    });
}

void ResponseDisplay::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (onUserEdit) onUserEdit();
    const int b = nodeAt (e.position);
    if (b >= 0)
    {
        const auto id = params::bandId (b, "on");
        beginGesture (id); setParam (id, 0.0f); endGesture (id);
        return;
    }

    for (int i = 0; i < params::numBands; ++i)
    {
        if (processor.readBandSettings (i).on)
            continue;

        auto set = [this, i] (const char* name, float v)
        {
            const auto id = params::bandId (i, name);
            beginGesture (id); setParam (id, v); endGesture (id);
        };
        set ("type", (float) params::Bell);
        set ("freq", freqForX (e.position.x));
        set ("gain", juce::jlimit (-dbRange, dbRange, dbForY (e.position.y)));
        set ("q", 1.0f);
        set ("act", 1.0f);
        set ("on", 1.0f);
        if (onSelect) onSelect (i);
        repaint();
        return;
    }
}

void ResponseDisplay::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel)
{
    int b = nodeAt (e.position);
    if (b < 0)
        b = selected;
    const auto s = processor.readBandSettings (b);
    if (! s.on)
        return;
    if (onUserEdit) onUserEdit();

    const float factor = std::pow (2.0f, wheel.deltaY * (wheel.isReversed ? -2.0f : 2.0f));
    const auto id = params::bandId (b, "q");
    beginGesture (id);
    setParam (id, juce::jlimit (0.1f, 18.0f, s.q * factor));
    endGesture (id);
    repaint();
}
