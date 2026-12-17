#include "AmperProcessor.h"
#include "AmperEditor.h"
#include "../ui/IrLoader.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
    constexpr double kAmpToFS = 0.26;       // ~3.4 V peak on the speaker flat out -> about -1 dBFS

    // one preset per key of the keypad: 1..9, *, 0, #
    struct Preset { const char* key; const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "1", "Manos Libres",      { {"micro",0},{"volume",6},{"gain",4},{"trem",0},{"des",0},{"outsel",0},{"cabon",1} } },
            { "2", "Crunch de Pila",    { {"micro",0},{"volume",8},{"gain",7},{"trem",0},{"des",0},{"outsel",0},{"cabon",1} } },
            { "3", "A Tope",            { {"micro",0},{"volume",10},{"gain",10},{"trem",0},{"des",0},{"outsel",0},{"cabon",1} } },
            { "4", "Tremolo Lento",     { {"micro",0},{"volume",6},{"gain",4},{"trem",1},{"rate",3},{"depth",6},{"des",0},{"outsel",0},{"cabon",1} } },
            { "5", "Tremolo Rapido",    { {"micro",0},{"volume",7},{"gain",6},{"trem",1},{"rate",7},{"depth",8},{"des",0},{"outsel",0},{"cabon",1} } },
            { "6", "Pila Gastada",      { {"micro",0},{"volume",8},{"gain",8},{"trem",0},{"des",1},{"wear",7},{"outsel",0},{"cabon",1} } },
            { "7", "Pila Muerta",       { {"micro",0},{"volume",9},{"gain",10},{"trem",0},{"des",1},{"wear",10},{"outsel",0},{"cabon",1} } },
            { "8", "Auricular",         { {"micro",0},{"volume",6},{"gain",5},{"trem",0},{"des",0},{"outsel",1},{"cabon",1} } },
            { "9", "Auricular Micro",   { {"volume",7},{"gain",6},{"trem",0},{"des",0},{"micro",1},{"miclevel",6},{"outsel",0},{"cabon",1} } },
            { "*", "Linea Directa",     { {"micro",0},{"volume",7},{"gain",6},{"trem",0},{"des",0},{"cabon",0} } },
            { "0", "Limpio",            { {"micro",0},{"volume",6},{"gain",0},{"trem",0},{"des",0},{"outsel",0},{"cabon",1} } },
            { "#", "Comunicando",       { {"micro",0},{"volume",9},{"gain",9},{"trem",1},{"rate",8},{"depth",10},{"des",1},{"wear",8},{"outsel",0},{"cabon",1} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout AmperProcessor::createLayout()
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
    onoff ("power", "CON", true);
    knob ("volume", "Volumen", 6.0f);
    knob ("gain", "Ganancia", 4.0f);
    onoff ("trem", "SILENC (Tremolo)", false);
    knob ("rate", "Velocidad", 4.0f);
    knob ("depth", "Profundidad", 6.0f);
    onoff ("des", "DES (Pila gastada)", false);
    knob ("wear", "Desgaste", 6.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "outsel", 1 }, "RLL/TF", StringArray { "RLL Altavoz", "TF Auricular" }, 0));
    onoff ("micro", "Micro", false);
    knob ("miclevel", "Micro Nivel", 5.0f);
    onoff ("cabon", "Altavoz", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabmodel", 1 }, "Cab Type", StringArray { "Original", "IR" }, 0));
    onoff ("roomon", "Room", true);
    unit ("roommix", "Room Mix", 0.12f);
    unit ("roomsize", "Room Size", 0.2f);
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

AmperProcessor::AmperProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pVolume = P ("volume"); pGain = P ("gain"); pRate = P ("rate"); pDepth = P ("depth"); pTrem = P ("trem");
    pPower = P ("power"); pDes = P ("des"); pWear = P ("wear");
    pOutSel = P ("outsel"); pMic = P ("micro"); pMicLevel = P ("miclevel"); pCabOn = P ("cabon"); pCabType = P ("cabmodel");
    pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq");
    adv.bind (apvts);
}

int AmperProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String AmperProcessor::getProgramName (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) presets().size())) return {};
    return juce::String (presets()[(size_t) i].key) + "  " + presets()[(size_t) i].name;
}
void AmperProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool AmperProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void AmperProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    for (auto* s : { &sVolume, &sGain, &sRate, &sDepth, &sBatt, &sMicLevel }) s->reset (sampleRate, 0.05);
    sMicLevel.setCurrentAndTargetValue (pMicLevel->load() / 10.0f);
    sVolume.setCurrentAndTargetValue (pVolume->load() / 10.0f);
    sGain.setCurrentAndTargetValue (pGain->load() / 10.0f);
    sRate.setCurrentAndTargetValue (pRate->load() / 10.0f);
    sDepth.setCurrentAndTargetValue (pDepth->load() / 10.0f);
    sBatt.setCurrentAndTargetValue ((float) battery());
    for (auto* s : { &sInGain, &sOutGain, &sRoomMix, &sRoomGain, &sEar, &sCabGain, &sPower, &sMic }) s->reset (sampleRate, 0.03);
    sMic.setCurrentAndTargetValue (pMic->load() > 0.5f ? 1.0f : 0.0f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sEar.setCurrentAndTargetValue (pOutSel->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sPower.setCurrentAndTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);

    decade::AmperAmp::Params c;
    c.volume = pVolume->load() / 10.0; c.gain = pGain->load() / 10.0; c.battery = battery();
    for (int q = 0; q < 2; ++q)
    {
        const double f = q == 1 ? osRate : sampleRate;
        amp[q].setParams (c);
        amp[q].prepare (f);
        trem[q].prepare (f);
        micro[q].prepare (f);
    }
    lastQ = -1;
    speaker.prepare (sampleRate);
    earpiece.prepare (sampleRate);
    micDry.prepare (sampleRate);
    irBuf.allocate ((size_t) maxBlock, true);
    inTap.allocate ((size_t) maxBlock, true);
    dryBuf.allocate ((size_t) maxBlock, true);
    convolution.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);
    const int osLat = (int) std::round (oversampler.getLatencyInSamples());
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) osLat);
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    dryDelay.setDelay ((float) (osLat + convolution.getLatency()));

    gate.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = 0;
    adv.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);

    setLatencySamples (osLat + convolution.getLatency() + adv.latency());
}

void AmperProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void AmperProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples())
    {
        mono.setSize (1, numSamples);
        irBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true); dryBuf.allocate ((size_t) numSamples, true);
    }

    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    sVolume.setTargetValue (pVolume->load() / 10.0f);
    sGain.setTargetValue (pGain->load() / 10.0f);
    sRate.setTargetValue (pRate->load() / 10.0f);
    sDepth.setTargetValue (pDepth->load() / 10.0f);
    sBatt.setTargetValue ((float) battery());
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sEar.setTargetValue (pOutSel->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sPower.setTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    sMic.setTargetValue (pMic->load() > 0.5f ? 1.0f : 0.0f);
    sMicLevel.setTargetValue (pMicLevel->load() / 10.0f);
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;
    const bool tremOn = pTrem->load() > 0.5f;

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
    // the dry signal for CON off (bypass), delayed to line up with the amp; with MICRO on, CON off
    // gives the earpiece-as-a-mic and its mic amp on their own (base rate)
    const bool micOn = pMic->load() > 0.5f;
    for (int i = 0; i < numSamples; ++i)
    {
        double d = m[i] * sInGain.getCurrentValue();
        if (micOn) d = 0.9 * micDry.process (d, pMicLevel->load() / 10.0);
        else d = m[i];
        dryDelay.pushSample (0, (float) d); dryBuf[i] = dryDelay.popSample (0);
    }

    const int q = (isNonRealtime() || pHQ->load() > 0.5f || sr < 80000.0) ? 1 : 0;
    if (q != lastQ) { if (lastQ >= 0) { amp[q].reset(); trem[q].reset(); micro[q].prepare (q == 1 ? sr * 2.0 : sr); } lastQ = q; }

    float inPeak = 0.0f, drivePeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        auto next = [n] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); };
        decade::AmperAmp::Params c;
        c.volume = next (sVolume); c.gain = next (sGain); c.battery = next (sBatt);
        amp[q].setParams (c);
        const double rate = next (sRate), depth = next (sDepth), mic = next (sMic), micLevel = next (sMicLevel);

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
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i)
        {
            const double tg = trem[q].next (rate, depth, tremOn);
            double in = u[i] * kVoltsPerFS;
            if (mic > 0.001) in = (1.0 - mic) * in + mic * micro[q].process (in, micLevel);
            const double y = amp[q].process (in, tg);
            drivePeak = juce::jmax (drivePeak, (float) std::abs (y));
            u[i] = (float) (y * kAmpToFS);
        }
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }
        for (int i = 0; i < n; ++i) x[i] = (float) dcBlock.highPass (x[i]);
    }
    inLevel.store (inPeak);
    drive.store (drivePeak / (0.5f * (float) amp[q].supply()));
    supply.store ((float) amp[q].supply());
    lfo.store (tremOn ? (float) trem[q].lfo() : 0.5f);

    // ---- speaker / earpiece (or IR), crossfaded; CAB off = the amp's line output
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
        const bool noCab = cabType == cabIR;
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = noCab ? 0.0f : sCabGain.getNextValue();
            const double e = sEar.getNextValue();
            const double spk = e < 0.999 ? speaker.process (m[i]) : 0.0;
            const double ear = e > 0.001 ? earpiece.process (m[i]) : 0.0;
            m[i] = (float) (g * ((1.0 - e) * spk + e * ear) + (1.0f - g) * m[i]);
        }
    }

    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float pw = sPower.getNextValue();
        const double wet = pw * m[i] + (1.0f - pw) * dryBuf[i];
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

void AmperProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void AmperProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* AmperProcessor::createEditor() { return new AmperEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new AmperProcessor(); }
