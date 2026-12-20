#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace emulamic;

static_assert ((int) params::Cardioid == (int) ref::Cardioid && (int) params::Omni == (int) ref::Omni,
               "pattern ids must match the reference data");

EmulamicProcessor::EmulamicProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Emulamic", params::createLayout())
{
}

bool EmulamicProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    // Mono or stereo; a mono input can feed a stereo output. Any main layout is accepted for Logic.
    const auto out = l.getMainOutputChannelSet();
    const auto in = l.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return in == out || (in == juce::AudioChannelSet::mono() && out == juce::AudioChannelSet::stereo());
}

Params EmulamicProcessor::readParams() const
{
    auto v = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    Params p;
    p.mic = mics::clampId ((int) std::lround (v (params::mic)));
    p.inputDb = v (params::input);
    p.outputDb = v (params::output);
    p.pattern = mics::effectivePattern (p.mic, v (params::pattern) > 0.5f ? ref::Omni : ref::Cardioid);
    p.voicing = v (params::voicing);
    p.proximity = v (params::proximity);
    p.emission = v (params::tube);
    p.noise = v (params::noise) > 0.5f;
    p.mix = v (params::mix);
    p.invert = v (params::invert) > 0.5f;
    p.mode = v (params::mode) > 0.5f ? 1 : 0;
    p.oversampling = juce::jlimit (0, 3, (int) std::lround (v (params::oversampling)));
    return p;
}

void EmulamicProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store (sampleRate);
    engine.setParams (readParams());
    engine.prepare (sampleRate, samplesPerBlock, juce::jmax (1, getTotalNumOutputChannels()));
    reportedLatency.store (engine.getLatencySamples());
    setLatencySamples (reportedLatency.load());
}

void EmulamicProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int nIn = getTotalNumInputChannels();
    const int nOut = getTotalNumOutputChannels();
    const int n = buffer.getNumSamples();

    for (int ch = nIn; ch < nOut; ++ch)
        buffer.clear (ch, 0, n);

    if (nOut >= 2 && nIn == 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, n);

    engine.setParams (readParams());
    engine.process (buffer);

    // The latency changes with the phase mode and the oversampling: tell the host outside the audio thread.
    const int latency = engine.getLatencySamples();
    if (latency != reportedLatency.load())
    {
        reportedLatency.store (latency);
        triggerAsyncUpdate();
    }
}

//==============================================================================
void EmulamicProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void EmulamicProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.markClean();
        }
}

void EmulamicProcessor::pushUndoSnapshot (std::vector<float> before)
{
    if (before == presets.captureValues())
        return;
    undoStack.push_back (std::move (before));
    if (undoStack.size() > maxUndo)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
}

bool EmulamicProcessor::undo()
{
    if (undoStack.empty())
        return false;
    redoStack.push_back (presets.captureValues());
    presets.applyValues (undoStack.back());
    undoStack.pop_back();
    return true;
}

bool EmulamicProcessor::redo()
{
    if (redoStack.empty())
        return false;
    undoStack.push_back (presets.captureValues());
    presets.applyValues (redoStack.back());
    redoStack.pop_back();
    return true;
}

juce::AudioProcessorEditor* EmulamicProcessor::createEditor()
{
    return new EmulamicEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new EmulamicProcessor();
}
