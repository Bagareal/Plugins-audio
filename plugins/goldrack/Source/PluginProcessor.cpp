#include "PluginProcessor.h"
#include "PluginEditor.h"

GoldRackProcessor::GoldRackProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                          .withInput ("Sidechain", juce::AudioChannelSet::stereo(), true)), // enabled by default: Logic only offers its Side Chain menu that way
      apvts (*this, nullptr, "goldRack", params::createLayout())
{
}

bool GoldRackProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    // Main input and output must match, the sidechain can be anything (as in the JUCE NoiseGate
    // example: this lets Logic offer its Side Chain menu). The first two channels are processed.
    return layouts.getMainInputChannelSet() == layouts.getMainOutputChannelSet()
        && ! layouts.getMainInputChannelSet().isDisabled();
}

dsp::ChainSettings GoldRackProcessor::readSettings() const
{
    using namespace params;
    auto v = [this] (const char* id) { return p (id)->load(); };
    auto b = [&v] (const char* id) { return v (id) > 0.5f; };

    dsp::ChainSettings s;
    s.order = decodeOrder ((int) v (order));
    for (int m = 0; m < numModules; ++m)
        s.on[(size_t) m] = b (moduleOn (m));

    s.eq.color = (int) v (eqColor);
    s.eq.hpf = v (eqHpf);
    s.eq.low = v (eqLow);
    s.eq.mid = v (eqMid);
    s.eq.midFreq = v (eqMidFreq);
    s.eq.high = v (eqHigh);
    s.eq.air = v (eqAir);
    s.eq.sat = v (eqSat) * 0.01f;

    s.sat.mode = (int) v (satMode);
    s.sat.driveDb = v (satDrive);
    s.sat.tone = v (satTone) * 0.01f;
    s.sat.mix = v (satMix) * 0.01f;
    s.sat.outDb = v (satOut);

    s.deEss.mode = (int) v (desMode);
    s.deEss.freq = v (desFreq);
    s.deEss.threshDb = v (desThresh);
    s.deEss.rangeDb = v (desRange);
    s.deEss.listen = b (desListen);
    s.deEss.sidechain = b (desSc);

    s.dePlose.freq = v (dplFreq);
    s.dePlose.threshDb = v (dplThresh);
    s.dePlose.rangeDb = v (dplRange);
    s.dePlose.listen = b (dplListen);

    s.comp.amount = v (cmpAmount);
    s.comp.gateDb = v (cmpGate);
    s.comp.outDb = v (cmpOut);
    s.comp.attackMs = v (cmpAttack);
    s.comp.releaseMs = v (cmpRelease);
    s.comp.autoRelease = b (cmpAuto);
    s.comp.ratio = v (cmpRatio);
    s.comp.sidechain = b (cmpSc);
    return s;
}

void GoldRackProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    currentSampleRate.store (sampleRate);
    maxBlock = std::max (1, samplesPerBlock);
    prepareEngine();

    inputGain.reset (sampleRate, 0.05);
    outputGain.reset (sampleRate, 0.05);
    inputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p (params::inGain)->load()));
    outputGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (p (params::outGain)->load()));

    monoScratch.assign ((size_t) maxBlock, 0.0f);
    sidechainScratch.setSize (2, maxBlock, false, true, false);
    analyzerFifo.reset();
}

void GoldRackProcessor::prepareEngine()
{
    const double fs = currentSampleRate.load();
    using OS = juce::dsp::Oversampling<float>;
    oversampler = std::make_unique<OS> (2, 1, OS::filterHalfBandPolyphaseIIR, true, true);
    scOversampler = std::make_unique<OS> (2, 1, OS::filterHalfBandPolyphaseIIR, true, true);
    oversampler->initProcessing ((size_t) maxBlock);
    scOversampler->initProcessing ((size_t) maxBlock);

    const auto settings = readSettings();
    for (int i = 0; i < 2; ++i)
    {
        chains[i].setSettings (settings);
        chains[i].prepare (fs * (i == 0 ? 1.0 : 2.0));
    }
    activeHq = p (params::hq)->load() > 0.5f ? 1 : 0;
    reportedLatency.store (activeHq == 1 ? juce::roundToInt (oversampler->getLatencyInSamples()) : 0);
    setLatencySamples (reportedLatency.load());
}

