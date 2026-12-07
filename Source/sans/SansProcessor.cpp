#include "SansProcessor.h"
#include "SansEditor.h"
#include "../ui/IrLoader.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;   // 0 dBFS in = 1 V at the jack
    constexpr double kOutToFS = 0.7;      // full clip (about 2 V at IC2d) at LEVEL 6 = about -9 dBFS; LEVEL 10 leaves the clean voicings room

    // DIP order: 1 mid boost 1, 2 mid boost 2, 3 low drive, 4 clean amp, 5 bright, 6 vintage tubes, 7 speaker edge, 8 close miking
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Studio Clean",   { {"inputsel",1},{"presence",4},{"drive",6},{"high",6},{"level",10},{"dip1",0},{"dip2",0},{"dip3",0},{"dip4",1},{"dip5",0},{"dip6",1},{"dip7",0},{"dip8",1},{"gateon",0} } },
            { "Glass Clean",    { {"inputsel",1},{"presence",6},{"drive",6.5f},{"high",7},{"level",10},{"dip1",0},{"dip2",0},{"dip3",0},{"dip4",1},{"dip5",1},{"dip6",0},{"dip7",1},{"dip8",0},{"gateon",0} } },
            { "Plexi Crunch",   { {"inputsel",1},{"presence",6},{"drive",5},{"high",5},{"level",7},{"dip1",1},{"dip2",0},{"dip3",0},{"dip4",0},{"dip5",1},{"dip6",0},{"dip7",0},{"dip8",0},{"gateon",0} } },
            { "Tweed Blues",    { {"inputsel",1},{"presence",4},{"drive",6},{"high",4},{"level",7},{"dip1",0},{"dip2",0},{"dip3",1},{"dip4",0},{"dip5",0},{"dip6",1},{"dip7",0},{"dip8",0},{"gateon",0} } },
            { "Singing Lead",   { {"inputsel",0},{"presence",5},{"drive",8},{"high",5},{"level",6},{"dip1",0},{"dip2",1},{"dip3",1},{"dip4",0},{"dip5",0},{"dip6",1},{"dip7",1},{"dip8",0},{"gateon",1},{"gatethr",-62} } },
            { "Scooped Hi-Gain",{ {"inputsel",0},{"presence",8},{"drive",10},{"high",7},{"level",6},{"dip1",0},{"dip2",0},{"dip3",1},{"dip4",0},{"dip5",1},{"dip6",0},{"dip7",1},{"dip8",0},{"gateon",1},{"gatethr",-58} } },
            { "Bass DI",        { {"inputsel",2},{"presence",3},{"drive",6},{"high",5},{"level",10},{"dip1",0},{"dip2",0},{"dip3",1},{"dip4",1},{"dip5",0},{"dip6",0},{"dip7",0},{"dip8",1},{"gateon",0} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout SansProcessor::createLayout()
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "inputsel", 1 }, "Input Voicing", StringArray { "Lead", "Normal", "Bass" }, 1));
    knob ("presence", "Presence Drive", 5.0f);
    knob ("drive", "Amp Drive", 5.0f);
    knob ("high", "High", 5.0f);
    knob ("level", "Level", 6.0f);
    const char* dipNames[8] { "Mid Boost 1", "Mid Boost 2", "Low Drive", "Clean Amp", "Bright", "Vintage Tubes", "Speaker Edge", "Close Miking" };
    for (int i = 0; i < 8; ++i) onoff (kDipIds[i], dipNames[i], false);
    onoff ("iron", "IR", false);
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
    return { p.begin(), p.end() };
}

SansProcessor::SansProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr"); pSel = P ("inputsel");
    pPres = P ("presence"); pDrive = P ("drive"); pHigh = P ("high"); pLevel = P ("level");
    for (int i = 0; i < 8; ++i) pDip[i] = P (kDipIds[i]);
    pIrOn = P ("iron"); pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
}

int SansProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String SansProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void SansProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool SansProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void SansProcessor::updatePreamp (int q, int chunkLen)
{
    auto next = [chunkLen] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, chunkLen - 1)); return (double) s.getNextValue(); };
    decade::SansPreamp::Params c;
    c.presence = next (sPres); c.drive = next (sDrive); c.high = next (sHigh);
    c.input = juce::jlimit (0, 2, (int) pSel->load());
    for (int i = 0; i < 8; ++i) c.dip[i] = pDip[i]->load() > 0.5f;
    pre[q].setParams (c);
}

void SansProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    for (auto* s : { &sPres, &sDrive, &sHigh }) s->reset (sampleRate, 0.05);
    sPres.setCurrentAndTargetValue (pPres->load() / 10.0f);
    sDrive.setCurrentAndTargetValue (pDrive->load() / 10.0f);
    sHigh.setCurrentAndTargetValue (pHigh->load() / 10.0f);
    for (auto* s : { &sLevel, &sInGain, &sOutGain, &sIrGain, &sRoomMix, &sRoomGain }) s->reset (sampleRate, 0.03);
    sLevel.setCurrentAndTargetValue ((float) decade::SansPreamp::audioTaper (pLevel->load() / 10.0f));
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sIrGain.setCurrentAndTargetValue (pIrOn->load() > 0.5f && irLoaded ? 1.0f : 0.0f);
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);

    for (int q = 0; q < 2; ++q) { pre[q].prepare (q == 1 ? osRate : sampleRate); updatePreamp (q, 1); }
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));

    gate.prepare (sampleRate);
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

void SansProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void SansProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples, true); }

    sPres.setTargetValue (pPres->load() / 10.0f);
    sDrive.setTargetValue (pDrive->load() / 10.0f);
    sHigh.setTargetValue (pHigh->load() / 10.0f);
    sLevel.setTargetValue ((float) decade::SansPreamp::audioTaper (pLevel->load() / 10.0f));
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sIrGain.setTargetValue (pIrOn->load() > 0.5f && irLoaded ? 1.0f : 0.0f);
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
            const double y = pre[q].process (u[i] * kVoltsPerFS);
            clipPeak = juce::jmax (clipPeak, (float) std::abs (y));
            u[i] = (float) (kOutToFS * y);
        }
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }
        for (int i = 0; i < n; ++i) x[i] = (float) (dcBlock.highPass (x[i]) * sLevel.getNextValue());
    }
    inLevel.store (inPeak);
    drive.store (clipPeak / 2.05f);   // IC2d swing at full clip

    // ---- optional IR after the circuit's own speaker emulation ----
    if (irLoaded && (sIrGain.isSmoothing() || sIrGain.getTargetValue() > 0.0f))
    {
        float* tmp = irBuf.get();
        std::memcpy (tmp, m, sizeof (float) * (size_t) numSamples);
        float* chans[] = { tmp };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) numSamples);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
        for (int i = 0; i < numSamples; ++i) { const float g = sIrGain.getNextValue(); m[i] = g * tmp[i] + (1.0f - g) * m[i]; }
    }
    else sIrGain.skip (numSamples);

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

void SansProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void SansProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* SansProcessor::createEditor() { return new SansEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SansProcessor(); }
