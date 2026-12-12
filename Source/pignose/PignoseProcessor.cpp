#include "PignoseProcessor.h"
#include "PignoseEditor.h"
#include "../ui/IrLoader.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
    constexpr double kSpeakerToFS = 0.11;   // about 6 V peak on the 8 ohm tap flat out -> -3.5 dBFS before the box
    constexpr double kPreampToFS = 0.08;    // PREAMP OUT: the 16 ohm tap through 33k, about 9 V peak flat out
    // the DIC4DE muff's output level vs SUSTAIN (measured on the circuit); FUZZ VOLUME 0 dB = level-matched with the clean signal
    inline double muffMakeup (double sustain)
    {
        static const double db[11] = { -5.0, 0.7, 6.3, 10.1, 12.6, 14.2, 15.2, 15.7, 15.9, 16.0, 16.3 };
        const double x = juce::jlimit (0.0, 1.0, sustain) * 10.0;
        const int i = juce::jmin (9, (int) x);
        const double g = db[i] + (db[i + 1] - db[i]) * (x - i);
        return std::pow (10.0, -g / 20.0);
    }

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Fresh Batteries Clean",   { {"version",0},{"volume",3.5f},{"battery",10},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
            { "Germanium Edge",          { {"version",0},{"volume",5.5f},{"battery",10},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
            { "Germanium Flat Out",      { {"version",0},{"volume",10},{"battery",10},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
            { "Dying Batteries",         { {"version",0},{"volume",8},{"battery",2.5f},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
            { "Lid Shut Practice",       { {"version",0},{"volume",6},{"battery",10},{"lid",1},{"cabon",1},{"cabtype",0},{"eqon",0} } },
            { "Silicon Bark",            { {"version",1},{"volume",4},{"battery",10},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
            { "Silicon Flat Out",        { {"version",1},{"volume",10},{"battery",10},{"lid",10},{"cabon",1},{"cabtype",0},{"eqon",0} } },
            { "Preamp Out Fuzz (GE)",    { {"version",0},{"volume",9},{"battery",8},{"lid",10},{"cabon",0},{"cabtype",0},{"eqon",0} } },
            { "Preamp Out Fuzz (SI)",    { {"version",1},{"volume",7},{"battery",6},{"lid",10},{"cabon",0},{"cabtype",0},{"eqon",0} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout PignoseProcessor::createLayout()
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

    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    onoff ("gateon", "Gate", false);
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -66.0f);
    db ("boost", "Boost", 0.0f, 24.0f, 0.0f);
    knob ("volume", "Volume", 5.0f);
    knob ("battery", "Battery", 10.0f);
    knob ("lid", "Lid", 10.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "version", 1 }, "Version", StringArray { "GE", "SI" }, 0));
    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabtype", 1 }, "Cab Type",
                                                         StringArray { "Original 5\"", "2\" Mini", "6\"", "8\"", "10\"", "12\"", "IR" }, 0));
    onoff ("roomon", "Room", true);
    unit ("roommix", "Room Mix", 0.15f);
    unit ("roomsize", "Room Size", 0.25f);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
    onoff ("fuzzon", "Fuzz", false);
    unit ("fuzzdrive", "Fuzz Sustain", 0.6f);
    unit ("fuzztone", "Fuzz Tone", 0.5f);
    unit ("fuzzgate", "Fuzz Gate", 0.0f);
    unit ("fuzzblend", "Fuzz Blend", 1.0f);
    db ("fuzzvol", "Fuzz Volume", -24.0f, 12.0f, 0.0f);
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
    decade::Advanced::addParameters (p);   // ADVANCED: cut slopes, six-band EQ, limiter / clipper
    return { p.begin(), p.end() };
}

PignoseProcessor::PignoseProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pBoost = P ("boost"); pVolume = P ("volume"); pBattery = P ("battery"); pVersion = P ("version"); pLid = P ("lid");
    pCabOn = P ("cabon"); pCabType = P ("cabtype");
    pFzOn = P ("fuzzon"); pFzDrive = P ("fuzzdrive"); pFzTone = P ("fuzztone"); pFzGate = P ("fuzzgate"); pFzBlend = P ("fuzzblend"); pFzVol = P ("fuzzvol");
    pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
    adv.bind (apvts);
}

int PignoseProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String PignoseProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void PignoseProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool PignoseProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void PignoseProcessor::updateAmps (int q, int chunkLen)
{
    auto next = [chunkLen] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, chunkLen - 1)); return (double) s.getNextValue(); };
    decade::PignoseAmp::Params c;
    c.volume = next (sVolume);
    c.battery = next (sBattery);
    for (int v = 0; v < 2; ++v)
        if (verGain[v] > 0.0f || v == activeVer) amp[q][v].setParams (c);
}

void PignoseProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    sVolume.reset (sampleRate, 0.05); sVolume.setCurrentAndTargetValue (pVolume->load() / 10.0f);
    sBattery.reset (sampleRate, 0.3); sBattery.setCurrentAndTargetValue (pBattery->load() / 10.0f);
    sBoost.reset (sampleRate, 0.05); sBoost.setCurrentAndTargetValue (pBoost->load());
    for (int q = 0; q < 2; ++q)
    {
        const double f = q == 1 ? osRate : sampleRate;
        boost[q].prepare (f); boost[q].setBoostDb (pBoost->load());
        fuzz[q].setParams ({ pFzDrive->load(), pFzTone->load(), pFzGate->load() });
        fuzz[q].prepare (f);
    }
    for (auto* s : { &sInGain, &sOutGain, &sRoomMix, &sRoomGain, &sSpeaker, &sCabGain, &sFzGain, &sFzBlend, &sFzLevel }) s->reset (sampleRate, 0.03);
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sFzGain.setCurrentAndTargetValue (pFzOn->load() > 0.5f ? 1.0f : 0.0f);
    sFzBlend.setCurrentAndTargetValue (pFzBlend->load());
    sFzLevel.setCurrentAndTargetValue ((float) (muffMakeup (pFzDrive->load()) * juce::Decibels::decibelsToGain (pFzVol->load())));
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sSpeaker.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);   // CAB off = PREAMP OUT

    activeVer = pVersion->load() > 0.5f ? 1 : 0;
    verGain[activeVer] = 1.0f; verGain[1 - activeVer] = 0.0f;
    decade::PignoseAmp::Params c; c.volume = pVolume->load() / 10.0; c.battery = pBattery->load() / 10.0;
    for (int q = 0; q < 2; ++q)
        for (int v = 0; v < 2; ++v) { amp[q][v].setParams (c); amp[q][v].prepare (q == 1 ? osRate : sampleRate, (decade::PignoseAmp::Version) v); }
    speaker.prepare (sampleRate);
    lidFilter.prepare (sampleRate);
    lidFilter.setLid (pLid->load() / 10.0);
    mini.prepare (sampleRate);
    cab.prepare (sampleRate);
    irBuf.allocate ((size_t) maxBlock, true);
    inTap.allocate ((size_t) maxBlock, true);
    convolution.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));

    gate.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = 0;
    adv.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + convolution.getLatency() + adv.latency());
}

void PignoseProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void PignoseProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true); }

    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sFzGain.setTargetValue (pFzOn->load() > 0.5f ? 1.0f : 0.0f);
    sFzBlend.setTargetValue (pFzBlend->load());
    sFzLevel.setTargetValue ((float) (muffMakeup (pFzDrive->load()) * juce::Decibels::decibelsToGain (pFzVol->load())));
    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    if (cabType >= cab6 && cabType <= cab12) cab.setSize (cabType - cab6);
    sVolume.setTargetValue (pVolume->load() / 10.0f);
    sBattery.setTargetValue (pBattery->load() / 10.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sBoost.setTargetValue (pBoost->load());
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sSpeaker.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    lidFilter.setLid (pLid->load() / 10.0);
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;
    activeVer = pVersion->load() > 0.5f ? 1 : 0;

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

    // Below 80 kHz the amp always runs oversampled: at 1x the silicon output stage (C8 across the collectors
    // against the output transformer's leakage) can lock into a 12 kHz oscillation after a sharp pick attack.
    const int q = (isNonRealtime() || pHQ->load() > 0.5f || sr < 80000.0) ? 1 : 0;
    const float fadeStep = (float) kChunk / (float) (0.04 * sr);   // 40 ms version cross-fade

    float inPeak = 0.0f, clipPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        updateAmps (q, n);

        float* x = m + start;
        sBoost.skip (juce::jmax (0, n - 1));
        const double boostDb = sBoost.getNextValue();
        const bool boostOn = boostDb > 0.05 || boostWasOn;
        if (boostOn) boost[q].setBoostDb (boostDb);
        if (boostDb <= 0.05 && boostWasOn) boost[q].reset();
        boostWasOn = boostDb > 0.05;
        sFzGain.skip (juce::jmax (0, n - 1)); sFzBlend.skip (juce::jmax (0, n - 1)); sFzLevel.skip (juce::jmax (0, n - 1));
        const double fzOn = sFzGain.getNextValue();
        const double fzWet = fzOn * sFzBlend.getNextValue(), fzLevel = sFzLevel.getNextValue();
        const bool fuzzRun = fzOn > 0.0 || sFzGain.isSmoothing();
        if (fuzzRun) fuzz[q].setParams ({ pFzDrive->load(), pFzTone->load(), pFzGate->load() });
        for (int i = 0; i < n; ++i)
        {
            double v = x[i] * sInGain.getNextValue();
            inPeak = juce::jmax (inPeak, (float) std::abs (v));
            inTap[start + i] = (float) v;
            if (gateOn) v = gate.process (v);
            x[i] = (float) v;
        }
        // version cross-fade: gains move once per chunk
        const float g0[2] { verGain[0], verGain[1] };
        for (int v = 0; v < 2; ++v)
            verGain[v] = v == activeVer ? juce::jmin (1.0f, verGain[v] + fadeStep) : juce::jmax (0.0f, verGain[v] - fadeStep);

        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        juce::dsp::AudioBlock<float> up = q == 1 ? oversampler.processSamplesUp (block) : block;
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i)
        {
            const float t = (float) (i + 1) / (float) un;
            double in = u[i] * kVoltsPerFS;
            if (fuzzRun) in = (1.0 - fzWet) * in + fzWet * fzLevel * fuzz[q].process (in);   // FUZZ, BLEND clean / fuzz
            if (boostOn) in = boost[q].process (in);                                           // BOOST
            double y = 0.0;
            for (int v = 0; v < 2; ++v)
            {
                const float g = g0[v] + (verGain[v] - g0[v]) * t;
                if (g0[v] > 0.0f || verGain[v] > 0.0f) y += g * amp[q][v].process (in);
            }
            clipPeak = juce::jmax (clipPeak, (float) std::abs (y));
            u[i] = (float) y;
        }
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }
        for (int i = 0; i < n; ++i)
        {
            const double sec = dcBlock.highPass (x[i]);
            const float s = sSpeaker.getNextValue();
            x[i] = (float) (sec * (s * decade::PignoseAmp::kTapRatio * kSpeakerToFS + (1.0f - s) * decade::PignoseAmp::kPreampOut * kPreampToFS));
        }
    }
    inLevel.store (inPeak);
    drive.store (clipPeak / 8.0f);   // secondary swing against roughly where the output stage runs out
    supply.store ((float) std::abs (amp[q][activeVer].nodeVoltage ("vcc")));

    // ---- cabinet (crossfaded on/off) ----
    if (cabType == cabIR && irLoaded)
    {
        float* tmp = irBuf.get();
        std::memcpy (tmp, m, sizeof (float) * (size_t) numSamples);
        float* chans[] = { tmp };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) numSamples);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
        for (int i = 0; i < numSamples; ++i) { const float g = sCabGain.getNextValue(); m[i] = (float) (g * lidFilter.process (tmp[i]) + (1.0f - g) * m[i]); }
    }
    else
    {
        const bool noCab = cabType == cabIR;   // IR selected but nothing loaded: pass through
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = noCab ? 0.0f : sCabGain.getNextValue();
            const double c = cabType == cabOriginal ? speaker.process (m[i])
                           : cabType == cabMini ? mini.process (m[i]) : cab.process (m[i]);
            m[i] = (float) (g * lidFilter.process (c) + (1.0f - g) * m[i]);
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

void PignoseProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void PignoseProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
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
            currentProgram = (int) state.getProperty ("program", 0);
            const juce::String path = state.getProperty ("irPath", "").toString();
            if (path.isNotEmpty()) loadImpulseResponse (juce::File (path));
        }
}

juce::AudioProcessorEditor* PignoseProcessor::createEditor() { return new PignoseEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PignoseProcessor(); }
