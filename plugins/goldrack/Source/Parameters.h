#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

// Parameter ids, ranges and helpers shared by the processor, the GUI, the presets and the tests.
namespace params
{
// Modules of the chain. The numbering is also the default processing order.
enum Module { DePlose = 0, Eq, Comp, DeEss, Sat, numModules };

inline const char* moduleName (int m)
{
    static const char* names[] = { "De-plose", "EQ", "Comp", "De-ess", "Saturate" };
    return names[juce::jlimit (0, numModules - 1, m)];
}

// EQ colours. Names describe a style of console, they are not product names.
enum Color { Clean = 0, BritishE, BritishG, ClassA, American, numColors };
inline const juce::StringArray colorNames { "Clean", "British E", "British G", "Class A", "American" };
inline const juce::StringArray colorShortNames { "Clean", "Brit E", "Brit G", "Class A", "US 550" };

enum SatMode { Vintage = 0, Modern };
enum DeEssMode { Split = 0, Wide };

// Global
inline constexpr const char* inGain  = "in";
inline constexpr const char* outGain = "out";
inline constexpr const char* hq      = "hq";
inline constexpr const char* order   = "order";

// On/off of each module, indexed by Module
inline const char* moduleOn (int m)
{
    static const char* ids[] = { "dplOn", "eqOn", "cmpOn", "desOn", "satOn" };
    return ids[juce::jlimit (0, numModules - 1, m)];
}

// EQ
inline constexpr const char* eqColor   = "eqColor";
inline constexpr const char* eqHpf     = "eqHpf";
inline constexpr const char* eqLow     = "eqLow";
inline constexpr const char* eqMid     = "eqMid";
inline constexpr const char* eqMidFreq = "eqMidFreq";
inline constexpr const char* eqHigh    = "eqHigh";
inline constexpr const char* eqAir     = "eqAir";
inline constexpr const char* eqSat     = "eqSat";

// Saturation
inline constexpr const char* satMode  = "satMode";
inline constexpr const char* satDrive = "satDrive";
inline constexpr const char* satTone  = "satTone";
inline constexpr const char* satMix   = "satMix";
inline constexpr const char* satOut   = "satOut";

// De-esser
inline constexpr const char* desMode   = "desMode";
inline constexpr const char* desFreq   = "desFreq";
inline constexpr const char* desThresh = "desThresh";
inline constexpr const char* desRange  = "desRange";
inline constexpr const char* desListen = "desListen";
inline constexpr const char* desSc     = "desSc";

// De-ploser
inline constexpr const char* dplFreq   = "dplFreq";
inline constexpr const char* dplThresh = "dplThresh";
inline constexpr const char* dplRange  = "dplRange";
inline constexpr const char* dplListen = "dplListen";

// Compressor
inline constexpr const char* cmpAmount  = "cmpAmount";
inline constexpr const char* cmpGate    = "cmpGate";
inline constexpr const char* cmpOut     = "cmpOut";
inline constexpr const char* cmpAttack  = "cmpAttack";
inline constexpr const char* cmpRelease = "cmpRelease";
inline constexpr const char* cmpAuto    = "cmpAuto";
inline constexpr const char* cmpRatio   = "cmpRatio";
inline constexpr const char* cmpSc      = "cmpSc";

// Parameters that belong to each module (used by the module reset button).
inline juce::StringArray moduleParamIds (int m)
{
    switch (m)
    {
        case Eq:      return { eqColor, eqHpf, eqLow, eqMid, eqMidFreq, eqHigh, eqAir, eqSat };
        case Sat:     return { satMode, satDrive, satTone, satMix, satOut };
        case DeEss:   return { desMode, desFreq, desThresh, desRange, desListen, desSc };
        case DePlose: return { dplFreq, dplThresh, dplRange, dplListen };
        case Comp:    return { cmpAmount, cmpGate, cmpOut, cmpAttack, cmpRelease, cmpAuto, cmpRatio, cmpSc };
        default:      return {};
    }
}

inline constexpr float hpfOffBelow = 20.0f; // the HPF knob at its minimum (16 Hz) means "off"
inline constexpr float gateOffBelow = -79.5f;

// ---------------------------------------------------------------------------------------------
// Processing order: a permutation of the 5 modules stored as one integer 0..119 (Lehmer code).
// 0 is the default order DePlose, Eq, Comp, DeEss, Sat.
inline constexpr int numOrders = 120;
using Order = std::array<int, numModules>;

inline Order decodeOrder (int index)
{
    index = juce::jlimit (0, numOrders - 1, index);
    std::array<int, numModules> pool { 0, 1, 2, 3, 4 };
    int remaining = numModules;
    Order out {};
    int factorial = 24;
    for (int i = 0; i < numModules; ++i)
    {
        const int pick = factorial > 0 ? index / factorial : 0;
        if (factorial > 0) index %= factorial;
        out[(size_t) i] = pool[(size_t) pick];
        for (int k = pick; k < remaining - 1; ++k)
            pool[(size_t) k] = pool[(size_t) k + 1];
        --remaining;
        if (remaining > 1) factorial /= remaining; else factorial = 0;
    }
    return out;
}

inline int encodeOrder (const Order& o)
{
    std::array<int, numModules> pool { 0, 1, 2, 3, 4 };
    int remaining = numModules, index = 0, factorial = 24;
    for (int i = 0; i < numModules; ++i)
    {
        int pos = 0;
        while (pos < remaining && pool[(size_t) pos] != o[(size_t) i]) ++pos;
        if (pos == remaining) return 0; // not a permutation
        index += pos * factorial;
        for (int k = pos; k < remaining - 1; ++k)
            pool[(size_t) k] = pool[(size_t) k + 1];
        --remaining;
        if (remaining > 1) factorial /= remaining; else factorial = 0;
    }
    return index;
}

// ---------------------------------------------------------------------------------------------
inline juce::NormalisableRange<float> freqRange (float lo, float hi, float centre)
{
    juce::NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

inline juce::String hzText (float v)
{
    return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + "k"
                        : juce::String (juce::roundToInt (v)) + " Hz";
}

inline juce::String dbText (float v, int decimals = 1)
{
    const auto s = juce::String (std::abs (v) < 0.05f ? 0.0f : v, decimals);
    return (v > 0.049f ? "+" : "") + s;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    const auto attrDb = [] (int decimals = 1)
    {
        return AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([decimals] (float v, int) { return dbText (v, decimals); });
    };
    const auto attrHz = AudioParameterFloatAttributes().withLabel ("Hz")
        .withStringFromValueFunction ([] (float v, int) { return hzText (v); });
    const auto attrPct = AudioParameterFloatAttributes().withLabel ("%")
        .withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + "%"; });
    const auto attrMs = AudioParameterFloatAttributes().withLabel ("ms")
        .withStringFromValueFunction ([] (float v, int) { return v < 10.0f ? String (v, 1) + " ms" : String (roundToInt (v)) + " ms"; });

