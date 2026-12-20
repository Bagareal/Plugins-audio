#include "PluginEditor.h"
#include <BinaryData.h>

using namespace emulamic;


static constexpr int designW = EmulamicEditor::baseWidth, designH = EmulamicEditor::baseHeight;

//==============================================================================
class EmulamicEditor::Content : public juce::Component,
                            private juce::Timer
{
public:
    PresetBar& getPresetBar() { return presetBar; }

    explicit Content (EmulamicProcessor& p, std::function<void()> beforeChange)
        : proc (p), apvts (p.apvts), presetBar (p, std::move (beforeChange))
    {
        setLookAndFeel (&laf);
        setSize (designW, designH);

        // knobs
        struct KnobSpec { const char* id; const char* label; const char* tip; bool warm; };
        static const KnobSpec knobSpecs[] = {
            { params::input,     "INPUT",     "Level into the microphone model. Higher levels push the tube", false },
            { params::voicing,   "VOICING",   "How much of the capsule's frequency response is applied", false },
            { params::proximity, "PROXIMITY", "Low-frequency boost of a close source (cardioid only)", false },
            { params::tube,      "TUBE",      "Tube emission: 100% is the nominal tube, lower is a weaker one", true },
            { params::output,    "OUTPUT",    "Output level", false },
            { params::mix,       "MIX",       "Dry and processed signal, latency compensated", true }
        };
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            auto& k = knobs[i];
            k.label = knobSpecs[i].label;
            k.param = apvts.getParameter (knobSpecs[i].id);
            setupSlider (k.slider, k.param, knobSpecs[i].warm ? theme::warm : theme::accent);
            k.slider.setTooltip (juce::String (knobSpecs[i].tip) + " (double-click to reset)");
            k.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
            k.slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
            k.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, knobSpecs[i].id, k.slider);
            k.slider.setDoubleClickReturnValue (true, k.param->convertFrom0to1 (k.param->getDefaultValue()));
        }

        // choice groups
        patternGroup.setup (*this, apvts, params::pattern, { "CARDIOID", "OMNI" }, 101,
                            "Cardioid: -32 dB/Pa. Omni: -35 dB/Pa, the same electrical limits");
        modeGroup.setup (*this, apvts, params::mode, { "LOW LATENCY", "LINEAR PHASE" }, 102,
                         "Low latency uses a minimum-phase filter. Linear phase adds delay but keeps the phase intact");
        osGroup.setup (*this, apvts, params::oversampling, { "1x", "2x", "4x", "8x" }, 103,
                       "Oversampling of the tube stage. Higher is cleaner and uses more CPU");

        noiseBtn.setButtonText ("SELF-NOISE");
        noiseBtn.getProperties().set ("style", "warm");
        noiseBtn.setClickingTogglesState (true);
        noiseBtn.setTooltip ("Adds the rated self-noise of the microphone");
        noiseAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, params::noise, noiseBtn);
        addAndMakeVisible (noiseBtn);

        invertBtn.setButtonText (juce::String (juce::CharPointer_UTF8 ("\xc3\x98")));
        invertBtn.getProperties().set ("style", "outline");
        invertBtn.setClickingTogglesState (true);
        invertBtn.setTooltip ("Polarity invert");
        invertAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, params::invert, invertBtn);
        addAndMakeVisible (invertBtn);

        // microphone menu: sits on the plate under the picture of the microphone
        for (int i = 0; i < mics::Count; ++i)
        {
            if (i == mics::C800G)  micBox.addSectionHeading ("TUBE");
            if (i == mics::Punch)  micBox.addSectionHeading ("DYNAMIC");
            micBox.addItem (juce::String (mics::info (i).name).toUpperCase(), i + 1);
        }
        micBox.setTooltip ("The microphone to emulate. The C-800G is the reference model; the others are voiced from "
                           "recordings of the same singer. Dynamic microphones have no tube stage");
        micBox.setWantsKeyboardFocus (false);
        micAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, params::mic, micBox);
        micBox.onChange = [this]
        {
            // omni exists only on the C-800G: go back to cardioid on the others
            if (! mics::info (currentMic()).hasOmni && apvts.getRawParameterValue (params::pattern)->load() > 0.5f)
                patternGroup.attachment->setValueAsCompleteGesture (0.0f);
            updateMicControls();
            repaint();
        };
        addAndMakeVisible (micBox);

        addAndMakeVisible (presetBar);
        addAndMakeVisible (updateButton);

        updateMicControls();
        resized();
        startTimerHz (30);
    }

    ~Content() override
    {
        stopTimer();
        setLookAndFeel (nullptr);
    }

    //==========================================================================
    void resized() override
    {
        micBox.setBounds (54, 580, 224, 28);
        presetBar.setBounds (250, 7, PresetBar::preferredWidth, 30);
        updateButton.setBounds (designW - 20 - UpdateButton::preferredWidth, 7, UpdateButton::preferredWidth, 30);

        // pattern row (inside the panel at 322,286,654,52)
        patternGroup.layoutAbs ({ 336, 294 }, { 102, 76 }, 8, 36);
        modeGroup.layoutAbs ({ 548, 294 }, { 122, 128 }, 8, 36);
        noiseBtn.setBounds (818, 294, 86, 36);
        invertBtn.setBounds (912, 294, 44, 36);

        osGroup.layoutAbs ({ 384, 562 }, { 40, 40, 40, 40 }, 4, 28);

        for (size_t i = 0; i < knobs.size(); ++i)
            knobs[i].slider.setBounds (knobX ((int) i), 380, 102, 102);
    }

    void paint (juce::Graphics& g) override
    {
        using juce::Colour;
        g.fillAll (Colour (0xff100e0b));

        // brass rack rails
        for (int side = 0; side < 2; ++side)
        {
            const int x = side == 0 ? 0 : designW - 14;
            juce::ColourGradient rail (Colour (0xff6e5320), (float) x, 0.0f, Colour (0xff6e5320), (float) x + 14.0f, 0.0f, false);
            rail.addColour (0.3, Colour (0xffe2bd6c));
            rail.addColour (0.55, Colour (0xff9a7830));
            g.setGradientFill (rail);
            g.fillRect (x, 0, 14, designH);
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillRect (side == 0 ? 14 : designW - 15, 0, 1, designH);
            for (int y : { 100, 320, 540 })
            {
                g.setColour (Colour (0xff0a0806));
                g.fillRoundedRectangle ((float) x + 3.0f, (float) y, 8.0f, 20.0f, 4.0f);
            }
        }

        paintHeader (g);
        paintMicWindow (g, { 24, 58, 284, 564 });

        panel (g, { 322, 58, 426, 214 }, 12.0f, true);
        paintResponse (g, { 322, 58, 426, 214 });
        panel (g, { 762, 58, 214, 214 }, 12.0f, true);
        paintPolar (g, { 762, 58, 214, 214 });

        panel (g, { 322, 286, 654, 52 }, 12.0f, false);
        paintDivider (g, 540, 296, 32);
        paintDivider (g, 810, 296, 32);

        panel (g, { 322, 352, 654, 176 }, 12.0f, true);
        for (size_t i = 0; i < knobs.size(); ++i)
        {
            const int x = knobX ((int) i) - 2;
            const float a = knobs[i].slider.isEnabled() ? 1.0f : 0.35f;
            g.setColour (theme::text.withAlpha (a));
            g.setFont (juce::Font (juce::FontOptions (12.5f, juce::Font::bold).withKerningFactor (0.16f)));
            g.drawText (knobs[i].label, x, 360, 106, 18, juce::Justification::centred, false);
            g.setColour (knobs[i].slider.isEnabled() ? theme::accent : theme::muted.withAlpha (a));
            g.setFont (theme::font (13.0f, true));
            g.drawText (knobs[i].param->getCurrentValueAsText(), x, 490, 106, 20, juce::Justification::centred, false);
        }

        panel (g, { 322, 542, 654, 80 }, 12.0f, false);
        paintBottomBar (g);
    }

