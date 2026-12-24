#include "SuiteProcessor.h"
#include "SuiteEditor.h"
#include "../ui/IrLoader.h"
#include <thread>

juce::AudioProcessorValueTreeState::ParameterLayout SuiteProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    };
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };
    auto unit = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    };

    {
        auto names = [] (int i, int) { const auto& a = suiteConfig().amps; return i < (int) a.size() ? String::fromUTF8 (a[(size_t) i].name) : String ("-"); };
        p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "amp", 1 }, "Amp", 0, kAmpSlots - 1, 0, AudioParameterIntAttributes().withStringFromValueFunction (names)));
    }
    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    onoff ("gateon", "Gate", false);
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -66.0f);
    db ("boost", "Boost", 0.0f, 24.0f, 0.0f);
    onoff ("power", "Power", true);
    knob ("lid", "Lid", 10.0f);
    knob ("spkdrive", "Speaker Drive", 0.0f);
    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "cabmodel", 1 }, "Cab Type", 0, kCabSlots - 1, 0,
        AudioParameterIntAttributes().withStringFromValueFunction ([] (int i, int) { return String (decade::SpeakerBank::name (i)); })));
    onoff ("roomon", "Room", true);
    unit ("roommix", "Room Mix", 0.15f);
    unit ("roomsize", "Room Size", 0.25f);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
    onoff ("hq", "HQ", false);
    {
        NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
        NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));
    }
    decade::Advanced::addParameters (p);
    for (auto& a : suiteConfig().amps)
    {
        db ((String (a.prefix) + "level").toRawUTF8(), (String::fromUTF8 (a.name) + " Level").toRawUTF8(), -24.0f, 24.0f, a.presetLevels.front());
        a.addParameters (p, a.prefix, String::fromUTF8 (a.name) + " ");
    }
    return { p.begin(), p.end() };
}

SuiteProcessor::SuiteProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      config (suiteConfig()),
      apvts (*this, nullptr, "PARAMS", createLayout()),
      presetOf (config.amps.size())
{
    pAmp = P ("amp");
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pBoost = P ("boost"); pPower = P ("power"); pLid = P ("lid"); pDrive = P ("spkdrive");
    pCabOn = P ("cabon"); pCabType = P ("cabmodel");
    pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq");
    for (auto& a : config.amps)
    {
        voices.push_back (a.makeVoice (apvts, a.prefix));
        anyDirect = anyDirect || voices.back()->hasDirect();
        pLevel.push_back (apvts.getRawParameterValue (juce::String (a.prefix) + "level"));
    }
    adv.bind (apvts);
    compare.before = [this] { match.forget(); };
    compare.save = [this] (juce::ValueTree& t)
    {
        for (size_t a = 0; a < config.amps.size(); ++a) t.setProperty (juce::String (config.amps[a].prefix) + "preset", presetOf[a].load(), nullptr);
        t.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    };
    compare.load = [this] (const juce::ValueTree& t)
    {
        for (size_t a = 0; a < config.amps.size(); ++a)
            presetOf[a].store (juce::jlimit (0, (int) config.amps[a].presets().size() - 1, (int) t.getProperty (juce::String (config.amps[a].prefix) + "preset", 0)));
        if (const auto path = t["irPath"].toString(); path.isNotEmpty() && path != irFile.getFullPathName()) loadImpulseResponse (juce::File (path));
    };
}

void SuiteProcessor::chooseAmp (int i)
{
    if (i == ampIndex()) return;
    match.change ([this, i]
    {
        decade::Advanced::toRest (apvts);
        const auto& def = config.amps[(size_t) i];       // a few presets come with an EQ: it belongs to their sound
        for (auto& [id, value] : def.presets()[(size_t) presetOf[(size_t) i].load()].values)
            if (decade::Advanced::ids().contains (id) && apvts.getParameter (def.prefix + juce::String (id)) == nullptr) set (id, value);
        selectAmp (i);
    });
}

int SuiteProcessor::getNumPrograms() { return firstProgram ((int) config.amps.size()); }
const juce::String SuiteProcessor::getProgramName (int i)
{
    for (auto& a : config.amps)
    {
        const int n = (int) a.presets().size();
        if (juce::isPositiveAndBelow (i, n)) return juce::String::fromUTF8 (a.name) + ": " + a.presets()[(size_t) i].name;
        i -= n;
    }
    return {};
}
void SuiteProcessor::setCurrentProgram (int index)
{
    if (index < 0) return;
    for (int a = 0; a < (int) config.amps.size(); ++a)
    {
        const int n = (int) config.amps[(size_t) a].presets().size();
        if (index < n) { selectAmp (a); loadPreset (a, index); return; }
        index -= n;
    }
}

