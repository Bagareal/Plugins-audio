#include "MicEngine.h"

namespace emulamic
{

namespace
{
    constexpr float tinyDelta = 0.0005f;
    constexpr int maxDryLatency = 16384;

    inline float uniform (uint32_t& s) noexcept
    {
        s ^= s << 13;
        s ^= s >> 17;
        s ^= s << 5;
        return (float) (int32_t) s * (1.0f / 2147483648.0f);
    }

    // sum of four uniform values, scaled to unit variance
    inline float gaussian (uint32_t& s) noexcept
    {
        return (uniform (s) + uniform (s) + uniform (s) + uniform (s)) * 0.8660254f;
    }

    inline float peakOf (const float* d, int n) noexcept
    {
        float p = 0.0f;
        for (int i = 0; i < n; ++i)
            p = juce::jmax (p, std::abs (d[i]));
        return p;
    }
}

MicEngine::MicEngine() : juce::Thread ("Emulamic design")
{
}

MicEngine::~MicEngine()
{
    stopThread (3000);
}

//==============================================================================
void MicEngine::prepare (double sampleRate, int maxBlockSize, int numChannels)
{
    stopThread (3000);

    sr = sampleRate;
    maxBlock = juce::jmax (1, maxBlockSize);
    nch = juce::jlimit (1, 2, numChannels);

    juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, (juce::uint32) nch };
    convolution.prepare (spec);
    convolution.reset();

    work.setSize (nch, maxBlock, false, true, false);
    rampIn.assign ((size_t) maxBlock, 1.0f);
    rampOut.assign ((size_t) maxBlock, 1.0f);
    rampMix.assign ((size_t) maxBlock, 1.0f);

    for (int type = 0; type < 2; ++type)
        for (int f = 0; f < 3; ++f)
        {
            auto os = std::make_unique<juce::dsp::Oversampling<float>> (
                (size_t) nch, (size_t) (f + 1),
                type == 0 ? juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR
                          : juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,
                true, true);
            os->initProcessing ((size_t) maxBlock);
            oversamplers[(size_t) type][(size_t) f] = std::move (os);
        }
    lastOs = lastType = -1;

    const size_t dryLen = (size_t) juce::nextPowerOfTwo (maxBlock + maxDryLatency);
    for (auto& d : dry)
        d.assign (dryLen, 0.0f);
    dryMask = dryLen - 1;
    dryPos = 0;

    dcX.fill (0.0f);
    dcY.fill (0.0f);
    dcR = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 5.0 / sr);

    // Noise level: white noise whose A-weighted RMS equals the rated self-noise.
    double sum = 0.0;
    constexpr int steps = 8192;
    for (int i = 0; i < steps; ++i)
    {
        const double a = ref::aWeighting (((double) i + 0.5) * (sr * 0.5) / steps);
        sum += a * a;
    }
    const double awFactor = std::sqrt (sum / steps);
    for (int pat = 0; pat < 2; ++pat)
    {
        const double rms = 0.70710678 * std::pow (10.0, (ref::selfNoiseSplDb[pat] - ref::fullScaleSplDb) / 20.0);
        noiseSigma[(size_t) pat] = (float) (rms / awFactor);
    }

    smIn.reset (sr, 0.03);
    smOut.reset (sr, 0.03);
    smMix.reset (sr, 0.03);
    smIn.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (cur.inputDb));
    smOut.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (cur.outputDb));
    smMix.setCurrentAndTargetValue (cur.mix);

    // first tube table and voicing filter, built here so the first block is already correct
    models[0].build ((double) reqEmission.load());
    models[1] = models[0];
    activeModel.store (0);
    builtEmission = reqEmission.load();
    flipCount = processCount.load();

    builtPattern = builtMode = builtMic = -1;
    builtVoicing = builtProx = -1.0f;
    reqVersion.fetch_add (1);
    updateLatency (true);
    serviceDesign();

    settle (3000);
    startThread (juce::Thread::Priority::low);
}

int MicEngine::effectiveOversampling() const noexcept
{
    return mics::info (cur.mic).tube ? juce::jlimit (0, 3, cur.oversampling) : 0;
}

void MicEngine::updateLatency (bool resetState)
{
    const int os = effectiveOversampling();
    const int type = cur.mode == 1 ? 1 : 0;

    if (resetState && (os != lastOs || type != lastType) && os > 0 && oversamplers[(size_t) type][(size_t) os - 1] != nullptr)
        oversamplers[(size_t) type][(size_t) os - 1]->reset();

    lastOs = os;
    lastType = type;

    int total = type == 1 ? voicingTaps (sr) / 2 : 0;
    if (os > 0 && oversamplers[(size_t) type][(size_t) os - 1] != nullptr)
        total += (int) std::lround (oversamplers[(size_t) type][(size_t) os - 1]->getLatencyInSamples());

    latency.store (juce::jmin (total, maxDryLatency));
}

