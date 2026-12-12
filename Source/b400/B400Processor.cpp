#include "B400Processor.h"
#include "B400Editor.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
    constexpr double kPowerToFS = 0.5;      // full power-amp output = -6 dBFS
    constexpr double kDrive = 1.6 / 3.0;   // channels -> power amp: the 10k mixing network, plus 4 dB more gain than the original (Fede)
    constexpr double kSagMakeup = 1.6;   // after the valve-style sag: about +2 dB louder at the default settings
    constexpr const char* kBandIds[6] = { "eq100", "eq300", "eq600", "eq1k2", "eq2k5", "eq5k" };

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Normal Clean",   { {"channel",1},{"vol2",2.5f},{"middle",6},{"bass",5.5f},{"treble",4.5f},{"cabon",1},{"cabtype",0},{"gateon",0} } },
            { "Harmonics Grit",    { {"channel",0},{"vol1",4},{"harm",8},{"level",7},{"harmon",1},{"slope",6},
                                     {"eq100",6},{"eq300",5},{"eq600",6},{"eq1k2",5},{"eq2k5",3.5f},{"eq5k",2},{"cabon",1},{"cabtype",2},{"gateon",1},{"gatethr",-62} } },
            { "Six-Band Scoop",    { {"channel",0},{"vol1",2.5f},{"harm",0},{"level",5},{"harmon",0},{"slope",8},
                                     {"eq100",8},{"eq300",4},{"eq600",2},{"eq1k2",3},{"eq2k5",4},{"eq5k",3},{"cabon",1},{"cabtype",2},{"gateon",0} } },
            { "Dub Room",          { {"channel",1},{"vol2",3},{"middle",3},{"bass",8},{"treble",2},{"cabon",1},{"cabtype",0},{"gateon",0} } },
            { "Both Channels",     { {"channel",2},{"vol1",2},{"harm",6},{"level",6},{"harmon",1},{"slope",3},
                                     {"eq100",3},{"eq300",4},{"eq600",6},{"eq1k2",6},{"eq2k5",5},{"eq5k",3},
                                     {"vol2",2.5f},{"middle",5},{"bass",7},{"treble",4},{"cabon",1},{"cabtype",3},{"gateon",1},{"gatethr",-64} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout B400Processor::createLayout()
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "injack", 1 }, "Input Jack", StringArray { "High", "Low" }, 0));
    onoff ("gateon", "Gate", false);
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -66.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "channel", 1 }, "Channel", StringArray { "Distortion", "Normal", "Both" }, 1));

    knob ("vol1", "Distortion Volume", 2.5f);
    knob ("harm", "Harmonics", 0.0f);
    knob ("level", "Levels", 5.0f);
    onoff ("harmon", "Footswitch", true);
    knob ("slope", "Slope", 5.0f);
    const char* bandNames[6] = { "Lo Bass", "Hi Bass", "Lo Mid", "Hi Mid", "Lo Treble", "Hi Treble" };
    for (int k = 0; k < 6; ++k)   // 0..10 with 5 = flat, shown as -12..+12 dB like the panel
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { kBandIds[k], 1 }, bandNames[k], NormalisableRange<float> (0.0f, 10.0f, 0.01f), 5.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
            {
                const float d = 2.4f * (v - 5.0f);
                return (d > 0.05f ? "+" : "") + String (d, 1) + " dB";
            })));

    knob ("vol2", "Normal Volume", 2.5f);
    knob ("middle", "Middle", 5.0f);
    knob ("bass", "Bass", 5.0f);
    knob ("treble", "Treble", 5.0f);

    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabtype", 1 }, "Cab Type", StringArray { "1x15", "2x10", "4x10", "8x10" }, 0));
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
    onoff ("hq", "HQ", false);
    {   // final LOW CUT / HIGH CUT (12 dB/oct), OFF at the extremes
        juce::NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
        p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v <= 20.5f ? juce::String ("OFF") : juce::String (juce::roundToInt (v)) + " Hz"; })));
        juce::NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
        p.push_back (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v >= 19500.0f ? juce::String ("OFF") : juce::String (v / 1000.0f, 1) + " kHz"; })));
    }
    decade::Advanced::addParameters (p);   // ADVANCED: cut slopes, six-band EQ, limiter / clipper

    return { p.begin(), p.end() };
}

