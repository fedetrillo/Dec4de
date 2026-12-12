#include "CityProcessor.h"
#include "CityEditor.h"
#include "../ui/IrLoader.h"

namespace
{
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            // the owner's own amp, read off the tape marks: channels bridged
            { "Fede's Tape",     { {"jack",2},{"atten",0},{"normal",5},{"brilliant",2},{"bass",5.5f},{"middle",1.5f},{"treble",3.5f},{"presence",5},{"cabtype",3} } },
            { "Fede's Tape + RAT", { {"jack",2},{"atten",0},{"normal",5},{"brilliant",2},{"bass",5.5f},{"middle",1.5f},{"treble",3.5f},{"presence",5},{"cabtype",3},{"raton",1},{"ratdist",5},{"ratfilter",4},{"ratvol",5} } },
            { "Clean Headroom",  { {"jack",0},{"atten",0},{"normal",3},{"brilliant",0},{"bass",5},{"middle",5},{"treble",5},{"presence",4},{"cabtype",2} } },
            { "Brilliant Chime", { {"jack",1},{"atten",0},{"normal",0},{"brilliant",4},{"bass",4},{"middle",6},{"treble",6},{"presence",5},{"cabtype",1} } },
            { "Bridged Roar",    { {"jack",2},{"atten",0},{"normal",9},{"brilliant",6},{"bass",6},{"middle",7},{"treble",6},{"presence",6},{"cabtype",3} } },
            { "Scooped Wall",    { {"jack",2},{"atten",0},{"normal",8},{"brilliant",3},{"bass",8},{"middle",1},{"treble",7},{"presence",7},{"cabtype",2} } },
            { "Attenuated Bass", { {"jack",0},{"atten",1},{"normal",6},{"brilliant",0},{"bass",7},{"middle",5},{"treble",3},{"presence",3},{"cabtype",7} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout CityProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const char* id, const char* name, float def)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def)); };
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    };
    auto onoff = [&] (const char* id, const char* name, bool def)
    { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto unit = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    };

    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    onoff ("gateon", "Gate", false);
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -66.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "jack", 1 }, "Input", StringArray { "Normal", "Brilliant", "Bridged" }, 2));
    onoff ("atten", "Attenuated Input", false);
    knob ("normal", "Normal Volume", 5.0f);
    knob ("brilliant", "Brilliant Volume", 2.0f);
    knob ("bass", "Bass", 5.5f);
    knob ("middle", "Middle", 1.5f);
    knob ("treble", "Treble", 3.5f);
    knob ("presence", "Presence", 5.0f);
    onoff ("bypass", "Bypass", false);
    onoff ("raton", "RAT", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "ratmode", 1 }, "RAT Clipping", StringArray { "RAT2", "Turbo", "Dirty" }, 0));
    knob ("ratdist", "RAT Distortion", 5.0f);
    knob ("ratfilter", "RAT Filter", 4.0f);
    knob ("ratvol", "RAT Volume", 5.0f);
    unit ("sag", "Sag", 0.3f);
    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabtype", 1 }, "Cab Type", StringArray { "1x12", "2x12", "4x12", "4x12 V30", "1x15", "2x10", "4x10", "8x10", "IR" }, 3));
    onoff ("roomon", "Room", true);
    unit ("roommix", "Room Mix", 0.12f);
    unit ("roomsize", "Room Size", 0.35f);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
    onoff ("hq", "HQ", false);
    {
        NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
        NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));
    }
    decade::Advanced::addParameters (p);   // ADVANCED: cut slopes, six-band EQ, limiter / clipper
    return { p.begin(), p.end() };
}

CityProcessor::CityProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr"); pJack = P ("jack"); pAtten = P ("atten");
    pNorm = P ("normal"); pBrill = P ("brilliant"); pBass = P ("bass"); pMid = P ("middle"); pTreb = P ("treble"); pPres = P ("presence");
    pBypass = P ("bypass"); pSag = P ("sag"); pCabOn = P ("cabon"); pCabType = P ("cabtype"); pRoomOn = P ("roomon"); pRoomMix = P ("roommix");
    pRoomSize = P ("roomsize"); pLimit = P ("limiton"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
    adv.bind (apvts);
    pRatOn = P ("raton"); pRatDist = P ("ratdist"); pRatFilt = P ("ratfilter"); pRatVol = P ("ratvol"); pRatMode = P ("ratmode");
}

namespace
{
    constexpr double kVoltsPerFS = 1.0;      // 0 dBFS in = 1 V at the jack
    constexpr double kSpeakerToFS = 0.0085;  // full power (44 V at the speaker) = about -8 dBFS before the cab
}

void CityProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();
    for (auto* s : { &sNorm, &sBrill, &sBass, &sMid, &sTreb, &sPres, &sRatDist, &sRatFilt, &sRatVol }) s->reset (sampleRate, 0.05);
    sRatMix.reset (sampleRate, 0.02);
    sRatMix.setCurrentAndTargetValue (pRatOn->load() > 0.5f ? 1.0f : 0.0f);
    sRatDist.setCurrentAndTargetValue (pRatDist->load() / 10.0f); sRatFilt.setCurrentAndTargetValue (pRatFilt->load() / 10.0f);
    sRatVol.setCurrentAndTargetValue (pRatVol->load() / 10.0f);
    for (auto* s : { &sInGain, &sOutGain, &sCabGain, &sRoomMix, &sRoomGain, &sWet }) s->reset (sampleRate, 0.03);
    sNorm.setCurrentAndTargetValue (pNorm->load() / 10.0f); sBrill.setCurrentAndTargetValue (pBrill->load() / 10.0f);
    sBass.setCurrentAndTargetValue (pBass->load() / 10.0f); sMid.setCurrentAndTargetValue (pMid->load() / 10.0f);
    sTreb.setCurrentAndTargetValue (pTreb->load() / 10.0f); sPres.setCurrentAndTargetValue (pPres->load() / 10.0f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sWet.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 0.0f : 1.0f);
    for (int k = 0; k < 2; ++k)
    {
        const double fs = k == 1 ? osRate : sampleRate;
        preamps[k].prepare (fs);
        powers[k].prepare (fs);
        rats[k].setParams ({ sRatDist.getCurrentValue(), sRatFilt.getCurrentValue(), sRatVol.getCurrentValue() });
        rats[k].setMode ((int) pRatMode->load());
        rats[k].prepare (fs);
    }
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));
    gate.prepare (sampleRate);
    gcab.prepare (sampleRate); bcab.prepare (sampleRate);
    room.prepare (sampleRate); roomTail = 0;
    adv.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);
    irBuf.allocate ((size_t) maxBlock, true);
    inTap.allocate ((size_t) maxBlock, true);
    dryBuf.allocate ((size_t) maxBlock * 2, true);
    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 1 };
    convolution.prepare (spec);
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);
    const int lat = (int) std::round (oversampler.getLatencyInSamples()) + convolution.getLatency() + adv.latency();
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 2 });
    dryDelay.setMaximumDelayInSamples (juce::jmax (64, lat + 8));
    dryDelay.setDelay ((float) lat);
    dryDelay.reset();
    setLatencySamples (lat);
}

void CityProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

bool CityProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo();
}

void CityProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    tunerFeed.push (buffer, numIn);
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true); dryBuf.allocate ((size_t) numSamples * 2, true); }

    sNorm.setTargetValue (pNorm->load() / 10.0f); sBrill.setTargetValue (pBrill->load() / 10.0f);
    sBass.setTargetValue (pBass->load() / 10.0f); sMid.setTargetValue (pMid->load() / 10.0f);
    sTreb.setTargetValue (pTreb->load() / 10.0f); sPres.setTargetValue (pPres->load() / 10.0f);
    sRatMix.setTargetValue (pRatOn->load() > 0.5f ? 1.0f : 0.0f);
    sRatDist.setTargetValue (pRatDist->load() / 10.0f); sRatFilt.setTargetValue (pRatFilt->load() / 10.0f); sRatVol.setTargetValue (pRatVol->load() / 10.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sWet.setTargetValue (pBypass->load() > 0.5f ? 0.0f : 1.0f);
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;
    const int jack = (int) pJack->load();
    const bool atten = pAtten->load() > 0.5f;
    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    if (cabType <= cab4x12V30) gcab.setSize (cabType);
    else if (cabType <= cab8x10) bcab.setSize (cabType - cab1x15);

    // keep the dry input (both channels) for the bypass, delayed by the plugin latency
    float* dry = dryBuf.get();
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < numSamples; ++i)
        {
            const float x = numIn > 0 ? buffer.getReadPointer (juce::jmin (c, numIn - 1))[i] : 0.0f;
            dryDelay.pushSample (c, x);
            dry[(size_t) c * (size_t) numSamples + (size_t) i] = dryDelay.popSample (c);
        }

    float* m = mono.getWritePointer (0);
    for (int i = 0; i < numSamples; ++i)
    {
        float s = 0.0f;
        for (int c = 0; c < numIn; ++c) s += buffer.getReadPointer (c)[i];
        m[i] = numIn > 0 ? s / (float) numIn : 0.0f;
    }
    if (autoSamplesLeft.load() > 0)
    {
        float pk = autoPeak.load();
        for (int i = 0; i < numSamples; ++i) pk = juce::jmax (pk, std::abs (m[i]));
        autoPeak.store (pk);
        if (autoSamplesLeft.fetch_sub (numSamples) <= numSamples)
        {
            autoSamplesLeft.store (0);
            if (pk > 1.0e-4f) { autoResultDb.store (juce::jlimit (-24.0f, 24.0f, -10.0f - juce::Decibels::gainToDecibels (pk))); autoReady.store (true); }
        }
    }

    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;
    auto& pre = preamps[q];
    auto& pa = powers[q];
    auto& rat = rats[q];
    pa.setSag (pSag->load());
    float inPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        for (auto* s : { &sNorm, &sBrill, &sBass, &sMid, &sTreb, &sPres, &sRatDist, &sRatFilt, &sRatVol, &sRatMix }) s->skip (n - 1);
        const float rmix = sRatMix.getNextValue();
        const bool ratActive = rmix > 0.0f || sRatMix.isSmoothing();
        rat.setMode ((int) pRatMode->load());
        if (ratActive) rat.setParams ({ sRatDist.getNextValue(), sRatFilt.getNextValue(), sRatVol.getNextValue() });
        else { sRatDist.getNextValue(); sRatFilt.getNextValue(); sRatVol.getNextValue(); }
        decade::CityPreamp::Params pp;
        pp.normal = sNorm.getNextValue(); pp.brilliant = sBrill.getNextValue();
        pp.bass = sBass.getNextValue(); pp.middle = sMid.getNextValue(); pp.treble = sTreb.getNextValue();
        pp.presence = sPres.getNextValue();
        pp.useNormal = jack != jackBrilliant; pp.useBrilliant = jack != jackNormal; pp.atten = atten;
        pre.setParams (pp);
        pa.setPresence (pp.presence);
        float* x = m + start;
        for (int i = 0; i < n; ++i)
        {
            double v = x[i] * sInGain.getNextValue();
            inPeak = juce::jmax (inPeak, (float) std::abs (v));
            inTap[start + i] = (float) v;
            if (gateOn) v = gate.process (v);
            x[i] = (float) v;
        }
        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        juce::dsp::AudioBlock<float> up = q == 1 ? oversampler.processSamplesUp (block) : block;
        float* u = up.getChannelPointer (0);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            double v = u[i] * kVoltsPerFS;
            if (ratActive) v = rmix * rat.process (v) + (1.0 - rmix) * v;     // the pedal in front of the amp
            u[i] = (float) (kSpeakerToFS * pa.process (pre.process (v)));
        }
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }
        for (int i = 0; i < n; ++i) x[i] = (float) dcBlock.highPass (x[i]);
    }
    inLevel.store (inPeak);

    if (cabType == cabIR && irLoaded)
    {
        float* tmp = irBuf.get();
        std::memcpy (tmp, m, sizeof (float) * (size_t) numSamples);
        float* chans[] = { tmp };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) numSamples);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
        for (int i = 0; i < numSamples; ++i) { const float g = sCabGain.getNextValue(); m[i] = g * tmp[i] + (1.0f - g) * m[i]; }
    }
    else
    {
        // keep the convolution's latency even when it is not used, so the delay never jumps
        float* tmp = irBuf.get();
        std::memcpy (tmp, m, sizeof (float) * (size_t) numSamples);
        float* chans[] = { tmp };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) numSamples);
        const bool noCab = cabType == cabIR;
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = noCab ? 0.0f : sCabGain.getNextValue();
            const float c = (float) (cabType <= cab4x12V30 ? gcab.process (m[i]) : bcab.process (m[i]));
            m[i] = g * c + (1.0f - g) * m[i];
        }
    }

    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        double wl = 0.0, wr = 0.0;
        const double mix = sRoomMix.getNextValue() * sRoomGain.getNextValue();
        if (mix > 0.0 || roomTail > 0) { room.process (m[i], wl, wr); if (mix <= 0.0) --roomTail; else roomTail = (int) (2.0 * sr); }
        const double g = sOutGain.getNextValue();
        const double dryPart = m[i] * (1.0 - 0.35 * mix);
        float l = (float) (g * adv.cut (dryPart + 1.1 * mix * wl, 0));
        float r = (float) (g * adv.cut (dryPart + 1.1 * mix * wr, 1));
        adv.finish (l, r, limitOn, inTap[i]);   // EQ -> limiter / clipper, analyser taps
        const float w = sWet.getNextValue();
        l = w * l + (1.0f - w) * dry[i];
        r = w * r + (1.0f - w) * dry[(size_t) numSamples + (size_t) i];
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = l; buffer.getWritePointer (1)[i] = r; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = 0.5f * (l + r);
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    adv.endBlock();
    outLevel.store (peak);
    limitGR.store (adv.gainReduction());
    tunerFeed.applyMute (buffer);
}

int CityProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String CityProcessor::getProgramName (int i)
{ return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String(); }
void CityProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    if (auto* prm = apvts.getParameter ("raton")) prm->setValueNotifyingHost (0.0f);
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}
void CityProcessor::getStateInformation (juce::MemoryBlock& d)
{
    auto state = apvts.copyState();
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, d);
}
void CityProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (state);
            currentProgram = (int) state.getProperty ("program", 0);
            const juce::String path = state.getProperty ("irPath", "").toString();
            if (path.isNotEmpty()) loadImpulseResponse (juce::File (path));
        }
}

juce::AudioProcessorEditor* CityProcessor::createEditor() { return new CityEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CityProcessor(); }
