#include "B115Processor.h"
#include "B115Editor.h"
#include "../ui/IrLoader.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;   // 0 dBFS in = 1 V at the jack
    constexpr double kOutToFS = 0.05;     // line out: a 0.3 V bass at GAIN / VOLUME 5 gives about 3.3 V = -15 dBFS

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Studio Flat",      { {"gain",5},{"bass",5},{"lomid",5},{"himid",5},{"treble",5},{"volume",5},{"ultralo",0},{"ultrahi",0},{"cabon",1},{"cabtype",0},{"roomon",0} } },
            { "Motown Thump",     { {"gain",4},{"bass",7},{"lomid",6},{"himid",3},{"treble",2},{"volume",6},{"ultralo",0},{"ultrahi",0},{"cabon",1},{"cabtype",0},{"roomon",1},{"roommix",0.1f},{"roomsize",0.25f} } },
            { "Ultra Lo Scoop",   { {"gain",5},{"bass",6},{"lomid",4},{"himid",5},{"treble",6},{"volume",6},{"ultralo",1},{"ultrahi",0},{"cabon",1},{"cabtype",1},{"roomon",0} } },
            { "Pick Clank",       { {"gain",5},{"bass",5},{"lomid",4},{"himid",7},{"treble",7},{"volume",5},{"ultralo",0},{"ultrahi",1},{"cabon",1},{"cabtype",1},{"roomon",0} } },
            { "Growl",            { {"gain",8},{"bass",6},{"lomid",7},{"himid",6},{"treble",5},{"volume",4},{"ultralo",0},{"ultrahi",0},{"cabon",1},{"cabtype",2},{"roomon",0} } },
            { "Full Grind",       { {"gain",10},{"bass",5},{"lomid",6},{"himid",7},{"treble",4},{"volume",4},{"ultralo",1},{"ultrahi",1},{"cabon",1},{"cabtype",2},{"roomon",0} } },
            { "DI Line Out",      { {"gain",5},{"bass",5},{"lomid",5},{"himid",5},{"treble",5},{"volume",5},{"ultralo",0},{"ultrahi",0},{"cabon",0},{"roomon",0} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout B115Processor::createLayout()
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
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -70.0f);
    const char* knobNames[kNumKnobs] { "Gain", "Bass", "Low Mid", "High Mid", "Treble", "Volume" };
    for (int i = 0; i < kNumKnobs; ++i) knob (kKnobIds[i], knobNames[i], 5.0f);
    onoff ("ultralo", "Ultra Lo", false);
    onoff ("ultrahi", "Ultra Hi", false);
    onoff ("bypass", "Bypass", false);
    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabtype", 1 }, "Cab Type",
                                                         StringArray { "1x15", "4x10", "8x10", "IR" }, 0));
    onoff ("roomon", "Room", false);
    unit ("roommix", "Room Mix", 0.12f);
    unit ("roomsize", "Room Size", 0.3f);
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
    return { p.begin(), p.end() };
}

B115Processor::B115Processor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    for (int i = 0; i < kNumKnobs; ++i) pKnob[i] = P (kKnobIds[i]);
    pUltraLo = P ("ultralo"); pUltraHi = P ("ultrahi"); pBypass = P ("bypass");
    pCabOn = P ("cabon"); pCabType = P ("cabtype"); pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
}

int B115Processor::getNumPrograms() { return (int) presets().size(); }
const juce::String B115Processor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void B115Processor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool B115Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void B115Processor::updatePreamp (int q, int chunkLen)
{
    auto next = [chunkLen] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, chunkLen - 1)); return (double) s.getNextValue(); };
    decade::B115Preamp::Params c;
    double k[kNumKnobs];
    for (int i = 0; i < kNumKnobs; ++i) k[i] = next (sKnob[i]);
    c.gain = k[0]; c.bass = k[1]; c.loMid = k[2]; c.hiMid = k[3]; c.treble = k[4]; c.volume = k[5];
    c.ultraLo = pUltraLo->load() > 0.5f;
    c.ultraHi = pUltraHi->load() > 0.5f;
    pre[q].setParams (c);
}