//==============================================================================
void MicEngine::setParams (const Params& p) noexcept
{
    cur = p;
    cur.mic = mics::clampId (p.mic);
    cur.pattern = mics::effectivePattern (cur.mic, p.pattern);

    smIn.setTargetValue (juce::Decibels::decibelsToGain (p.inputDb));
    smOut.setTargetValue (juce::Decibels::decibelsToGain (p.outputDb));
    smMix.setTargetValue (p.mix);

    if (cur.mic != sentMic || cur.pattern != sentPattern || p.mode != sentMode
        || std::abs (p.voicing - sentVoicing) > tinyDelta
        || std::abs (p.proximity - sentProx) > tinyDelta
        || std::abs (p.emission - sentEmission) > tinyDelta)
    {
        reqMic.store (cur.mic);
        reqPattern.store (cur.pattern);
        reqMode.store (p.mode);
        reqVoicing.store (p.voicing);
        reqProx.store (p.proximity);
        reqEmission.store (p.emission);
        reqVersion.fetch_add (1);

        sentMic = cur.mic;
        sentPattern = cur.pattern;
        sentMode = p.mode;
        sentVoicing = p.voicing;
        sentProx = p.proximity;
        sentEmission = p.emission;
    }

    const int type = p.mode == 1 ? 1 : 0;
    if (effectiveOversampling() != lastOs || type != lastType)
        updateLatency (true);
}

//==============================================================================
void MicEngine::run()
{
    while (! threadShouldExit())
    {
        serviceDesign();
        wait (10);
    }
}

void MicEngine::serviceDesign()
{
    const uint32_t v = reqVersion.load();
    if (v == doneVersion.load())
        return;

    const int pat = reqPattern.load(), mode = reqMode.load(), mic = reqMic.load();
    const float vo = reqVoicing.load(), px = reqProx.load(), em = reqEmission.load();

    if (reqVersion.load() != v)
        return;   // the audio thread changed something while we read: pick it up next time

    if (pat != builtPattern || mode != builtMode || mic != builtMic
        || std::abs (vo - builtVoicing) > 1.0e-4f || std::abs (px - builtProx) > 1.0e-4f)
    {
        const auto ir = designVoicingIr (pat, (double) vo, (double) px, sr, mode == 1, mic);

        juce::AudioBuffer<float> buf (1, (int) ir.size());
        std::copy (ir.begin(), ir.end(), buf.getWritePointer (0));

        convolution.loadImpulseResponse (std::move (buf), sr,
                                         juce::dsp::Convolution::Stereo::yes,
                                         juce::dsp::Convolution::Trim::no,
                                         juce::dsp::Convolution::Normalise::no);
        irLoadedTaps.store ((int) ir.size());

        builtPattern = pat;
        builtMode = mode;
        builtMic = mic;
        builtVoicing = vo;
        builtProx = px;
    }

    if (std::abs (em - builtEmission) > 1.0e-4f)
    {
        // The audio thread may still be reading the table we are about to overwrite, so wait
        // until it has started two blocks since the last switch.
        const auto t0 = juce::Time::getMillisecondCounter();
        while (processCount.load() < flipCount + 2 && juce::Time::getMillisecondCounter() - t0 < 300 && ! threadShouldExit())
            juce::Thread::sleep (2);

        const int inactive = 1 - activeModel.load();
        models[(size_t) inactive].build ((double) em);
        activeModel.store (inactive, std::memory_order_release);
        flipCount = processCount.load();
        builtEmission = em;
    }

    doneVersion.store (v);
}

bool MicEngine::settle (int timeoutMs)
{
    juce::AudioBuffer<float> silence (nch, juce::jmin (maxBlock, 256));
    silence.clear();

    const auto t0 = juce::Time::getMillisecondCounter();
    for (;;)
    {
        if (! isThreadRunning())
            serviceDesign();

        // lets the convolution install an impulse response that has finished loading
        juce::dsp::AudioBlock<float> blk (silence);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (blk));

        if (doneVersion.load() == reqVersion.load() && convolution.getCurrentIRSize() == irLoadedTaps.load())
            return true;

        if (juce::Time::getMillisecondCounter() - t0 > (juce::uint32) timeoutMs)
            return false;

        juce::Thread::sleep (5);
    }
}

