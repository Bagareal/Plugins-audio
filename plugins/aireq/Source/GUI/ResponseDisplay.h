#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_dsp/juce_dsp.h>
#include "../PluginProcessor.h"
#include "Theme.h"
#include "BandPopup.h"

// EQ curve, spectrum analyzer, draggable band nodes and the air saturation zone.
//  - drag a node: frequency (and gain for bell/shelf)
//  - mouse wheel on a node: Q
//  - double-click empty space: add a bell band there; double-click a node: remove it
//  - drag the orange line: air saturation frequency
//  - Shift while dragging: fine adjustment; right-click a node: menu
//  - click a node: floating details (on/off, frequency, gain, Q, filter type)
class ResponseDisplay : public juce::Component
{
public:
    explicit ResponseDisplay (AirEqAudioProcessor&);

    std::function<void (int)> onSelect;
    std::function<void()> onUserEdit; // called before the user changes something (undo point)
    void setSelected (int band);

    void updateAnalyzer(); // called by the editor timer
    void showPopup (int band); // floating details of a band next to its node
    void refreshPopup();   // keeps the floating band details next to their node (editor timer)

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    static constexpr float minFreq = 20.0f, maxFreq = 20000.0f, dbRange = 18.0f;

    juce::Rectangle<float> plotArea() const;
    float xForFreq (float f) const;
    float freqForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;

    double bandResponseDb (const dsp::BandSettings&, double f, double fs, float extraGainDb) const;
    juce::Point<float> nodePosition (int band, const dsp::BandSettings&) const;
    int nodeAt (juce::Point<float>) const;
    bool nearAirLine (juce::Point<float>) const;

    void setParam (const juce::String& id, float value);
    void beginGesture (const juce::String& id);
    void endGesture (const juce::String& id);

    void drawGrid (juce::Graphics&);
    void drawSpectrum (juce::Graphics&);
    void drawAirZone (juce::Graphics&);
    void drawCurves (juce::Graphics&);
    void drawNodes (juce::Graphics&);

    AirEqAudioProcessor& processor;
    int selected = 0;

    enum class Drag { none, node, air } dragMode = Drag::none;
    int dragBand = -1;
    juce::Point<float> lastDragPos, dragNodePos; // Shift = fine: mouse moves are scaled down
    void showNodeMenu (int band, juce::Rectangle<int> screenTarget);
    int pendingMenuBand = -1;
    BandPopup popup;

    // Analyzer
    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> history = std::vector<float> ((size_t) fftSize, 0.0f);
    std::vector<float> fftData = std::vector<float> ((size_t) fftSize * 2, 0.0f);
    std::vector<float> spectrumDb = std::vector<float> ((size_t) fftSize / 2, -120.0f);
    std::vector<float> incoming = std::vector<float> ((size_t) AirEqAudioProcessor::analyzerFifoSize, 0.0f);
};
