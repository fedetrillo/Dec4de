#include "SportsmanProcessor.h"
#include "SportsmanEditor.h"
#include "../ui/IrLoader.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
    constexpr double kSpeakerToFS = 0.024;  // about 18 V peak on the 4 ohm secondary flat out -> about -7 dBFS before the cab

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Blue Plate Special", { {"channel",1},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",6.5f},{"tone",4},{"speed",5},{"intensity",0},{"reverb",3.5f},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
            { "Standard Crunch", { {"channel",0},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",8},{"stdtone",3},{"volume",6},{"tone",4},{"speed",5},{"intensity",0},{"reverb",0},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
            { "Surf Drip", { {"channel",1},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",6},{"tone",6},{"speed",5},{"intensity",0},{"reverb",8},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
            { "Slow Throb", { {"channel",1},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",6.5f},{"tone",4},{"speed",1},{"intensity",8},{"reverb",3},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
            { "Noir Shimmer", { {"channel",1},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",6},{"tone",3},{"speed",7.5f},{"intensity",6},{"reverb",6},{"tremsw",1},{"revsw",1},{"boost",0},{"output",2},{"cabon",1},{"cabmodel",0},{"lid",10} } },
            { "Both Channels", { {"channel",2},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",6.5f},{"stdtone",2.5f},{"volume",6.5f},{"tone",5},{"speed",5},{"intensity",0},{"reverb",3.5f},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
            { "Flat Out", { {"channel",0},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",10},{"stdtone",4},{"volume",6},{"tone",4},{"speed",5},{"intensity",0},{"reverb",0},{"tremsw",1},{"revsw",1},{"boost",0},{"output",-6},{"cabon",1},{"cabmodel",0},{"lid",10} } },
            { "Boosted Lead", { {"channel",2},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",8},{"stdtone",3},{"volume",8},{"tone",4},{"speed",5},{"intensity",0},{"reverb",3},{"tremsw",1},{"revsw",1},{"boost",12},{"output",-7},{"cabon",1},{"cabmodel",0},{"lid",10} } },
            { "Treble Jack Twang", { {"channel",1},{"stdjack",1},{"fxjack",0},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",8},{"tone",3.5f},{"speed",5},{"intensity",0},{"reverb",4},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
            { "Bass Through Standard", { {"channel",0},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",6.5f},{"stdtone",0.5f},{"volume",6},{"tone",4},{"speed",5},{"intensity",0},{"reverb",0},{"tremsw",1},{"revsw",1},{"boost",0},{"output",2},{"cabon",1},{"cabmodel",0},{"lid",10} } },
            { "Drowned Ship", { {"channel",1},{"stdjack",1},{"fxjack",1},{"phase",1},{"stdvolume",5},{"stdtone",3},{"volume",7.5f},{"tone",3},{"speed",0.5f},{"intensity",10},{"reverb",10},{"tremsw",1},{"revsw",1},{"boost",0},{"output",0},{"cabon",1},{"cabmodel",0},{"lid",10} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout SportsmanProcessor::createLayout()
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "channel", 1 }, "Channel", StringArray { "Standard", "Tremolo-Reverb", "Both" }, 1));
    knob ("stdvolume", "Standard Volume", 5.0f);
    knob ("stdtone", "Standard Tone", 3.0f);
    knob ("volume", "Volume", 6.5f);
    knob ("tone", "Tone", 4.0f);
    knob ("speed", "Tremolo Speed", 5.0f);
    knob ("intensity", "Tremolo Intensity", 0.0f);
    knob ("reverb", "Reverb Intensity", 3.5f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "stdjack", 1 }, "Standard Input", StringArray { "HIGH", "LOW" }, 1));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "fxjack", 1 }, "Tremolo-Reverb Input", StringArray { "HIGH", "LOW" }, 1));
    onoff ("phase", "Phase (both channels)", true);
    onoff ("tremsw", "Tremolo Switch", true);
    onoff ("revsw", "Reverb Switch", true);
    onoff ("standby", "Standby", false);
    onoff ("power", "Power", true);
    knob ("lid", "Lid", 10.0f);
    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabmodel", 1 }, "Cab Type",
                                                         StringArray { "Original 2x12\"", "2\" Mini", "5\" Pig", "6\"", "8\"", "10\"", "12\"", "IR" }, 0));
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
    return { p.begin(), p.end() };
}

SportsmanProcessor::SportsmanProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pBoost = P ("boost");
    { int i = 0; for (auto* id : { "stdvolume", "stdtone", "volume", "tone", "speed", "intensity", "reverb" }) pKnob[i++] = P (id); }
    pChannel = P ("channel"); pStdJack = P ("stdjack"); pFxJack = P ("fxjack"); pPhase = P ("phase"); pTremSw = P ("tremsw"); pRevSw = P ("revsw");
    pStandby = P ("standby"); pPower = P ("power"); pLid = P ("lid");
    pCabOn = P ("cabon"); pCabType = P ("cabmodel");
    pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq");
    adv.bind (apvts);
}

int SportsmanProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String SportsmanProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void SportsmanProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool SportsmanProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

decade::SportsmanAmp::Params SportsmanProcessor::switches() const
{
    decade::SportsmanAmp::Params c;
    const int ch = (int) pChannel->load();
    c.stdIn = ch != 1; c.fxIn = ch != 0;
    c.stdHigh = pStdJack->load() < 0.5f; c.fxHigh = pFxJack->load() < 0.5f;
    c.flip = ch == 2 && pPhase->load() > 0.5f;
    c.tremOn = pTremSw->load() > 0.5f; c.reverbOn = pRevSw->load() > 0.5f;
    c.standby = pStandby->load() > 0.5f;
    return c;
}

void SportsmanProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    int latency[2] {};
    for (int q = 0; q < 2; ++q)
    {
        oversampler[q] = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) 1, (size_t) (q + (sampleRate < 80000.0 ? 1 : 0)),
            juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        oversampler[q]->initProcessing ((size_t) kChunk);
        latency[q] = (int) std::round (oversampler[q]->getLatencyInSamples());
    }
    const int ampLatency = juce::jmax (latency[0], latency[1]);

    for (int k = 0; k < 7; ++k) { sKnob[k].reset (sampleRate, 0.05); sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f); }
    sBoost.reset (sampleRate, 0.05); sBoost.setCurrentAndTargetValue (pBoost->load());
    for (auto* s : { &sInGain, &sOutGain, &sRoomMix, &sRoomGain, &sPower, &sCabGain }) s->reset (sampleRate, 0.03);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sPower.setCurrentAndTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);

    auto c = switches();
    setKnobs (c, [this] (int k) { return pKnob[k]->load() / 10.0; });
    for (int q = 0; q < 2; ++q)
    {
        const double f = sampleRate * (double) oversampler[q]->getOversamplingFactor();
        amp[q].setParams (c);
        amp[q].prepare (f);
        boost[q].prepare (f); boost[q].setBoostDb (pBoost->load());
    }
    lastQ = -1;
    speaker.prepare (sampleRate);
    pig.prepare (sampleRate);
    lidFilter.prepare (sampleRate);
    lidFilter.setLid (pLid->load() / 10.0);
    mini.prepare (sampleRate);
    cab.prepare (sampleRate);
    irBuf.allocate ((size_t) maxBlock, true);
    inTap.allocate ((size_t) maxBlock, true);
    convolution.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);
    for (auto* d : { &wetDelay, &dryDelay }) d->prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    for (int q = 0; q < 2; ++q) qualityPad[q] = ampLatency - latency[q];
    dryDelay.setDelay ((float) ampLatency);

    gate.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = 0;
    adv.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);

    setLatencySamples (ampLatency + convolution.getLatency() + adv.latency());
}

void SportsmanProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void SportsmanProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true); }

    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    if (cabType >= cab6 && cabType <= cab12) cab.setSize (cabType - cab6);
    for (int k = 0; k < 7; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
    sBoost.setTargetValue (pBoost->load());
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sPower.setTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    lidFilter.setLid (pLid->load() / 10.0);
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;
    auto c = switches();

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

    // below 80 kHz the circuit runs 2x oversampled, 4x in HQ and in exports (1x / 2x from 88.2 kHz up)
    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;
    if (q != lastQ) { if (lastQ >= 0) { amp[q].reset(); boost[q].reset(); oversampler[q]->reset(); } lastQ = q; wetDelay.setDelay ((float) qualityPad[q]); }

    float inPeak = 0.0f, drivePeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        auto next = [n] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); };
        setKnobs (c, [&] (int k) { return next (sKnob[k]); });
        amp[q].setParams (c);
        const double boostDb = next (sBoost);
        const bool boostOn = boostDb > 0.05 || boostWasOn;
        if (boostOn) boost[q].setBoostDb (boostDb);
        if (boostDb <= 0.05 && boostWasOn) boost[q].reset();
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

        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        juce::dsp::AudioBlock<float> up = oversampler[q]->processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i)
        {
            double in = u[i] * kVoltsPerFS;
            if (boostOn) in = boost[q].process (in);
            const double spk = amp[q].process (in);
            drivePeak = juce::jmax (drivePeak, (float) std::abs (spk));
            u[i] = (float) (spk * kSpeakerToFS);
        }
        oversampler[q]->processSamplesDown (block);
        for (int i = 0; i < n; ++i) { wetDelay.pushSample (0, x[i]); x[i] = wetDelay.popSample (0); }
        for (int i = 0; i < n; ++i) x[i] = (float) dcBlock.highPass (x[i]);
    }
    inLevel.store (inPeak);
    drive.store (drivePeak / 18.0f);
    supply.store ((float) amp[q].supply());

    // ---- cabinet (crossfaded on/off)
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
        const bool noCab = cabType == cabIR;
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = noCab ? 0.0f : sCabGain.getNextValue();
            const double c = cabType == cabOriginal ? speaker.process (m[i])
                           : cabType == cabMini ? mini.process (m[i])
                           : cabType == cabPig ? pig.process (m[i]) : cab.process (m[i]);
            m[i] = (float) (g * lidFilter.process (c) + (1.0f - g) * m[i]);
        }
    }

    // POWER off: the untouched input, in time with the amp
    for (int i = 0; i < numSamples; ++i)
    {
        dryDelay.pushSample (0, inTap[i]);
        const float dry = dryDelay.popSample (0), g = sPower.getNextValue();
        m[i] = g * m[i] + (1.0f - g) * dry;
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
        adv.finish (l, r, limitOn, inTap[i]);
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

void SportsmanProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void SportsmanProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* SportsmanProcessor::createEditor() { return new SportsmanEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SportsmanProcessor(); }
