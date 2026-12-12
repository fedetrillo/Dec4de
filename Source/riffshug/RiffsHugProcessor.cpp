#include "RiffsHugProcessor.h"
#include "RiffsHugEditor.h"

namespace
{
    constexpr double kVoltsPerFS = 0.5;   // 0 dBFS at the input = 0.5 V at the jack (a guitar peaking at -10 dBFS = 0.16 V)
    constexpr double kOutToFS = 0.75;     // VOL 10 / SUSTAIN 5: the jack peaks around 0.65 V = about -6 dBFS

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Classic Wall",  { {"vol",7},{"sustain",7},{"tone",5},{"toneon",1},{"gateon",0} } },
            { "Singing Lead",  { {"vol",5.5f},{"sustain",10},{"tone",6.5f},{"toneon",1},{"gateon",1},{"gatethr",-64} } },
            { "Doom Hug",      { {"vol",6.5f},{"sustain",8.5f},{"tone",2},{"toneon",1},{"gateon",1},{"gatethr",-60} } },
            { "Mids Back",     { {"vol",1.8f},{"sustain",6},{"tone",5},{"toneon",0},{"gateon",0} } },
            { "Light Fuzz",    { {"vol",8.5f},{"sustain",1.5f},{"tone",6},{"toneon",1},{"gateon",0} } },
            { "Tight Riffs",   { {"vol",5.5f},{"sustain",6.5f},{"tone",7},{"toneon",1},{"gateon",1},{"gatethr",-56} } },
            { "Bass Hug",      { {"vol",1.8f},{"sustain",5},{"tone",3.5f},{"toneon",0},{"gateon",0} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout RiffsHugProcessor::createLayout()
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
    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    onoff ("gateon", "Gate", false);
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -66.0f);
    knob ("vol", "Volume", 6.0f);
    knob ("sustain", "Sustain", 7.0f);
    knob ("tone", "Tone", 5.0f);
    onoff ("toneon", "Tone Switch", true);
    onoff ("on", "Footswitch", true);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    return { p.begin(), p.end() };
}

RiffsHugProcessor::RiffsHugProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pVol = P ("vol"); pSus = P ("sustain"); pTone = P ("tone"); pToneOn = P ("toneon"); pOn = P ("on");
}

int RiffsHugProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String RiffsHugProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void RiffsHugProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool RiffsHugProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void RiffsHugProcessor::updateCircuit (int q, int chunkLen)
{
    auto next = [chunkLen] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, chunkLen - 1)); return (double) s.getNextValue(); };
    decade::RiffsHug::Params c;
    c.vol = next (sVol); c.sustain = next (sSus); c.tone = next (sTone);
    c.toneOn = pToneOn->load() > 0.5f;
    fuzz[q].setParams (c);
}

void RiffsHugProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    os2.reset(); os2.initProcessing ((size_t) kChunk);
    os4.reset(); os4.initProcessing ((size_t) kChunk);
    lat2 = (int) std::round (os2.getLatencyInSamples());
    lat4 = (int) std::round (os4.getLatencyInSamples());

    for (auto* s : { &sVol, &sSus, &sTone }) s->reset (sampleRate, 0.05);
    sVol.setCurrentAndTargetValue (pVol->load() / 10.0f);
    sSus.setCurrentAndTargetValue (pSus->load() / 10.0f);
    sTone.setCurrentAndTargetValue (pTone->load() / 10.0f);
    for (auto* s : { &sInGain, &sOutGain, &sWet, &sMute }) s->reset (sampleRate, 0.02);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sWet.setCurrentAndTargetValue (pOn->load() > 0.5f ? 1.0f : 0.0f);
    sMute.setCurrentAndTargetValue (1.0f);

    for (int q = 0; q < 2; ++q) { fuzz[q].prepare (sampleRate * (q == 0 ? 2.0 : 4.0)); updateCircuit (q, 1); }
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    dryDelay.setDelay ((float) juce::jmax (lat2, lat4));
    padDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    padDelay.setDelay ((float) juce::jmax (0, lat4 - lat2));

    gate.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);
    dry.setSize (1, maxBlock);
    tunerDecim = juce::jmax (1, (int) std::round (sampleRate / 12000.0));   // the tuner works at ~12 kHz
    tunerPhase = 0; tunerAcc = 0.0f;

    setLatencySamples (juce::jmax (lat2, lat4));
}

void RiffsHugProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); dry.setSize (1, numSamples); }

    sVol.setTargetValue (pVol->load() / 10.0f);
    sSus.setTargetValue (pSus->load() / 10.0f);
    sTone.setTargetValue (pTone->load() / 10.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sWet.setTargetValue (pOn->load() > 0.5f ? 1.0f : 0.0f);
    sMute.setTargetValue (tunerMuting.load() ? 0.0f : 1.0f);
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;

    float* m = mono.getWritePointer (0);
    float* d = dry.getWritePointer (0);
    for (int i = 0; i < numSamples; ++i)
    {
        float s = 0.0f;
        for (int c = 0; c < numIn; ++c) s += buffer.getReadPointer (c)[i];
        m[i] = numIn > 0 ? s / (float) numIn : 0.0f;
        dryDelay.pushSample (0, m[i]);
        d[i] = dryDelay.popSample (0);
    }
    // tuner feed: plain decimation after a boxcar (it only needs the fundamental)
    {
        int w = tunerWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < numSamples; ++i)
        {
            tunerAcc += m[i];
            if (++tunerPhase >= tunerDecim)
            {
                tunerRing[w] = tunerAcc / (float) tunerDecim;
                w = (w + 1) & (kTunerLen - 1);
                tunerPhase = 0; tunerAcc = 0.0f;
            }
        }
        tunerWrite.store (w, std::memory_order_release);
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
                // aim the loudest peaks at -10 dBFS (0.16 V at the pedal's input)
                autoResultDb.store (juce::jlimit (-24.0f, 24.0f, -10.0f - juce::Decibels::gainToDecibels (pk)));
                autoReady.store (true);
            }
        }
    }

    const int q = isNonRealtime() ? 1 : 0;
    auto& os = q == 1 ? os4 : os2;

    float inPeak = 0.0f, clipPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        updateCircuit (q, n);
        float* x = m + start;
        for (int i = 0; i < n; ++i)
        {
            double v = x[i] * sInGain.getNextValue();
            inPeak = juce::jmax (inPeak, (float) std::abs (v));
            if (gateOn) v = gate.process (v);
            x[i] = (float) v;
        }
        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        auto up = os.processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i)
        {
            u[i] = (float) (kOutToFS * fuzz[q].process (u[i] * kVoltsPerFS));
            clipPeak = juce::jmax (clipPeak, (float) std::abs (fuzz[q].ic2()));
        }
        os.processSamplesDown (block);
        if (q == 0) for (int i = 0; i < n; ++i) { padDelay.pushSample (0, x[i]); x[i] = padDelay.popSample (0); }
    }
    inLevel.store (inPeak);
    drive.store (clipPeak / 1.7f);   // the diode strings hold the 741 around 1.7 V

    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float wet = sWet.getNextValue();
        const float y = (float) dcBlock.highPass (m[i]);
        const float g = sOutGain.getNextValue();
        const float o = (wet * y * g + (1.0f - wet) * d[i]) * sMute.getNextValue();   // off = true bypass
        for (int c = 0; c < juce::jmin (2, numOut); ++c) buffer.getWritePointer (c)[i] = o;
        peak = juce::jmax (peak, std::abs (o));
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    outLevel.store (peak);
}

void RiffsHugProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void RiffsHugProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (state);
            currentProgram = (int) state.getProperty ("program", 0);
        }
}

juce::AudioProcessorEditor* RiffsHugProcessor::createEditor() { return new RiffsHugEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RiffsHugProcessor(); }
