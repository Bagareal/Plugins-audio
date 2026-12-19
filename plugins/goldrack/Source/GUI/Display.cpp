#include "Display.h"

namespace
{
constexpr float fMin = 20.0f, fMax = 20000.0f;
constexpr double displayFs = 48000.0;
} // namespace

Display::Display (GoldRackProcessor& p) : processor (p)
{
    for (auto& h : grHistory)
        h.assign ((size_t) historyLength, 0.0f);
    levelHistory.assign ((size_t) historyLength, -90.0f);
}

juce::Rectangle<float> Display::plot() const
{
    return getLocalBounds().toFloat().reduced (6.0f).withTrimmedLeft (26.0f).withTrimmedBottom (16.0f).withTrimmedTop (4.0f);
}

float Display::xForFreq (float f) const
{
    const auto a = plot();
    return a.getX() + a.getWidth() * std::log (f / fMin) / std::log (fMax / fMin);
}

float Display::freqForX (float x) const
{
    const auto a = plot();
    return fMin * std::pow (fMax / fMin, (x - a.getX()) / a.getWidth());
}

float Display::yForDb (float db) const
{
    const auto a = plot();
    return a.getY() + a.getHeight() * (maxDb - db) / (maxDb - minDb);
}

float Display::dbForY (float y) const
{
    const auto a = plot();
    return maxDb - (y - a.getY()) / a.getHeight() * (maxDb - minDb);
}

//==============================================================================
void Display::tick()
{
    // Spectrum
    const int n = processor.pullAnalyzerSamples (incoming.data(), (int) incoming.size());
    if (n <= 0)
    {
        for (auto& v : spectrumDb)
            v = std::max (-120.0f, v - 2.0f);
    }
    else
    {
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
        const float norm = 4.0f / (float) fftSize;
        for (size_t k = 0; k < spectrumDb.size(); ++k)
        {
            const float db = juce::Decibels::gainToDecibels (fftData[k] * norm, -120.0f);
            auto& v = spectrumDb[k];
            v = db > v ? db : v + 0.25f * (db - v);
        }
    }

    // History
    historyPos = (historyPos + 1) % historyLength;
    for (int m = 0; m < params::numModules; ++m)
        grHistory[(size_t) m][(size_t) historyPos] = processor.getGainReduction (m);
    levelHistory[(size_t) historyPos] = juce::Decibels::gainToDecibels (processor.getInputLevel(), -90.0f);
    repaint();
}

//==============================================================================
void Display::paint (juce::Graphics& g)
{
    theme::drawInset (g, getLocalBounds().toFloat().reduced (0.5f), 6.0f);
    if (module == params::Eq) paintEq (g);
    else if (module == params::Sat) paintSat (g);
    else paintHistory (g);
}

void Display::paintTitle (juce::Graphics& g, const juce::String& right)
{
    const auto a = plot();
    g.setFont (theme::font (12.0f));
    const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), right) + 16.0f;
    const auto box = juce::Rectangle<float> (a.getRight() - w - 4.0f, a.getY() + 2.0f, w, 18.0f);
    g.setColour (theme::display.withAlpha (0.85f));
    g.fillRoundedRectangle (box, 4.0f);
    g.setColour (theme::textDim);
    g.drawText (right, box, juce::Justification::centred);
}