private:
    //==========================================================================
    struct Cell
    {
        juce::Slider slider;
        juce::String label;
        juce::RangedAudioParameter* param = nullptr;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    /** A row of radio pills bound to a choice parameter. */
    struct ChoiceGroup
    {
        void setup (Content& owner, juce::AudioProcessorValueTreeState& state, const char* id,
                    const juce::StringArray& names, int radioId, const juce::String& tip)
        {
            param = state.getParameter (id);
            attachment = std::make_unique<juce::ParameterAttachment> (*param, [&owner, this] (float v) { show ((int) std::lround (v)); owner.repaint(); });

            for (int i = 0; i < names.size(); ++i)
            {
                auto b = std::make_unique<juce::TextButton> (names[i]);
                b->getProperties().set ("style", "pill");
                b->setRadioGroupId (radioId);
                b->setClickingTogglesState (true);
                b->setTooltip (tip);
                b->onClick = [&owner, this, i]
                {
                    attachment->setValueAsCompleteGesture ((float) i);
                    owner.repaint();   // the response and polar displays depend on the choice
                };
                owner.addAndMakeVisible (*b);
                buttons.push_back (std::move (b));
            }
            attachment->sendInitialUpdate();
        }

        void layout (int x, int y, const std::vector<int>& widths, int gap)
        {
            for (size_t i = 0; i < buttons.size(); ++i)
            {
                buttons[i]->setBounds (x, y, widths[i], 38);
                x += widths[i] + gap;
            }
        }

        void layoutAbs (juce::Point<int> at, const std::vector<int>& widths, int gap, int h)
        {
            int x = at.x;
            for (size_t i = 0; i < buttons.size(); ++i)
            {
                buttons[i]->setBounds (x, at.y, widths[i], h);
                x += widths[i] + gap;
            }
        }

        void show (int index)
        {
            for (size_t i = 0; i < buttons.size(); ++i)
                buttons[i]->setToggleState ((int) i == index, juce::dontSendNotification);
        }

        juce::RangedAudioParameter* param = nullptr;
        std::unique_ptr<juce::ParameterAttachment> attachment;
        std::vector<std::unique_ptr<juce::TextButton>> buttons;
    };

    static int knobX (int i) { return 337 + i * 105; }

    void setupSlider (juce::Slider& s, juce::RangedAudioParameter*, juce::Colour colour)
    {
        s.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
        s.setColour (juce::Slider::rotarySliderFillColourId, colour);
        s.setPopupDisplayEnabled (false, false, nullptr);
        s.onValueChange = [this] { repaint(); };
        addAndMakeVisible (s);
    }

    int currentMic() const
    {
        return mics::clampId ((int) std::lround (apvts.getRawParameterValue (params::mic)->load()));
    }

    int currentPattern() const
    {
        return mics::effectivePattern (currentMic(), apvts.getRawParameterValue (params::pattern)->load() > 0.5f ? ref::Omni : ref::Cardioid);
    }

    /** What the selected microphone does not have is greyed out: omni (C-800G only) and the tube stage (tube microphones only). */
    void updateMicControls()
    {
        const auto& m = mics::info (currentMic());
        const bool omni = currentPattern() == ref::Omni;

        auto setEnabledIfChanged = [] (juce::Component& c, bool on) { if (c.isEnabled() != on) c.setEnabled (on); };
        setEnabledIfChanged (*patternGroup.buttons[1], m.hasOmni);
        setEnabledIfChanged (knobs[2].slider, ! omni);   // proximity: cardioid only
        setEnabledIfChanged (knobs[3].slider, m.tube);   // tube emission
        setEnabledIfChanged (noiseBtn, m.tube);
        for (auto& b : osGroup.buttons)
            setEnabledIfChanged (*b, m.tube);
    }

    //==========================================================================
    static void label (juce::Graphics& g, const juce::String& t, juce::Rectangle<int> r, float h, juce::Colour c,
                       juce::Justification j = juce::Justification::centred, float kern = 0.16f, bool bold = true)
    {
        g.setColour (c);
        g.setFont (juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain).withKerningFactor (kern)));
        g.drawText (t, r, j, false);
    }

    static void screw (juce::Graphics& g, float x, float y)
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffe0b866), x - 2.0f, y - 2.0f, juce::Colour (0xff5a431a), x + 4.0f, y + 4.0f, true));
        g.fillEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawLine (x - 3.0f, y + 2.0f, x + 3.0f, y - 2.0f, 1.5f);
        g.drawEllipse (x - 5.0f, y - 5.0f, 10.0f, 10.0f, 1.0f);
    }

    void panel (juce::Graphics& g, juce::Rectangle<int> r, float radius, bool screws)
    {
        using juce::Colour;
        const auto rf = r.toFloat();
        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 10, { 0, 4 }).drawForRectangle (g, r);
        g.setGradientFill (juce::ColourGradient (Colour (0xff1e1a16), 0.0f, rf.getY(), Colour (0xff12100d), 0.0f, rf.getBottom(), false));
        g.fillRoundedRectangle (rf, radius);
        g.setColour (Colour (0x24ffc478));
        g.drawLine (rf.getX() + radius, rf.getY() + 1.0f, rf.getRight() - radius, rf.getY() + 1.0f, 1.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (rf.reduced (0.5f), radius, 1.0f);
        if (screws)
        {
            screw (g, rf.getX() + 10.0f, rf.getY() + 10.0f);
            screw (g, rf.getRight() - 10.0f, rf.getY() + 10.0f);
            screw (g, rf.getX() + 10.0f, rf.getBottom() - 10.0f);
            screw (g, rf.getRight() - 10.0f, rf.getBottom() - 10.0f);
        }
    }

    static void paintDivider (juce::Graphics& g, int x, int y, int h)
    {
        g.setColour (juce::Colours::black);
        g.fillRect (x, y, 1, h);
        g.setColour (juce::Colour (0x24ffc478));
        g.fillRect (x + 1, y, 1, h);
    }

    void paintHeader (juce::Graphics& g)
    {
        using juce::Colour;
        g.setGradientFill (juce::ColourGradient (Colour (0xff1b1713), 0.0f, 0.0f, Colour (0xff0e0c0a), 0.0f, 44.0f, false));
        g.fillRect (14, 0, designW - 28, 44);
        g.setColour (Colour (0x24ffc478));
        g.fillRect (14, 43, designW - 28, 1);
        g.setColour (juce::Colours::black);
        g.fillRect (14, 44, designW - 28, 2);

        const auto serif = juce::Font::getDefaultSerifFontName();
        for (int pass = 0; pass < 2; ++pass)
        {
            g.setColour (pass == 0 ? Colour (0x55ff9d2e) : Colour (0xffffbd5a));
            g.setFont (juce::Font (juce::FontOptions (serif, 20.0f, juce::Font::bold).withKerningFactor (0.2f)));
            if (pass == 0)
                for (auto o : { -1, 1 })
                    g.drawText ("EMULAMIC", 28 + o, 4, 220, 36, juce::Justification::centredLeft, false);
            else
                g.drawText ("EMULAMIC", 28, 4, 220, 36, juce::Justification::centredLeft, false);
        }
    }

    void paintMicWindow (juce::Graphics& g, juce::Rectangle<int> r)
    {
        using juce::Colour;
        panel (g, r, 12.0f, true);

        const auto win = r.toFloat().reduced (16.0f, 16.0f).withTrimmedBottom (36.0f);
        juce::Path wp;
        wp.addRoundedRectangle (win, 8.0f);
        g.setGradientFill (juce::ColourGradient (Colour (0xff3a2410), win.getCentreX(), win.getY() + win.getHeight() * 0.4f,
                                                 Colour (0xff0d0804), win.getX(), win.getBottom(), true));
        g.fillPath (wp);

        {
            juce::Graphics::ScopedSaveState s (g);
            g.reduceClipRegion (wp);

            // warm glow behind the capsule
            g.setGradientFill (juce::ColourGradient (Colour (0xffff9d2e).withAlpha (0.50f), win.getCentreX(), win.getY() + 120.0f,
                                                     Colour (0x00ff9d2e), win.getX() - 20.0f, win.getY() + 270.0f, true));
            g.fillEllipse (win.getX() - 20.0f, win.getY() - 30.0f, win.getWidth() + 40.0f, 330.0f);

            // the microphone picture, with a soft contact shadow under it
            const auto micImage = juce::ImageCache::getFromMemory (BinaryData::mic_png, BinaryData::mic_pngSize);
            if (micImage.isValid())
            {
                const float aspect = (float) micImage.getWidth() / (float) micImage.getHeight();
                const float mh = juce::jmin (win.getHeight() - 30.0f, (win.getWidth() - 24.0f) / aspect);
                const float mw = mh * aspect;
                const juce::Rectangle<float> mr (win.getCentreX() - mw * 0.5f, win.getY() + 15.0f, mw, mh);
                g.setGradientFill (juce::ColourGradient (Colour (0x99000000), mr.getCentreX(), mr.getBottom(), Colour (0x00000000), mr.getCentreX() + mw * 0.9f, mr.getBottom() + 14.0f, true));
                g.fillEllipse (mr.getCentreX() - mw * 0.9f, mr.getBottom() - 8.0f, mw * 1.8f, 22.0f);
                g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
                g.drawImage (micImage, mr, juce::RectanglePlacement::stretchToFit);
            }

            // diagonal gloss
            juce::Path gloss;
            gloss.startNewSubPath (win.getX(), win.getY());
            gloss.lineTo (win.getX() + win.getWidth() * 0.55f, win.getY());
            gloss.lineTo (win.getX(), win.getY() + win.getHeight() * 0.5f);
            gloss.closeSubPath();
            g.setGradientFill (juce::ColourGradient (Colour (0x1cffc878), win.getX(), win.getY(), Colour (0x00ffc878), win.getX() + 160.0f, win.getY() + 160.0f, false));
            g.fillPath (gloss);

            // inner shadow
            for (int i = 0; i < 14; ++i)
            {
                g.setColour (juce::Colours::black.withAlpha (0.045f * (14 - i) / 4.0f));
                g.drawRoundedRectangle (win.reduced ((float) i), 8.0f, 1.0f);
            }
        }
        g.setColour (juce::Colours::black);
        g.strokePath (wp, juce::PathStrokeType (2.0f));
        g.setColour (Colour (0x24ffc478));
        g.drawRoundedRectangle (win.expanded (2.0f), 10.0f, 1.0f);

        const juce::Rectangle<float> plate (r.getX() + 30.0f, (float) r.getBottom() - 42.0f, r.getWidth() - 60.0f, 28.0f);
        g.setGradientFill (juce::ColourGradient (Colour (0xff2a2016), 0.0f, plate.getY(), Colour (0xff120d08), 0.0f, plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 4.0f);
        g.setColour (Colour (0x24ffc478));
        g.drawRoundedRectangle (plate.reduced (0.5f), 4.0f, 1.0f);
    }

    //==========================================================================
    void paintResponse (juce::Graphics& g, juce::Rectangle<int> r)
    {
        using juce::Colour;
        const auto inner = r.toFloat().reduced (3.0f);
        g.setGradientFill (juce::ColourGradient (Colour (0xff2a1a0b), inner.getCentreX(), inner.getY() + inner.getHeight() * 0.4f,
                                                 Colour (0xff0c0805), inner.getX(), inner.getBottom(), true));
        g.fillRoundedRectangle (inner, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (inner, 10.0f, 2.0f);

        label (g, "CAPSULE RESPONSE  ON AXIS", { r.getX() + 24, r.getY() + 10, 300, 16 }, 11.5f, theme::muted, juce::Justification::centredLeft, 0.2f);

        const int pattern = currentPattern();
        const float voicing = apvts.getRawParameterValue (params::voicing)->load();
        const float prox = apvts.getRawParameterValue (params::proximity)->load();

        const juce::Rectangle<float> plot ((float) r.getX() + 52.0f, (float) r.getY() + 36.0f, (float) r.getWidth() - 52.0f - 22.0f, (float) r.getHeight() - 36.0f - 34.0f);
        constexpr float dbMin = -6.0f, dbMax = 6.0f;
        auto xOf = [&] (double hz) { return plot.getX() + plot.getWidth() * (float) (std::log (hz / 20.0) / std::log (1000.0)); };
        auto yOf = [&] (double db) { return plot.getBottom() - plot.getHeight() * (float) ((juce::jlimit ((double) dbMin, (double) dbMax, db) - dbMin) / (dbMax - dbMin)); };

        g.setFont (theme::font (10.5f, false));
        for (int db = -6; db <= 6; db += 3)
        {
            g.setColour (Colour (0xffff9d2e).withAlpha (db == 0 ? 0.30f : 0.14f));
            g.drawHorizontalLine ((int) yOf (db), plot.getX(), plot.getRight());
            g.setColour (theme::muted);
            g.drawText ((db > 0 ? "+" : "") + juce::String (db), (int) plot.getX() - 38, (int) yOf (db) - 7, 32, 14, juce::Justification::centredRight, false);
        }
        for (auto [hz, text] : { std::pair<double, const char*> { 50.0, "50" }, { 100.0, "100" }, { 200.0, "200" }, { 500.0, "500" }, { 1000.0, "1k" },
                                  { 2000.0, "2k" }, { 5000.0, "5k" }, { 10000.0, "10k" }, { 20000.0, "20k" } })
        {
            g.setColour (Colour (0xffff9d2e).withAlpha (0.14f));
            g.drawVerticalLine ((int) xOf (hz), plot.getY(), plot.getBottom());
            g.setColour (theme::muted);
            g.drawText (text, (int) xOf (hz) - 18, (int) plot.getBottom() + 5, 36, 14, juce::Justification::centred, false);
        }

        juce::Path curve, fill;
        constexpr int points = 200;
        for (int i = 0; i <= points; ++i)
        {
            const double hz = 20.0 * std::pow (1000.0, (double) i / points);
            const float x = xOf (hz), y = yOf (voicingTargetDb (pattern, voicing, prox, hz, currentMic()));
            if (i == 0) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, yOf (0.0)); fill.lineTo (x, y); }
            else        { curve.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (xOf (20000.0), yOf (0.0));
        fill.closeSubPath();

        g.setGradientFill (juce::ColourGradient (Colour (0xffff9d2e).withAlpha (0.38f), 0.0f, plot.getY(), Colour (0xffff9d2e).withAlpha (0.02f), 0.0f, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (Colour (0xffff9d2e).withAlpha (0.35f));
        g.strokePath (curve, juce::PathStrokeType (6.0f));
        g.setColour (Colour (0xffffd08a));
        g.strokePath (curve, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved));
    }

    void paintPolar (juce::Graphics& g, juce::Rectangle<int> r)
    {
        using juce::Colour;
        const auto inner = r.toFloat().reduced (3.0f);
        g.setGradientFill (juce::ColourGradient (Colour (0xff2a1a0b), inner.getCentreX(), inner.getCentreY(), Colour (0xff0c0805), inner.getX(), inner.getBottom(), true));
        g.fillRoundedRectangle (inner, 10.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (inner, 10.0f, 2.0f);
        label (g, "POLAR PATTERN", { r.getX(), r.getY() + 10, r.getWidth(), 16 }, 11.5f, theme::muted, juce::Justification::centred, 0.2f);

        const float cx = (float) r.getCentreX(), cy = (float) r.getY() + 128.0f, R = 74.0f;
        auto pt = [&] (float deg, float rad) { const float a = juce::degreesToRadians (deg); return juce::Point<float> (cx + rad * std::sin (a), cy - rad * std::cos (a)); };

        g.setFont (theme::font (9.5f, false));
        for (int db : { 0, -6, -12, -18, -24 })
        {
            const float rr = R * (1.0f + (float) db / 30.0f);
            g.setColour (Colour (0xffff9d2e).withAlpha (db == 0 ? 0.30f : 0.14f));
            g.drawEllipse (cx - rr, cy - rr, rr * 2.0f, rr * 2.0f, db == 0 ? 1.4f : 1.0f);
            if (db < 0)
            {
                g.setColour (theme::muted);
                g.drawText (juce::String (db), (int) cx + 3, (int) (cy - rr) + 1, 22, 12, juce::Justification::left, false);
            }
        }
        g.setColour (Colour (0xffff9d2e).withAlpha (0.14f));
        for (int a = 0; a < 360; a += 30)
            g.drawLine (cx, cy, pt ((float) a, R).x, pt ((float) a, R).y, 1.0f);
        g.setColour (theme::muted);
        for (auto [deg, text] : { std::pair<float, const char*> { 0.0f, "0" }, { 90.0f, "90" }, { 180.0f, "180" }, { 270.0f, "270" } })
        {
            const auto p = pt (deg, R + 11.0f);
            g.drawText (text, (int) p.x - 14, (int) p.y - 6, 28, 12, juce::Justification::centred, false);
        }

        const bool omni = currentPattern() == ref::Omni;

        // the pattern that is not selected stays as a dashed reference
        juce::Path ref;
        if (! omni) ref.addEllipse (cx - R, cy - R, R * 2.0f, R * 2.0f);
        else
        {
            for (int a = 0; a <= 360; a += 3)
            {
                const float gain = 0.5f + 0.5f * std::cos (juce::degreesToRadians ((float) a));
                const float db = 20.0f * std::log10 (juce::jmax (gain, 1.0e-3f));
                const auto p = pt ((float) a, R * juce::jmax (0.0f, (db + 30.0f) / 30.0f));
                if (a == 0) ref.startNewSubPath (p); else ref.lineTo (p);
            }
            ref.closeSubPath();
        }
        juce::Path dashed;
        const float dashes[] = { 3.0f, 4.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, ref, dashes, 2);
        g.setColour (theme::muted.withAlpha (0.8f));
        g.fillPath (dashed);

        juce::Path shape;
        if (omni) shape.addEllipse (cx - R, cy - R, R * 2.0f, R * 2.0f);
        else
        {
            for (int a = 0; a <= 360; a += 3)
            {
                const float gain = 0.5f + 0.5f * std::cos (juce::degreesToRadians ((float) a));
                const float db = 20.0f * std::log10 (juce::jmax (gain, 1.0e-3f));
                const auto p = pt ((float) a, R * juce::jmax (0.0f, (db + 30.0f) / 30.0f));
                if (a == 0) shape.startNewSubPath (p); else shape.lineTo (p);
            }
            shape.closeSubPath();
        }
        g.setColour (Colour (0xffff9d2e).withAlpha (0.25f));
        g.fillPath (shape);
        g.setColour (Colour (0xffff9d2e).withAlpha (0.35f));
        g.strokePath (shape, juce::PathStrokeType (5.0f));
        g.setColour (Colour (0xffffd08a));
        g.strokePath (shape, juce::PathStrokeType (2.0f));
    }

    void paintBottomBar (juce::Graphics& g)
    {
        using juce::Colour;
        // power lamp
        const juce::Rectangle<float> lamp (340.0f, 556.0f, 24.0f, 24.0f);
        g.setColour (Colour (0xffff9d2e).withAlpha (0.3f));
        g.fillEllipse (lamp.expanded (6.0f));
        g.setGradientFill (juce::ColourGradient (Colour (0xffffd08a), lamp.getX() + 8.0f, lamp.getY() + 6.0f, Colour (0xffd9791a), lamp.getRight(), lamp.getBottom(), true));
        g.fillEllipse (lamp);
        g.setColour (juce::Colours::black.withAlpha (0.7f));
        g.drawEllipse (lamp.expanded (1.5f), 2.0f);
        label (g, "POWER", { 332, 588, 40, 14 }, 9.5f, theme::text, juce::Justification::centred, 0.1f);

        label (g, "OVERSAMPLING", { 384, 546, 160, 14 }, 10.0f, theme::muted, juce::Justification::centredLeft, 0.18f);

        // input meter, dB SPL peak
        const juce::Rectangle<float> m (572.0f, 574.0f, 232.0f, 24.0f);
        g.setColour (Colour (0xff070605));
        g.fillRoundedRectangle (m, 4.0f);
        g.setColour (juce::Colours::black);
        g.drawRoundedRectangle (m, 4.0f, 1.5f);
        label (g, "MIC LEVEL  dB SPL", { 572, 546, 232, 14 }, 10.0f, theme::muted, juce::Justification::centredLeft, 0.18f);
        constexpr int segs = 28;
        const float level = juce::jlimit (0.0f, 1.0f, (inSpl - 60.0f) / 80.0f);
        for (int i = 0; i < segs; ++i)
        {
            const float f = (float) i / (float) segs;
            const bool on = f < level;
            const Colour col = f < 0.70f ? Colour (0xffff9d2e) : f < 0.89f ? Colour (0xffffd24a) : Colour (0xffff5a3a);
            const juce::Rectangle<float> s (m.getX() + 5.0f + (float) i * ((m.getWidth() - 10.0f) / segs), m.getY() + 5.0f, (m.getWidth() - 10.0f) / segs - 2.0f, m.getHeight() - 10.0f);
            g.setColour (on ? col : Colour (0xff241a10));
            g.fillRoundedRectangle (s, 1.5f);
        }
        label (g, juce::String (juce::roundToInt (inSpl)) + " dB SPL", { 572, 598, 232, 16 }, 11.0f, theme::accent, juce::Justification::centredLeft, 0.05f, false);

        const int L = proc.getLatencySamples();
        const double sr = proc.getSampleRate() > 0.0 ? proc.getSampleRate() : 48000.0;
        if (mics::info (currentMic()).tube)
            label (g, "TUBE DRIVE  " + juce::String (driveDb > 0 ? "+" : "") + juce::String (driveDb, 1) + " dB", { 820, 552, 148, 16 }, 11.5f, driveDb > 0.0f ? theme::warm : theme::text, juce::Justification::centredRight, 0.06f);
        else
            label (g, "NO TUBE STAGE", { 820, 552, 148, 16 }, 11.5f, theme::muted, juce::Justification::centredRight, 0.06f);
        label (g, "OUT  " + juce::String (outDb, 1) + " dBFS", { 820, 572, 148, 16 }, 11.5f, theme::text, juce::Justification::centredRight, 0.06f);
        label (g, "LATENCY  " + juce::String (L) + " smp  " + juce::String (1000.0 * L / sr, 1) + " ms", { 820, 592, 148, 16 }, 11.0f, theme::muted, juce::Justification::centredRight, 0.04f, false);
    }

    void timerCallback() override
    {
        auto& e = proc.getEngine();
        auto follow = [] (float& shown, float target, float fall, float floorDb)
        {
            shown = target > shown ? target : juce::jmax (floorDb, shown - fall);
        };

        follow (inSpl,   131.0f + juce::Decibels::gainToDecibels (e.takeInputPeak(), -120.0f), 1.5f, 40.0f);
        follow (driveDb, juce::Decibels::gainToDecibels (e.takeDrivePeak(), -120.0f), 1.5f, -60.0f);
        follow (outDb,   juce::Decibels::gainToDecibels (e.takeOutputPeak(), -120.0f), 1.5f, -90.0f);

        updateMicControls();   // also follows the host's automation and presets

        repaint (322, 542, 654, 80);
    }

    //==========================================================================
    EmulamicProcessor& proc;
    juce::AudioProcessorValueTreeState& apvts;
    theme::LookAndFeel laf;

    std::array<Cell, 6> knobs;
    ChoiceGroup patternGroup, modeGroup, osGroup;
    juce::ComboBox micBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> micAtt;
    PresetBar presetBar;
    UpdateButton updateButton;
    juce::TextButton noiseBtn, invertBtn;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> noiseAtt, invertAtt;

    float inSpl = 40.0f, driveDb = -60.0f, outDb = -90.0f;
};

//==============================================================================
EmulamicEditor::EmulamicEditor (EmulamicProcessor& p)
    : AudioProcessorEditor (&p), processor (p),
      content (std::make_unique<Content> (p, [this] { markUserEdit(); }))
{
    setLookAndFeel (&lookAndFeel);
    content->getPresetBar().afterStateJump = [this] { afterUndoRedo(); };

    addAndMakeVisible (*content);
    addChildComponent (dialog);   // direct child of the editor, drawn on top of everything

    addMouseListener (this, true); // any click in the window counts as a user edit for undo
    setWantsKeyboardFocus (true);
    lastStable = processor.presets.captureValues();

    setResizable (true, true);
    setResizeLimits (baseWidth * 5 / 10, baseHeight * 5 / 10, baseWidth * 9 / 5, baseHeight * 9 / 5);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) baseWidth / (double) baseHeight);
    setSize (baseWidth, baseHeight);
    startTimerHz (10);
}

EmulamicEditor::~EmulamicEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void EmulamicEditor::mouseDown (const juce::MouseEvent&)
{
    markUserEdit();
}

void EmulamicEditor::afterUndoRedo()
{
    lastStable = processor.presets.captureValues();
    userTouched = false;
    content->getPresetBar().refresh();
}

bool EmulamicEditor::keyPressed (const juce::KeyPress& key)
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

void EmulamicEditor::timerCallback()
{
    content->getPresetBar().refresh();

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

void EmulamicEditor::resized()
{
    const auto t = juce::AffineTransform::scale ((float) getWidth() / (float) baseWidth);
    content->setBounds (0, 0, baseWidth, baseHeight);
    content->setTransform (t);
    dialog.setBounds (0, 0, baseWidth, baseHeight);
    dialog.setTransform (t);
}