void GoldRackProcessor::applyGain (juce::SmoothedValue<float>& gain, float* const* ch, int numChannels, int numSamples)
{
    if (gain.isSmoothing())
    {
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = gain.getNextValue();
            for (int c = 0; c < numChannels; ++c)
                ch[c][i] *= g;
        }
    }
    else if (std::abs (gain.getCurrentValue() - 1.0f) > 1.0e-6f)
    {
        for (int c = 0; c < numChannels; ++c)
            juce::FloatVectorOperations::multiply (ch[c], gain.getCurrentValue(), numSamples);
    }
}

void GoldRackProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numChannels = std::min (getMainBusNumInputChannels(), 2);
    const int numSamples = buffer.getNumSamples();

    // Sidechain input (if the host provides one): copy it before the unused channels are cleared.
    const float* scPtrs[2] = { nullptr, nullptr };
    bool haveSc = false;
    if (getBusCount (true) > 1 && getBus (true, 1)->isEnabled() && numSamples <= sidechainScratch.getNumSamples())
    {
        auto sc = getBusBuffer (buffer, true, 1);
        if (sc.getNumChannels() > 0)
        {
            for (int c = 0; c < 2; ++c)
                sidechainScratch.copyFrom (c, 0, sc, std::min (c, sc.getNumChannels() - 1), 0, numSamples);
            scPtrs[0] = sidechainScratch.getReadPointer (0);
            scPtrs[1] = sidechainScratch.getReadPointer (1);
            haveSc = true;
        }
    }

    for (int c = getMainBusNumOutputChannels(); c < buffer.getNumChannels(); ++c)
        buffer.clear (c, 0, numSamples);
    if (numChannels == 0 || numSamples == 0)
        return;
    if (numSamples > maxBlock)
    {
        // The host sent a bigger block than announced: process it in pieces.
        juce::AudioBuffer<float> part;
        for (int pos = 0; pos < numSamples; pos += maxBlock)
        {
            const int n = std::min (maxBlock, numSamples - pos);
            part.setDataToReferTo (buffer.getArrayOfWritePointers(), buffer.getNumChannels(), pos, n);
            juce::MidiBuffer none;
            processBlock (part, none);
        }
        return;
    }

    float* ch[2] = { buffer.getWritePointer (0), numChannels > 1 ? buffer.getWritePointer (1) : nullptr };

    inputGain.setTargetValue (juce::Decibels::decibelsToGain (p (params::inGain)->load()));
    applyGain (inputGain, ch, numChannels, numSamples);
    float inPeak = 0.0f, inRms = 0.0f;
    for (int c = 0; c < numChannels; ++c)
    {
        inPeak = std::max (inPeak, buffer.getMagnitude (c, 0, numSamples));
        inRms = std::max (inRms, buffer.getRMSLevel (c, 0, numSamples));
    }
    inputLevel.store (inPeak);
    inputRms.store (inRms);

    const auto settings = readSettings();
    const int hq = p (params::hq)->load() > 0.5f ? 1 : 0;
    if (hq != activeHq)
    {
        activeHq = hq;
        chains[hq].reset();
        oversampler->reset();
        scOversampler->reset();
        const int latency = hq == 1 ? juce::roundToInt (oversampler->getLatencyInSamples()) : 0;
        if (latency != reportedLatency.load())
        {
            reportedLatency.store (latency);
            triggerAsyncUpdate();
        }
    }
    auto& chain = chains[activeHq.load()];
    chain.setSettings (settings);

    if (activeHq == 1)
    {
        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);
        auto up = oversampler->processSamplesUp (block);
        float* upPtrs[2] = { up.getChannelPointer (0), numChannels > 1 ? up.getChannelPointer (1) : nullptr };
        const float* scUp[2] = { nullptr, nullptr };
        if (haveSc)
        {
            juce::dsp::AudioBlock<float> scBlock (sidechainScratch.getArrayOfWritePointers(), 2, (size_t) numSamples);
            auto scBlockUp = scOversampler->processSamplesUp (scBlock);
            scUp[0] = scBlockUp.getChannelPointer (0);
            scUp[1] = scBlockUp.getChannelPointer (1);
        }
        chain.process (upPtrs, numChannels, (int) up.getNumSamples(), haveSc ? scUp : nullptr);
        oversampler->processSamplesDown (block);
    }
    else
    {
        chain.process (ch, numChannels, numSamples, haveSc ? scPtrs : nullptr);
    }

    outputGain.setTargetValue (juce::Decibels::decibelsToGain (p (params::outGain)->load()));
    applyGain (outputGain, ch, numChannels, numSamples);
    float outPeak = 0.0f;
    for (int c = 0; c < numChannels; ++c)
        outPeak = std::max (outPeak, buffer.getMagnitude (c, 0, numSamples));
    outputLevel.store (outPeak);

    // Analyzer feed (mono sum)
    for (int i = 0; i < numSamples; ++i)
        monoScratch[(size_t) i] = numChannels == 2 ? 0.5f * (ch[0][i] + ch[1][i]) : ch[0][i];
    if (analyzerFifo.getFreeSpace() >= numSamples)
    {
        const auto scope = analyzerFifo.write (numSamples);
        if (scope.blockSize1 > 0) std::copy_n (monoScratch.data(), scope.blockSize1, analyzerBuffer.data() + scope.startIndex1);
        if (scope.blockSize2 > 0) std::copy_n (monoScratch.data() + scope.blockSize1, scope.blockSize2, analyzerBuffer.data() + scope.startIndex2);
    }
}