void Display::paintEq (juce::Graphics& g)
{
    const auto a = plot();
    const auto s = processor.readSettings();

    // Grid
    g.setFont (theme::font (10.5f));
    const std::pair<float, const char*> freqs[] = { { 50.f, "50" }, { 100.f, "100" }, { 200.f, "200" }, { 500.f, "500" },
                                                   { 1000.f, "1k" }, { 2000.f, "2k" }, { 5000.f, "5k" }, { 10000.f, "10k" } };
    for (auto& [f, label] : freqs)
    {
        const float x = xForFreq (f);
        g.setColour (theme::grid);
        g.drawVerticalLine ((int) x, a.getY(), a.getBottom());
        g.setColour (theme::textFaint);
        g.drawText (label, juce::Rectangle<float> (40.0f, 14.0f).withCentre ({ x, a.getBottom() + 9.0f }), juce::Justification::centred);
    }
    for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
    {
        const float y = yForDb (db);
        g.setColour (juce::exactlyEqual (db, 0.0f) ? theme::gridZero : theme::grid);
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
        g.setColour (theme::textFaint);
        g.drawText ((db > 0 ? "+" : "") + juce::String ((int) db), juce::Rectangle<float> (24.0f, 14.0f).withCentre ({ a.getX() - 14.0f, y }),
                    juce::Justification::centred);
    }

    // Spectrum (output), mapped -90..0 dBFS onto the plot height
    {
        juce::Path sp;
        const float binHz = (float) processor.getCurrentSampleRate() / (float) fftSize;
        bool started = false;
        for (float x = a.getX(); x <= a.getRight(); x += 2.0f)
        {
            const float f = freqForX (x);
            const int bin = juce::jlimit (1, (int) spectrumDb.size() - 1, (int) (f / binHz));
            const int bin2 = juce::jlimit (1, (int) spectrumDb.size() - 1, (int) (freqForX (x + 2.0f) / binHz));
            float db = -120.0f;
            for (int k = bin; k <= std::max (bin, bin2); ++k)
                db = std::max (db, spectrumDb[(size_t) k]);
            db += 4.5f * std::log2 (std::max (f, 20.0f) / 1000.0f); // tilt: voice spectrum looks flatter
            const float y = a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 90.0f) / 90.0f);
            if (! started) { sp.startNewSubPath (x, a.getBottom()); started = true; }
            sp.lineTo (x, y);
        }
        sp.lineTo (a.getRight(), a.getBottom());
        sp.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3f4a).withAlpha (0.75f), 0.0f, a.getY(),
                                                 juce::Colour (0xff1c1f26).withAlpha (0.6f), 0.0f, a.getBottom(), false));
        g.fillPath (sp);
    }

    // EQ curve
    const auto design = dsp::designEq (s.eq, displayFs);
    juce::Path curve;
    bool first = true;
    for (float x = a.getX(); x <= a.getRight() + 0.5f; x += 1.5f)
    {
        const float db = (float) dsp::eqResponseDb (design, freqForX (x), displayFs);
        const float y = juce::jlimit (a.getY() - 2.0f, a.getBottom() + 2.0f, yForDb (db));
        if (first) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
        first = false;
    }
    const bool on = s.on[params::Eq];
    juce::Path fill (curve);
    fill.lineTo (a.getRight(), yForDb (0.0f));
    fill.lineTo (a.getX(), yForDb (0.0f));
    fill.closeSubPath();
    g.setColour (theme::accent.withAlpha (on ? 0.10f : 0.04f));
    g.fillPath (fill);
    g.setColour (on ? theme::accent : theme::textFaint);
    g.strokePath (curve, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Nodes
    g.setFont (theme::font (11.0f, true));
    for (int nIdx = 0; nIdx < numNodes; ++nIdx)
    {
        if (nIdx == nHpf && s.eq.hpf < params::hpfOffBelow && dragging != nHpf && hover != nHpf)
            continue;
        const auto pos = nodePosition (nIdx);
        const float r = (nIdx == hover || nIdx == dragging) ? 8.5f : 7.0f;
        g.setColour (theme::display);
        g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (pos));
        g.setColour (on ? theme::accent : theme::textFaint);
        g.drawEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (pos), 2.0f);
        const char* labels[] = { "H", "L", "M", "H", "A" };
        g.drawText (nIdx == nHpf ? "/" : labels[nIdx], juce::Rectangle<float> (r * 2, r * 2).withCentre (pos), juce::Justification::centred);
    }
    if (hover >= 0 || dragging >= 0)
    {
        const char* names[] = { "HPF", "Low", "Mid", "High", "Air" };
        const char* ids[] = { params::eqHpf, params::eqLow, params::eqMid, params::eqHigh, params::eqAir };
        const int nIdx = dragging >= 0 ? dragging : hover;
        auto text = juce::String (names[nIdx]) + "  " + processor.apvts.getParameter (ids[nIdx])->getCurrentValueAsText();
        if (nIdx == nMid)
            text << " @ " << processor.apvts.getParameter (params::eqMidFreq)->getCurrentValueAsText();
        g.setColour (theme::lcdText);
        g.setFont (theme::mono (12.0f));
        g.drawText (text, a.withHeight (20.0f).withTrimmedLeft (8.0f), juce::Justification::centredLeft);
    }
    paintTitle (g, "EQ  -  " + params::colorNames[s.eq.color]);
}

juce::Point<float> Display::nodePosition (int node) const
{
    const auto s = processor.readSettings();
    const auto& spec = dsp::colorSpec (s.eq.color);
    const auto design = dsp::designEq (s.eq, displayFs);
    auto onCurve = [&] (float f) { return juce::Point<float> (xForFreq (f), yForDb ((float) dsp::eqResponseDb (design, f, displayFs))); };
    switch (node)
    {
        case nHpf:  return onCurve (std::max (s.eq.hpf, params::hpfOffBelow)).withY (yForDb (-3.0f));
        case nLow:  return { xForFreq ((float) spec.lowFreq * 0.7f), yForDb (s.eq.low) };
        case nMid:  return { xForFreq (s.eq.midFreq), yForDb (s.eq.mid) };
        case nHigh: return { xForFreq ((float) spec.highFreq), yForDb (s.eq.high) };
        case nAir:  return { xForFreq ((float) spec.airFreq * 1.25f), yForDb (s.eq.air) };
        default:    return {};
    }
}

