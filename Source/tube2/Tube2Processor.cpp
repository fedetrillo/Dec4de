#include "Tube2Processor.h"
#include "Tube2Editor.h"
#include "../ui/IrLoader.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;   // 0 dBFS in = 1 V at the jack
    constexpr double kOutToFS = 0.18;     // CRUNCH flat out at MASTER 5 (about 1.4 V peak) = about -12 dBFS

    const char* kKnobIds[] = { "vol1", "gain2", "vol2", "gain3", "voice3", "vol3", "bass", "mid", "treble", "master" };

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Clean Studio",   { {"channel",0},{"vol1",5},{"bass",5},{"mid",5.5f},{"treble",6},{"master",5},{"cabon",1},{"cabmodel",0},{"roomon",1},{"roommix",0.15f},{"roomsize",0.3f},{"gateon",0} } },
            { "Clean Sparkle",  { {"channel",0},{"vol1",7},{"bass",6},{"mid",3},{"treble",7.5f},{"master",4},{"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.2f},{"roomsize",0.35f},{"gateon",0} } },
            { "Crunch Rhythm",  { {"channel",1},{"gain2",5},{"vol2",6},{"bass",5.5f},{"mid",6},{"treble",6},{"master",5},{"cabon",1},{"cabmodel",0},{"roomon",1},{"roommix",0.12f},{"roomsize",0.3f},{"gateon",0} } },
            { "Crunch Hot",     { {"channel",1},{"gain2",9},{"vol2",6},{"bass",5},{"mid",7},{"treble",5.5f},{"master",5},{"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.15f},{"roomsize",0.3f},{"gateon",1},{"gatethr",-64} } },
            { "Lead Singing",   { {"channel",2},{"gain3",7},{"voice3",4},{"vol3",6},{"bass",5},{"mid",7},{"treble",5.5f},{"master",5},{"cabon",1},{"cabmodel",0},{"roomon",1},{"roommix",0.22f},{"roomsize",0.45f},{"gateon",1},{"gatethr",-62} } },
            { "Lead Scooped",   { {"channel",2},{"gain3",9},{"voice3",8},{"vol3",6},{"bass",7},{"mid",2.5f},{"treble",6.5f},{"master",5},{"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.15f},{"roomsize",0.35f},{"gateon",1},{"gatethr",-58} } },
            { "Into Power Amp", { {"channel",1},{"gain2",6},{"vol2",6},{"bass",5},{"mid",5},{"treble",5},{"master",5},{"cabon",0},{"roomon",0},{"gateon",0} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout Tube2Processor::createLayout()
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "channel", 1 }, "Channel", StringArray { "Clean", "Crunch", "Lead" }, 1));
    knob ("vol1", "Clean Volume", 5.0f);
    knob ("gain2", "Crunch Gain", 5.0f);
    knob ("vol2", "Crunch Volume", 6.0f);
    knob ("gain3", "Lead Gain", 6.0f);
    knob ("voice3", "Lead Voicing", 5.0f);
    knob ("vol3", "Lead Volume", 6.0f);
    knob ("bass", "Bass", 5.0f);
    knob ("mid", "Mid", 5.0f);
    knob ("treble", "Treble", 5.0f);
    knob ("master", "Master", 5.0f);
    onoff ("cabon", "Speaker Sim", true);
    // "cabmodel" replaces the old "cabtype" (Sim/8/10/12/IR); old sessions are mapped in setStateInformation
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabmodel", 1 }, "Cab",
        StringArray { "Sim", "2\" Mini", "5\" Pig", "6\"", "8\"", "10\"", "12\"", "IR" }, 0));
    knob ("lid", "Lid", 10.0f);
    onoff ("roomon", "Room", true);
    unit ("roommix", "Room Mix", 0.15f);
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
    decade::Advanced::addParameters (p);   // ADVANCED: cut slopes, six-band EQ, limiter / clipper
    return { p.begin(), p.end() };
}

Tube2Processor::Tube2Processor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr"); pChannel = P ("channel");
    for (int k = 0; k < kNumKnobs; ++k) pKnob[k] = P (kKnobIds[k]);
    pCabOn = P ("cabon"); pCabType = P ("cabmodel"); pLid = P ("lid"); pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
    adv.bind (apvts);
}

int Tube2Processor::getNumPrograms() { return (int) presets().size(); }
const juce::String Tube2Processor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void Tube2Processor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool Tube2Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void Tube2Processor::updatePreamps (int q, int chunkLen)
{
    float v[kNumKnobs];
    for (int k = 0; k < kNumKnobs; ++k) { sKnob[k].skip (juce::jmax (0, chunkLen - 1)); v[k] = sKnob[k].getNextValue(); }
    decade::Tube2Preamp::Params c;
    c.bass = v[kBass]; c.mid = v[kMid]; c.treble = v[kTreble]; c.master = v[kMaster];
    auto forChannel = [&] (int ch)
    {
        auto p = c;
        if (ch == 0) p.volume = v[kVol1];
        if (ch == 1) { p.gain = v[kGain2]; p.volume = v[kVol2]; }
        if (ch == 2) { p.gain = v[kGain3]; p.volume = v[kVol3]; p.voicing = v[kVoice3]; }
        return p;
    };
    pre[q][activeCh].setParams (forChannel (activeCh));
    if (fadeFrom >= 0) pre[q][fadeFrom].setParams (forChannel (fadeFrom));
}

void Tube2Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    for (int k = 0; k < kNumKnobs; ++k)
    {
        sKnob[k].reset (sampleRate, 0.05);
        sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    for (auto* s : { &sInGain, &sOutGain, &sCabGain, &sRoomMix, &sRoomGain }) s->reset (sampleRate, 0.03);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);

    activeCh = juce::jlimit (0, 2, (int) pChannel->load());
    fadeFrom = -1; fadePos = 1.0f;
    fadeStep = (float) (1.0 / (0.025 * sampleRate));
    for (int q = 0; q < 2; ++q)
        for (int ch = 0; ch < 3; ++ch)
            pre[q][ch].prepare (q == 1 ? osRate : sampleRate);
    for (int q = 0; q < 2; ++q)
    {
        const int saved = activeCh;
        for (int ch = 0; ch < 3; ++ch) { activeCh = ch; updatePreamps (q, 1); }
        activeCh = saved;
    }
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));

    gate.prepare (sampleRate);
    sim.prepare (sampleRate);
    cab.prepare (sampleRate);
    mini.prepare (sampleRate);
    pig.prepare (sampleRate);
    lidFilter.prepare (sampleRate);
    lidFilter.setLid (pLid->load() / 10.0);
    room.prepare (sampleRate);
    roomTail = 0;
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

void Tube2Processor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void Tube2Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true); }

    for (int k = 0; k < kNumKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;
    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    if (cabType >= cab6 && cabType <= cab12) cab.setSize (decade::CabVoicing::in6 + (cabType - cab6));
    lidFilter.setLid (pLid->load() / 10.0);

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
                // a guitar pickup peaks around 0.3 V: aim the input there
                autoResultDb.store (juce::jlimit (-24.0f, 24.0f, -10.0f - juce::Decibels::gainToDecibels (pk)));
                autoReady.store (true);
            }
        }
    }

    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;

    // channel change: the old channel fades out while the new one fades in (the 4053s switch in silence)
    const int wantCh = juce::jlimit (0, 2, (int) pChannel->load());
    if (wantCh != activeCh)
    {
        fadeFrom = activeCh; activeCh = wantCh; fadePos = 0.0f;
        pre[q][activeCh].reset();
    }

    float inPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        updatePreamps (q, n);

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
        const float step = fadeStep * (float) n / (float) un;
        auto& a = pre[q][activeCh];
        for (int i = 0; i < un; ++i)
        {
            const double vin = u[i] * kVoltsPerFS;
            double y = a.process (vin);
            if (fadeFrom >= 0)
            {
                const double g = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * fadePos);
                y = g * y + (1.0 - g) * pre[q][fadeFrom].process (vin);
                fadePos += step;
                if (fadePos >= 1.0f) { fadePos = 1.0f; fadeFrom = -1; }
            }
            u[i] = (float) (kOutToFS * y);
        }
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }
        for (int i = 0; i < n; ++i) x[i] = (float) dcBlock.highPass (x[i]);
    }
    inLevel.store (inPeak);

    // ---- MIXER out: speaker emulation / cab voicing / IR (crossfaded with the dry POWER AMP out); LID in front of all of them ----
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
        // level match to SIM (RMS over the three channels on the test riff), so switching speakers keeps the volume
        static constexpr double kCabTrim[cabIR] { 1.000, 1.438, 0.821, 0.931, 1.013, 0.930, 0.987 };
        const double trim = kCabTrim[juce::jlimit (0, (int) cabIR - 1, cabType)];
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = noCab ? 0.0f : sCabGain.getNextValue();
            const double c = cabType == cabSim ? sim.process (m[i])
                           : cabType == cabMini ? mini.process (m[i])
                           : cabType == cabPig ? pig.process (m[i]) : cab.process (m[i]);
            m[i] = (float) (g * lidFilter.process (trim * c) + (1.0f - g) * m[i]);
        }
    }

    // ---- room + output filter + output + ADVANCED (EQ, limiter / clipper) ----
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
    outLevel.store (peak);
    adv.endBlock();
    limitGR.store (adv.gainReduction());
    tunerFeed.applyMute (buffer);
}

void Tube2Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void Tube2Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            // sessions from before the new CAB stored "cabtype" (Sim, 8", 10", 12", IR): same speaker in the new list
            const auto oldCab = state.getChildWithProperty ("id", "cabtype");
            static const int oldToNew[] { cabSim, cab8, cab10, cab12, cabIR };
            const int migratedCab = oldCab.isValid() && ! state.getChildWithProperty ("id", "cabmodel").isValid()
                                  ? oldToNew[juce::jlimit (0, 4, juce::roundToInt ((float) oldCab.getProperty ("value")))] : -1;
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
            if (migratedCab >= 0)
                if (auto* prm = apvts.getParameter ("cabmodel"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) migratedCab));
            currentProgram = (int) state.getProperty ("program", 0);
            const juce::String path = state.getProperty ("irPath", "").toString();
            if (path.isNotEmpty()) loadImpulseResponse (juce::File (path));
        }
}

juce::AudioProcessorEditor* Tube2Processor::createEditor() { return new Tube2Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Tube2Processor(); }