void B115Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    for (int i = 0; i < kNumKnobs; ++i) { sKnob[i].reset (sampleRate, 0.05); sKnob[i].setCurrentAndTargetValue (pKnob[i]->load() / 10.0f); }
    for (auto* s : { &sInGain, &sOutGain, &sCabGain, &sRoomMix, &sRoomGain, &sBypass }) s->reset (sampleRate, 0.03);
    sBypass.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);

    for (int q = 0; q < 2; ++q) { pre[q].prepare (q == 1 ? osRate : sampleRate); updatePreamp (q, 1); }
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    dryDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));

    gate.prepare (sampleRate);
    cab.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = 0;
    outFilter.prepare (sampleRate);
    limiter.prepare (sampleRate, -0.3);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);
    irBuf.allocate ((size_t) maxBlock, true);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 1 };
    convolution.prepare (spec);
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + convolution.getLatency() + limiter.latency());
}

void B115Processor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void B115Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples, true); }

    for (int i = 0; i < kNumKnobs; ++i) sKnob[i].setTargetValue (pKnob[i]->load() / 10.0f);
    sBypass.setTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;
    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    if (cabType != cabIR) cab.setSize (cabType == cab1x15 ? decade::BassCabVoicing::c1x15
                                       : cabType == cab4x10 ? decade::BassCabVoicing::c4x10 : decade::BassCabVoicing::c8x10);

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
                // a passive bass peaks around 0.5 V: aim the input there
                autoResultDb.store (juce::jlimit (-24.0f, 24.0f, -6.0f - juce::Decibels::gainToDecibels (pk)));
                autoReady.store (true);
            }
        }
    }

    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;

    float inPeak = 0.0f, clipPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        updatePreamp (q, n);

        float* x = m + start;
        for (int i = 0; i < n; ++i)
        {
            double v = x[i] * sInGain.getNextValue();
            inPeak = juce::jmax (inPeak, (float) std::abs (v));
            if (gateOn) v = gate.process (v);
            x[i] = (float) v;
        }
        float dryChunk[kChunk];
        for (int i = 0; i < n; ++i) dryChunk[i] = x[i];
        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        juce::dsp::AudioBlock<float> up = q == 1 ? oversampler.processSamplesUp (block) : block;
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i)
        {
            const double y = pre[q].process (u[i] * kVoltsPerFS);
            clipPeak = juce::jmax (clipPeak, (float) std::abs (y));
            u[i] = (float) (kOutToFS * y);
        }
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }
        for (int i = 0; i < n; ++i)
        {
            // BYPASS (the on/bypass footswitch): the dry input, delayed like the circuit, at unity
            dryDelay.pushSample (0, dryChunk[i]);
            const float d = dryDelay.popSample (0);
            const float b = sBypass.getNextValue();
            x[i] = (float) dcBlock.highPass (x[i]) * (1.0f - b) + d * b;
        }
    }
    inLevel.store (inPeak);
    drive.store (clipPeak / 60.0f);   // V2a starts to flatten around 60 V of plate swing

    // ---- CAB: voicing or IR (crossfaded with the dry line out) ----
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
        const bool noCab = cabType == cabIR;   // IR selected but nothing loaded: pass through
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = noCab ? 0.0f : sCabGain.getNextValue();
            const float c = (float) cab.process (m[i]);
            m[i] = g * c + (1.0f - g) * m[i];
        }
    }

    // ---- room + output filter + output + limiter ----
    const bool limitOn = pLimit->load() > 0.5f;
    outFilter.set (pLowCut->load(), pHighCut->load());
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        double wl = 0.0, wr = 0.0;
        const double mix = sRoomMix.getNextValue() * sRoomGain.getNextValue();
        if (mix > 0.0 || roomTail > 0) { room.process (m[i], wl, wr); if (mix <= 0.0) --roomTail; else roomTail = (int) (2.0 * sr); }
        const double g = sOutGain.getNextValue();
        const double dryPart = m[i] * (1.0 - 0.35 * mix);
        float l = (float) (g * outFilter.process (dryPart + 1.1 * mix * wl, 0));
        float r = (float) (g * outFilter.process (dryPart + 1.1 * mix * wr, 1));
        limiter.process (l, r, limitOn);
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = l; buffer.getWritePointer (1)[i] = r; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = 0.5f * (l + r);
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    outLevel.store (peak);
    limitGR.store (limiter.gainReduction());
}

void B115Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void B115Processor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* B115Processor::createEditor() { return new B115Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new B115Processor(); }
