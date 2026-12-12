#include "PluginProcessor.h"
#include "dsp/PowerAmp.h"
#include "PluginEditor.h"
#include "ui/IrLoader.h"

namespace
{
    // circuit conventions (as in LiveSPICE): 0 dBFS in = 1 V, 0 dBFS out = 0.3 V
    constexpr double kVoltsPerFS_in = 1.0;
    constexpr double kStockInGain = 1.07;    // ORIGINAL voicing: +0.6 dB into the circuit (matched at 1 kHz)
    constexpr double kVoltsPerFS_out = 0.3;
    // Decade 10 W power amp: rails reached with ~0.11 V peak from the preamp (POST around 7 played hard)
    constexpr double kPowerAmpClipV = 0.11;
    // Big Muff output level vs SUSTAIN knob (measured on the circuit with a bass/guitar note);
    // FUZZ VOLUME 0 dB = level-matched with the clean signal
    inline double muffMakeup (double sustain)
    {
        static const double db[11] = { -5.0, 0.7, 6.3, 10.1, 12.6, 14.2, 15.2, 15.7, 15.9, 16.0, 16.3 };
        const double x = juce::jlimit (0.0, 1.0, sustain) * 10.0;
        const int i = juce::jmin (9, (int) x);
        const double g = db[i] + (db[i + 1] - db[i]) * (x - i);
        return std::pow (10.0, (3.0 - g) / 20.0);    // +3 dB: sits with the amp's own drive
    }

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Desert Crunch", { {"mode",1},{"pre",6.5f},{"post",5},{"low",5},{"mid",7.5f},{"high",6},{"octon",0},{"fuzzdrive",0.6f},
                                 {"cabon",1},{"cabmodel",5},{"roomon",1},{"roommix",0.2f},{"roomsize",0.35f},{"gateon",1},{"gatethr",-62} } },
            { "Clean Decade",  { {"mode",0},{"pre",3},{"post",6},{"low",5},{"mid",5},{"high",6},{"octon",0},
                                 {"cabon",1},{"cabmodel",5},{"roomon",1},{"roommix",0.25f},{"roomsize",0.4f},{"gateon",0} } },
            { "Fuzz Riot",     { {"mode",2},{"pre",4},{"post",5},{"low",5.5f},{"mid",6},{"high",5},{"fuzzdrive",0.85f},{"fuzzgate",0.35f},{"fuzztone",0.55f},{"fuzzblend",0.85f},{"fuzzvol",0.0f},
                                 {"octon",0},{"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.15f},{"roomsize",0.3f},{"gateon",1},{"gatethr",-58} } },
            { "Sub Doom",      { {"mode",1},{"pre",7},{"post",5},{"low",6},{"mid",6},{"high",4.5f},{"octon",1},{"octpos",0},{"dry",1},{"down1",0.85f},{"down2",0},{"up",0},
                                 {"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.2f},{"roomsize",0.5f},{"gateon",1},{"gatethr",-60} } },
            { "Octave Lead",   { {"mode",2},{"pre",5},{"post",5},{"low",4.5f},{"mid",7},{"high",6},{"fuzzdrive",0.75f},{"fuzzgate",0.0f},{"fuzztone",0.65f},{"fuzzblend",1.0f},{"fuzzvol",-2.0f},
                                 {"octon",1},{"octpos",1},{"dry",1},{"up",0.6f},{"down1",0.3f},{"down2",0},
                                 {"cabon",1},{"cabmodel",6},{"roomon",1},{"roommix",0.3f},{"roomsize",0.45f},{"gateon",1},{"gatethr",-60} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout DecadeOctProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def));
    };
    auto pct = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100)) + " %"; })));
    };
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    };
    auto hz = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        NormalisableRange<float> r (lo, hi, 1.0f);
        r.setSkewForCentre (std::sqrt (lo * hi));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withLabel ("Hz")));
    };
    auto onoff = [&] (const char* id, const char* name, bool def)
    {
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def));
    };

    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    onoff ("gateon", "Gate", true);
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -62.0f);

    knob ("pre", "Pre Gain", 6.5f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "mode", 1 }, "Mode",
        StringArray { "Normal", "Saturation", "Fuzz" }, 1));
    knob ("post", "Post Gain", 5.0f);
    knob ("low", "Low", 5.0f);
    knob ("mid", "Mid", 7.5f);
    knob ("high", "High", 6.0f);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
    onoff ("poweramp", "Power Amp", true);
    onoff ("hq", "HQ", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "voicing", 1 }, "Voicing", StringArray { "Mod", "Original" }, 0));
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

    onoff ("octon", "Octave", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "octpos", 1 }, "Octave Position", StringArray { "Pre", "Post" }, 0));
    pct ("dry", "Octave Dry", 1.0f);
    pct ("down2", "-2 Oct", 0.0f);   // kept for old sessions; no longer on the panel
    pct ("down1", "-1 Oct", 0.7f);
    pct ("up", "+1 Oct", 0.2f);
    hz ("track", "Octave Tracking", 150.0f, 1200.0f, 450.0f);
    hz ("octtone", "Octave Tone", 400.0f, 6000.0f, 1800.0f);

    pct ("fuzzdrive", "Fuzz Sustain", 0.6f);
    pct ("fuzztone", "Fuzz Tone", 0.5f);
    pct ("fuzzgate", "Fuzz Gate", 0.0f);
    pct ("fuzzblend", "Fuzz Blend", 1.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "fuzzvol", 1 }, "Fuzz Volume", NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));

    onoff ("roomon", "Room", true);
    pct ("roommix", "Room Mix", 0.2f);
    pct ("roomsize", "Room Size", 0.35f);

    onoff ("cabon", "Cab", true);
    // "cabmodel" replaces the old "cabtype" (6/8/10/12/IR); old sessions are mapped in setStateInformation
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabmodel", 1 }, "Cab",
        StringArray { "Original 8\"", "2\" Mini", "5\" Pig", "6\"", "8\"", "10\"", "12\"", "IR" }, 0));
    knob ("lid", "Lid", 10.0f);

    return { p.begin(), p.end() };
}