    auto addFloat = [&layout] (const char* id, const char* name, NormalisableRange<float> range, float def,
                               AudioParameterFloatAttributes attr)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def, attr));
    };
    auto addBool = [&layout] (const char* id, const char* name, bool def)
    {
        layout.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };
    auto addChoice = [&layout] (const char* id, const char* name, const StringArray& items, int def)
    {
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };

    // Global
    addFloat (inGain, "Input", { -24.0f, 24.0f, 0.1f }, 0.0f, attrDb());
    addFloat (outGain, "Output", { -24.0f, 24.0f, 0.1f }, 0.0f, attrDb());
    addBool (hq, "HQ (2x oversampling)", true);
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { order, 1 }, "Module order", 0, numOrders - 1, 0,
                    AudioParameterIntAttributes().withAutomatable (false)));

    addBool (moduleOn (DePlose), "De-plose On", true);
    addBool (moduleOn (Eq), "EQ On", true);
    addBool (moduleOn (Comp), "Comp On", true);
    addBool (moduleOn (DeEss), "De-ess On", true);
    addBool (moduleOn (Sat), "Saturate On", false);

    // EQ
    addChoice (eqColor, "EQ Color", colorNames, Clean);
    addFloat (eqHpf, "EQ HPF", freqRange (16.0f, 500.0f, 90.0f), 16.0f,
              AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
                  { return v < hpfOffBelow ? String ("Off") : hzText (v); }));
    addFloat (eqLow, "EQ Low", { -15.0f, 15.0f, 0.1f }, 0.0f, attrDb());
    addFloat (eqMid, "EQ Mid", { -15.0f, 15.0f, 0.1f }, 0.0f, attrDb());
    addFloat (eqMidFreq, "EQ Mid Freq", freqRange (200.0f, 8000.0f, 1500.0f), 1500.0f, attrHz);
    addFloat (eqHigh, "EQ High", { -15.0f, 15.0f, 0.1f }, 0.0f, attrDb());
    addFloat (eqAir, "EQ Air", { -12.0f, 12.0f, 0.1f }, 0.0f, attrDb());
    addFloat (eqSat, "EQ Color Sat", { 0.0f, 100.0f, 1.0f }, 30.0f, attrPct);

    // Saturation
    addChoice (satMode, "Sat Mode", { "Vintage", "Modern" }, Vintage);
    addFloat (satDrive, "Sat Drive", { 0.0f, 24.0f, 0.1f }, 6.0f, attrDb());
    addFloat (satTone, "Sat Tone", { -100.0f, 100.0f, 1.0f }, 0.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                  { const int i = roundToInt (v); return i == 0 ? String ("0") : (i > 0 ? "+" : "") + String (i); }));
    addFloat (satMix, "Sat Mix", { 0.0f, 100.0f, 1.0f }, 100.0f, attrPct);
    addFloat (satOut, "Sat Output", { -12.0f, 12.0f, 0.1f }, 0.0f, attrDb());

    // De-esser
    addChoice (desMode, "De-ess Mode", { "Split", "Wide" }, Split);
    addFloat (desFreq, "De-ess Freq", freqRange (2000.0f, 12000.0f, 6000.0f), 6500.0f, attrHz);
    addFloat (desThresh, "De-ess Threshold", { -60.0f, 0.0f, 0.1f }, -20.0f, attrDb());
    addFloat (desRange, "De-ess Range", { 0.0f, 24.0f, 0.1f }, 10.0f, attrDb());
    addBool (desListen, "De-ess Listen", false);
    addBool (desSc, "De-ess Sidechain", false);

    // De-ploser
    addFloat (dplFreq, "De-plose Freq", freqRange (50.0f, 300.0f, 140.0f), 150.0f, attrHz);
    addFloat (dplThresh, "De-plose Threshold", { -60.0f, 0.0f, 0.1f }, -20.0f, attrDb());
    addFloat (dplRange, "De-plose Range", { 0.0f, 24.0f, 0.1f }, 12.0f, attrDb());
    addBool (dplListen, "De-plose Listen", false);

    // Compressor
    addFloat (cmpAmount, "Comp", { 0.0f, 10.0f, 0.01f }, 0.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); }));
    addFloat (cmpGate, "Gate", { -80.0f, -20.0f, 0.1f }, -80.0f,
              AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int)
                  { return v < gateOffBelow ? String ("Off") : String (roundToInt (v)); }));
    addFloat (cmpOut, "Comp Output", { -12.0f, 12.0f, 0.1f }, 0.0f, attrDb());
    addFloat (cmpAttack, "Comp Attack", freqRange (0.5f, 100.0f, 10.0f), 8.0f, attrMs);
    addFloat (cmpRelease, "Comp Release", freqRange (20.0f, 1000.0f, 150.0f), 150.0f, attrMs);
    addBool (cmpAuto, "Comp Auto Release", true);
    addFloat (cmpRatio, "Comp Ratio", freqRange (1.5f, 20.0f, 4.0f), 4.0f,
              AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
                  { return String (v, v < 10.0f ? 1 : 0) + ":1"; }));
    addBool (cmpSc, "Comp Sidechain", false);

    return layout;
}
} // namespace params
