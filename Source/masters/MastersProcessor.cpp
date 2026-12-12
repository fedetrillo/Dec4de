#include "MastersProcessor.h"
#include "MastersEditor.h"
#include "../ui/IrLoader.h"
#include <cstring>

namespace
{
    constexpr double kVoltsPerFS = 1.0;   // 0 dBFS in = 1 V at the jack
    constexpr double kOutToFS = 0.25;
    // level match per model [crunch, cream, metal, bass] with the unit's own output (ORIG) and with the
    // plain valve output (cab off / speakers / IR)
    constexpr float kOrigDb[4]   { 6.0f, -3.0f, -5.0f, -0.5f };
    constexpr float kDirectDb[4] { 1.7f, -8.0f, -5.0f, -0.5f };
    constexpr float kBassPreDb = 16.0f;   // PRE output level against POST

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Crunch Blues",          { {"model",0},{"gain",4},{"bass",5},{"mid",6},{"treble",6},{"master",7},{"bright",0},{"gateon",0},{"roomon",1},{"roommix",0.2f} } },
            { "Crunch Cranked",        { {"model",0},{"gain",7.5f},{"bass",5},{"mid",7},{"treble",6.5f},{"master",7.5f},{"bright",1},{"gateon",0},{"roomon",1},{"roommix",0.18f} } },
            { "Crunch Clean Push",     { {"model",0},{"gain",2},{"bass",5},{"mid",5},{"treble",6},{"master",10},{"bright",1},{"gateon",0},{"roomon",1},{"roommix",0.22f} } },
            { "Cream Machine",         { {"model",1},{"gain",5},{"master",6},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.18f} } },
            { "Cream Full",            { {"model",1},{"gain",8},{"master",7},{"gateon",1},{"gatethr",-60},{"roomon",1},{"roommix",0.15f} } },
            { "Metal Rhythm",          { {"model",2},{"gain",7},{"mid",4},{"bass",6},{"treble",6},{"master",8},{"gateon",1},{"gatethr",-60},{"roomon",1},{"roommix",0.15f} } },
            { "Metal Lead",            { {"model",2},{"gain",9},{"mid",7},{"bass",5},{"treble",6},{"master",9},{"gateon",1},{"gatethr",-62},{"roomon",1},{"roommix",0.22f} } },
            { "Bass Warm",             { {"model",3},{"gain",4},{"treble",5},{"master",6},{"post",1},{"cabon",1},{"bcabtype",0},{"roomon",0} } },
            { "Bass Growl",            { {"model",3},{"gain",8},{"treble",6},{"master",6},{"midboost",1},{"post",1},{"cabon",1},{"bcabtype",2},{"roomon",0} } },
            { "Bass Pick Bright",      { {"model",3},{"gain",6},{"treble",6},{"master",6},{"treboost",1},{"post",1},{"cabon",1},{"bcabtype",1},{"roomon",0} } },
        };
        return p;
    }
}

const juce::StringArray& MastersProcessor::modelNames()
{
    static const juce::StringArray n { "Crunch Master", "Cream Machine", "Metal Master", "Bass Master" };
    return n;
}

juce::AudioProcessorValueTreeState::ParameterLayout MastersProcessor::createLayout()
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "model", 1 }, "Model", modelNames(), 0));
    knob ("gain", "Gain", 5.0f);
    knob ("bass", "Bass", 5.0f);
    knob ("mid", "Middle", 5.0f);
    knob ("treble", "Treble / Tone", 5.0f);
    knob ("master", "Master", 6.0f);
    onoff ("bright", "Bright", false);
    onoff ("treboost", "Treble Boost", false);
    onoff ("midboost", "Mid Boost", false);
    onoff ("bassboost", "Bass Boost", false);
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "post", 1 }, "Pre / Post Power Amp", true,
        AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int) { return v ? String ("POST") : String ("PRE"); })));
    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabtype", 1 }, "Cab Type",
                                                         StringArray { "Original", "2\" Mini", "5\" Pig Box", "6\"", "8\"", "10\"", "12\"", "IR" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "bcabtype", 1 }, "Bass Cab Type",
                                                         StringArray { "1x15", "2x10", "4x10", "8x10", "IR" }, 0));
    knob ("lid", "Lid", 10.0f);
    onoff ("roomon", "Room", true);
    unit ("roommix", "Room Mix", 0.2f);
    unit ("roomsize", "Room Size", 0.35f);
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
    decade::Advanced::addParameters (p);   // ADVANCED: cut slopes, six-band EQ, limiter / clipper
    return { p.begin(), p.end() };
}

