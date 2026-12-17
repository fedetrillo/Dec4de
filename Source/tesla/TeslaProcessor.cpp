#include "TeslaProcessor.h"
#include "TeslaEditor.h"
#include "../ui/IrLoader.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the interrupter's audio jack
    constexpr double kOutToFS = 0.32;       // spark pressure -> dBFS (presets land around -18 dBFS RMS)

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        // mode: 0 INTERRUPTOR, 1 PLASMA, 2 CHISPERO
        static const std::vector<Preset> p {
            { "Zeus Lead",          { {"mode",0},{"power",6},{"ontime",110},{"bpsmax",900},{"track",7},{"dyn",3},{"arc",4},{"distance",3},{"mix",1} } },
            { "Zeus Gordo",         { {"mode",0},{"power",8},{"ontime",260},{"bpsmax",700},{"track",8},{"dyn",2},{"arc",5},{"distance",4},{"mix",1} } },
            { "Caos Sin Filtro",    { {"mode",0},{"power",7},{"ontime",90},{"bpsmax",1600},{"track",0},{"dyn",0},{"arc",7},{"distance",3},{"mix",1} } },
            { "Puente Limitado",    { {"mode",0},{"power",7},{"ontime",180},{"bpsmax",220},{"track",6},{"dyn",4},{"arc",5},{"distance",4},{"mix",1} } },
            { "Dinamico",           { {"mode",0},{"power",6},{"ontime",200},{"bpsmax",900},{"track",7},{"dyn",10},{"arc",3},{"distance",3},{"mix",1} } },
            { "Plasma Limpio",      { {"mode",1},{"power",3},{"bias",4},{"arc",1},{"distance",2},{"mix",1} } },
            { "Plasma Chisporroteo",{ {"mode",1},{"power",6},{"bias",3},{"arc",7},{"distance",3},{"mix",1} } },
            { "Plasma Reventado",   { {"mode",1},{"power",10},{"bias",2},{"arc",6},{"distance",3},{"mix",1} } },
            { "Chispero 50 Hz",     { {"mode",2},{"power",7},{"gap",4},{"arc",4},{"mains",0},{"distance",5},{"mix",1} } },
            { "Chispero Gap Ancho", { {"mode",2},{"power",9},{"gap",8},{"arc",5},{"mains",0},{"distance",6},{"mix",1} } },
            { "Chispero 60 Hz",     { {"mode",2},{"power",7},{"gap",3},{"arc",4},{"mains",1},{"distance",5},{"mix",1} } },
            { "Mitad Guitarra",     { {"mode",0},{"power",6},{"ontime",120},{"bpsmax",900},{"track",7},{"dyn",4},{"arc",4},{"distance",3},{"mix",0.5f} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout TeslaProcessor::createLayout()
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
    onoff ("gateon", "Gate", true);
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -60.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Bobina", StringArray { "Interruptor", "Plasma", "Chispero" }, 0));
    knob ("power", "Power", 6.0f);
    {
        NormalisableRange<float> r (20.0f, 400.0f, 1.0f); r.setSkewForCentre (120.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "ontime", 1 }, "On Time", r, 110.0f,
            AudioParameterFloatAttributes().withLabel ("us").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " us"; })));
        NormalisableRange<float> b (100.0f, 2000.0f, 1.0f); b.setSkewForCentre (600.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "bpsmax", 1 }, "BPS Max", b, 900.0f,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " Hz"; })));
    }
    knob ("track", "Track", 7.0f);
    knob ("dyn", "Dinamica", 3.0f);
    knob ("arc", "Arc", 4.0f);
    knob ("bias", "Bias", 4.0f);
    knob ("gap", "Gap", 4.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mains", 1 }, "Red", StringArray { "50 Hz", "60 Hz" }, 0));
    knob ("distance", "Distance", 3.0f);
    onoff ("cabon", "Cab", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabmodel", 1 }, "Cab Type",
                                                         StringArray { "2\" Mini", "5\" Pig", "6\"", "8\"", "10\"", "12\"", "IR" }, 5));
    unit ("mix", "Mix", 1.0f);
    onoff ("roomon", "Room", true);
    unit ("roommix", "Room Mix", 0.18f);
    unit ("roomsize", "Room Size", 0.45f);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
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

TeslaProcessor::TeslaProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pMode = P ("mode"); pPower = P ("power"); pOnTime = P ("ontime"); pBps = P ("bpsmax"); pTrack = P ("track");
    pDyn = P ("dyn"); pArc = P ("arc"); pBias = P ("bias"); pGap = P ("gap"); pMains = P ("mains"); pCabOn = P ("cabon"); pCabType = P ("cabmodel");
    pDist = P ("distance"); pMix = P ("mix");
    pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize"); pLimit = P ("limiton");
    adv.bind (apvts);
}

int TeslaProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String TeslaProcessor::getProgramName (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) presets().size())) return {};
    return presets()[(size_t) i].name;
}
void TeslaProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool TeslaProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void TeslaProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();
    coil.prepare (osRate);

    for (auto* s : { &sInGain, &sOutGain, &sRoomMix, &sRoomGain, &sMix, &sPower, &sLevel }) s->reset (sampleRate, 0.03);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sMix.setCurrentAndTargetValue (pMix->load());
    { static constexpr float g[] { 7.0f, 0.6f, 12.0f }; sLevel.setCurrentAndTargetValue (g[juce::jlimit (0, 2, (int) pMode->load())]); }

    inTap.allocate ((size_t) maxBlock, true);
    dryBuf.allocate ((size_t) maxBlock, true);
    irBuf.allocate ((size_t) maxBlock, true);
    mini.prepare (sampleRate); pig.prepare (sampleRate); cab.prepare (sampleRate);
    sCabGain.reset (sampleRate, 0.03);
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    convolution.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);
    const int osLat = (int) std::round (oversampler.getLatencyInSamples());
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    dryDelay.setDelay ((float) (osLat + convolution.getLatency()));

    gate.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = 0;
    lastDist = -1.0;
    airLp.reset(); airLp2.reset();
    adv.prepare (sampleRate);
    mono.setSize (1, maxBlock);

    setLatencySamples (osLat + convolution.getLatency() + adv.latency());
}

void TeslaProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void TeslaProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples())
    {
        mono.setSize (1, numSamples);
        inTap.allocate ((size_t) numSamples, true); dryBuf.allocate ((size_t) numSamples, true); irBuf.allocate ((size_t) numSamples, true);
    }

    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sMix.setTargetValue (pMix->load());
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;

    decade::TeslaCoil::Params cp;
    cp.mode = juce::jlimit (0, 2, (int) pMode->load());
    cp.power = pPower->load() / 10.0;
    cp.onTimeUs = pOnTime->load();
    cp.bpsMax = pBps->load();
    cp.track = pTrack->load() / 10.0;
    cp.dyn = pDyn->load() / 10.0;
    cp.arc = pArc->load() / 10.0;
    cp.bias = 0.05 + 0.6 * pBias->load() / 10.0;
    cp.gap = pGap->load() / 10.0;
    cp.mains60 = pMains->load() > 0.5f;
    coil.setParams (cp);
    // level match between the three coils (presets around -18 dBFS RMS)
    static constexpr float kModeGain[] { 7.0f, 0.6f, 12.0f };
    sLevel.setTargetValue (kModeGain[cp.mode]);

    // DISTANCE: the air between the coil and the mic takes the top off and the level down
    const double dist = pDist->load() / 10.0;
    if (std::abs (dist - lastDist) > 1.0e-3)
    {
        lastDist = dist;
        airLp.setLowPass (sr, 18000.0 * std::pow (4500.0 / 18000.0, dist));
        airLp2.setLowPass (sr, 22000.0 * std::pow (7000.0 / 18000.0, dist));
    }
    const float distGain = (float) (1.0 / (0.6 + 0.8 * dist));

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

    float inPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        float* x = m + start;
        for (int i = 0; i < n; ++i)
        {
            double v = x[i] * sInGain.getNextValue();
            inPeak = juce::jmax (inPeak, (float) std::abs (v));
            inTap[start + i] = (float) v;
            if (gateOn) v = gate.process (v);
            x[i] = (float) v;
            dryDelay.pushSample (0, (float) v);
            dryBuf[start + i] = dryDelay.popSample (0);
        }
        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        juce::dsp::AudioBlock<float> up = oversampler.processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i)
            u[i] = (float) (coil.process (u[i] * kVoltsPerFS) * kOutToFS);
        oversampler.processSamplesDown (block);
        for (int i = 0; i < n; ++i) x[i] = (float) (airLp2.lowPass (airLp.lowPass (x[i])) * distGain * sLevel.getNextValue());
    }
    // ---- CAB: a guitar speaker in front of the coil (or an IR), crossfaded on / off
    {
        const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
        if (cabType >= cab6 && cabType <= cab12) cab.setSize (cabType - cab6);
        sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
        float* tmp = irBuf.get();
        std::memcpy (tmp, m, sizeof (float) * (size_t) numSamples);
        if (cabType == cabIR)
        {
            // the convolution always runs so its latency stays constant
            float* chans[] = { tmp };
            juce::dsp::AudioBlock<float> block (chans, 1, (size_t) numSamples);
            convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
        }
        else
        {
            for (int i = 0; i < numSamples; ++i)
                tmp[i] = (float) (0.7 * (cabType == cabMini ? mini.process (m[i]) : cabType == cabPig ? pig.process (m[i]) : 1.4 * cab.process (m[i])));
        }
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = (cabType == cabIR && ! irLoaded) ? 0.0f : sCabGain.getNextValue();
            m[i] = g * tmp[i] + (1.0f - g) * m[i];
        }
    }
    inLevel.store (inPeak);
    spark.store ((float) coil.sparkActivity());

    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float mx = sMix.getNextValue();
        const double wet = mx * m[i] + (1.0f - mx) * dryBuf[i];
        double wl = 0.0, wr = 0.0;
        const double mix = sRoomMix.getNextValue() * sRoomGain.getNextValue();
        if (mix > 0.0 || roomTail > 0) { room.process (wet, wl, wr); if (mix <= 0.0) --roomTail; else roomTail = (int) (2.0 * sr); }
        const double g = sOutGain.getNextValue();
        const double dryPart = wet * (1.0 - 0.35 * mix);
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

void TeslaProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void TeslaProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* TeslaProcessor::createEditor() { return new TeslaEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TeslaProcessor(); }