// A plugin's preset inside the suite: its OUTPUT becomes the amp's own LEVEL, so changing amps leaves
// the output alone; what is not a knob of the amp (boost, cab, lid, and gate or room if it has them) is the shared one.
void SuiteProcessor::loadPreset (int amp, int preset)
{
    if (! juce::isPositiveAndBelow (amp, (int) config.amps.size())) return;
    const auto& def = config.amps[(size_t) amp];
    if (! juce::isPositiveAndBelow (preset, (int) def.presets().size())) return;
    presetOf[(size_t) amp].store (preset); match.forget();
    for (const auto& [id, value] : { std::pair<const char*, float> { "boost", 0.0f }, { "lid", 10.0f }, { "cabon", 1.0f }, { "cabmodel", 0.0f } })
    {   // what a preset does not mention goes back to rest, instead of staying as the last amp left it
        const auto& v = def.presets()[(size_t) preset].values;
        if (std::none_of (v.begin(), v.end(), [&id = id] (auto& kv) { return juce::String (kv.first) == id; })) set (id, value);
    }
    for (auto& [id, value] : def.presets()[(size_t) preset].values)
    {
        const juce::String key (id);
        if (key == "output") continue;
        const bool own = apvts.getParameter (def.prefix + key) != nullptr;
        set (own ? def.prefix + key : key, value);
    }
    set (juce::String (def.prefix) + "level", def.presetLevels[(size_t) preset]);
}

bool SuiteProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void SuiteProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate; transport.sampleRate = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    int latency[kOrders] {};
    double rate[kOrders] {};
    for (int o = 0; o < kOrders; ++o)
    {
        oversampler[o] = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) 1, (size_t) o,
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampler[o]->initProcessing ((size_t) kChunk);
        latency[o] = (int) std::round (oversampler[o]->getLatencyInSamples());
        rate[o] = sampleRate * (double) oversampler[o]->getOversamplingFactor();
    }
    const int ampLatency = latency[sampleRate < 80000.0 ? 2 : 1];
    for (int o = 0; o < kOrders; ++o) pad[o] = juce::jmax (0, ampLatency - latency[o]);

    active = ampIndex(); ampGain = 1.0f;
    sBoost.reset (sampleRate, 0.05); sBoost.setCurrentAndTargetValue (pBoost->load());
    for (auto* s : { &sInGain, &sOutGain, &sLevel, &sRoomMix, &sRoomGain, &sPower, &sCabGain, &sDrive, &sSides }) s->reset (sampleRate, 0.03);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sLevel.setCurrentAndTargetValue (levelGain (active));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sPower.setCurrentAndTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);

    sDrive.setCurrentAndTargetValue (pDrive->load() / 10.0f);
    sSides.setCurrentAndTargetValue (voices[(size_t) active]->stereo() ? 1.0f : 0.0f);

    {   // settling a circuit takes a while, and there will be many: all at once
        std::vector<std::thread> jobs;
        for (int a = 0; a < (int) voices.size(); ++a)
        {
            const int o0 = order (a, 0), o1 = order (a, 1);
            const AmpVoice::Spec spec { sampleRate, { rate[o0], rate[o1] }, { latency[o0], latency[o1] }, ampLatency };
            jobs.emplace_back ([this, a, spec] { voices[(size_t) a]->prepare (spec); });
        }
        for (auto& j : jobs) j.join();
    }
    for (int o = 0; o < kOrders; ++o) { boost[o].prepare (rate[o]); boost[o].setBoostDb (pBoost->load()); }
    boostWasOn = false;
    lastQ = -1;
    for (int c = 0; c < 2; ++c)
    {
        speakers[c].prepare (sampleRate, maxBlock);
        spkDrive[c].prepare (sampleRate);
        lidFilter[c].prepare (sampleRate);
        lidFilter[c].setLid (pLid->load() / 10.0);
    }
    rightWasOn = false;
    effectAmp = voices[(size_t) active]->hasEffect() ? active : -1; effectGain = 1.0f;
    if (effectAmp >= 0) voices[(size_t) effectAmp]->resetEffect();
    cabBuf.allocate ((size_t) maxBlock, true); coneBuf.allocate ((size_t) maxBlock, true);
    inTap.allocate ((size_t) maxBlock, true); right.allocate ((size_t) maxBlock, true);
    if (anyDirect) { directAdd.allocate ((size_t) maxBlock, true); directKeep.allocate ((size_t) maxBlock, true); }
    keepNow = -1.0f;      // wherever the first amp has it
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);
    for (auto* d : { &wetDelay, &dryDelay }) d->prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    dryDelay.setDelay ((float) ampLatency);

    gate.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = 0;
    adv.prepare (sampleRate); match.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);

    setLatencySamples (ampLatency + speakers[0].convolution.getLatency() + adv.latency());
}

void SuiteProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (decade::loadCabIR (speakers[0].convolution, file) && decade::loadCabIR (speakers[1].convolution, file)) irLoaded = true;
}

void SuiteProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); cabBuf.allocate ((size_t) numSamples, true); coneBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true); right.allocate ((size_t) numSamples, true); if (anyDirect) { directAdd.allocate ((size_t) numSamples, true); directKeep.allocate ((size_t) numSamples, true); } }

    const int cabType = (int) pCabType->load();
    const bool useIr = cabType == decade::SpeakerBank::ir;
    sBoost.setTargetValue (pBoost->load());
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sPower.setTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setTargetValue (pCabOn->load() > 0.5f && ! (useIr && ! irLoaded) ? 1.0f : 0.0f);
    sDrive.setTargetValue (pDrive->load() / 10.0f);
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;

    transport.ppq = -1.0e9;
    if (auto* ph = getPlayHead())
        if (const auto pos = ph->getPosition())
        {
            if (const auto b = pos->getBpm(); b && *b > 1.0) transport.bpm = *b;
            if (const auto q0 = pos->getPpqPosition(); q0 && pos->getIsPlaying()) transport.ppq = *q0;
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
            if (pk > 1.0e-4f)
            {
                autoResultDb.store (juce::jlimit (-24.0f, 24.0f, -10.0f - juce::Decibels::gainToDecibels (pk)));
                autoReady.store (true);
            }
        }
    }

    // below 80 kHz the circuits run 2x oversampled, 4x in HQ and in exports (1x / 2x from 88.2 kHz up, or if its plugin does so)
    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;
    int o = order (active, q);
    if (q != lastQ) { if (lastQ >= 0) { voices[(size_t) active]->reset (q); boost[o].reset(); oversampler[o]->reset(); } lastQ = q; wetDelay.setDelay ((float) pad[o]); }

    const int wanted = ampIndex();
    voices[(size_t) active]->beginBlock (transport);
    sLevel.setTargetValue (levelGain (active));

    float inPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        if (wanted != active && ampGain <= 0.0f)
        {   // the old amp is silent: the new one takes over, at rest, knobs already in place
            active = wanted;
            voices[(size_t) active]->reset (q);
            voices[(size_t) active]->beginBlock (transport);
            sLevel.setCurrentAndTargetValue (levelGain (active));
            if (const int now = order (active, q); now != o) { o = now; boost[o].reset(); wetDelay.setDelay ((float) pad[o]); }
            oversampler[o]->reset(); wetDelay.reset(); dcBlock.reset();
        }
        auto& voice = *voices[(size_t) active];
        voice.beginChunk (q, start, n);
        sBoost.skip (juce::jmax (0, n - 1));
        const double boostDb = sBoost.getNextValue();
        const bool boostOn = boostDb > 0.05 || boostWasOn;
        if (boostOn) boost[o].setBoostDb (boostDb);
        if (boostDb <= 0.05 && boostWasOn) boost[o].reset();
        boostWasOn = boostDb > 0.05;

        float* x = m + start;
        for (int i = 0; i < n; ++i)
        {
            double v = x[i] * sInGain.getNextValue();
            inPeak = juce::jmax (inPeak, (float) std::abs (v));
            inTap[start + i] = (float) v;
            if (gateOn) v = gate.process (v);
            x[i] = (float) v;
        }

        voice.before (x, n);

        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        juce::dsp::AudioBlock<float> up = oversampler[o]->processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i) volts[i] = (double) u[i];     // 0 dBFS = 1 V at the jack
        voice.pedals (q, volts, un);
        if (boostOn) for (int i = 0; i < un; ++i) volts[i] = boost[o].process (volts[i]);
        voice.process (q, volts, u, un);
        oversampler[o]->processSamplesDown (block);
        for (int i = 0; i < n; ++i) { wetDelay.pushSample (0, x[i]); x[i] = wetDelay.popSample (0); }
        voice.after (x, n);
        if (config.amps[(size_t) active].dcBlock) for (int i = 0; i < n; ++i) x[i] = (float) dcBlock.highPass (x[i]);
        float* xr = right + start;
        std::copy (x, x + n, xr);
        if (voice.stereo()) voice.split (x, xr, n);
        float* const add = anyDirect ? directAdd + start : nullptr;
        if (anyDirect)
        {
            float* const keep = directKeep + start;
            std::fill (add, add + n, 0.0f); std::fill (keep, keep + n, 1.0f);
            if (voice.hasDirect()) voice.direct (add, keep, n);
            // the speaker is still ringing when the amp changes: 15 ms from one to the other. Slower than that, `keep` as it comes
            const float step = 1.0f / (0.015f * (float) sr);
            if (keepNow < 0.0f) keepNow = keep[0];
            for (int i = 0; i < n; ++i) keep[i] = keepNow = juce::jlimit (keepNow - step, keepNow + step, keep[i]);
        }
        for (int i = 0; i < n; ++i) { const float g = sLevel.getNextValue(); x[i] *= g; xr[i] *= g; if (add != nullptr) add[i] *= g; }
        // 15 ms out, 15 ms in around an amp change
        if (const float step = (wanted != active ? -1.0f : 1.0f) / (0.015f * (float) sr); step < 0.0f || ampGain < 1.0f)
            for (int i = 0; i < n; ++i) { ampGain = juce::jlimit (0.0f, 1.0f, ampGain + step); x[i] *= ampGain; xr[i] *= ampGain; if (add != nullptr) add[i] *= ampGain; }
    }
    inLevel.store (inPeak);

    // ---- cabinet (crossfaded on/off). The right side only gets its own for the amps with a stereo output
    float* const r = right.get();
    sSides.setTargetValue (voices[(size_t) active]->stereo() ? 1.0f : 0.0f);
    const bool rightOn = sSides.getTargetValue() > 0.0f || sSides.isSmoothing();
    const int speaker = cabType > 0 && cabType < decade::SpeakerBank::kCount ? cabType : ownSpeaker (active);
    if (rightOn && ! rightWasOn) { speakers[1].restart (speaker); spkDrive[1].reset(); lidFilter[1].reset(); }
    rightWasOn = rightOn;

    const bool driveOn = sDrive.getCurrentValue() > 0.0f || sDrive.isSmoothing();
    const auto cabGain = sCabGain; const auto coneDrive = sDrive;       // both sides run through the same ramps
    for (int c = 0; c < (rightOn ? 2 : 1); ++c)
    {
        float* const y = c == 0 ? m : r;
        const float* cone = y;
        sCabGain = cabGain; sDrive = coneDrive;
        if (driveOn)
        {
            spkDrive[c].setDriver (decade::SpeakerBank::driver (speaker));
            for (int start = 0; start < numSamples; start += kChunk)
            {
                const int n = juce::jmin (kChunk, numSamples - start);
                spkDrive[c].setDrive (sDrive.skip (n), sLevel.getCurrentValue());
                for (int i = start; i < start + n; ++i) coneBuf[i] = (float) spkDrive[c].process (y[i]);
            }
            cone = coneBuf.get();
        }
        else if (driveWasOn) spkDrive[c].reset();
        lidFilter[c].setLid (decade::SpeakerBank::isSpeaker (speaker) ? pLid->load() / 10.0 : 1.0);
        speakers[c].process (speaker, cone, cabBuf.get(), numSamples);
        for (int i = 0; i < numSamples; ++i) { const float g = sCabGain.getNextValue(); y[i] = (float) (g * lidFilter[c].process (cabBuf[i]) + (1.0f - g) * y[i]); }
    }
    driveWasOn = driveOn;
    if (anyDirect)
        for (int i = 0; i < numSamples; ++i) { m[i] = directKeep[i] * m[i] + directAdd[i]; if (rightOn) r[i] = directKeep[i] * r[i] + directAdd[i]; }

    // ---- the amp's own effect. After an amp change the old one fades out first (30 ms)
    const int wantedEffect = voices[(size_t) active]->hasEffect() ? active : -1;
    if (effectAmp != wantedEffect && (effectAmp < 0 || effectGain <= 0.0f))
    {
        effectAmp = wantedEffect; effectGain = 0.0f;
        if (effectAmp >= 0) voices[(size_t) effectAmp]->resetEffect();
    }
    if (effectAmp >= 0)
    {
        std::copy (m, m + numSamples, cabBuf.get());
        voices[(size_t) effectAmp]->effect (cabBuf, numSamples);
        const float step = (effectAmp == wantedEffect ? 1.0f : -1.0f) / (0.03f * (float) sr);
        for (int i = 0; i < numSamples; ++i) { effectGain = juce::jlimit (0.0f, 1.0f, effectGain + step); m[i] = effectGain * cabBuf[i] + (1.0f - effectGain) * m[i]; }
    }
    if (rightOn) for (int i = 0; i < numSamples; ++i) { const float g = sSides.getNextValue(); r[i] = g * r[i] + (1.0f - g) * m[i]; }
    else std::copy (m, m + numSamples, r);

    // POWER off: the untouched input, in time with the amp
    for (int i = 0; i < numSamples; ++i)
    {
        dryDelay.pushSample (0, inTap[i]);
        const float dry = dryDelay.popSample (0), g = sPower.getNextValue();
        m[i] = g * m[i] + (1.0f - g) * dry;
        r[i] = g * r[i] + (1.0f - g) * dry;
    }

    const bool limitOn = pLimit->load() > 0.5f;
    adv.update(); match.begin (pLevel[(size_t) active]->load(), pPower->load() > 0.5f);
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        double wl = 0.0, wr = 0.0;
        const double mix = sRoomMix.getNextValue() * sRoomGain.getNextValue();
        if (mix > 0.0 || roomTail > 0) { room.process (0.5 * (m[i] + r[i]), wl, wr); if (mix <= 0.0) --roomTail; else roomTail = (int) (2.0 * sr); }
        const double g = sOutGain.getNextValue();
        const double dry = 1.0 - 0.35 * mix;
        float outL = (float) (g * adv.cut (m[i] * dry + 1.1 * mix * wl, 0));
        float outR = (float) (g * adv.cut (r[i] * dry + 1.1 * mix * wr, 1));
        adv.finish (outL, outR, limitOn, inTap[i]); match.push (inTap[i], outL, outR);
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = outL; buffer.getWritePointer (1)[i] = outR; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = 0.5f * (outL + outR);
        peak = juce::jmax (peak, std::abs (outL), std::abs (outR));
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    adv.endBlock();
    outLevel.store (peak);
    limitGR.store (adv.gainReduction()); match.end (adv.gainReduction());
    tunerFeed.applyMute (buffer);
}

void SuiteProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    // the preset of each amp by name, so that adding presets later does not shift them
    for (size_t a = 0; a < config.amps.size(); ++a)
        state.setProperty (juce::String (config.amps[a].prefix) + "preset", juce::String (config.amps[a].presets()[(size_t) presetOf[a].load()].name), nullptr);
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void SuiteProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml); match.forget();
            apvts.replaceState (state);
            for (auto* prm : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                {
                    auto child = state.getChildWithProperty ("id", rp->paramID);
                    if (! child.isValid()) continue;
                    const float target = rp->convertTo0to1 ((float) child.getProperty ("value"));
                    if (std::abs (rp->getValue() - target) > 1.0e-4f)
                        rp->setValueNotifyingHost (target);
                }
            for (size_t a = 0; a < config.amps.size(); ++a)
            {
                const auto name = state.getProperty (juce::String (config.amps[a].prefix) + "preset", "").toString();
                const auto& list = config.amps[a].presets();
                for (size_t i = 0; i < list.size(); ++i) if (name == list[i].name) presetOf[a].store ((int) i);
            }
            const juce::String path = state.getProperty ("irPath", "").toString();
            if (path.isNotEmpty()) loadImpulseResponse (juce::File (path));
        }
}

juce::AudioProcessorEditor* SuiteProcessor::createEditor() { return new SuiteEditor (*this); }
