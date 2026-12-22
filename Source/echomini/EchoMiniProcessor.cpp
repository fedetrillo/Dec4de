#include "EchoMiniProcessor.h"
#include "EchoMiniEditor.h"

namespace
{
    constexpr double kVoltsPerFS = 0.5;     // 0 dBFS in = 0.5 V at the high-impedance input
    constexpr double kOutToFS = 0.25;       // VOLUME I at 5: about as loud as it went in, with the tone in the middle

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        enum { MONO, STEREO, PING }; enum { PRE, CLEAN, OFF };
        auto p = [] (const char* n, float v1, float tone, float str, float dur, float et, float ms, float lng, float sync, float div, float wow, float wear, float hiss, float dry, float out, float gain)
        {
            return Preset { n, { {"vol1",v1},{"vol2",0},{"tone",tone},{"strength",str},{"duration",dur},{"echotone",et},{"time",ms},{"long",lng},{"sync",sync},{"div",div},
                                 {"wow",wow},{"wear",wear},{"hiss",hiss},{"dry",dry},{"outmode",out},{"tape",1},{"hall",1},{"output",gain} } };
        };
        static const std::vector<Preset> v {
            //  name               vol tone str  dur  et   ms   long sync div wow  wear hiss dry    out     gain
            p ("Mini Original",    5,  5,   5,   4,   7,   210, 0,   0,   3,  2,   1,   1.5f, PRE,   MONO,   0),
            p ("Slapback",         5,  6,   6,   1,   8,   120, 0,   0,   3,  1.5f,1,   1.5f, PRE,   MONO,   0),
            p ("Clean Dry",        5,  5,   5,   4.5f,7,   280, 0,   0,   3,  2,   1,   1,    CLEAN, MONO,   0),
            p ("Shatter Hall",     5,  5,   6,   6.5f,8,   60,  0,   0,   3,  2,   1,   1,    PRE,   MONO,   0),
            p ("Cathedral",        5,  4.5f,6,   7.5f,5,   95,  0,   0,   3,  3,   1.5f,1,    CLEAN, STEREO, 0),
            p ("Dotted Eighth",    5,  5,   5.5f,4.5f,7.5f,360, 1,   1,   4,  2,   1,   1,    CLEAN, MONO,   0),
            p ("Ping-Pong Quarter",5,  6,   6,   5.5f,7,   360, 1,   1,   6,  2,   1,   1,    CLEAN, PING,   0),
            p ("Hot Preamp",       8,  5.5f,4,   3,   6,   150, 0,   0,   3,  2,   1,   1.5f, PRE,   MONO,  -11),
            p ("Tired Tape",       5,  4,   6,   5.5f,4,   330, 0,   0,   3,  7,   7,   4,    PRE,   MONO,   0),
            p ("Dub Runaway",      5,  5,   7,   8.6f,4.5f,360, 1,   1,   4,  3.5f,2.5f,2,    CLEAN, MONO,  -3),
            p ("Aux Send",         5,  5,   8,   4.5f,7,   360, 1,   1,   3,  2,   1,   1,    OFF,   STEREO, 0),
        };
        return v;
    }
}

const juce::StringArray& EchoMiniProcessor::divisionNames()
{
    static const juce::StringArray n { "1/32", "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2" };
    return n;
}
double EchoMiniProcessor::divisionBeats (int i)
{
    static const double b[kDivs] { 0.125, 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0 };
    return b[juce::jlimit (0, kDivs - 1, i)];
}
double EchoMiniProcessor::syncedMs (int division, double bpm)
{
    double ms = divisionBeats (division) * 60000.0 / juce::jlimit (20.0, 400.0, bpm);
    while (ms > 2000.0) ms *= 0.5;       // longer than the tape allows: an octave of the rhythm below
    while (ms < 25.0) ms *= 2.0;
    return ms;
}