MastersProcessor::MastersProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pModel = P ("model"); pGain = P ("gain"); pBass = P ("bass"); pMid = P ("mid"); pTreble = P ("treble"); pMaster = P ("master"); pBright = P ("bright");
    pTrebBoost = P ("treboost"); pMidBoost = P ("midboost"); pBassBoost = P ("bassboost"); pPost = P ("post");
    pCabOn = P ("cabon"); pCabType = P ("cabtype"); pBassCabType = P ("bcabtype"); pLid = P ("lid"); pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
    adv.bind (apvts);
}

int MastersProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String MastersProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void MastersProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool MastersProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void MastersProcessor::updatePreamp (int q)
{
    decade::MastersPreamp::Params c;
    c.model = juce::jlimit (0, (int) decade::MastersPreamp::kNumModels - 1, (int) pModel->load());
    c.gain = pGain->load() / 10.0f;
    c.bass = pBass->load() / 10.0f;
    c.mid = pMid->load() / 10.0f;
    c.treble = pTreble->load() / 10.0f;
    c.master = c.model == decade::MastersPreamp::bass ? 1.0 : pMaster->load() / 10.0f;
    c.bright = pBright->load() > 0.5f;
    c.trebleBoost = pTrebBoost->load() > 0.5f;
    c.midBoost = pMidBoost->load() > 0.5f;
    c.bassBoost = pBassBoost->load() > 0.5f;
    c.post = pPost->load() > 0.5f;
    pre[q].setParams (c);
}

void MastersProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    for (auto* s : { &sInGain, &sOutGain, &sRoomMix, &sRoomGain, &sLevel }) s->reset (sampleRate, 0.03);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sLevel.setCurrentAndTargetValue (1.0f);

    for (int q = 0; q < 2; ++q)
    {
        pre[q].prepare (q == 1 ? osRate : sampleRate);
        updatePreamp (q);
    }
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));

    gate.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = 0;
    pigBox.prepare (sampleRate);
    lidFilter.prepare (sampleRate);
    lidFilter.setLid (pLid->load() / 10.0);
    mini.prepare (sampleRate);
    cab.prepare (sampleRate);
    bassCab.prepare (sampleRate);
    irBuf.allocate ((size_t) maxBlock, true);
    inTap.allocate ((size_t) maxBlock, true);
    convolution.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);
    adv.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + convolution.getLatency() + adv.latency());
}

void MastersProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void MastersProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true); }

    const int mdl = juce::jlimit (0, 3, (int) pModel->load());
    const bool bassM = mdl == decade::MastersPreamp::bass;
    // CAB off = the plain output (no speaker emulation at all). Guitar models: ORIG = the unit's own
    // speaker simulator, or a speaker / IR. The Bass Master has no simulator of its own: bass cabinets.
    const bool cabOn = pCabOn->load() > 0.5f;
    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    const int bassCabType = juce::jlimit (0, (int) bcabIR, (int) pBassCabType->load());
    const bool useSim = cabOn && cabType == cabOriginal && ! bassM;
    const bool useIR = cabOn && irLoaded && (bassM ? bassCabType == bcabIR : cabType == cabIR);

    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    {
        float lvlDb = useSim ? kOrigDb[mdl] : kDirectDb[mdl];
        if (bassM && pPost->load() < 0.5f) lvlDb += kBassPreDb;
        // Bass Master MASTER: VR1 10k lin on the line output (level only)
        const float bassVol = bassM ? juce::jlimit (0.0f, 1.0f, pMaster->load() / 10.0f) * 1.6667f : 1.0f;
        sLevel.setTargetValue ((float) kOutToFS * juce::Decibels::decibelsToGain (lvlDb) * bassVol);
    }
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;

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

    // Below 80 kHz the circuit always runs oversampled: at 1x the valve tables alias (harsh, grainy top end)
    const int q = (isNonRealtime() || pHQ->load() > 0.5f || sr < 80000.0) ? 1 : 0;
    updatePreamp (q);

    float inPeak = 0.0f, drv = 0.0f;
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
        juce::dsp::AudioBlock<float> up = q == 1 ? oversampler.processSamplesUp (block) : block;
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i)
        {
            double w = pre[q].process (u[i] * kVoltsPerFS);
            drv = juce::jmax (drv, (float) std::abs (w));
            if (useSim) w = pre[q].cabinet (w);
            u[i] = (float) w;
        }
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }
        for (int i = 0; i < n; ++i) x[i] = (float) (sLevel.getNextValue() * dcBlock.highPass (x[i]));
    }
    inLevel.store (inPeak);
    drive.store (drv);

    // ---- cabinet
    lidFilter.setLid (pLid->load() / 10.0);
    if (cabType >= cab6 && cabType <= cab12) cab.setSize (cabType - cab6);
    if (useIR)
    {
        std::memcpy (irBuf.get(), m, sizeof (float) * (size_t) numSamples);
        float* tmp[] = { irBuf.get() };
        juce::dsp::AudioBlock<float> block (tmp, 1, (size_t) numSamples);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
        for (int i = 0; i < numSamples; ++i) m[i] = bassM ? irBuf[i] : (float) lidFilter.process (irBuf[i]);
    }
    else if (! cabOn) {}
    else if (bassM)
    {
        if (bassCabType != bcabIR)
        {
            bassCab.setSize (bassCabType);
            for (int i = 0; i < numSamples; ++i) m[i] = (float) bassCab.process (m[i]);
        }
    }
    else if (cabType >= cabMini && cabType <= cab12)
        for (int i = 0; i < numSamples; ++i)
            m[i] = (float) lidFilter.process (cabType == cabPig ? pigBox.process (m[i]) : cabType == cabMini ? mini.process (m[i]) : cab.process (m[i]));

    // ---- room
    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        double wl = 0.0, wr = 0.0;
        const double mix = sRoomMix.getNextValue() * sRoomGain.getNextValue();
        if (mix > 0.0 || roomTail > 0) { room.process (m[i], wl, wr); if (mix <= 0.0) --roomTail; else roomTail = (int) (2.0 * sr); }
        const double g = sOutGain.getNextValue();
        const double dry = m[i] * (1.0 - 0.35 * mix);
        float l = (float) (g * adv.cut (dry + 1.1 * mix * wl, 0));
        float r = (float) (g * adv.cut (dry + 1.1 * mix * wr, 1));
        adv.finish (l, r, limitOn, inTap[i]);   // EQ -> limiter / clipper, analyser taps
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = l; buffer.getWritePointer (1)[i] = r; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = 0.5f * (l + r);
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    outLevel.store (peak);
    adv.endBlock();
    limitGR.store (adv.gainReduction());
    tunerFeed.applyMute (buffer);
}

void MastersProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void MastersProcessor::setStateInformation (const void* data, int sizeInBytes)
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
            const juce::String ir = state.getProperty ("irPath", "").toString();
            if (ir.isNotEmpty()) { irLoaded = false; loadImpulseResponse (juce::File (ir)); }
        }
}

juce::AudioProcessorEditor* MastersProcessor::createEditor() { return new MastersEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MastersProcessor(); }
