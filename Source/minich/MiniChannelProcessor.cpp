#include "MiniChannelProcessor.h"
#include "MiniChannelEditor.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the jack
    constexpr double kVuPeak = 0.447;       // 0 VU on the REC bus: -10 dBV (sine peak)
    constexpr double kOutToFS = 1.0;

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Cinta Nueva",      { {"insel",1},{"trim",12},{"low",0},{"high",0},{"fader",7.5f},{"dbx",1},{"monitor",1},{"pitch",0},{"wow",2},{"flutter",2},{"hiss",2},{"age",0},{"transport",1},{"output",0} } },
            { "Cinta de Siempre", { {"insel",1},{"trim",12},{"low",0},{"high",0},{"fader",7.5f},{"dbx",1},{"monitor",1},{"pitch",0},{"wow",3},{"flutter",3},{"hiss",3},{"age",2},{"transport",1},{"output",0} } },
            { "Cinta Gastada",    { {"insel",1},{"trim",12},{"low",1},{"high",-1},{"fader",7.5f},{"dbx",1},{"monitor",1},{"pitch",0},{"wow",6},{"flutter",5},{"hiss",5},{"age",7},{"transport",1},{"output",0} } },
            { "Sin dbx",          { {"insel",1},{"trim",12},{"low",0},{"high",0},{"fader",7.5f},{"dbx",0},{"monitor",1},{"pitch",0},{"wow",3},{"flutter",3},{"hiss",4},{"age",2},{"transport",1},{"output",0} } },
            { "Cinta Saturada",   { {"insel",1},{"trim",24},{"low",2},{"high",0},{"fader",8.5f},{"dbx",1},{"monitor",1},{"pitch",0},{"wow",3},{"flutter",3},{"hiss",3},{"age",2},{"transport",1},{"output",-12.0f} } },
            { "Previo a Tope",    { {"insel",1},{"trim",40},{"low",0},{"high",-2},{"fader",5.0f},{"dbx",1},{"monitor",1},{"pitch",0},{"wow",2},{"flutter",2},{"hiss",2},{"age",1},{"transport",1},{"output",-12.5f} } },
            { "Voz al Micro",     { {"insel",0},{"trim",8},{"low",-3},{"high",3},{"fader",7.5f},{"dbx",1},{"monitor",1},{"pitch",0},{"wow",2},{"flutter",2},{"hiss",2},{"age",1},{"transport",1},{"output",0} } },
            { "Lo-Fi",            { {"insel",1},{"trim",20},{"low",-4},{"high",-6},{"fader",8.0f},{"dbx",0},{"monitor",1},{"pitch",0},{"wow",7},{"flutter",6},{"hiss",6},{"age",8},{"transport",1},{"output",-4.5f} } },
            { "Pitch Abajo",      { {"insel",1},{"trim",12},{"low",0},{"high",0},{"fader",7.5f},{"dbx",1},{"monitor",1},{"pitch",-10},{"wow",3},{"flutter",3},{"hiss",3},{"age",2},{"transport",1},{"output",0} } },
            { "Pitch Arriba",     { {"insel",1},{"trim",12},{"low",0},{"high",0},{"fader",7.5f},{"dbx",1},{"monitor",1},{"pitch",8},{"wow",3},{"flutter",3},{"hiss",3},{"age",2},{"transport",1},{"output",0} } },
            { "Auriculares Cue",  { {"insel",1},{"trim",14},{"low",0},{"high",0},{"fader",7.5f},{"dbx",1},{"monitor",2},{"pitch",0},{"wow",3},{"flutter",3},{"hiss",3},{"age",2},{"transport",1},{"output",4.0f} } },
            { "Solo Canal",       { {"insel",1},{"trim",12},{"low",0},{"high",0},{"fader",7.5f},{"monitor",0},{"transport",1},{"output",0} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout MiniChannelProcessor::createLayout()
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "insel", 1 }, "Mic/Line", StringArray { "MIC", "LINE" }, 1));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "trim", 1 }, "Trim", NormalisableRange<float> (0.0f, 40.0f, 0.1f), 12.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    db ("high", "High (10 kHz)", -10.0f, 10.0f, 0.0f);
    db ("low", "Low (100 Hz)", -10.0f, 10.0f, 0.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "pan", 1 }, "Pan", NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        { const int k = roundToInt (std::abs (v) * 100.0f); return k == 0 ? String ("C") : (v < 0 ? "L" : "R") + String (k); })));
    knob ("fader", "Fader", 7.5f);
    onoff ("dbx", "dbx NR", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "monitor", 1 }, "Monitor", StringArray { "INPUT", "TAPE", "CUE" }, 1));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "pitch", 1 }, "Pitch", NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " %"; })));
    knob ("wow", "Wow", 3.0f);
    knob ("flutter", "Flutter", 3.0f);
    knob ("hiss", "Hiss", 3.0f);
    knob ("age", "Age", 2.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "transport", 1 }, "Transport", StringArray { "STOP", "PLAY", "REW", "FF" }, 1));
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