juce::AudioProcessorValueTreeState::ParameterLayout EchoMiniProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    };
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    };
    auto onoff = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    knob ("vol1", "Volume I", 5.0f);
    knob ("tone", "Tone", 5.0f);
    knob ("strength", "Echo Strength", 5.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "time", 1 }, "Tape Slider", NormalisableRange<float> (kMinMs, kMaxMs, 0.1f), 210.0f,
        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
    choice ("long", "Tape Length", { "Original", "Long (x4)" }, 0);
    onoff ("sync", "Sync", false);
    choice ("div", "Division", divisionNames(), 3);
    onoff ("tape", "Tape Motor", true);
    onoff ("power", "Power", true);
    knob ("duration", "Repeats", 4.0f);
    knob ("echotone", "Echo Tone", 7.0f);
    knob ("vol2", "Volume II", 0.0f);
    choice ("in2", "Input II Source", { "Same as I", "Side-chain" }, 0);
    onoff ("hall", "Echo Send (footswitch)", true);
    knob ("wow", "Wow", 2.0f);
    knob ("wear", "Wear", 1.0f);
    knob ("hiss", "Hiss", 1.5f);
    choice ("dry", "Dry", { "Preamp", "Clean", "Off" }, 0);
    choice ("outmode", "Output Mode", { "Mono", "Stereo", "Ping-Pong" }, 0);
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

EchoMiniProcessor::EchoMiniProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withInput ("Input II", juce::AudioChannelSet::stereo(), false)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pVol1 = P ("vol1"); pVol2 = P ("vol2"); pTone = P ("tone"); pStrength = P ("strength");
    pDuration = P ("duration"); pEchoTone = P ("echotone"); pTime = P ("time"); pLong = P ("long"); pSync = P ("sync"); pDiv = P ("div");
    pTape = P ("tape"); pHall = P ("hall"); pPower = P ("power"); pWow = P ("wow"); pWear = P ("wear"); pHiss = P ("hiss");
    pDry = P ("dry"); pOutput = P ("outmode"); pIn2 = P ("in2"); pLimit = P ("limiton");
    adv.bind (apvts);
}

int EchoMiniProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String EchoMiniProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void EchoMiniProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool EchoMiniProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    auto ok = [] (const juce::AudioChannelSet& s) { return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };
    if (! ok (layouts.getMainOutputChannelSet()) || ! ok (layouts.getMainInputChannelSet())) return false;
    const auto side = layouts.inputBuses.size() > 1 ? layouts.inputBuses.getReference (1) : juce::AudioChannelSet::disabled();
    return side.isDisabled() || ok (side);
}

double EchoMiniProcessor::targetMs() const
{
    if (pSync->load() > 0.5f) return syncedMs ((int) pDiv->load(), hostBpm.load());
    return pTime->load() * (pLong->load() > 0.5f ? kLong : 1.0f);
}

void EchoMiniProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    const size_t stages = sampleRate < 80000.0 ? 1 : 0;
    for (auto [os, chans] : { std::pair { &upsampler, 4 }, std::pair { &downsampler, 2 } })
    {
        *os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) chans, stages, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        (*os)->initProcessing ((size_t) kChunk);
    }
    const int latency = (int) std::round (upsampler->getLatencyInSamples());
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 2 });
    dryDelay.setDelay ((float) latency);

    for (auto& [s, p] : std::initializer_list<std::pair<juce::SmoothedValue<float>*, std::atomic<float>*>> {
             { &sVol1, pVol1 }, { &sVol2, pVol2 }, { &sTone, pTone }, { &sStrength, pStrength }, { &sDuration, pDuration }, { &sEchoTone, pEchoTone }, { &sWow, pWow }, { &sWear, pWear }, { &sHiss, pHiss } })
    { s->reset (sampleRate, 0.05); s->setCurrentAndTargetValue (p->load() / 10.0f); }
    for (auto* s : { &sInGain, &sOutGain, &sPower, &sPre, &sClean }) s->reset (sampleRate, 0.03);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sPower.setCurrentAndTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    sPre.setCurrentAndTargetValue ((int) pDry->load() == 0 ? 1.0f : 0.0f);
    sClean.setCurrentAndTargetValue ((int) pDry->load() == 1 ? 1.0f : 0.0f);

    output = (int) pOutput->load(); modeGain = 1.0f;
    decade::EchoMini::Params c;
    c.vol1 = pVol1->load() / 10.0; c.vol2 = pVol2->load() / 10.0; c.tone = pTone->load() / 10.0; c.strength = pStrength->load() / 10.0;
    c.duration = pDuration->load() / 10.0; c.echoTone = pEchoTone->load() / 10.0; c.wow = pWow->load() / 10.0; c.wear = pWear->load() / 10.0; c.hiss = pHiss->load() / 10.0;
    c.timeMs = targetMs(); c.motor = pTape->load() > 0.5f; c.hall = pHall->load() > 0.5f; c.output = output;
    echo.set (c);
    echo.prepare (sampleRate * (double) upsampler->getOversamplingFactor());

    adv.prepare (sampleRate);
    for (auto& d : dcBlock) { d.setLowPass (sampleRate, 8.0); d.reset(); }
    work.setSize (4, maxBlock); clean.setSize (2, maxBlock);
    setLatencySamples (latency + adv.latency());
}

void EchoMiniProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;
    if (numSamples > work.getNumSamples()) { work.setSize (4, numSamples); clean.setSize (2, numSamples); }

    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 1.0) hostBpm.store (*bpm);

    // INPUT I (main bus) and INPUT II (the same, or the side-chain)
    const bool side = pIn2->load() > 0.5f;
    {
        auto main = getBusBuffer (buffer, true, 0);
        const int nm = main.getNumChannels();
        for (int c = 0; c < 2; ++c)
            if (nm > 0) work.copyFrom (c, 0, main, juce::jmin (c, nm - 1), 0, numSamples); else work.clear (c, 0, numSamples);
        juce::AudioBuffer<float> aux;
        if (side && getBusCount (true) > 1 && getBus (true, 1)->isEnabled()) aux = getBusBuffer (buffer, true, 1);
        const int na = aux.getNumChannels();
        for (int c = 0; c < 2; ++c)
            if (! side) work.copyFrom (2 + c, 0, work, c, 0, numSamples);
            else if (na > 0) work.copyFrom (2 + c, 0, aux, juce::jmin (c, na - 1), 0, numSamples);
            else work.clear (2 + c, 0, numSamples);
    }
    if (autoSamplesLeft.load() > 0)
    {
        const float pk = juce::jmax (autoPeak.load(), work.getMagnitude (0, 0, numSamples), work.getMagnitude (1, 0, numSamples));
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

    for (auto& [s, p] : std::initializer_list<std::pair<juce::SmoothedValue<float>*, std::atomic<float>*>> {
             { &sVol1, pVol1 }, { &sVol2, pVol2 }, { &sTone, pTone }, { &sStrength, pStrength }, { &sDuration, pDuration }, { &sEchoTone, pEchoTone }, { &sWow, pWow }, { &sWear, pWear }, { &sHiss, pHiss } })
        s->setTargetValue (p->load() / 10.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sPower.setTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    const int dry = (int) pDry->load(), wantOutput = (int) pOutput->load();
    sPre.setTargetValue (dry == 0 ? 1.0f : 0.0f);
    sClean.setTargetValue (dry == 1 ? 1.0f : 0.0f);

    decade::EchoMini::Params c;
    c.timeMs = targetMs();
    timeMs.store ((float) c.timeMs);
    c.motor = pTape->load() > 0.5f; c.hall = pHall->load() > 0.5f;

    float inPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        auto next = [n] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); };
        if (wantOutput != output && modeGain <= 0.0f) output = wantOutput;
        c.vol1 = next (sVol1); c.vol2 = next (sVol2); c.tone = next (sTone); c.strength = next (sStrength); c.duration = next (sDuration); c.echoTone = next (sEchoTone);
        c.wow = next (sWow); c.wear = next (sWear); c.hiss = next (sHiss); c.output = output; c.dry = next (sPre);
        echo.set (c);

        float* x[4]; for (int k = 0; k < 4; ++k) x[k] = work.getWritePointer (k, start);
        const bool monoIn = output == decade::EchoMini::mono;
        for (int i = 0; i < n; ++i)
        {
            const float g = sInGain.getNextValue();
            for (auto* ch : x) ch[i] *= g;
            inPeak = juce::jmax (inPeak, std::abs (x[0][i]), std::abs (x[1][i]));
            for (int k = 0; k < 2; ++k) clean.setSample (k, start + i, x[k][i]);
            if (monoIn) { x[0][i] = 0.5f * (x[0][i] + x[1][i]); x[2][i] = 0.5f * (x[2][i] + x[3][i]); }
        }

        juce::dsp::AudioBlock<float> inBlock (x, 4, (size_t) n), outBlock (x, 2, (size_t) n);
        auto up = upsampler->processSamplesUp (inBlock);
        auto wet = downsampler->processSamplesUp (outBlock);      // only for its buffer at the high rate
        const int un = (int) up.getNumSamples();
        float* u[4]; for (int k = 0; k < 4; ++k) u[k] = up.getChannelPointer ((size_t) k);
        float* y[2] { wet.getChannelPointer (0), wet.getChannelPointer (1) };
        for (int i = 0; i < un; ++i)
        {
            const double a[2] { u[0][i] * kVoltsPerFS, u[1][i] * kVoltsPerFS }, b[2] { u[2][i] * kVoltsPerFS, u[3][i] * kVoltsPerFS };
            double o[2];
            echo.process (a, b, o);
            y[0][i] = (float) (o[0] * kOutToFS); y[1][i] = (float) (o[1] * kOutToFS);
        }
        downsampler->processSamplesDown (outBlock);

        // 15 ms out, 15 ms in around a change of output mode
        const float step = (wantOutput != output ? -1.0f : 1.0f) / (0.015f * (float) sr);
        if (step < 0.0f || modeGain < 1.0f)
            for (int i = 0; i < n; ++i) { modeGain = juce::jlimit (0.0f, 1.0f, modeGain + step); x[0][i] *= modeGain; x[1][i] *= modeGain; }
    }
    inLevel.store (inPeak);
    recLevel.store ((float) echo.recordLevel());
    tapeSpeed.store ((float) echo.tapeSpeed());

    const int numOut = getMainBusNumOutputChannels();
    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float pw = sPower.getNextValue(), cl = sClean.getNextValue(), g = sOutGain.getNextValue();
        float v[2], in = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            dryDelay.pushSample (k, clean.getSample (k, i));
            const float d = dryDelay.popSample (k);
            in += 0.5f * d;
            const float w = (float) dcBlock[k].highPass (work.getSample (k, i)) + cl * d;
            v[k] = (float) (g * adv.cut (pw * w + (1.0f - pw) * d, k));     // POWER off: the untouched input
        }
        adv.finish (v[0], v[1], limitOn, in);
        if (numOut >= 2) { buffer.setSample (0, i, v[0]); buffer.setSample (1, i, v[1]); }
        else if (numOut == 1) buffer.setSample (0, i, 0.5f * (v[0] + v[1]));
        peak = juce::jmax (peak, std::abs (v[0]), std::abs (v[1]));
    }
    for (int k = numOut; k < buffer.getNumChannels(); ++k) buffer.clear (k, 0, numSamples);
    adv.endBlock();
    outLevel.store (peak);
    limitGR.store (adv.gainReduction());
}

void EchoMiniProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void EchoMiniProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* EchoMiniProcessor::createEditor() { return new EchoMiniEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EchoMiniProcessor(); }
