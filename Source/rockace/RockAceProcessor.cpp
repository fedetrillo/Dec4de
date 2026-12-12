#include "RockAceProcessor.h"
#include "RockAceEditor.h"
#include "../ui/IrLoader.h"
#include <cstring>

namespace
{
    constexpr double kVoltsPerFS = 1.0;   // 0 dBFS in = 1 V at the jack
    constexpr double kOutToFS = 0.25;     // LM386 flat out (about 3.6 V) = -1 dBFS
    // Fetman [EDGE, FULL][FAT, TIGHT]
    constexpr float kFetDb[2][2] { { 13.7f, 18.9f }, { 10.7f, 13.4f } };
    // X100 [CLN, DRIVE][1 / EDGE, 2 / DIST]
    constexpr float kX100Db[2][2] { { 31.5f, 28.6f }, { 40.3f, 36.3f } };
    // TONE fully up: level change of the distortion modes, taken back out [model]
    constexpr float kToneDb[2][3] { { 0.0f, -13.3f, -9.5f }, { 0.0f, -13.8f, -16.1f } };
    // level match per board and mode [model][clean, semi, heavy]; the Mockman has no clean mode
    constexpr float kMakeupDb[3][3] { { 15.8f, 11.2f, 14.4f }, { 15.8f, 22.0f, 22.0f }, { 0.0f, 8.4f, 8.2f } };

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Guitar Ace Clean",      { {"chorus",1},{"model",0},{"dist",0},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",0},{"roomon",1},{"roommix",0.22f} } },
            { "Guitar Ace Semi",       { {"chorus",1},{"model",0},{"dist",1},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",0},{"roomon",1},{"roommix",0.2f} } },
            { "Guitar Ace Heavy",      { {"chorus",0},{"model",0},{"dist",1},{"heavy",1},{"volume",6},{"sustain",5.75f},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.2f} } },
            { "Metal Ace Clean",       { {"chorus",0},{"model",1},{"dist",0},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",0},{"roomon",1},{"roommix",0.18f} } },
            { "Metal Ace Semi",        { {"chorus",0},{"model",1},{"dist",1},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.15f} } },
            { "Metal Ace Heavy",       { {"chorus",0},{"model",1},{"dist",1},{"heavy",1},{"volume",6},{"sustain",6.5f},{"gateon",1},{"gatethr",-60},{"roomon",1},{"roommix",0.15f} } },
            { "Mockman Classic",       { {"chorus",0},{"cabtype",6},{"model",2},{"heavy",0},{"volume",6},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.15f} } },
            { "Mockman Modern",        { {"chorus",0},{"cabtype",6},{"model",2},{"heavy",1},{"volume",6},{"gateon",1},{"gatethr",-62},{"roomon",1},{"roommix",0.15f} } },
            { "Fetman Edge",           { {"chorus",0},{"cabtype",5},{"model",3},{"dist",0},{"heavy",0},{"volume",6},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.15f} } },
            { "Fetman Full Tight",     { {"chorus",0},{"cabtype",6},{"model",3},{"dist",1},{"heavy",1},{"volume",6},{"gateon",1},{"gatethr",-62},{"roomon",1},{"roommix",0.15f} } },
            { "X100 Clean 1",          { {"chorus",1},{"chmix",0.5f},{"model",4},{"dist",0},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",0},{"roomon",1},{"roommix",0.25f} } },
            { "X100 Clean 2",          { {"chorus",1},{"chmix",0.5f},{"model",4},{"dist",0},{"heavy",1},{"volume",6},{"sustain",5.75f},{"gateon",0},{"roomon",1},{"roommix",0.25f} } },
            { "X100 Edge",             { {"chorus",0},{"model",4},{"dist",1},{"heavy",0},{"volume",6},{"sustain",5.75f},{"gateon",1},{"gatethr",-64},{"roomon",1},{"roommix",0.2f} } },
            { "X100 Distortion",       { {"chorus",0},{"model",4},{"dist",1},{"heavy",1},{"volume",6},{"sustain",5.75f},{"gateon",1},{"gatethr",-62},{"roomon",1},{"roommix",0.2f} } },
            { "Endless Sustain Clean", { {"chorus",1},{"chmix",0.6f},{"model",0},{"dist",0},{"heavy",0},{"volume",6},{"sustain",10},{"gateon",0},{"roomon",1},{"roommix",0.3f},{"roomsize",0.5f} } },
        };
        return p;
    }
}

const juce::StringArray& RockAceProcessor::modelNames()
{
    static const juce::StringArray n { "Guitar Ace", "Metal Ace", "Mockman 2.0", "Fetman", "X100" };
    return n;
}