MiniChannelProcessor::MiniChannelProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pInSel = P ("insel"); pTrim = P ("trim"); pLow = P ("low"); pHigh = P ("high");
    pPan = P ("pan"); pFader = P ("fader"); pDbx = P ("dbx"); pMonitor = P ("monitor"); pPitch = P ("pitch");
    pWow = P ("wow"); pFlutter = P ("flutter"); pHiss = P ("hiss"); pAge = P ("age"); pTransport = P ("transport");
    pLimit = P ("limiton"); pHQ = P ("hq");
    adv.bind (apvts);
}

int MiniChannelProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String MiniChannelProcessor::getProgramName (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) presets().size())) return {};
    return presets()[(size_t) i].name;
}
void MiniChannelProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool MiniChannelProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void MiniChannelProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    for (auto* s : { &sTrim, &sLow, &sHigh, &sFader }) s->reset (sampleRate, 0.05);
    sTrim.setCurrentAndTargetValue (pTrim->load());
    sLow.setCurrentAndTargetValue (pLow->load());
    sHigh.setCurrentAndTargetValue (pHigh->load());
    sFader.setCurrentAndTargetValue (pFader->load());
    for (auto* s : { &sInGain, &sOutGain, &sPan, &sMonIn, &sMonTape, &sMonCue }) s->reset (sampleRate, 0.03);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sPan.setCurrentAndTargetValue (pPan->load());
    const int mon = (int) pMonitor->load();
    sMonIn.setCurrentAndTargetValue (mon == monInput ? 1.0f : 0.0f);
    sMonTape.setCurrentAndTargetValue (mon == monTape ? 1.0f : 0.0f);
    sMonCue.setCurrentAndTargetValue (mon == monCue ? 1.0f : 0.0f);

    for (int q = 0; q < 2; ++q) strip[q].prepare (q == 1 ? osRate : sampleRate);
    lastQ = -1;

    decade::MiniCassette::Params tp;
    tp.play = (int) pTransport->load() == tPlay;
    cassette.set (tp);
    cassette.prepare (sampleRate);
    cue.prepare (sampleRate);

    const int osLat = (int) std::round (oversampler.getLatencyInSamples());
    const int tapeLat = (int) std::round (cassette.latencySamples());
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) osLat);
    inputDelay.setMaximumDelayInSamples (tapeLat + 8);
    inputDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    inputDelay.setDelay ((float) tapeLat);
    inTap.allocate ((size_t) maxBlock, true);

    adv.prepare (sampleRate);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);
    vuEnv = 0.0; vuCoef = std::exp (-1.0 / (0.3 * sampleRate / 2.2));   // VU: 300 ms to 99 %

    setLatencySamples (osLat + tapeLat + adv.latency());
}

void MiniChannelProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); inTap.allocate ((size_t) numSamples, true); }

    sTrim.setTargetValue (pTrim->load());
    sLow.setTargetValue (pLow->load());
    sHigh.setTargetValue (pHigh->load());
    sFader.setTargetValue (pFader->load());
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sPan.setTargetValue (pPan->load());
    const int mon = juce::jlimit (0, 2, (int) pMonitor->load());
    sMonIn.setTargetValue (mon == monInput ? 1.0f : 0.0f);
    sMonTape.setTargetValue (mon == monTape ? 1.0f : 0.0f);
    sMonCue.setTargetValue (mon == monCue ? 1.0f : 0.0f);
    const bool mic = (int) pInSel->load() == 0;

    decade::MiniCassette::Params tp;
    tp.dbx = pDbx->load() > 0.5f;
    tp.pitch = pPitch->load() / 100.0;
    tp.wow = pWow->load() / 10.0; tp.flutter = pFlutter->load() / 10.0; tp.hiss = pHiss->load() / 10.0; tp.age = pAge->load() / 10.0;
    tp.play = (int) pTransport->load() == tPlay;
    cassette.set (tp);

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

    const int q = (isNonRealtime() || pHQ->load() > 0.5f || sr < 80000.0) ? 1 : 0;
    if (q != lastQ) { if (lastQ >= 0) strip[q].reset(); lastQ = q; }

    float inPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        auto next = [n] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); };
        decade::MiniChannelStrip::Params cp;
        cp.mic = mic; cp.trim = next (sTrim) / 40.0; cp.lowDb = next (sLow); cp.highDb = next (sHigh); cp.fader = next (sFader) / 10.0;
        strip[q].setParams (cp);

        float* x = m + start;
        for (int i = 0; i < n; ++i)
        {
            const double v = x[i] * sInGain.getNextValue();
            inPeak = juce::jmax (inPeak, (float) std::abs (v));
            inTap[start + i] = (float) v;
            x[i] = (float) v;
        }
        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        juce::dsp::AudioBlock<float> up = q == 1 ? oversampler.processSamplesUp (block) : block;
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i) u[i] = (float) (strip[q].process (u[i] * kVoltsPerFS) / kVuPeak);
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }
    }
    inLevel.store (inPeak);
    drive.store ((float) strip[q].driveLevel());

    // ---- the deck: tape (or the input when it is stopped), monitor select
    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    double env = vuEnv;
    for (int i = 0; i < numSamples; ++i)
    {
        const double rec = dcBlock.highPass (m[i]);
        env = std::abs (rec) + vuCoef * (env - std::abs (rec));
        inputDelay.pushSample (0, (float) rec);
        const double direct = inputDelay.popSample (0);
        const double t = cassette.process (rec, direct);
        const double mi = sMonIn.getNextValue(), mt = sMonTape.getNextValue(), mc = sMonCue.getNextValue();
        const double c = mc > 0.001 ? cue.process (t) : 0.0;
        const double y = (mi * direct + mt * t + mc * c) * kVuPeak * kOutToFS;
        // PAN: a plain pot, -3 dB per side in the middle (made up to unity)
        const double pan = sPan.getNextValue();
        const double th = (pan + 1.0) * 0.25 * decade::kPi;
        const double g = sOutGain.getNextValue();
        float l = (float) (g * adv.cut (y * std::cos (th) * juce::MathConstants<double>::sqrt2, 0));
        float r = (float) (g * adv.cut (y * std::sin (th) * juce::MathConstants<double>::sqrt2, 1));
        adv.finish (l, r, limitOn, inTap[i]);
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = l; buffer.getWritePointer (1)[i] = r; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = 0.5f * (l + r);
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }
    vuEnv = env;
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    adv.endBlock();
    outLevel.store (peak);
    limitGR.store (adv.gainReduction());
    vu.store ((float) (env * 1.11));     // average of a rectified sine -> its peak scale (0 VU = 1)
    const double sp = cassette.speedNow();
    speed.store ((float) sp);
    if (counterReset.exchange (false)) tapeSeconds.store (0.0);
    tapeSeconds.store (tapeSeconds.load() + sp * numSamples / sr);
    tunerFeed.applyMute (buffer);
}

void MiniChannelProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void MiniChannelProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* MiniChannelProcessor::createEditor() { return new MiniChannelEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MiniChannelProcessor(); }
