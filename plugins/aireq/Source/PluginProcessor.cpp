#include "PluginProcessor.h"
#include "PluginEditor.h"

AirEqAudioProcessor::AirEqAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)), // enabled by default, as in the JUCE NoiseGate example: Logic only offers its Side Chain menu that way
      apvts (*this, nullptr, "AirEQ", params::createLayout())
{
    for (int b = 0; b < params::numBands; ++b)
    {
        auto& p = bandParams[(size_t) b];
        auto get = [this, b] (const char* name) { return apvts.getRawParameterValue (params::bandId (b, name)); };
        p.on = get ("on"); p.type = get ("type"); p.freq = get ("freq"); p.gain = get ("gain");
        p.q = get ("q"); p.slope = get ("slope"); p.place = get ("place"); p.dyn = get ("dyn");
        p.thresh = get ("thresh"); p.range = get ("range"); p.attack = get ("attack"); p.release = get ("release");
        p.act = get ("act"); p.sc = get ("sc");
    }
}

bool AirEqAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Same rule as the JUCE NoiseGate example: the main input and output must match, the sidechain
    // can be anything. Accepting every main layout lets the AU report "any channel count" to Logic,
    // which is what makes Logic offer its Side Chain menu. Only the first two main channels are
    // processed; any further channels (surround) pass through untouched.
    return layouts.getMainInputChannelSet() == layouts.getMainOutputChannelSet()
        && ! layouts.getMainInputChannelSet().isDisabled();
}

dsp::BandSettings AirEqAudioProcessor::readBandSettings (int band) const
{
    const auto& p = bandParams[(size_t) band];
    dsp::BandSettings s;
    s.on = p.on->load() > 0.5f;
    s.act = p.act->load() > 0.5f;
    s.sc = p.sc->load() > 0.5f;
    s.type = (int) p.type->load();
    s.freq = p.freq->load();
    s.gain = p.gain->load();
    s.q = p.q->load();
    s.slope = (int) p.slope->load();
    s.place = (int) p.place->load();
    s.dyn = p.dyn->load() > 0.5f;
    s.thresh = p.thresh->load();
    s.range = p.range->load();
    s.attackMs = p.attack->load();
    s.releaseMs = p.release->load();
    return s;
}

void AirEqAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store (sampleRate);
    const int numChannels = std::min (getMainBusNumOutputChannels(), 2);

    for (int b = 0; b < params::numBands; ++b)
    {
        bands[(size_t) b].setSettings (readBandSettings (b));
        bands[(size_t) b].prepare (sampleRate);
    }

    air.setParameters (apvts.getRawParameterValue (params::airOn)->load() > 0.5f,
                       apvts.getRawParameterValue (params::airFreq)->load(),
                       apvts.getRawParameterValue (params::airDrive)->load(),
                       apvts.getRawParameterValue (params::airTone)->load(),
                       apvts.getRawParameterValue (params::airMix)->load(),
                       (int) apvts.getRawParameterValue (params::airChar)->load());
    air.setOversamplingStages ((int) apvts.getRawParameterValue (params::airOs)->load());
    air.prepare (sampleRate, samplesPerBlock, numChannels);
    reportedLatency.store (juce::roundToInt (air.getLatencyInSamples()));
    setLatencySamples (reportedLatency.load());

    outputGain.reset (sampleRate, 0.05);
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (params::outGain)->load()));

    monoScratch.assign ((size_t) samplesPerBlock, 0.0f);
    sidechainScratch.setSize (2, samplesPerBlock, false, true, false);
    analyzerFifo.reset();
}

void AirEqAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = std::min (getMainBusNumInputChannels(), 2);
    const int numSamples = buffer.getNumSamples();

    // Sidechain input (if the host provides one): copy it before the unused channels are cleared.
    const float* scPtrs[2] = { nullptr, nullptr };
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled() && numSamples <= sidechainScratch.getNumSamples())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0 && numChannels > 0)
        {
            for (int c = 0; c < 2; ++c)
                sidechainScratch.copyFrom (c, 0, sc, std::min (c, sc.getNumChannels() - 1), 0, numSamples);
            if (numChannels == 2)
                for (int i = 0; i < numSamples; ++i)
                {
                    const float l = sidechainScratch.getSample (0, i), r = sidechainScratch.getSample (1, i);
                    sidechainScratch.setSample (0, i, 0.5f * (l + r));
                    sidechainScratch.setSample (1, i, 0.5f * (l - r));
                }
            scPtrs[0] = sidechainScratch.getReadPointer (0);
            scPtrs[1] = numChannels > 1 ? sidechainScratch.getReadPointer (1) : nullptr;
        }
    }

    for (int c = getMainBusNumOutputChannels(); c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, numSamples); // sidechain channels: already copied above
    if (numChannels == 0 || numSamples == 0)
        return;

    for (int b = 0; b < params::numBands; ++b)
        bands[(size_t) b].setSettings (readBandSettings (b));

    float* ch[2] = { buffer.getWritePointer (0), numChannels > 1 ? buffer.getWritePointer (1) : nullptr };

    // L/R -> M/S
    if (numChannels == 2)
        for (int i = 0; i < numSamples; ++i)
        {
            const float l = ch[0][i], r = ch[1][i];
            ch[0][i] = 0.5f * (l + r);
            ch[1][i] = 0.5f * (l - r);
        }

    for (auto& band : bands)
        band.process (ch, numChannels, numSamples, scPtrs[0] != nullptr ? scPtrs : nullptr);

    // M/S -> L/R
    if (numChannels == 2)
        for (int i = 0; i < numSamples; ++i)
        {
            const float m = ch[0][i], s = ch[1][i];
            ch[0][i] = m + s;
            ch[1][i] = m - s;
        }

    air.setParameters (apvts.getRawParameterValue (params::airOn)->load() > 0.5f,
                       apvts.getRawParameterValue (params::airFreq)->load(),
                       apvts.getRawParameterValue (params::airDrive)->load(),
                       apvts.getRawParameterValue (params::airTone)->load(),
                       apvts.getRawParameterValue (params::airMix)->load(),
                       (int) apvts.getRawParameterValue (params::airChar)->load());

    air.setOversamplingStages ((int) apvts.getRawParameterValue (params::airOs)->load());
    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);
    air.process (block);

    // The oversampling setting changes the latency: tell the host (from the message thread).
    const int latency = juce::roundToInt (air.getLatencyInSamples());
    if (latency != reportedLatency.load())
    {
        reportedLatency.store (latency);
        triggerAsyncUpdate();
    }

    outputGain.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (params::outGain)->load()));
    if (outputGain.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = outputGain.getNextValue();
            for (int c = 0; c < numChannels; ++c)
                ch[c][i] *= g;
        }
    }
    else if (std::abs (outputGain.getCurrentValue() - 1.0f) > 1.0e-6f)
    {
        for (int c = 0; c < numChannels; ++c)
            juce::FloatVectorOperations::multiply (ch[c], outputGain.getCurrentValue(), numSamples);
    }

    // Analyzer feed (mono sum)
    if ((int) monoScratch.size() < numSamples)
        return; // host gave a bigger block than announced: skip the analyzer, never allocate here
    for (int i = 0; i < numSamples; ++i)
        monoScratch[(size_t) i] = numChannels == 2 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];

    if (analyzerFifo.getFreeSpace() >= numSamples)
    {
        const auto scope = analyzerFifo.write (numSamples);
        if (scope.blockSize1 > 0) std::copy_n (monoScratch.data(), scope.blockSize1, analyzerBuffer.data() + scope.startIndex1);
        if (scope.blockSize2 > 0) std::copy_n (monoScratch.data() + scope.blockSize1, scope.blockSize2, analyzerBuffer.data() + scope.startIndex2);
    }
}

int AirEqAudioProcessor::pullAnalyzerSamples (float* dest, int maxSamples)
{
    const int n = std::min (maxSamples, analyzerFifo.getNumReady());
    const auto scope = analyzerFifo.read (n);
    if (scope.blockSize1 > 0) std::copy_n (analyzerBuffer.data() + scope.startIndex1, scope.blockSize1, dest);
    if (scope.blockSize2 > 0) std::copy_n (analyzerBuffer.data() + scope.startIndex2, scope.blockSize2, dest + scope.blockSize1);
    return n;
}

void AirEqAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void AirEqAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.markClean();
        }
}

void AirEqAudioProcessor::pushUndoSnapshot (std::vector<float> before)
{
    if (before == presets.captureValues())
        return;
    undoStack.push_back (std::move (before));
    if (undoStack.size() > maxUndo)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
}

bool AirEqAudioProcessor::undo()
{
    if (undoStack.empty())
        return false;
    redoStack.push_back (presets.captureValues());
    presets.applyValues (undoStack.back());
    undoStack.pop_back();
    return true;
}

bool AirEqAudioProcessor::redo()
{
    if (redoStack.empty())
        return false;
    undoStack.push_back (presets.captureValues());
    presets.applyValues (redoStack.back());
    redoStack.pop_back();
    return true;
}

juce::AudioProcessorEditor* AirEqAudioProcessor::createEditor()
{
    return new AirEqAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new AirEqAudioProcessor();
}
