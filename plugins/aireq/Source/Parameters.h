#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace params
{
constexpr int numBands = 6;

enum FilterType { Bell = 0, LowShelf, HighShelf, LowCut, HighCut, Notch };
enum Placement { Stereo = 0, Mid, Side };
enum Character { Tape = 0, Tube, Soft };

inline const juce::StringArray typeNames { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch" };
inline const juce::StringArray slopeNames { "12 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct" };
inline const juce::StringArray placementNames { "Stereo", "Mid", "Side" };
inline const juce::StringArray characterNames { "Tape", "Tube", "Soft" };
inline const juce::StringArray oversamplingNames { "Off", "2x", "4x", "8x" }; // index = number of 2x stages

// Per-band parameter ids: "b1_freq", "b2_gain", ...
inline juce::String bandId (int band, const char* name) { return "b" + juce::String (band + 1) + "_" + name; }

inline constexpr const char* airOn   = "air_on";
inline constexpr const char* airFreq = "air_freq";
inline constexpr const char* airDrive = "air_drive";
inline constexpr const char* airTone = "air_tone";
inline constexpr const char* airMix  = "air_mix";
inline constexpr const char* airChar = "air_char";
inline constexpr const char* airOs   = "air_os";
inline constexpr const char* outGain = "out_gain";

inline bool isGainType (int type) { return type == Bell || type == LowShelf || type == HighShelf; }

inline juce::String formatFreq (float hz)
{
    if (hz >= 1000.0f)
        return juce::String (hz / 1000.0f, hz >= 10000.0f ? 1 : 2) + " kHz";
    return juce::String (juce::roundToInt (hz)) + " Hz";
}

inline juce::String formatDb (float db)
{
    auto s = juce::String (std::abs (db), 1);
    return (db < -0.05f ? "-" : (db > 0.05f ? "+" : "")) + s + " dB";
}

inline juce::NormalisableRange<float> logRange (float lo, float hi)
{
    return { lo, hi,
             [] (float s, float e, float n) { return s * std::pow (e / s, n); },
             [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
             [] (float s, float e, float v) { return juce::jlimit (s, e, v); } };
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto freqAttr = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return formatFreq (v); });
    auto dbAttr   = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return formatDb (v); });
    auto qAttr    = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 2); });
    auto msAttr   = AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 10.0f ? String (v, 1) + " ms" : String (roundToInt (v)) + " ms"; });

    const float defaultFreqs[numBands] = { 40.0f, 120.0f, 400.0f, 1200.0f, 4000.0f, 10000.0f };
    const int defaultTypes[numBands]   = { LowCut, LowShelf, Bell, Bell, Bell, HighShelf };

    for (int b = 0; b < numBands; ++b)
    {
        const auto prefix = "Band " + String (b + 1) + " ";
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "on"), 1 }, prefix + "On", false));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "type"), 1 }, prefix + "Type", typeNames, defaultTypes[b]));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "freq"), 1 }, prefix + "Freq", logRange (20.0f, 20000.0f), defaultFreqs[b], freqAttr));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "gain"), 1 }, prefix + "Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f, dbAttr));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "q"), 1 }, prefix + "Q", logRange (0.1f, 18.0f), 0.707f, qAttr));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "slope"), 1 }, prefix + "Slope", slopeNames, 1));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "place"), 1 }, prefix + "Placement", placementNames, Stereo));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "dyn"), 1 }, prefix + "Dynamic", false));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "thresh"), 1 }, prefix + "Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -24.0f, dbAttr));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "range"), 1 }, prefix + "Range", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), -6.0f, dbAttr));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "attack"), 1 }, prefix + "Attack", logRange (0.1f, 200.0f), 10.0f, msAttr));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "release"), 1 }, prefix + "Release", logRange (5.0f, 2000.0f), 120.0f, msAttr));
        // "on" = the band exists (is shown in the graph); "act" = it is not bypassed; "sc" = its dynamics listen to the sidechain input
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "act"), 2 }, prefix + "Active", true));
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "sc"), 2 }, prefix + "Sidechain", false));
    }

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { airOn, 1 }, "Air On", false));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { airFreq, 1 }, "Air Freq", logRange (1000.0f, 16000.0f), 8000.0f, freqAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { airDrive, 1 }, "Air Drive", NormalisableRange<float> (0.0f, 24.0f, 0.1f), 6.0f, dbAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { airTone, 1 }, "Air Tone", NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)); })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { airMix, 1 }, "Air Mix", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 50.0f,
                                                       AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + "%"; })));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { airChar, 1 }, "Air Character", characterNames, Tape));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { airOs, 2 }, "Air Oversampling", oversamplingNames, 1));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { outGain, 1 }, "Output", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f, dbAttr));

    return layout;
}
} // namespace params