B400Processor::B400Processor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pInJack = P ("injack"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pChannel = P ("channel"); pVol1 = P ("vol1"); pHarm = P ("harm"); pLevel = P ("level"); pHarmOn = P ("harmon"); pSlope = P ("slope");
    pVol2 = P ("vol2"); pMid = P ("middle"); pBass = P ("bass"); pTreble = P ("treble");
    pCabOn = P ("cabon"); pCabType = P ("cabtype"); pLimit = P ("limiton"); pHQ = P ("hq");
    adv.bind (apvts);
    for (int k = 0; k < 6; ++k) pBand[k] = P (kBandIds[k]);
}

int B400Processor::getNumPrograms() { return (int) presets().size(); }
const juce::String B400Processor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void B400Processor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool B400Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void B400Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    for (auto* s : { &sVol1, &sHarm, &sLevel, &sSlope, &sVol2, &sMid, &sBass, &sTreble }) s->reset (sampleRate, 0.05);
    for (auto& s : sBand) s.reset (sampleRate, 0.05);
    for (auto* s : { &sG1, &sG2, &sInGain, &sOutGain, &sCabGain }) s->reset (sampleRate, 0.03);
    sVol1.setCurrentAndTargetValue (pVol1->load() / 10.0f);
    sHarm.setCurrentAndTargetValue (pHarm->load() / 10.0f);
    sLevel.setCurrentAndTargetValue (pLevel->load() / 10.0f);
    sSlope.setCurrentAndTargetValue (pSlope->load() / 10.0f);
    sVol2.setCurrentAndTargetValue (pVol2->load() / 10.0f);
    sMid.setCurrentAndTargetValue (pMid->load() / 10.0f);
    sBass.setCurrentAndTargetValue (pBass->load() / 10.0f);
    sTreble.setCurrentAndTargetValue (pTreble->load() / 10.0f);
    for (int k = 0; k < 6; ++k) sBand[k].setCurrentAndTargetValue (pBand[k]->load() / 10.0f);
    const int chSel = (int) pChannel->load();
    sG1.setCurrentAndTargetValue (chSel != 1 ? 1.0f : 0.0f);
    sG2.setCurrentAndTargetValue (chSel != 0 ? 1.0f : 0.0f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);

    decade::Bass400Ch1::Params p1;
    p1.volume = sVol1.getCurrentValue(); p1.harmonics = sHarm.getCurrentValue(); p1.level = sLevel.getCurrentValue();
    p1.slope = sSlope.getCurrentValue(); p1.harmOn = pHarmOn->load() > 0.5f; p1.lowJack = pInJack->load() > 0.5f;
    for (int k = 0; k < 6; ++k) p1.band[(size_t) k] = sBand[k].getCurrentValue();
    for (int k = 0; k < 2; ++k) { ch1s[k].setParams (p1); ch1s[k].prepare (k == 1 ? osRate : sampleRate); }
    decade::Bass400Ch2::Params p2 { sVol2.getCurrentValue(), sMid.getCurrentValue(), sBass.getCurrentValue(), sTreble.getCurrentValue(), p1.lowJack };
    for (int k = 0; k < 2; ++k) { ch2s[k].setParams (p2); ch2s[k].prepare (k == 1 ? osRate : sampleRate); }
    for (int k = 0; k < 2; ++k) sags[k].prepare (k == 1 ? osRate : sampleRate);
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));   // ECO keeps the HQ latency

    gate.prepare (sampleRate);
    cab.prepare (sampleRate);
    adv.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);
    inTap.allocate ((size_t) maxBlock, true);

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + adv.latency());
}