//==============================================================================
void MicEngine::process (juce::AudioBuffer<float>& buffer) noexcept
{
    processCount.fetch_add (1);

    const int total = buffer.getNumSamples();
    const int nc = juce::jmin (buffer.getNumChannels(), nch);

    for (int pos = 0; pos < total; pos += maxBlock)
        processChunk (buffer, pos, juce::jmin (maxBlock, total - pos), nc);
}

void MicEngine::processChunk (juce::AudioBuffer<float>& buffer, int start, int n, int nc) noexcept
{
    const TubeModel& tube = models[(size_t) activeModel.load (std::memory_order_acquire)];
    const int pattern = cur.pattern == ref::Omni ? ref::Omni : ref::Cardioid;   // already limited to what the microphone has
    const bool tubeOn = mics::info (cur.mic).tube;
    const float sens = (float) ref::relativeSensitivity (pattern);
    const float k = (float) tube.driveVolts * sens;   // grid volts per unit of the voiced signal
    const float invK = 1.0f / k;
    const int osIdx = effectiveOversampling();
    const int type = cur.mode == 1 ? 1 : 0;
    const int L = latency.load();

    for (int i = 0; i < n; ++i)
    {
        rampIn[(size_t) i] = smIn.getNextValue();
        rampOut[(size_t) i] = smOut.getNextValue() * (cur.invert ? -1.0f : 1.0f);
        rampMix[(size_t) i] = smMix.getNextValue();
    }

    // 1. keep the dry signal for the mix and apply the input gain
    float inPk = 0.0f;
    for (int ch = 0; ch < nc; ++ch)
    {
        const float* src = buffer.getReadPointer (ch, start);
        float* w = work.getWritePointer (ch);
        auto& d = dry[(size_t) ch];

        for (int i = 0; i < n; ++i)
        {
            d[(dryPos + (size_t) i) & dryMask] = src[i];
            w[i] = src[i] * rampIn[(size_t) i];
        }
        inPk = juce::jmax (inPk, peakOf (w, n));
    }

    // 2. capsule voicing
    juce::dsp::AudioBlock<float> blk (work.getArrayOfWritePointers(), (size_t) nc, (size_t) n);
    convolution.process (juce::dsp::ProcessContextReplacing<float> (blk));

    float drivePk = 0.0f;
    for (int ch = 0; ch < nc; ++ch)
        drivePk = juce::jmax (drivePk, peakOf (work.getReadPointer (ch), n));
    drivePk *= sens;

    // 3. tube stage (dynamic microphones have none)
    if (! tubeOn)
    {
        drivePk = 0.0f;
    }
    else if (osIdx == 0)
    {
        for (int ch = 0; ch < nc; ++ch)
        {
            float* w = work.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
                w[i] = tube.shape (k * w[i]) * invK;
        }
    }
    else
    {
        auto& os = *oversamplers[(size_t) type][(size_t) osIdx - 1];
        auto up = os.processSamplesUp (blk);
        const int m = (int) up.getNumSamples();
        for (int ch = 0; ch < nc; ++ch)
        {
            float* w = up.getChannelPointer ((size_t) ch);
            for (int i = 0; i < m; ++i)
                w[i] = tube.shape (k * w[i]) * invK;
        }
        os.processSamplesDown (blk);
    }

    // 4. DC block, self-noise, output level, polarity and mix
    const float sigma = cur.noise && tubeOn ? noiseSigma[(size_t) pattern] : 0.0f;
    float outPk = 0.0f;
    for (int ch = 0; ch < nc; ++ch)
    {
        const float* w = work.getReadPointer (ch);
        float* out = buffer.getWritePointer (ch, start);
        auto& d = dry[(size_t) ch];
        float x1 = dcX[(size_t) ch], y1 = dcY[(size_t) ch];
        auto& ns = noiseState[(size_t) ch];

        for (int i = 0; i < n; ++i)
        {
            const float x = w[i];
            const float y = x - x1 + dcR * y1;
            x1 = x;
            y1 = y;

            float s = y;
            if (sigma > 0.0f)
                s += sigma * gaussian (ns);

            const float wet = s * rampOut[(size_t) i];
            const float dr = d[(dryPos + (size_t) i + dryMask + 1 - (size_t) L) & dryMask];
            const float o = dr + rampMix[(size_t) i] * (wet - dr);
            out[i] = o;
            outPk = juce::jmax (outPk, std::abs (o));
        }

        dcX[(size_t) ch] = x1;
        dcY[(size_t) ch] = y1;
    }

    dryPos = (dryPos + (size_t) n) & dryMask;

    if (inPk > inPeak.load())       inPeak.store (inPk);
    if (drivePk > drivePeak.load()) drivePeak.store (drivePk);
    if (outPk > outPeak.load())     outPeak.store (outPk);
}

} // namespace emulamic
