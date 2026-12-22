#include "SupremProcessor.h"
#include "SupremEditor.h"
#include "../ui/IrLoader.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
    constexpr double kSpeakerToFS[2] { 0.017, 0.024 };  // the 55 W and the 30 W head end up about as loud: -5 dBFS before the cab

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Super 80 Crunch", { {"model",0},{"volume",3.5f},{"bass",5},{"treble",6},{"master",3},{"hall",0},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",0},{"cabmodel",0},{"lid",10},{"cabon",1} } },
            { "Super 80 Clean", { {"model",0},{"volume",2},{"bass",5},{"treble",6},{"master",1},{"hall",2},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",9},{"cabmodel",0},{"lid",10},{"cabon",1} } },
            { "Super 80 Flat Out", { {"model",0},{"volume",6},{"bass",4.5f},{"treble",6.5f},{"master",8},{"hall",0},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",-10},{"cabmodel",0},{"lid",10},{"cabon",1} } },
            { "Beat Club", { {"model",0},{"volume",2.6f},{"bass",4},{"treble",7.5f},{"master",3},{"hall",4},{"vibon",1},{"vibrato",4},{"tempo",5.5f},{"boost",0},{"output",3},{"cabmodel",0},{"lid",10},{"cabon",1} } },
            { "Bass Head", { {"model",0},{"volume",2.6f},{"bass",7.5f},{"treble",4},{"master",2},{"hall",0},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",8},{"cabmodel",0},{"lid",10},{"cabon",1} } },
            { "Luxor 30 Clean", { {"model",1},{"volume",3},{"bass",6},{"treble",6},{"master",5},{"hall",3.5f},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",2},{"cabmodel",0},{"lid",10},{"cabon",1} } },
            { "Luxor 30 Breakup", { {"model",1},{"volume",5.5f},{"bass",6},{"treble",6},{"master",5},{"hall",2.5f},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",-4},{"cabmodel",0},{"lid",10},{"cabon",1} } },
            { "Luxor 30 Flat Out", { {"model",1},{"volume",9},{"bass",6},{"treble",6},{"master",5},{"hall",0},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",-9.5f},{"cabmodel",0},{"lid",10},{"cabon",1} } },
            { "Surf in Swabia", { {"model",1},{"volume",3.5f},{"bass",6},{"treble",7},{"master",5},{"hall",7},{"vibon",1},{"vibrato",5},{"tempo",6},{"boost",0},{"output",1},{"cabmodel",0},{"lid",10},{"cabon",1} } },
            { "Boosted Lead", { {"model",1},{"volume",7},{"bass",6},{"treble",6},{"master",5},{"hall",3.5f},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",12},{"output",-12},{"cabmodel",0},{"lid",10},{"cabon",1} } },
            { "Drowned Hall", { {"model",1},{"volume",3.5f},{"bass",6},{"treble",6},{"master",5},{"hall",9.5f},{"vibon",0},{"vibrato",5},{"tempo",5},{"boost",0},{"output",1},{"cabmodel",0},{"lid",10},{"cabon",1} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout SupremProcessor::createLayout()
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "model", 1 }, "Model", StringArray { "Super 80", "Luxor 30" }, 0));
    knob ("volume", "Volume", 3.5f);
    knob ("bass", "Bass", 5.0f);
    knob ("treble", "Treble", 6.0f);
    knob ("master", "Master", 3.0f);
    knob ("hall", "Echo-Hall", 0.0f);
    onoff ("vibon", "Vibrato On", false);
    knob ("vibrato", "Vibrato", 5.0f);
    knob ("tempo", "Tempo", 5.0f);
    onoff ("vibsync", "Vibrato Sync", false);
    onoff ("standby", "Standby", false);
    onoff ("power", "Power", true);
    knob ("lid", "Lid", 10.0f);
    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabmodel", 1 }, "Cab Type",
                                                         StringArray { "Closed 2x12\"", "2\" Mini", "5\" Pig", "6\"", "8\"", "10\"", "12\"", "IR" }, 0));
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

SupremProcessor::SupremProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pBoost = P ("boost"); pVolume = P ("volume"); pBass = P ("bass"); pTreble = P ("treble"); pMaster = P ("master"); pHall = P ("hall");
    pModel = P ("model"); pTempo = P ("tempo"); pVibrato = P ("vibrato"); pVibOn = P ("vibon"); pVibSync = P ("vibsync"); pStandby = P ("standby"); pPower = P ("power"); pLid = P ("lid");
    pCabOn = P ("cabon"); pCabType = P ("cabmodel");
    pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq");
    adv.bind (apvts);
}

int SupremProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String SupremProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void SupremProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool SupremProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void SupremProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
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

    for (auto& [s, p] : std::initializer_list<std::pair<juce::SmoothedValue<float>*, std::atomic<float>*>> {
             { &sVolume, pVolume }, { &sBass, pBass }, { &sTreble, pTreble }, { &sMaster, pMaster }, { &sHall, pHall }, { &sTempo, pTempo }, { &sVibrato, pVibrato } })
    { s->reset (sampleRate, 0.05); s->setCurrentAndTargetValue (p->load() / 10.0f); }
    sBoost.reset (sampleRate, 0.05); sBoost.setCurrentAndTargetValue (pBoost->load());
    for (auto* s : { &sInGain, &sOutGain, &sRoomMix, &sRoomGain, &sPower, &sCabGain }) s->reset (sampleRate, 0.03);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sPower.setCurrentAndTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);

    decade::SupremAmp::Params c;
    c.volume = pVolume->load() / 10.0; c.bass = pBass->load() / 10.0; c.treble = pTreble->load() / 10.0; c.master = pMaster->load() / 10.0;
    c.hall = pHall->load() / 10.0; c.tempo = pTempo->load() / 10.0; c.vibrato = pVibrato->load() / 10.0; c.vibOn = pVibOn->load() > 0.5f;
    model = pModel->load() > 0.5f ? 1 : 0; modelGain = 1.0f;
    c.standby = model == 0 && pStandby->load() > 0.5f;      // only the SUPER 80 has the switch
    for (int q = 0; q < 2; ++q)
    {
        const double f = sampleRate * (double) oversampler[q]->getOversamplingFactor();
        amp[q].setModel (model);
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

void SupremProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void SupremProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true); }

    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    if (cabType >= cab6 && cabType <= cab12) cab.setSize (cabType - cab6);
    for (auto& [s, p] : std::initializer_list<std::pair<juce::SmoothedValue<float>*, std::atomic<float>*>> {
             { &sVolume, pVolume }, { &sBass, pBass }, { &sTreble, pTreble }, { &sMaster, pMaster }, { &sHall, pHall }, { &sTempo, pTempo }, { &sVibrato, pVibrato } })
        s->setTargetValue (p->load() / 10.0f);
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
    const int wantModel = pModel->load() > 0.5f ? 1 : 0;
    const bool standby = pStandby->load() > 0.5f, vibOn = pVibOn->load() > 0.5f;

    // vibrato in time with the DAW: its rate always, its place in the bar too while the transport runs
    const bool sync = pVibSync->load() > 0.5f;
    double ppq = -1.0e9;
    if (sync)
        if (auto* ph = getPlayHead())
            if (const auto pos = ph->getPosition())
            {
                if (const auto b = pos->getBpm(); b && *b > 1.0) bpm = *b;
                if (const auto q0 = pos->getPpqPosition(); q0 && pos->getIsPlaying()) ppq = *q0;
            }
    const double divQ = divQuarters (divIndex (pTempo->load()));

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
        decade::SupremAmp::Params c;
        c.volume = next (sVolume); c.bass = next (sBass); c.treble = next (sTreble); c.master = next (sMaster);
        c.hall = next (sHall); c.tempo = next (sTempo); c.vibrato = next (sVibrato); c.vibOn = vibOn;
        c.syncHz = sync ? bpm / 60.0 / divQ : 0.0;
        if (wantModel != model && modelGain <= 0.0f)
        {
            model = wantModel;
            for (auto& a : amp) a.setModel (model);
        }
        c.standby = model == 0 && standby;
        amp[q].setParams (c);
        if (ppq > -1.0e8)
            amp[q].steerVibrato ((ppq + start / sr * bpm / 60.0) / divQ, juce::jmin (1.0, n / (0.03 * sr)));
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
            u[i] = (float) (spk * kSpeakerToFS[model]);
        }
        oversampler[q]->processSamplesDown (block);
        {   // 15 ms out, 15 ms in around a model change
            const float step = (wantModel != model ? -1.0f : 1.0f) / (0.015f * (float) sr);
            if (step < 0.0f || modelGain < 1.0f)
                for (int i = 0; i < n; ++i) { modelGain = juce::jlimit (0.0f, 1.0f, modelGain + step); x[i] *= modelGain; }
        }
        for (int i = 0; i < n; ++i) { wetDelay.pushSample (0, x[i]); x[i] = wetDelay.popSample (0); }
        for (int i = 0; i < n; ++i) x[i] = (float) dcBlock.highPass (x[i]);
    }
    inLevel.store (inPeak);
    drive.store (drivePeak / 30.0f);
    vibLamp.store (vibOn ? (float) amp[q].lamp() : 0.0f);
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

void SupremProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void SupremProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* SupremProcessor::createEditor() { return new SupremEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SupremProcessor(); }