void B400Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); inTap.allocate ((size_t) numSamples, true); }

    sVol1.setTargetValue (pVol1->load() / 10.0f);
    sHarm.setTargetValue (pHarm->load() / 10.0f);
    sLevel.setTargetValue (pLevel->load() / 10.0f);
    sSlope.setTargetValue (pSlope->load() / 10.0f);
    sVol2.setTargetValue (pVol2->load() / 10.0f);
    sMid.setTargetValue (pMid->load() / 10.0f);
    sBass.setTargetValue (pBass->load() / 10.0f);
    sTreble.setTargetValue (pTreble->load() / 10.0f);
    for (int k = 0; k < 6; ++k) sBand[k].setTargetValue (pBand[k]->load() / 10.0f);
    const int chSel = (int) pChannel->load();
    sG1.setTargetValue (chSel != 1 ? 1.0f : 0.0f);
    sG2.setTargetValue (chSel != 0 ? 1.0f : 0.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;
    const bool harmOn = pHarmOn->load() > 0.5f;
    const bool lowJack = pInJack->load() > 0.5f;
    cab.setSize (juce::jlimit (0, 3, (int) pCabType->load()));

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
                // the amp likes a hot signal: aim peaks at -6 dBFS (0.5 V at the jack)
                autoResultDb.store (juce::jlimit (-24.0f, 24.0f, -6.0f - juce::Decibels::gainToDecibels (pk)));
                autoReady.store (true);
            }
        }
    }

    // HQ (oversampled) when asked for, and always when the host renders offline
    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;
    auto& ch1 = ch1s[q];
    auto& ch2 = ch2s[q];
    auto& sag = sags[q];
    float inPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);

        for (auto* s : { &sVol1, &sHarm, &sLevel, &sSlope, &sVol2, &sMid, &sBass, &sTreble }) s->skip (n - 1);
        for (auto& s : sBand) s.skip (n - 1);
        decade::Bass400Ch1::Params p1;
        p1.volume = sVol1.getNextValue(); p1.harmonics = sHarm.getNextValue(); p1.level = sLevel.getNextValue();
        p1.slope = sSlope.getNextValue(); p1.harmOn = harmOn; p1.lowJack = lowJack;
        for (int k = 0; k < 6; ++k) p1.band[(size_t) k] = sBand[k].getNextValue();
        ch1.setParams (p1);
        ch2.setParams ({ sVol2.getNextValue(), sMid.getNextValue(), sBass.getNextValue(), sTreble.getNextValue(), lowJack });

        sG1.skip (n - 1); sG2.skip (n - 1);
        const double g1 = sG1.getNextValue(), g2 = sG2.getNextValue();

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
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            const double vin = u[i] * kVoltsPerFS;
            double y = 0.0;
            // only the channels in use are simulated; both outputs meet through 10k resistors
            if (g1 > 1.0e-4) y += g1 * ch1.process (vin);
            if (g2 > 1.0e-4) y += g2 * ch2.process (vin);
            u[i] = (float) (kPowerToFS * decade::bass400PowerAmp (kSagMakeup * sag.process (y * kDrive)));
        }
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }
        for (int i = 0; i < n; ++i) x[i] = (float) dcBlock.highPass (x[i]);
    }
    inLevel.store (inPeak);

    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = sCabGain.getNextValue();
        const float y = (float) adv.cut (g * (float) cab.process (m[i]) + (1.0f - g) * m[i], 0);
        float l = sOutGain.getNextValue() * y, r = l;
        adv.finish (l, r, limitOn, inTap[i]);   // EQ -> limiter / clipper, analyser taps
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = l; buffer.getWritePointer (1)[i] = r; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = l;
        peak = juce::jmax (peak, std::abs (l));
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    adv.endBlock();
    outLevel.store (peak);
    limitGR.store (adv.gainReduction());
    tunerFeed.applyMute (buffer);
}

void B400Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void B400Processor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* B400Processor::createEditor() { return new B400Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new B400Processor(); }