juce::AudioProcessorValueTreeState::ParameterLayout RockAceProcessor::createLayout()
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
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "dist", 1 }, "CLN / DIST", true,
        AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int) { return v ? String ("DIST") : String ("CLN"); })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "heavy", 1 }, "SEMI / HVY", false,
        AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool v, int) { return v ? String ("HVY") : String ("SEMI"); })));
    knob ("volume", "Volume", 6.0f);
    knob ("sustain", "Sustain Trim", 5.75f);   // TP1 11k5 of 20k, as found in a real unit
    onoff ("comp", "Compressor (TJ1)", true);
    knob ("tone", "Tone (mod)", 0.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabtype", 1 }, "Cab",
                                                         StringArray { "Original", "2\" Mini", "5\" Pig Box", "6\"", "8\"", "10\"", "12\"", "IR" }, 0));
    knob ("lid", "Lid", 10.0f);
    onoff ("chorus", "Chorus", false);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "chrate", 1 }, "Chorus Rate", NormalisableRange<float> (0.1f, 4.0f, 0.01f, 0.5f), 0.7f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return String (v, 2) + " Hz"; })));
    unit ("chdepth", "Chorus Depth", 0.5f);
    unit ("chmix", "Chorus Mix", 0.5f);
    onoff ("chstereo", "Chorus Stereo", true);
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

RockAceProcessor::RockAceProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pModel = P ("model"); pDist = P ("dist"); pHeavy = P ("heavy"); pVol = P ("volume"); pSustain = P ("sustain"); pTone = P ("tone"); pComp = P ("comp");
    pCabType = P ("cabtype"); pChOn = P ("chorus"); pChRate = P ("chrate"); pChDepth = P ("chdepth"); pChMix = P ("chmix"); pChStereo = P ("chstereo"); pLid = P ("lid"); pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
    adv.bind (apvts);
}

int RockAceProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String RockAceProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void RockAceProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    if (auto* cabP = apvts.getParameter ("cabtype")) cabP->setValueNotifyingHost (0.0f);   // ORIG unless the preset names a cab
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool RockAceProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void RockAceProcessor::updatePreamp (int q)
{
    decade::RockAcePreamp::Params c;
    c.model = juce::jlimit (0, (int) decade::RockAcePreamp::kNumModels - 1, (int) pModel->load());
    c.dist = pDist->load() > 0.5f;
    c.heavy = pHeavy->load() > 0.5f;
    c.trim = pSustain->load() / 10.0f;
    c.tone = pTone->load() / 10.0f;
    c.comp = pComp->load() > 0.5f;
    pre[q].setParams (c);
}

void RockAceProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();

    for (auto* s : { &sVol, &sInGain, &sOutGain, &sRoomMix, &sRoomGain, &sChMix }) s->reset (sampleRate, 0.03);
    sChMix.setCurrentAndTargetValue (pChOn->load() > 0.5f ? pChMix->load() : 0.0f);
    sVol.setCurrentAndTargetValue ((float) decade::RockAcePreamp::audioTaper (pVol->load() / 10.0f));
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);

    for (int q = 0; q < 2; ++q)
    {
        const double r = q == 1 ? osRate : sampleRate;
        pre[q].prepare (r); updatePreamp (q);
        amp[q].prepare (r);
    }
    ecoDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    ecoDelay.setDelay ((float) std::round (oversampler.getLatencyInSamples()));

    gate.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = 0;
    chorus.prepare (sampleRate);
    for (int c = 0; c < 2; ++c)
    {
        pigBox[c].prepare (sampleRate);
        lidFilter[c].prepare (sampleRate);
        lidFilter[c].setLid (pLid->load() / 10.0);
        mini[c].prepare (sampleRate);
        cab[c].prepare (sampleRate);
    }
    irBuf.allocate ((size_t) maxBlock * 2, true);
    rBuf.allocate ((size_t) maxBlock, true);
    convolution.prepare ({ sampleRate, (juce::uint32) maxBlock, 2 });
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);
    adv.prepare (sampleRate);
    inTap.allocate ((size_t) maxBlock, true);
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);

    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + convolution.getLatency() + adv.latency());
}

void RockAceProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void RockAceProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples * 2, true); rBuf.allocate ((size_t) numSamples, true); inTap.allocate ((size_t) numSamples, true); }

    sVol.setTargetValue ((float) decade::RockAcePreamp::audioTaper (pVol->load() / 10.0f));
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sChMix.setTargetValue (pChOn->load() > 0.5f ? pChMix->load() : 0.0f);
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

    // the op-amp / LED clippers alias badly at 1x: always oversampled below 80 kHz (as in P1GNO1SE); HQ matters above
    const int q = (isNonRealtime() || pHQ->load() > 0.5f || sr < 80000.0) ? 1 : 0;
    updatePreamp (q);
    // each board / mode lands at about the same loudness for the same VOLUME (the real units differ by up to 25 dB)
    const int mdl = juce::jlimit (0, 4, (int) pModel->load());
    // [model][mode]: Ace boards clean / semi / heavy; Mockman - / classic / modern (the Fetman has its own table)
    const int mode = pDist->load() < 0.5f && mdl != 2 ? 0 : (pHeavy->load() > 0.5f ? 2 : 1);
    const int dI = pDist->load() > 0.5f ? 1 : 0, hI = pHeavy->load() > 0.5f ? 1 : 0;
    const float lvlDb = mdl == 4 ? kX100Db[dI][hI] : mdl == 3 ? kFetDb[dI][hI] : kMakeupDb[mdl][mode];
    const double makeup = kOutToFS * juce::Decibels::decibelsToGain (lvlDb);
    // TONE: taken back out in front of the LM386, so it changes the colour and not how hard the power amp is hit
    const double toneTrim = mdl < 2 && mode > 0 ? juce::Decibels::decibelsToGain (kToneDb[mdl][mode] * std::sqrt (pTone->load() / 10.0f)) : 1.0;

    float inPeak = 0.0f, grMax = 0.0f, ledPk = 0.0f;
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
        // VOLUME sits between the circuit and the LM386: smooth it at the host rate, step it per chunk
        sVol.skip (juce::jmax (0, n - 1));
        const double vol = sVol.getNextValue();
        const bool hp = pre[q].hasHeadphoneAmp();

        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        juce::dsp::AudioBlock<float> up = q == 1 ? oversampler.processSamplesUp (block) : block;
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i)
        {
            const double w = pre[q].process (u[i] * kVoltsPerFS);
            u[i] = (float) (makeup * (hp ? amp[q].process (w * vol * toneTrim) : w * vol));
        }
        grMax = juce::jmax (grMax, (float) pre[q].gainReductionDb());
        ledPk = juce::jmax (ledPk, (float) pre[q].ledLevel());
        if (q == 1) oversampler.processSamplesDown (block);
        else for (int i = 0; i < n; ++i) { ecoDelay.pushSample (0, x[i]); x[i] = ecoDelay.popSample (0); }
        for (int i = 0; i < n; ++i) x[i] = (float) dcBlock.highPass (x[i]);
    }
    inLevel.store (inPeak);
    compGR.store (grMax);
    led.store (ledPk);

    // ---- chorus: part of the circuit (the X100's sits before its outputs), so before the cab and the room.
    // STEREO = dry left, dry + chorus right (the Rockman spread); MONO = both sides mixed
    const double chRate = pChRate->load(), chDepth = pChDepth->load();
    const bool chStereo = pChStereo->load() > 0.5f, chOn = pChOn->load() > 0.5f;
    float* rr = rBuf.get();
    bool split = false;
    for (int i = 0; i < numSamples; ++i)
    {
        const double cm = sChMix.getNextValue();
        double cl = m[i], cr = m[i];
        if (cm > 1.0e-4 || chOn)
        {
            const double wet = chorus.process (m[i], chRate, chDepth);
            if (chStereo) { cr = m[i] * (1.0 - cm) + wet * cm * 2.4; split = true; }
            else cl = cr = m[i] * (1.0 - 0.5 * cm) + wet * cm * 1.2;
        }
        m[i] = (float) cl; rr[i] = (float) cr;
    }

    // ---- cabinet: ORIG = the headphone output as is; the right side only gets its own speaker when the chorus splits
    const int nSides = split ? 2 : 1;
    float* side[] = { m, rr };
    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    for (int c = 0; c < 2; ++c)
    {
        lidFilter[c].setLid (pLid->load() / 10.0);
        if (cabType >= cab6 && cabType <= cab12) cab[c].setSize (cabType - cab6);
    }
    if (cabType == cabIR && irLoaded)
    {
        float* tmp[] = { irBuf.get(), irBuf.get() + numSamples };
        for (int c = 0; c < nSides; ++c) std::memcpy (tmp[c], side[c], sizeof (float) * (size_t) numSamples);
        juce::dsp::AudioBlock<float> block (tmp, (size_t) nSides, (size_t) numSamples);
        convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
        for (int c = 0; c < nSides; ++c)
            for (int i = 0; i < numSamples; ++i) side[c][i] = (float) lidFilter[c].process (tmp[c][i]);
    }
    else if (cabType != cabOriginal && cabType != cabIR)
        for (int c = 0; c < nSides; ++c)
        {
            float* x = side[c];
            for (int i = 0; i < numSamples; ++i)
                x[i] = (float) lidFilter[c].process (cabType == cabPig ? pigBox[c].process (x[i]) : cabType == cabMini ? mini[c].process (x[i]) : cab[c].process (x[i]));
        }
    if (! split) std::memcpy (rr, m, sizeof (float) * (size_t) numSamples);

    // ---- room, fed with both sides
    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        double wl = 0.0, wr = 0.0;
        const double mix = sRoomMix.getNextValue() * sRoomGain.getNextValue();
        if (mix > 0.0 || roomTail > 0) { room.process (0.5 * (m[i] + rr[i]), wl, wr); if (mix <= 0.0) --roomTail; else roomTail = (int) (2.0 * sr); }
        const double g = sOutGain.getNextValue();
        const double dryL = m[i] * (1.0 - 0.35 * mix), dryR = rr[i] * (1.0 - 0.35 * mix);
        float l = (float) (g * adv.cut (dryL + 1.1 * mix * wl, 0));
        float r = (float) (g * adv.cut (dryR + 1.1 * mix * wr, 1));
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

void RockAceProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void RockAceProcessor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* RockAceProcessor::createEditor() { return new RockAceEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RockAceProcessor(); }