int Display::nodeAt (juce::Point<float> p) const
{
    if (module != params::Eq) return -1;
    int best = -1;
    float bestD = 14.0f;
    for (int n = 0; n < numNodes; ++n)
    {
        const float d = nodePosition (n).getDistanceFrom (p);
        if (d < bestD) { bestD = d; best = n; }
    }
    return best;
}

void Display::setParam (const char* id, float value)
{
    if (auto* p = processor.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (value));
}

void Display::gesture (const char* id, bool begin)
{
    if (auto* p = processor.apvts.getParameter (id))
    {
        if (begin) p->beginChangeGesture(); else p->endChangeGesture();
    }
}

void Display::mouseMove (const juce::MouseEvent& e)
{
    const int h = nodeAt (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
}

void Display::mouseDown (const juce::MouseEvent& e)
{
    dragging = nodeAt (e.position);
    if (dragging < 0) return;
    if (onUserEdit) onUserEdit();
    switch (dragging)
    {
        case nHpf: gesture (params::eqHpf, true); break;
        case nLow: gesture (params::eqLow, true); break;
        case nMid: gesture (params::eqMid, true); gesture (params::eqMidFreq, true); break;
        case nHigh: gesture (params::eqHigh, true); break;
        case nAir: gesture (params::eqAir, true); break;
        default: break;
    }
}

void Display::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging < 0) return;
    const auto a = plot();
    const float y = juce::jlimit (a.getY(), a.getBottom(), e.position.y);
    const float x = juce::jlimit (a.getX(), a.getRight(), e.position.x);
    const float gain = std::round (dbForY (y) * 10.0f) / 10.0f;
    switch (dragging)
    {
        case nHpf: setParam (params::eqHpf, juce::jlimit (16.0f, 500.0f, freqForX (x))); break;
        case nLow: setParam (params::eqLow, gain); break;
        case nMid: setParam (params::eqMid, gain); setParam (params::eqMidFreq, juce::jlimit (200.0f, 8000.0f, freqForX (x))); break;
        case nHigh: setParam (params::eqHigh, gain); break;
        case nAir: setParam (params::eqAir, gain); break;
        default: break;
    }
    repaint();
}

void Display::mouseUp (const juce::MouseEvent&)
{
    switch (dragging)
    {
        case nHpf: gesture (params::eqHpf, false); break;
        case nLow: gesture (params::eqLow, false); break;
        case nMid: gesture (params::eqMid, false); gesture (params::eqMidFreq, false); break;
        case nHigh: gesture (params::eqHigh, false); break;
        case nAir: gesture (params::eqAir, false); break;
        default: break;
    }
    dragging = -1;
}

void Display::mouseDoubleClick (const juce::MouseEvent& e)
{
    const int n = nodeAt (e.position);
    if (n < 0) return;
    if (onUserEdit) onUserEdit();
    const char* ids[] = { params::eqHpf, params::eqLow, params::eqMid, params::eqHigh, params::eqAir };
    if (auto* p = processor.apvts.getParameter (ids[n]))
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
}

