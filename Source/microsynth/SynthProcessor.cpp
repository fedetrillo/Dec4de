#include "SynthProcessor.h"
#include "SynthEditor.h"
#include "../ui/IrLoader.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the input jack
    constexpr double kOutToFS = 6.30;       // output jack volts -> dBFS (presets land around -18 dBFS RMS)

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        // model: 0 GUITAR, 1 BASS. Voices / filter / trigger sliders 0..10
        static const std::vector<Preset> p {
            { "Sinte Clasico",     { {"model",0},{"guitar",0},{"octave",0},{"sub",7},{"square",6},{"resonance",5},{"start",9},{"stop",2},{"rate",5},{"trigger",6},{"attack",0},{"output",1.0f} } },
            { "Wah Automatico",    { {"model",0},{"guitar",7},{"octave",0},{"sub",0},{"square",0},{"resonance",7},{"start",8},{"stop",2.5f},{"rate",6},{"trigger",6},{"attack",0},{"output",-4.0f} } },
            { "Barrido Al Reves",  { {"model",0},{"guitar",2},{"octave",0},{"sub",4},{"square",8},{"resonance",6},{"start",1},{"stop",9},{"rate",4},{"trigger",6},{"attack",0},{"output",-3.0f} } },
            { "Sub Gordo",         { {"model",0},{"guitar",3},{"octave",0},{"sub",9},{"square",0},{"resonance",2},{"start",4.5f},{"stop",4.5f},{"rate",5},{"trigger",5},{"attack",0},{"output",-0.5f} } },
            { "Cuadrada Pura",     { {"model",0},{"guitar",0},{"octave",0},{"sub",0},{"square",9},{"resonance",6},{"start",7.5f},{"stop",3},{"rate",5.5f},{"trigger",6},{"attack",0},{"output",-5.0f} } },
            { "Octava Arriba",     { {"model",0},{"guitar",3},{"octave",8},{"sub",0},{"square",0},{"resonance",4},{"start",7},{"stop",6},{"rate",5},{"trigger",5},{"attack",0},{"output",2.5f} } },
            { "Violin",            { {"model",0},{"guitar",7},{"octave",0},{"sub",3},{"square",0},{"resonance",2},{"start",6.5f},{"stop",6.5f},{"rate",5},{"trigger",6},{"attack",6},{"output",5.5f} } },
            { "Todo A La Vez",     { {"model",0},{"guitar",5},{"octave",5},{"sub",6},{"square",6},{"resonance",6},{"start",8.5f},{"stop",3},{"rate",5},{"trigger",6},{"attack",0},{"output",-1.5f} } },
            { "Lento Y Resonante", { {"model",0},{"guitar",4},{"octave",0},{"sub",5},{"square",5},{"resonance",9},{"start",9},{"stop",1},{"rate",1.5f},{"trigger",6},{"attack",0},{"output",-1.5f} } },
            { "Bajo Sintetico",    { {"model",1},{"guitar",0},{"octave",0},{"sub",8},{"square",6},{"resonance",6},{"start",8},{"stop",1.5f},{"rate",5},{"trigger",6},{"attack",0},{"output",-2.5f} } },
            { "Bajo Funk",         { {"model",1},{"guitar",6},{"octave",0},{"sub",3},{"square",0},{"resonance",8},{"start",9},{"stop",2},{"rate",7},{"trigger",7},{"attack",0},{"output",-3.5f} } },
            { "Bajo Pad",          { {"model",1},{"guitar",4},{"octave",0},{"sub",7},{"square",4},{"resonance",4},{"start",6},{"stop",4},{"rate",3},{"trigger",6},{"attack",7},{"output",3.0f} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout SynthProcessor::createLayout()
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "model", 1 }, "Model", StringArray { "Guitar", "Bass" }, 0));
    knob ("guitar", "Guitar", 0.0f);
    knob ("octave", "Octave", 0.0f);
    knob ("sub", "Sub Octave", 7.0f);
    knob ("square", "Square Wave", 6.0f);
    knob ("resonance", "Resonance", 5.0f);
    knob ("start", "Start Freq", 9.0f);
    knob ("stop", "Stop Freq", 2.0f);
    knob ("rate", "Sweep Rate", 5.0f);
    knob ("trigger", "Trigger", 6.0f);
    knob ("attack", "Attack Delay", 0.0f);
    knob ("squelch", "Squelch", 3.0f);
    onoff ("cabon", "Cab", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabmodel", 1 }, "Cab Type",
                                                         StringArray { "2\" Mini", "5\" Pig", "6\"", "8\"", "10\"", "12\"", "IR" }, 5));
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

SynthProcessor::SynthProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pModel = P ("model"); pGuitar = P ("guitar"); pOctave = P ("octave"); pSub = P ("sub"); pSquare = P ("square");
    pRes = P ("resonance"); pStart = P ("start"); pStop = P ("stop"); pRate = P ("rate"); pTrigger = P ("trigger");
    pAttack = P ("attack"); pSquelch = P ("squelch"); pCabOn = P ("cabon"); pCabType = P ("cabmodel");
    pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize"); pLimit = P ("limiton");
    adv.bind (apvts);
}

int SynthProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String SynthProcessor::getProgramName (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) presets().size())) return {};
    return presets()[(size_t) i].name;
}
void SynthProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool SynthProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void SynthProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();
    synth.prepare (osRate);

    for (auto* s : { &sInGain, &sOutGain, &sRoomMix, &sRoomGain }) s->reset (sampleRate, 0.03);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);

    inTap.allocate ((size_t) maxBlock, true);
    irBuf.allocate ((size_t) maxBlock, true);
    mini.prepare (sampleRate); pig.prepare (sampleRate); cab.prepare (sampleRate);
    sCabGain.reset (sampleRate, 0.03);
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    convolution.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);
    const int osLat = (int) std::round (oversampler.getLatencyInSamples());

    gate.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = 0;
    adv.prepare (sampleRate);
    mono.setSize (1, maxBlock);

    setLatencySamples (osLat + convolution.getLatency() + adv.latency());
}

void SynthProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void SynthProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples())
    {
        mono.setSize (1, numSamples);
        inTap.allocate ((size_t) numSamples, true); irBuf.allocate ((size_t) numSamples, true);
    }

    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;

    decade::MicroSynth::Params sp;
    sp.bass = pModel->load() > 0.5f;
    sp.guitar = pGuitar->load() / 10.0;
    sp.octave = pOctave->load() / 10.0;
    sp.sub = pSub->load() / 10.0;
    sp.square = pSquare->load() / 10.0;
    sp.resonance = pRes->load() / 10.0;
    sp.start = pStart->load() / 10.0;
    sp.stop = pStop->load() / 10.0;
    sp.rate = pRate->load() / 10.0;
    sp.trigger = pTrigger->load() / 10.0;
    sp.attackDelay = pAttack->load() / 10.0;
    sp.squelch = pSquelch->load() / 10.0;
    synth.setParams (sp);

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
        }
        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        juce::dsp::AudioBlock<float> up = oversampler.processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i)
            u[i] = (float) (synth.process (u[i] * kVoltsPerFS) * kOutToFS);
        oversampler.processSamplesDown (block);
    }
    // ---- CAB: an amp speaker after the synth (or an IR), crossfaded on / off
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
    cutoff.store ((float) synth.cutoff());
    vcaLevel.store ((float) synth.vcaLevel());
    triggers.store (synth.triggerCount());

    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const double wet = m[i];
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

void SynthProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void SynthProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* SynthProcessor::createEditor() { return new SynthEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SynthProcessor(); }
