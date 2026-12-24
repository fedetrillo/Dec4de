#include "B115Processor.h"
#include "B115Editor.h"
#include "../ui/IrLoader.h"

using namespace b115kit;

juce::AudioProcessorValueTreeState::ParameterLayout B115Processor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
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

    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    onoff ("gateon", "Gate", false);
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -70.0f);
    b115kit::addAmpParameters (p);
    onoff ("bypass", "Bypass", false);
    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabtype", 1 }, "Cab Type",
                                                         StringArray { "1x15", "4x10", "8x10", "IR" }, 0));
    // ---- compressor (first in the chain)
    b115kit::addCompParameters (p);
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

B115Processor::B115Processor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    for (int i = 0; i < kNumKnobs; ++i) pKnob[i] = P (kKnobIds[i]);
    pUltraLo = P ("ultralo"); pUltraHi = P ("ultrahi"); pBypass = P ("bypass");
    pCabOn = P ("cabon"); pCabType = P ("cabtype");
    pCompOn = P ("compon"); pCompThr = P ("compthr"); pCompRatio = P ("compratio"); pCompAtt = P ("compatt"); pCompRel = P ("comprel");
    pCompKnee = P ("compknee"); pCompMakeup = P ("compmakeup"); pCompMix = P ("compmix"); pCompHpf = P ("comphpf");
    pCompDetect = P ("compdetect"); pCompAutoRel = P ("compautorel"); pCompAutoMk = P ("compautomk");
    pLimit = P ("limiton"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
    adv.bind (apvts);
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

void B115Processor::updateComp()
{
    decade::Compressor::Params c;
    c.thresholdDb = pCompThr->load(); c.ratio = pCompRatio->load(); c.kneeDb = pCompKnee->load();
    c.attackMs = pCompAtt->load(); c.releaseMs = pCompRel->load(); c.scHpfHz = pCompHpf->load();
    c.makeupDb = pCompMakeup->load(); c.mix = pCompMix->load();
    c.rms = pCompDetect->load() > 0.5f; c.autoRelease = pCompAutoRel->load() > 0.5f; c.autoMakeup = pCompAutoMk->load() > 0.5f;
    comp.setParams (c);
}

void B115Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    for (int i = 0; i < kNumKnobs; ++i) { sKnob[i].reset (sampleRate, 0.05); sKnob[i].setCurrentAndTargetValue (pKnob[i]->load() / 10.0f); }
    for (auto* s : { &sInGain, &sOutGain, &sCabGain, &sBypass }) s->reset (sampleRate, 0.03);
    sBypass.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);

    for (int q = 0; q < 2; ++q) { pre[q].prepare (q == 1 ? osRate : sampleRate); updatePreamp (q, 1); }
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    dryDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));

    gate.prepare (sampleRate);
    cab.prepare (sampleRate);
    comp.prepare (sampleRate);
    updateComp();
    adv.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);
    irBuf.allocate ((size_t) maxBlock, true);
    inTap.allocate ((size_t) maxBlock, true);

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 1 };
    convolution.prepare (spec);
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + convolution.getLatency() + adv.latency());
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
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true); }

    for (int i = 0; i < kNumKnobs; ++i) sKnob[i].setTargetValue (pKnob[i]->load() / 10.0f);
    sBypass.setTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    updateComp();
    const bool compOn = pCompOn->load() > 0.5f;
    float grMax = 0.0f;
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
            inTap[start + i] = (float) v;
            if (gateOn) v = gate.process (v);
            if (compOn) { v = comp.process (v); grMax = juce::jmax (grMax, (float) comp.gainReductionDb()); }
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
    compGR.store (grMax);
    if (! compOn) comp.reset();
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

    // ---- output filter + output + ADVANCED (EQ, limiter / clipper) ----
    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const double g = sOutGain.getNextValue();
        float l = (float) (g * adv.cut (m[i], 0));
        float r = (float) (g * adv.cut (m[i], 1));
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