//==============================================================================
void Display::paintSat (juce::Graphics& g)
{
    const auto s = processor.readSettings();
    auto a = plot();
    // Square plot centred: input -1..1 (x), output -1..1 (y)
    const float side = std::min (a.getHeight(), a.getWidth());
    auto sq = juce::Rectangle<float> (side, side).withCentre (a.getCentre());

    g.setColour (theme::grid);
    for (int i = 0; i <= 4; ++i)
    {
        const float t = (float) i / 4.0f;
        g.drawHorizontalLine ((int) (sq.getY() + t * sq.getHeight()), sq.getX(), sq.getRight());
        g.drawVerticalLine ((int) (sq.getX() + t * sq.getWidth()), sq.getY(), sq.getBottom());
    }
    g.setColour (theme::gridZero);
    g.drawLine (sq.getX(), sq.getBottom(), sq.getRight(), sq.getY(), 1.0f);

    const double drive = dsp::dbToGain (s.sat.driveDb);
    const double comp = dsp::satCompensation (s.sat.mode, drive);
    const double out = dsp::dbToGain (s.sat.outDb);
    juce::Path curve;
    for (int i = 0; i <= 200; ++i)
    {
        const double x = -1.0 + 2.0 * i / 200.0;
        const double wet = dsp::satShape (s.sat.mode, x * drive) * comp;
        const double y = juce::jlimit (-1.2, 1.2, (x * (1.0 - s.sat.mix) + wet * s.sat.mix) * out);
        const float px = sq.getX() + (float) ((x + 1.0) * 0.5) * sq.getWidth();
        const float py = sq.getBottom() - (float) ((y + 1.0) * 0.5) * sq.getHeight();
        if (i == 0) curve.startNewSubPath (px, py); else curve.lineTo (px, py);
    }
    g.setColour (s.on[params::Sat] ? theme::accent : theme::textFaint);
    g.strokePath (curve, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // Current input peak as a dot on the curve
    const float peak = juce::jlimit (0.0f, 1.0f, processor.getInputLevel());
    if (peak > 0.001f)
    {
        const double wet = dsp::satShape (s.sat.mode, peak * drive) * comp;
        const double y = juce::jlimit (-1.2, 1.2, (peak * (1.0 - s.sat.mix) + wet * s.sat.mix) * out);
        const juce::Point<float> p (sq.getX() + (peak + 1.0f) * 0.5f * sq.getWidth(), sq.getBottom() - (float) ((y + 1.0) * 0.5) * sq.getHeight());
        theme::drawLed (g, p, 3.5f, true);
    }

    g.setColour (theme::textFaint);
    g.setFont (theme::font (11.0f));
    g.drawText ("in", sq.withTop (sq.getBottom() + 1.0f).withHeight (14.0f), juce::Justification::centredRight);
    g.drawText ("out", juce::Rectangle<float> (sq.getX() - 30.0f, sq.getY(), 26.0f, 14.0f), juce::Justification::centredRight);
    paintTitle (g, juce::String ("Saturate  -  ") + (s.sat.mode == params::Modern ? "Modern" : "Vintage")
                       + "  " + juce::String (s.sat.driveDb, 1) + " dB drive");
}

void Display::paintHistory (juce::Graphics& g)
{
    const auto a = plot();
    const auto s = processor.readSettings();
    const float grMax = 24.0f;

    // Level scale (input, -60..0 dBFS) from the bottom; gain reduction (0..24 dB) from the top.
    g.setFont (theme::font (10.5f));
    for (float gr : { 6.0f, 12.0f, 18.0f })
    {
        const float y = a.getY() + a.getHeight() * gr / grMax;
        g.setColour (theme::grid);
        g.drawHorizontalLine ((int) y, a.getX(), a.getRight());
        g.setColour (theme::textFaint);
        g.drawText ("-" + juce::String ((int) gr), juce::Rectangle<float> (24.0f, 14.0f).withCentre ({ a.getX() - 14.0f, y }), juce::Justification::centred);
    }

    auto levelY = [&a] (float db) { return a.getBottom() - a.getHeight() * juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f); };
    const float step = a.getWidth() / (float) (historyLength - 1);

    juce::Path level;
    level.startNewSubPath (a.getX(), a.getBottom());
    for (int i = 0; i < historyLength; ++i)
    {
        const int idx = (historyPos + 1 + i) % historyLength;
        level.lineTo (a.getX() + step * (float) i, levelY (levelHistory[(size_t) idx]));
    }
    level.lineTo (a.getRight(), a.getBottom());
    level.closeSubPath();
    g.setColour (juce::Colour (0xff2a2e37));
    g.fillPath (level);

    // Threshold of this module on the level scale
    float thresh = -100.0f;
    if (module == params::DeEss) thresh = s.deEss.threshDb;
    else if (module == params::DePlose) thresh = s.dePlose.threshDb;
    else if (module == params::Comp) thresh = (float) dsp::Compressor::thresholdDb (s.comp.amount);
    if (thresh > -60.0f)
    {
        const float y = levelY (thresh);
        juce::Path line, dash;
        line.startNewSubPath (a.getX(), y);
        line.lineTo (a.getRight(), y);
        const float dashes[] = { 5.0f, 4.0f };
        juce::PathStrokeType (1.0f).createDashedStroke (dash, line, dashes, 2);
        g.setColour (theme::textDim.withAlpha (0.7f));
        g.fillPath (dash);
        g.setFont (theme::font (10.5f));
        g.drawText ("thr " + juce::String (thresh, 1), juce::Rectangle<float> (a.getX() + 6.0f, y - 15.0f, 80.0f, 13.0f), juce::Justification::centredLeft);
    }

    const auto& h = grHistory[(size_t) module];
    juce::Path gr;
    gr.startNewSubPath (a.getX(), a.getY());
    for (int i = 0; i < historyLength; ++i)
    {
        const int idx = (historyPos + 1 + i) % historyLength;
        gr.lineTo (a.getX() + step * (float) i, a.getY() + a.getHeight() * juce::jlimit (0.0f, 1.0f, h[(size_t) idx] / grMax));
    }
    gr.lineTo (a.getRight(), a.getY());
    gr.closeSubPath();
    g.setColour (theme::accent.withAlpha (0.25f));
    g.fillPath (gr);
    g.setColour (theme::accent);
    g.strokePath (gr, juce::PathStrokeType (1.6f));

    const float now = h[(size_t) historyPos];
    paintTitle (g, juce::String (params::moduleName (module)) + "  -  gain reduction " + juce::String (now, 1) + " dB");
}