float GoldRackProcessor::getGainReduction (int module) const noexcept
{
    const auto& chain = chains[std::max (0, activeHq.load())];
    switch (module)
    {
        case params::DeEss:   return chain.deEss.meter.value.load();
        case params::DePlose: return chain.dePlose.meter.value.load();
        case params::Comp:    return chain.comp.meter.value.load();
        default:              return 0.0f;
    }
}

int GoldRackProcessor::pullAnalyzerSamples (float* dest, int maxSamples)
{
    const int n = std::min (maxSamples, analyzerFifo.getNumReady());
    const auto scope = analyzerFifo.read (n);
    if (scope.blockSize1 > 0) std::copy_n (analyzerBuffer.data() + scope.startIndex1, scope.blockSize1, dest);
    if (scope.blockSize2 > 0) std::copy_n (analyzerBuffer.data() + scope.startIndex2, scope.blockSize2, dest + scope.blockSize1);
    return n;
}

void GoldRackProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void GoldRackProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            presets.markClean();
        }
}

void GoldRackProcessor::pushUndoSnapshot (std::vector<float> before)
{
    if (before == presets.captureValues())
        return;
    undoStack.push_back (std::move (before));
    if (undoStack.size() > maxUndo)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
}

bool GoldRackProcessor::undo()
{
    if (undoStack.empty())
        return false;
    redoStack.push_back (presets.captureValues());
    presets.applyValues (undoStack.back());
    undoStack.pop_back();
    return true;
}

bool GoldRackProcessor::redo()
{
    if (redoStack.empty())
        return false;
    undoStack.push_back (presets.captureValues());
    presets.applyValues (redoStack.back());
    redoStack.pop_back();
    return true;
}

juce::AudioProcessorEditor* GoldRackProcessor::createEditor()
{
    return new GoldRackEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GoldRackProcessor();
}
