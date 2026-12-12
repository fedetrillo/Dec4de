#include "Ps41Processor.h"
#include "Ps41Editor.h"

namespace
{
    constexpr double kVoltsPerFS = 0.25;  // 0 dBFS in = 0.25 V at the jack (matched to the PSA-1 plugin)
    constexpr double kOutToFS = 0.23;     // same 1 kHz gain as the PSA-1 plugin at default settings (checked against the plugin in Pro Tools)

    // knob order: PRE-AMP BUZZ PUNCH CRUNCH DRIVE LOW HIGH LEVEL (0..10)
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Clean Studio",    { {"preamp",2},{"buzz",5},{"punch",5.5f},{"crunch",3},{"drive",0},{"low",5.5f},{"high",6},{"level",9.5f},{"mix",0},{"gateon",0} } },
            { "Funk Clean",      { {"preamp",3},{"buzz",3.5f},{"punch",6},{"crunch",5},{"drive",1},{"low",4.5f},{"high",7},{"level",8.5f},{"mix",0},{"gateon",0} } },
            { "Bluesy Edge",     { {"preamp",5},{"buzz",5},{"punch",6},{"crunch",4},{"drive",3},{"low",5},{"high",5},{"level",6},{"mix",0},{"gateon",0} } },
            { "British Crunch",  { {"preamp",6},{"buzz",4},{"punch",7},{"crunch",6},{"drive",4.5f},{"low",5},{"high",5.5f},{"level",4.5f},{"mix",0},{"gateon",0} } },
            { "Singing Lead",    { {"preamp",7},{"buzz",5.5f},{"punch",6.5f},{"crunch",5},{"drive",7},{"low",5.5f},{"high",5},{"level",3.8f},{"mix",0},{"gateon",1},{"gatethr",-62} } },
            { "Modern Hi-Gain",  { {"preamp",8},{"buzz",6.5f},{"punch",3},{"crunch",7},{"drive",9},{"low",6.5f},{"high",6},{"level",3.5f},{"mix",0},{"gateon",1},{"gatethr",-56} } },
            { "Bass DI",         { {"preamp",3},{"buzz",6},{"punch",5},{"crunch",3},{"drive",2},{"low",6},{"high",5},{"level",8},{"mix",0},{"gateon",0} } },
            { "Bass Grind",      { {"preamp",6},{"buzz",6},{"punch",6},{"crunch",5},{"drive",6},{"low",5},{"high",5.5f},{"level",2.5f},{"mix",0},{"gateon",0} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout Ps41Processor::createLayout()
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
    const char* knobNames[kNumKnobs] { "Pre-Amp", "Buzz", "Punch", "Crunch", "Drive", "Low", "High", "Level" };
    for (int i = 0; i < kNumKnobs; ++i) knob (kKnobIds[i], knobNames[i], 5.0f);
    onoff ("mix", "Mix 50/50", false);
    onoff ("bypass", "Bypass", false);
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

Ps41Processor::Ps41Processor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pMix = P ("mix"); pBypass = P ("bypass");
    for (int i = 0; i < kNumKnobs; ++i) pKnob[i] = P (kKnobIds[i]);
    pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
    adv.bind (apvts);
}

int Ps41Processor::getNumPrograms() { return (int) presets().size(); }
const juce::String Ps41Processor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void Ps41Processor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool Ps41Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void Ps41Processor::updatePreamp (int q, int chunkLen)
{
    auto next = [chunkLen] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, chunkLen - 1)); return (double) s.getNextValue(); };
    decade::Ps41Preamp::Params c;
    double k[kNumKnobs];
    for (int i = 0; i < kNumKnobs; ++i) k[i] = next (sKnob[i]);
    c.preamp = k[0]; c.buzz = k[1]; c.punch = k[2]; c.crunch = k[3]; c.drive = k[4]; c.low = k[5]; c.high = k[6]; c.level = k[7];
    c.mix = false;   // always 100 % processed (Fede): the old MIX 50/50 parameter stays only so old sessions load
    pre[q].setParams (c);
}

void Ps41Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    for (int i = 0; i < kNumKnobs; ++i) { sKnob[i].reset (sampleRate, 0.05); sKnob[i].setCurrentAndTargetValue (pKnob[i]->load() / 10.0f); }
    for (auto* s : { &sInGain, &sOutGain, &sRoomMix, &sRoomGain, &sBypass, &sMixDry }) s->reset (sampleRate, 0.03);
    sBypass.setCurrentAndTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
    sMixDry.setCurrentAndTargetValue (0.0f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);

    for (int q = 0; q < 2; ++q) { pre[q].prepare (q == 1 ? osRate : sampleRate); updatePreamp (q, 1); }
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    dryDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));

    gate.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = 0;
    adv.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);
    inTap.allocate ((size_t) maxBlock, true);

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + adv.latency());
}

void Ps41Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); inTap.allocate ((size_t) numSamples, true); }

    for (int i = 0; i < kNumKnobs; ++i) sKnob[i].setTargetValue (pKnob[i]->load() / 10.0f);
    sBypass.setTargetValue (pBypass->load() > 0.5f ? 1.0f : 0.0f);
    sMixDry.setTargetValue (0.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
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
                // a guitar pickup peaks around 0.3 V: aim the input there
                autoResultDb.store (juce::jlimit (-24.0f, 24.0f, -10.0f - juce::Decibels::gainToDecibels (pk)));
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
            // the dry feed, delayed like the circuit: summed in (MIX 50/50, same volts-to-FS as the wet)
            // or alone at unity (BYPASS)
            dryDelay.pushSample (0, dryChunk[i]);
            const float d = dryDelay.popSample (0);
            const float wet = (float) dcBlock.highPass (x[i]) + (float) (sMixDry.getNextValue() * kOutToFS * kVoltsPerFS) * d;
            const float b = sBypass.getNextValue();
            x[i] = wet * (1.0f - b) + d * b;
        }
    }
    inLevel.store (inPeak);
    drive.store (clipPeak / 3.7f);   // U4b swing with the TLC2272 stages on their rails

    // ---- room + output filter + output + limiter ----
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

void Ps41Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void Ps41Processor::setStateInformation (const void* data, int sizeInBytes)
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
        }
}

juce::AudioProcessorEditor* Ps41Processor::createEditor() { return new Ps41Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Ps41Processor(); }
