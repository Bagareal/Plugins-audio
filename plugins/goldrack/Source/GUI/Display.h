#pragma once

#include <juce_dsp/juce_dsp.h>
#include "../PluginProcessor.h"
#include "Theme.h"

// Big screen above the chain. What it shows follows the selected module:
//   EQ:                 frequency response, spectrum of the output, draggable band nodes
//   Saturate:           transfer curve (input level -> output level)
//   De-ess/De-plose/Comp: scrolling history of the gain reduction over the input level
class Display : public juce::Component
{
public:
    explicit Display (GoldRackProcessor&);

    void setModule (int m) { if (m != module) { module = m; repaint(); } }
    void tick();                       // timer: pulls analyzer data and meter history
    std::function<void()> onUserEdit;  // a drag started (for undo)

    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }

private:
    juce::Rectangle<float> plot() const;
    float xForFreq (float f) const;
    float freqForX (float x) const;
    float yForDb (float db) const;
    float dbForY (float y) const;

    void paintEq (juce::Graphics&);
    void paintSat (juce::Graphics&);
    void paintHistory (juce::Graphics&);
    void paintTitle (juce::Graphics&, const juce::String& right);

    // EQ nodes
    enum Node { nHpf, nLow, nMid, nHigh, nAir, numNodes };
    juce::Point<float> nodePosition (int node) const;
    int nodeAt (juce::Point<float>) const;
    void setParam (const char* id, float value);
    void gesture (const char* id, bool begin);

    GoldRackProcessor& processor;
    int module = params::Eq;
    int hover = -1, dragging = -1;

    static constexpr int fftOrder = 12, fftSize = 1 << fftOrder;
    juce::dsp::FFT fft { fftOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> incoming = std::vector<float> ((size_t) GoldRackProcessor::analyzerFifoSize, 0.0f);
    std::vector<float> history = std::vector<float> ((size_t) fftSize, 0.0f);
    std::vector<float> fftData = std::vector<float> ((size_t) fftSize * 2, 0.0f);
    std::vector<float> spectrumDb = std::vector<float> ((size_t) fftSize / 2, -120.0f);

    // Meter history (one value per timer tick)
    static constexpr int historyLength = 240;
    std::array<std::vector<float>, params::numModules> grHistory;
    std::vector<float> levelHistory;
    int historyPos = 0;

    static constexpr float minDb = -18.0f, maxDb = 18.0f;
};
