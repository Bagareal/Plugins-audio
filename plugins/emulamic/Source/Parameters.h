#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/Mics.h"

// Parameter ids and the parameter layout, shared by the processor, the GUI, the presets and the tests.
namespace params
{
// Same order as ref::Cardioid / ref::Omni in DSP/Reference.h (checked in PluginProcessor.cpp).
enum Pattern { Cardioid = 0, Omni = 1 };

inline constexpr const char* mic          = "mic";            // index into emulamic::mics (0 = C-800G)
inline constexpr const char* input        = "input";
inline constexpr const char* pattern      = "pattern";
inline constexpr const char* voicing      = "voicing";
inline constexpr const char* proximity    = "proximity";
inline constexpr const char* tube         = "tube";
inline constexpr const char* noise        = "noise";
inline constexpr const char* output       = "output";
inline constexpr const char* mix          = "mix";
inline constexpr const char* invert       = "invert";
inline constexpr const char* mode         = "mode";          // 0 = low latency, 1 = linear phase
inline constexpr const char* oversampling = "oversampling";  // 0..3 = 1x, 2x, 4x, 8x

inline juce::String percentText (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
inline juce::String decibelText (float v, int) { return (v > 0.05f ? "+" : "") + juce::String (v, 1) + " dB"; }

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using F = juce::AudioParameterFloat;
    using R = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout l;

    auto add = [&l] (const char* id, const char* name, R range, float def, std::function<juce::String (float, int)> text)
    {
        l.add (std::make_unique<F> (juce::ParameterID { id, 1 }, name, range, def,
                                    juce::AudioParameterFloatAttributes().withStringFromValueFunction (text)));
    };

    add (input,     "Input",     R (-24.0f, 24.0f, 0.1f), 0.0f, decibelText);
    add (voicing,   "Voicing",   R (0.0f, 1.0f, 0.001f),  1.0f, percentText);
    add (proximity, "Proximity", R (0.0f, 1.0f, 0.001f),  0.0f, percentText);
    add (tube,      "Tube",      R (0.6f, 1.4f, 0.001f),  1.0f, percentText);
    add (output,    "Output",    R (-24.0f, 24.0f, 0.1f), 0.0f, decibelText);
    add (mix,       "Mix",       R (0.0f, 1.0f, 0.001f),  1.0f, percentText);

    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { pattern, 1 }, "Pattern",
                                                         juce::StringArray { "Cardioid", "Omni" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { mode, 1 }, "Phase mode",
                                                         juce::StringArray { "Low latency", "Linear phase" }, 0));
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { oversampling, 1 }, "Oversampling",
                                                         juce::StringArray { "1x", "2x", "4x", "8x" }, 1));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { noise, 1 }, "Self-noise", false));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { invert, 1 }, "Polarity invert", false));

    // Added last so that the order of the older parameters does not change. Sessions and presets saved before it
    // existed do not have it and load as the C-800G.
    juce::StringArray micNames;
    for (int i = 0; i < emulamic::mics::Count; ++i)
        micNames.add (emulamic::mics::info (i).name);
    l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { mic, 1 }, "Microphone", micNames, 0));
    return l;
}
} // namespace params
