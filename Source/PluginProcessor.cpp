#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // LiveSPICE conventions used to build the model: 0 dBFS in = 1 V, 0 dBFS out = 0.3 V
    constexpr double kVoltsPerFS_in = 1.0;
    constexpr double kVoltsPerFS_out = 0.3;
}

juce::AudioProcessorValueTreeState::ParameterLayout DecadeOctProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
            NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };
    auto pct = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
            NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + " %"; })));
    };
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name,
            NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("dB")));
    };
    auto hz = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        NormalisableRange<float> r (lo, hi, 1.0f);
        r.setSkewForCentre (std::sqrt (lo * hi));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withLabel ("Hz")));
    };

    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    knob ("pre", "Pre Gain", 5.0f);
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "sat", 1 }, "Saturation", false));
    knob ("low", "Low", 5.0f);
    knob ("mid", "Mid", 5.0f);
    knob ("high", "High", 5.0f);
    knob ("post", "Post Gain", 5.0f);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "octpos", 1 }, "Octaver Position",
        StringArray { "PRE", "POST" }, 0));
    pct ("dry", "Dry", 1.0f);
    pct ("up", "+1 Oct", 0.0f);
    pct ("down1", "-1 Oct", 0.0f);
    pct ("down2", "-2 Oct", 0.0f);
    hz ("track", "Tracking", 150.0f, 1200.0f, 450.0f);
    hz ("octtone", "Oct Tone", 400.0f, 6000.0f, 1800.0f);

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cab", 1 }, "Cabinet",
        StringArray { "Off", "8in Decade", "IR" }, 1));
    pct ("roommix", "Room", 0.2f);
    pct ("roomsize", "Room Size", 0.35f);

    return { p.begin(), p.end() };
}

DecadeOctProcessor::DecadeOctProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pPre = get ("pre"); pLow = get ("low"); pMid = get ("mid"); pHigh = get ("high"); pPost = get ("post");
    pSat = get ("sat"); pIn = get ("input"); pOut = get ("output"); pPos = get ("octpos"); pDry = get ("dry");
    pUp = get ("up"); pD1 = get ("down1"); pD2 = get ("down2"); pTrack = get ("track"); pTone = get ("octtone");
    pCab = get ("cab"); pRoomMix = get ("roommix"); pRoomSize = get ("roomsize");
}

bool DecadeOctProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void DecadeOctProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);

    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * oversampler.getOversamplingFactor();

    preamp.prepare (osRate);
    octaver.prepare (sampleRate);
    room.prepare (sampleRate);
    envClean.prepare (sampleRate, 5.0, 150.0);
    envAmp.prepare (sampleRate, 5.0, 150.0);
    matchGain = 0.0;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 1 };
    convolution.prepare (spec);
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);

    mono.setSize (1, maxBlock);
    wetL.setSize (1, maxBlock);
    wetR.setSize (1, maxBlock);
    postUp.allocate ((size_t) maxBlock, true);
    cleanBuf.allocate ((size_t) kChunk, true);

    for (auto* s : { &sPre, &sLow, &sMid, &sHigh, &sPost })
        s->reset (sampleRate, 0.05);
    for (auto* s : { &sInGain, &sOutGain, &sDry, &sUp, &sD1, &sD2, &sRoomMix })
        s->reset (sampleRate, 0.03);
    sPre.setCurrentAndTargetValue (pPre->load() / 10.0f);
    sLow.setCurrentAndTargetValue (pLow->load() / 10.0f);
    sMid.setCurrentAndTargetValue (pMid->load() / 10.0f);
    sHigh.setCurrentAndTargetValue (pHigh->load() / 10.0f);
    sPost.setCurrentAndTargetValue (pPost->load() / 10.0f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sDry.setCurrentAndTargetValue (pDry->load());
    sUp.setCurrentAndTargetValue (pUp->load());
    sD1.setCurrentAndTargetValue (pD1->load());
    sD2.setCurrentAndTargetValue (pD2->load());
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());

    lastSpeakerSr = 0;
    updateSpeaker();

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + convolution.getLatency());
}

void DecadeOctProcessor::updateSpeaker()
{
    if (lastSpeakerSr == (float) sr) return;
    lastSpeakerSr = (float) sr;
    // rough voicing of the stock 8" (Rola-style) speaker in the small open-back combo
    spkHP.setHighPass (sr, 95.0, 0.85);
    spkBell.setPeak (sr, 1900.0, 1.1, 4.0);
    spkNotch.setPeak (sr, 650.0, 1.2, -2.5);
    spkLP.setLowPass (sr, 4800.0, 0.9);
}

void DecadeOctProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    convolution.loadImpulseResponse (file, juce::dsp::Convolution::Stereo::no,
                                     juce::dsp::Convolution::Trim::yes, 0,
                                     juce::dsp::Convolution::Normalise::yes);
    irLoaded = true;
}

void DecadeOctProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples())
    {
        // host sent a bigger block than announced: grow (rare, not real-time safe but safe)
        mono.setSize (1, numSamples); wetL.setSize (1, numSamples); wetR.setSize (1, numSamples);
        postUp.allocate ((size_t) numSamples, true);
    }

    // ---- targets ----
    sPre.setTargetValue (pPre->load() / 10.0f);
    sLow.setTargetValue (pLow->load() / 10.0f);
    sMid.setTargetValue (pMid->load() / 10.0f);
    sHigh.setTargetValue (pHigh->load() / 10.0f);
    sPost.setTargetValue (pPost->load() / 10.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sDry.setTargetValue (pDry->load());
    sUp.setTargetValue (pUp->load());
    sD1.setTargetValue (pD1->load());
    sD2.setTargetValue (pD2->load());
    sRoomMix.setTargetValue (pRoomMix->load());
    octaver.setTracking (pTrack->load());
    octaver.setTone (pTone->load());
    room.setSize (pRoomSize->load());
    const bool sat = pSat->load() > 0.5f;
    const bool octPost = pPos->load() > 0.5f;
    const int cab = (int) pCab->load();

    // ---- mono input ----
    float* m = mono.getWritePointer (0);
    for (int i = 0; i < numSamples; ++i)
    {
        float s = 0.0f;
        for (int c = 0; c < numIn; ++c) s += buffer.getReadPointer (c)[i];
        m[i] = numIn > 0 ? s / (float) numIn : 0.0f;
    }

    float envMax = 0.0f;

    // ---- chunks: octaver -> 4x preamp -> post-mix ----
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);

        decade::DecadePreamp::Params pp;
        sPre.skip (n - 1); sLow.skip (n - 1); sMid.skip (n - 1); sHigh.skip (n - 1); sPost.skip (n - 1);
        pp.pre = sPre.getNextValue(); pp.low = sLow.getNextValue(); pp.mid = sMid.getNextValue();
        pp.high = sHigh.getNextValue(); pp.post = sPost.getNextValue(); pp.saturation = sat;
        preamp.setParams (pp);

        float* x = m + start;
        for (int i = 0; i < n; ++i)
        {
            const double clean = x[i] * sInGain.getNextValue();
            auto v = octaver.process (clean);
            envMax = juce::jmax (envMax, (float) v.env);
            const double oct = sUp.getNextValue() * v.up + sD1.getNextValue() * v.down1 + sD2.getNextValue() * v.down2;
            const double dry = sDry.getNextValue();
            cleanBuf[i] = (float) clean;
            if (octPost) { x[i] = (float) clean; postUp[start + i] = (float) oct; }
            else         { x[i] = (float) (dry * clean + oct); postUp[start + i] = 0.0f; }
        }

        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        auto up = oversampler.processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
            u[i] = (float) (preamp.process (u[i] * kVoltsPerFS_in) / kVoltsPerFS_out);
        oversampler.processSamplesDown (block);

        if (octPost)
        {
            // octaves after the amp: level-match them to the amp's output envelope
            for (int i = 0; i < n; ++i)
            {
                const double ec = envClean.process (cleanBuf[i]);
                const double ea = envAmp.process (x[i]);
                const double target = ec > 2e-3 ? juce::jlimit (0.0, 12.0, ea / ec) : matchGain;
                matchGain += 0.0002 * (target - matchGain);
                const double dry = sDry.isSmoothing() ? sDry.getCurrentValue() : sDry.getTargetValue();
                const double o = matchGain * postUp[start + i];
                x[i] = (float) (dry * x[i] + 0.6 * std::tanh (o / 0.6)); // soft ceiling on the added voices
            }
        }
    }
    octEnv.store (envMax);

    // ---- cabinet ----
    if (cab == 1)
    {
        for (int i = 0; i < numSamples; ++i)
            m[i] = (float) spkLP.process (spkNotch.process (spkBell.process (spkHP.process (m[i]))));
    }
    else if (cab == 2 && irLoaded)
    {
        float* chans[] = { m };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) numSamples);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
    }

    // ---- room + output ----
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        double wl, wr;
        room.process (m[i], wl, wr);
        const double mix = sRoomMix.getNextValue();
        const double g = sOutGain.getNextValue();
        const double dryPart = m[i] * (1.0 - 0.35 * mix);
        const float l = (float) (g * (dryPart + 1.1 * mix * wl));
        const float r = (float) (g * (dryPart + 1.1 * mix * wr));
        if (numOut >= 2)
        {
            buffer.getWritePointer (0)[i] = l;
            buffer.getWritePointer (1)[i] = r;
        }
        else if (numOut == 1)
            buffer.getWritePointer (0)[i] = 0.5f * (l + r);
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    outLevel.store (peak);
}

void DecadeOctProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void DecadeOctProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (state);
            const juce::String path = state.getProperty ("irPath").toString();
            if (path.isNotEmpty()) loadImpulseResponse (juce::File (path));
        }
}

juce::AudioProcessorEditor* DecadeOctProcessor::createEditor() { return new DecadeOctEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DecadeOctProcessor(); }