DecadeOctProcessor::DecadeOctProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pPre = P ("pre"); pMode = P ("mode"); pPost = P ("post"); pLow = P ("low"); pMid = P ("mid"); pHigh = P ("high");
    pOctOn = P ("octon"); pOctPos = P ("octpos"); pDry = P ("dry"); pUp = P ("up"); pD1 = P ("down1"); pD2 = P ("down2");
    pTrack = P ("track"); pOctTone = P ("octtone");
    pFzDrive = P ("fuzzdrive"); pFzGate = P ("fuzzgate"); pFzTone = P ("fuzztone"); pFzBlend = P ("fuzzblend"); pFzVol = P ("fuzzvol");
    pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pCabOn = P ("cabon"); pCabType = P ("cabmodel"); pLid = P ("lid"); pLimit = P ("limiton"); pPowerAmp = P ("poweramp"); pHQ = P ("hq"); pVoicing = P ("voicing");
    adv.bind (apvts);
}

int DecadeOctProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String DecadeOctProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}

void DecadeOctProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool DecadeOctProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void DecadeOctProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);

    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    preamps[0].prepare (sampleRate);
    preamps[1].prepare (osRate);
    for (auto& f : fuzzes) f.setParams ({ pFzDrive->load(), pFzTone->load(), pFzGate->load() });
    fuzzes[0].prepare (sampleRate);
    fuzzes[1].prepare (osRate);
    ecoDelay.prepare ({ sampleRate, (juce::uint32) juce::jmax (samplesPerBlock, kChunk), 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));   // ECO keeps the HQ latency
    lastQ = -1;
    octaver.prepare (sampleRate);
    room.prepare (sampleRate);
    gate.prepare (sampleRate);
    cab.prepare (sampleRate);
    speaker.prepare (sampleRate);
    stockSpeaker.prepare (sampleRate);
    mini.prepare (sampleRate);
    pig.prepare (sampleRate);
    lidFilter.prepare (sampleRate);
    lidFilter.setLid (pLid->load() / 10.0);
    adv.prepare (sampleRate);
    envClean.prepare (sampleRate, 5.0, 150.0);
    envAmp.prepare (sampleRate, 5.0, 150.0);
    matchGain = 0.0;

    juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlock, 1 };
    convolution.prepare (spec);
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);

    mono.setSize (1, maxBlock);
    postOct.allocate ((size_t) maxBlock, true);
    irBuf.allocate ((size_t) maxBlock, true);
    inTap.allocate ((size_t) maxBlock, true);
    cleanBuf.allocate ((size_t) kChunk, true);

    for (auto* s : { &sPre, &sLow, &sMid, &sHigh, &sPost }) s->reset (sampleRate, 0.05);
    for (auto* s : { &sInGain, &sOutGain, &sDry, &sUp, &sD1, &sD2, &sRoomMix, &sOctGain, &sRoomGain, &sCabGain }) s->reset (sampleRate, 0.03);
    sFzBlend.reset (sampleRate, 0.03); sFzLevel.reset (sampleRate, 0.05);
    sFzBlend.setCurrentAndTargetValue (pFzBlend->load());
    sFzLevel.setCurrentAndTargetValue ((float) (muffMakeup (pFzDrive->load()) * juce::Decibels::decibelsToGain (pFzVol->load())));
    sPre.setCurrentAndTargetValue (pPre->load() / 10.0f);
    sLow.setCurrentAndTargetValue (pLow->load() / 10.0f);
    sMid.setCurrentAndTargetValue (pMid->load() / 10.0f);
    sHigh.setCurrentAndTargetValue (pHigh->load() / 10.0f);
    sPost.setCurrentAndTargetValue (pPost->load() / 10.0f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sDry.setCurrentAndTargetValue (pDry->load());
    sUp.setCurrentAndTargetValue (pUp->load());
    sD1.setCurrentAndTargetValue (pD1->load());
    sD2.setCurrentAndTargetValue (pD2->load());
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sOctGain.setCurrentAndTargetValue (pOctOn->load() > 0.5f ? 1.0f : 0.0f);
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + convolution.getLatency() + adv.latency());
}

void DecadeOctProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void DecadeOctProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples())
    {
        mono.setSize (1, numSamples);
        postOct.allocate ((size_t) numSamples, true);
        irBuf.allocate ((size_t) numSamples, true);
        inTap.allocate ((size_t) numSamples, true);
    }

    // ---- targets ----
    sPre.setTargetValue (pPre->load() / 10.0f);
    sLow.setTargetValue (pLow->load() / 10.0f);
    sMid.setTargetValue (pMid->load() / 10.0f);
    sHigh.setTargetValue (pHigh->load() / 10.0f);
    sPost.setTargetValue (pPost->load() / 10.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sDry.setTargetValue (pDry->load());
    sUp.setTargetValue (pUp->load());
    sD1.setTargetValue (pD1->load());
    sD2.setTargetValue (pD2->load());
    sRoomMix.setTargetValue (pRoomMix->load());
    sOctGain.setTargetValue (pOctOn->load() > 0.5f ? 1.0f : 0.0f);
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);

    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;
    octaver.setTracking (pTrack->load());
    octaver.setTone (pOctTone->load());
    room.setSize (pRoomSize->load());
    const int mode = (int) pMode->load();
    const bool stock = (int) pVoicing->load() == voicingOriginal;
    const bool octPost = pOctPos->load() > 0.5f;
    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    if (cabType >= cab6 && cabType <= cab12) cab.setSize (cabType - cab6);
    lidFilter.setLid (pLid->load() / 10.0);
    // HQ (oversampled) when asked for, and always when the host renders offline
    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;
    auto& preamp = preamps[q];
    auto& fuzz = fuzzes[q];
    lastQ = q;   // the idle set keeps its settled bias, so switching is click-free enough
    fuzz.setParams ({ pFzDrive->load(), pFzTone->load(), pFzGate->load() });
    sFzBlend.setTargetValue (pFzBlend->load());
    sFzLevel.setTargetValue ((float) (muffMakeup (pFzDrive->load()) * juce::Decibels::decibelsToGain (pFzVol->load())));

    // ---- mono input ----
    float* m = mono.getWritePointer (0);
    float inPeak = 0.0f;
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
                const float gainDb = juce::jlimit (-24.0f, 24.0f, -6.0f - juce::Decibels::gainToDecibels (pk));
                autoResultDb.store (gainDb);   // applied by the editor on the message thread
                autoReady.store (true);
            }
        }
    }

    // ---- chunks: gate -> octaver -> 4x [fuzz] -> preamp -> post octaves ----
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);

        decade::DecadePreamp::Params pp;
        sPre.skip (n - 1); sLow.skip (n - 1); sMid.skip (n - 1); sHigh.skip (n - 1); sPost.skip (n - 1);
        pp.pre = sPre.getNextValue(); pp.low = sLow.getNextValue(); pp.mid = sMid.getNextValue();
        pp.high = sHigh.getNextValue(); pp.post = sPost.getNextValue();
        pp.saturation = (mode == modeSaturation);
        preamp.setParams (pp);

        float* x = m + start;
        for (int i = 0; i < n; ++i)
        {
            double clean = x[i] * sInGain.getNextValue();
            inPeak = juce::jmax (inPeak, (float) std::abs (clean));
            inTap[start + i] = (float) clean;
            if (gateOn) clean = gate.process (clean);
            const double og = sOctGain.getNextValue();
            // the octaver only runs while it is switched on (or fading out)
            const auto v = (og > 0.0 || sOctGain.isSmoothing()) ? octaver.process (clean) : decade::Octaver::Voices {};
            const double oct = og * (sUp.getNextValue() * v.up + sD1.getNextValue() * v.down1 + sD2.getNextValue() * v.down2);
            const double dry = 1.0 - og * (1.0 - sDry.getNextValue());
            cleanBuf[i] = (float) clean;
            if (octPost) { x[i] = (float) clean; postOct[start + i] = (float) oct; }
            else         { x[i] = (float) (dry * clean + oct); postOct[start + i] = 0.0f; }
        }

        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        juce::dsp::AudioBlock<float> up = q == 1 ? oversampler.processSamplesUp (block) : block;
        float* u = up.getChannelPointer (0);
        const bool useFuzz = (mode == modeFuzz);
        sFzBlend.skip (n - 1); sFzLevel.skip (n - 1);
        const double fzWet = sFzBlend.getNextValue(), fzLevel = sFzLevel.getNextValue();
        const bool powerAmpOn = pPowerAmp->load() > 0.5f;
        const double inScale = kVoltsPerFS_in * (stock ? kStockInGain : 1.0);
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            double vin = u[i] * inScale;
            if (useFuzz) vin = (1.0 - fzWet) * vin + fzWet * fzLevel * fuzz.process (vin);   // BLEND clean / fuzz
            double vo = preamp.process (vin);
            if (powerAmpOn) vo = decade::solidStatePowerAmp (vo, kPowerAmpClipV);
            u[i] = (float) (vo / kVoltsPerFS_out);
        }
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }

        if (octPost)
        {
            // octaves added after the amp, level-matched to the amp's envelope
            const double dry = 1.0 - sOctGain.getCurrentValue() * (1.0 - sDry.getCurrentValue());
            for (int i = 0; i < n; ++i)
            {
                const double ec = envClean.process (cleanBuf[i]);
                const double ea = envAmp.process (x[i]);
                const double target = ec > 2e-3 ? juce::jlimit (0.0, 12.0, ea / ec) : matchGain;
                matchGain += 0.0002 * (target - matchGain);
                const double o = matchGain * postOct[start + i];
                x[i] = (float) (dry * x[i] + 0.6 * std::tanh (o / 0.6));
            }
        }
    }
    inLevel.store (inPeak);
    gateOpen.store (gateOn ? (float) gate.currentGain() : 1.0f);

    // ---- cabinet (crossfaded on/off; LID in front of every speaker and the IR) ----
    const bool useIR = (cabType == cabIR) && irLoaded;
    if (useIR)
    {
        // convolution runs on a copy so we can crossfade with the dry path
        float* tmp = irBuf.get();
        std::memcpy (tmp, m, sizeof (float) * (size_t) numSamples);
        float* chans[] = { tmp };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) numSamples);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = sCabGain.getNextValue();
            m[i] = (float) (g * lidFilter.process (tmp[i]) + (1.0f - g) * m[i]);
        }
    }
    else
    {
        const bool noCab = (cabType == cabIR);   // IR selected but nothing loaded: pass through
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = noCab ? 0.0f : sCabGain.getNextValue();
            const double c = cabType == cabOriginal ? (stock ? stockSpeaker.process (m[i]) : speaker.process (m[i]))
                           : cabType == cabMini ? mini.process (m[i])
                           : cabType == cabPig ? pig.process (m[i]) : cab.process (m[i]);
            m[i] = (float) (g * lidFilter.process (c) + (1.0f - g) * m[i]);
        }
    }

    // ---- room + output filter + output + limiter ----
    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        double wl = 0.0, wr = 0.0;
        const double mix = sRoomMix.getNextValue() * sRoomGain.getNextValue();
        // the room only runs while it is audible (plus a 2 s tail after switching off)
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
    adv.endBlock();
    outLevel.store (peak);
    limitGR.store (adv.gainReduction());
    tunerFeed.applyMute (buffer);
}

void DecadeOctProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void DecadeOctProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            // sessions from before the new CAB stored "cabtype" (6", 8", 10", 12", IR): same speaker in the new list
            const auto oldCab = state.getChildWithProperty ("id", "cabtype");
            const int migratedCab = oldCab.isValid() && ! state.getChildWithProperty ("id", "cabmodel").isValid()
                                  ? cab6 + juce::jlimit (0, 4, juce::roundToInt ((float) oldCab.getProperty ("value"))) : -1;
            apvts.replaceState (state);
            // force every parameter to the stored value (APVTS skips values it thinks are
            // unchanged, which can leave a host-set in-between value on bool parameters)
            for (auto* prm : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                {
                    auto child = state.getChildWithProperty ("id", rp->paramID);
                    if (! child.isValid()) continue;
                    const float target = rp->convertTo0to1 ((float) child.getProperty ("value"));
                    // only touch parameters the restore left out of place: notifying the
                    // host for every parameter during a session load can stall some hosts
                    if (std::abs (rp->getValue() - target) > 1.0e-4f)
                        rp->setValueNotifyingHost (target);
                }
            if (migratedCab >= 0)
                if (auto* prm = apvts.getParameter ("cabmodel"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) migratedCab));
            currentProgram = (int) state.getProperty ("program", 0);
            const juce::String path = state.getProperty ("irPath").toString();
            if (path.isNotEmpty()) loadImpulseResponse (juce::File (path));
        }
}

juce::AudioProcessorEditor* DecadeOctProcessor::createEditor() { return new DecadeOctEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DecadeOctProcessor(); }
