#include "G257Processor.h"
#include "G257Editor.h"
#include "../ui/IrLoader.h"

namespace
{
    constexpr double kVoltsPerFS = 1.0;     // 0 dBFS in = 1 V at the Micro jack
    constexpr double kSpeakerToFS = 0.05;   // about 3.5 V peak on the 4 ohm speaker flat out (1.4 W)
    constexpr double kTapeRef = 20.0;       // volts on the second plate = 0 VU into the tape

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Audizione Clean",      { {"volume",25},{"tape",0},{"echoon",0},{"lid",10},{"cabon",1},{"cabtype",0} } },
            { "Edge of Breakup",      { {"volume",50},{"tape",0},{"echoon",0},{"lid",10},{"cabon",1},{"cabtype",0} } },
            { "Crunch",               { {"volume",72},{"tape",0},{"echoon",0},{"lid",10},{"cabon",1},{"cabtype",0} } },
            { "Fuzz Flat Out",        { {"volume",100},{"tape",0},{"echoon",0},{"lid",10},{"cabon",1},{"cabtype",0} } },
            { "Tape Warm",            { {"volume",45},{"tape",1},{"taperec",5},{"tapewow",2},{"tapehiss",2},{"echoon",0},{"cabtype",0} } },
            { "Tape Saturated",       { {"volume",60},{"tape",1},{"taperec",8.5f},{"tapewow",3},{"tapehiss",3},{"echoon",0},{"cabtype",0} } },
            { "Tired Old Reel",       { {"volume",50},{"tape",1},{"taperec",6},{"tapewow",8},{"tapehiss",6},{"echoon",0},{"cabtype",0} } },
            { "Slapback",             { {"volume",55},{"tape",0},{"echoon",1},{"echotime",110},{"echorep",1},{"echomix",0.35f},{"cabtype",0} } },
            { "Tape Echo Fuzz",       { {"volume",100},{"tape",1},{"taperec",6},{"echoon",1},{"echotime",380},{"echorep",5},{"echomix",0.3f},{"cabtype",0} } },
            { "Fuzz into a 12\"",     { {"volume",100},{"tape",0},{"echoon",0},{"cabtype",6},{"roomon",1},{"roommix",0.2f} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout G257Processor::createLayout()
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
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (0.0f, 100.0f, 0.1f), 40.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)); })));
    db ("boost", "Boost", 0.0f, 24.0f, 0.0f);
    onoff ("tape", "Tape", false);
    knob ("taperec", "Tape Rec Level", 5.0f);
    knob ("tapewow", "Tape Wow", 3.0f);
    knob ("tapehiss", "Tape Hiss", 3.0f);
    onoff ("echoon", "Echo", false);
    {
        NormalisableRange<float> t (60.0f, 900.0f, 1.0f); t.setSkewForCentre (300.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "echotime", 1 }, "Echo Time", t, 320.0f,
            AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
    }
    knob ("echorep", "Echo Repeats", 4.0f);
    unit ("echomix", "Echo Mix", 0.3f);
    knob ("lid", "Lid", 10.0f);
    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabtype", 1 }, "Cab Type",
                                                         StringArray { "Original EL712", "2\" Mini", "5\" Pig", "6\"", "8\"", "10\"", "12\"", "IR" }, 0));
    onoff ("roomon", "Room", true);
    unit ("roommix", "Room Mix", 0.2f);
    unit ("roomsize", "Room Size", 0.5f);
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
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "lowslope", 1 }, "Low Cut Slope", StringArray { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct" }, 1));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "highslope", 1 }, "High Cut Slope", StringArray { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct" }, 1));
    // advanced mode: six-band dynamic EQ at the end of the chain
    onoff ("eqon", "EQ", false);
    db ("limgain", "Limiter Gain", 0.0f, 18.0f, 0.0f);
    db ("limceil", "Limiter Ceiling", -12.0f, 0.0f, -0.3f);
    {
        NormalisableRange<float> rr (5.0f, 1000.0f, 1.0f); rr.setSkewForCentre (100.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "limrel", 1 }, "Limiter Release", rr, 80.0f,
            AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
    }
    onoff ("limauto", "Limiter Auto Release", false);
    onoff ("limsoft", "Limiter Soft Clip", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "limmode", 1 }, "Limiter Mode", StringArray { "Limiter", "Clipper" }, 0));
    unit ("limsoftness", "Clipper Softness", 0.5f);
    {
        const float fDef[] { 90.0f, 250.0f, 600.0f, 1500.0f, 3500.0f, 9000.0f };
        const int tDef[] { 0, 1, 1, 1, 1, 2 };
        for (int b = 0; b < decade::DynamicEq::kBands; ++b)
        {
            const String n = "EQ " + String (b + 1) + " ";
            p.push_back (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "on"), 1 }, n + "On", true));
            p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "type"), 1 }, n + "Type", StringArray { "Low Shelf", "Peak", "High Shelf" }, tDef[b]));
            NormalisableRange<float> fr (20.0f, 20000.0f, 1.0f); fr.setSkewForCentre (630.0f);
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "freq"), 1 }, n + "Freq", fr, fDef[b],
                AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
                { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; })));
            auto dbp = [&] (const char* what, const String& name, float lo, float hi, float def)
            {
                p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, what), 1 }, n + name, NormalisableRange<float> (lo, hi, 0.1f), def,
                    AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
            };
            dbp ("gain", "Gain", -18.0f, 18.0f, 0.0f);
            NormalisableRange<float> qr (0.3f, 8.0f, 0.01f); qr.setSkewForCentre (1.0f);
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "q"), 1 }, n + "Q", qr, 0.9f));
        }
    }
    return { p.begin(), p.end() };
}

G257Processor::G257Processor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pGateOn = P ("gateon"); pGateThr = P ("gatethr");
    pVolume = P ("volume"); pTape = P ("tape"); pTapeRec = P ("taperec"); pTapeWow = P ("tapewow"); pTapeHiss = P ("tapehiss");
    pEchoOn = P ("echoon"); pEchoTime = P ("echotime"); pEchoRep = P ("echorep"); pEchoMix = P ("echomix");
    pLid = P ("lid"); pCabOn = P ("cabon"); pCabType = P ("cabtype");
    pRoomOn = P ("roomon"); pRoomMix = P ("roommix"); pRoomSize = P ("roomsize");
    pLimit = P ("limiton"); pHQ = P ("hq"); pLowCut = P ("lowcut"); pHighCut = P ("highcut");
    pEqOn = P ("eqon"); pLowSlope = P ("lowslope"); pHighSlope = P ("highslope"); pBoost = P ("boost");
    pLimGain = P ("limgain"); pLimCeil = P ("limceil"); pLimRel = P ("limrel"); pLimAuto = P ("limauto"); pLimSoft = P ("limsoft");
    pLimMode = P ("limmode"); pLimSoftness = P ("limsoftness");
    for (int b = 0; b < decade::DynamicEq::kBands; ++b)
    {
        auto g = [&] (const char* w) { return apvts.getRawParameterValue (bandId (b, w)); };
        pBand[b] = { g ("on"), g ("type"), g ("freq"), g ("gain"), g ("q") };
    }
}

int G257Processor::getNumPrograms() { return (int) presets().size(); }
const juce::String G257Processor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void G257Processor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool G257Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void G257Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    tunerFeed.prepare (sampleRate);
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    os2.reset(); os2.initProcessing ((size_t) kChunk);
    os4.reset(); os4.initProcessing ((size_t) kChunk);
    amp[0].prepare (sampleRate * 2.0);
    amp[1].prepare (sampleRate * 4.0);
    const int l2 = (int) std::round (os2.getLatencyInSamples()), l4 = (int) std::round (os4.getLatencyInSamples());
    latMax = juce::jmax (l2, l4);
    padSamples[0] = latMax - l2; padSamples[1] = latMax - l4;
    latPad.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    latPad.setMaximumDelayInSamples (juce::jmax (8, latMax + 4));
    lastQ = -1;

    sVolume.reset (sampleRate, 0.05); sVolume.setCurrentAndTargetValue (pVolume->load() / 100.0f);
    for (auto* s : { &sInGain, &sOutGain, &sRoomMix, &sRoomGain, &sCabGain, &sEchoMix }) s->reset (sampleRate, 0.03);
    sCabGain.setCurrentAndTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setCurrentAndTargetValue (pRoomMix->load());
    sRoomGain.setCurrentAndTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sEchoMix.setCurrentAndTargetValue (pEchoOn->load() > 0.5f ? 1.0f : 0.0f);
    tapeGain = pTape->load() > 0.5f ? 1.0f : 0.0f;

    speaker.prepare (sampleRate);
    pig.prepare (sampleRate);
    lidFilter.prepare (sampleRate);
    lidFilter.setLid (pLid->load() / 10.0);
    mini.prepare (sampleRate);
    cab.prepare (sampleRate);
    echo.prepare (sampleRate);
    irBuf.allocate ((size_t) maxBlock, true);
    convolution.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
    if (irFile.existsAsFile() && ! irLoaded) loadImpulseResponse (irFile);

    gate.prepare (sampleRate);
    room.prepare (sampleRate);
    roomTail = echoTail = 0;
    cuts.prepare (sampleRate);
    limiter.prepare (sampleRate);
    sBoost.reset (sampleRate, 0.05); sBoost.setCurrentAndTargetValue (pBoost->load());
    boost.prepare (sampleRate); boost.setBoostDb (pBoost->load()); boostWasOn = false;
    dcBlock.setLowPass (sampleRate, 10.0); dcBlock.reset();
    mono.setSize (1, maxBlock);
    preBuf.setSize (1, maxBlock);
    eq.prepare (sampleRate);

    setLatencySamples (latMax + convolution.getLatency() + limiter.latency());
}

void G257Processor::loadImpulseResponse (const juce::File& file)
{
    if (! file.existsAsFile()) return;
    irFile = file;
    if (! decade::loadCabIR (convolution, file)) return;
    irLoaded = true;
}

void G257Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    tunerFeed.push (buffer, numIn);
    if (numSamples > mono.getNumSamples()) { mono.setSize (1, numSamples); preBuf.setSize (1, numSamples); irBuf.allocate ((size_t) numSamples, true); }

    sCabGain.setTargetValue (pCabOn->load() > 0.5f ? 1.0f : 0.0f);
    const int cabType = juce::jlimit (0, (int) cabIR, (int) pCabType->load());
    if (cabType >= cab6 && cabType <= cab12) cab.setSize (cabType - cab6);
    sVolume.setTargetValue (pVolume->load() / 100.0f);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sRoomMix.setTargetValue (pRoomMix->load());
    sRoomGain.setTargetValue (pRoomOn->load() > 0.5f ? 1.0f : 0.0f);
    sEchoMix.setTargetValue (pEchoOn->load() > 0.5f ? 1.0f : 0.0f);
    lidFilter.setLid (pLid->load() / 10.0);
    room.setSize (pRoomSize->load());
    gate.setThresholdDb (pGateThr->load());
    const bool gateOn = pGateOn->load() > 0.5f;
    const bool tapeOn = pTape->load() > 0.5f;
    {
        decade::TapeMachine::Params tp;
        tp.rec = pTapeRec->load() / 10.0; tp.wow = pTapeWow->load() / 10.0; tp.hiss = pTapeHiss->load() / 10.0;
        amp[0].tape.set (tp); amp[1].tape.set (tp);
        decade::TapeEcho::Params ep;
        ep.timeMs = pEchoTime->load(); ep.repeats = pEchoRep->load() / 10.0; ep.mix = pEchoMix->load(); ep.wow = 0.3;
        echo.set (ep);
    }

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

    // 2x while playing, 4x in HQ and on export; the shorter oversampler is padded so the latency never moves
    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;
    if (q != lastQ) { amp[q].reset(); latPad.reset(); lastQ = q; }
    auto& A = amp[q];
    auto& os = q == 1 ? os4 : os2;
    const float fadeStep = (float) kChunk / (float) (0.04 * sr);

    float inPeak = 0.0f, eyePeak = 0.0f, tapePeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        sVolume.skip (juce::jmax (0, n - 1));
        A.pre.setVolume (sVolume.getNextValue());

        float* x = m + start;
        sBoost.setTargetValue (pBoost->load());
        sBoost.skip (juce::jmax (0, n - 1));
        const double boostDb = sBoost.getNextValue();
        const bool boostOn = boostDb > 0.05 || boostWasOn;
        if (boostOn) boost.setBoostDb (boostDb);
        if (boostDb <= 0.05 && boostWasOn) boost.reset();
        boostWasOn = boostDb > 0.05;
        for (int i = 0; i < n; ++i)
        {
            double v = x[i] * sInGain.getNextValue();
            preBuf.getWritePointer (0)[start + i] = (float) v;
            inPeak = juce::jmax (inPeak, (float) std::abs (v));
            if (gateOn) v = gate.process (v);
            if (boostOn) v = boost.process (v);
            x[i] = (float) v;
        }
        const float t0 = tapeGain;
        tapeGain = tapeOn ? juce::jmin (1.0f, tapeGain + fadeStep) : juce::jmax (0.0f, tapeGain - fadeStep);

        float* chans[] = { x };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        auto up = os.processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int un = (int) up.getNumSamples();
        for (int i = 0; i < un; ++i)
        {
            const float tg = t0 + (tapeGain - t0) * (float) (i + 1) / (float) un;
            double v = A.pre.process (u[i] * kVoltsPerFS);
            if (tg > 0.0f)
            {
                const double tin = v / kTapeRef;
                tapePeak = juce::jmax (tapePeak, (float) std::abs (tin));
                const double t = A.tape.process (tin) * kTapeRef;
                v = tg * t + (1.0f - tg) * v;
            }
            eyePeak = juce::jmax (eyePeak, (float) std::abs (v));
            u[i] = (float) A.power.process (v);
        }
        os.processSamplesDown (block);
        for (int i = 0; i < n; ++i)
        {
            latPad.pushSample (0, x[i]);
            const float d = latPad.popSample (0, (float) padSamples[q]);
            x[i] = (float) (dcBlock.highPass (d) * kSpeakerToFS);
        }
    }
    inLevel.store (inPeak);
    eye.store (juce::jlimit (0.0f, 1.0f, eyePeak / 14.0f));   // the eye closes about where the EL95 grid reaches its bias
    tapeLevel.store (tapePeak);
    supply.store ((float) A.power.supply());

    // ---- cabinet (crossfaded on/off; LID in front of every speaker and the IR)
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
        const bool noCab = cabType == cabIR;
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = noCab ? 0.0f : sCabGain.getNextValue();
            const double c = cabType == cabOriginal ? speaker.process (m[i])
                           : cabType == cabMini ? mini.process (m[i])
                           : cabType == cabPig ? pig.process (m[i]) : cab.process (m[i]);
            m[i] = (float) (g * lidFilter.process (c) + (1.0f - g) * m[i]);
        }
    }

    // ---- tape echo, ahead of the room
    for (int i = 0; i < numSamples; ++i)
    {
        const float e = sEchoMix.getNextValue();
        if (e > 0.0f || echoTail > 0)
        {
            const double y = echo.process (m[i]);
            m[i] = (float) (e * y + (1.0f - e) * m[i]);
            if (e > 0.0f) echoTail = (int) (6.0 * sr); else --echoTail;
        }
    }

    const bool limitOn = pLimit->load() > 0.5f;
    {
        decade::AdvLimiter::Params lp;
        lp.gainDb = pLimGain->load(); lp.ceilingDb = pLimCeil->load(); lp.releaseMs = pLimRel->load();
        lp.autoRelease = pLimAuto->load() > 0.5f; lp.softClip = pLimSoft->load() > 0.5f;
        lp.clipper = pLimMode->load() > 0.5f; lp.softness = pLimSoftness->load();
        limiter.set (lp);
    }
    cuts.set (pLowCut->load(), (int) pLowSlope->load(), pHighCut->load(), (int) pHighSlope->load());
    eq.setEnabled (pEqOn->load() > 0.5f);
    for (int b = 0; b < decade::DynamicEq::kBands; ++b)
    {
        decade::DynamicEq::Band bd;
        bd.on = pBand[b].on->load() > 0.5f; bd.type = (int) pBand[b].type->load(); bd.freq = pBand[b].freq->load();
        bd.gain = pBand[b].gain->load(); bd.q = pBand[b].q->load(); bd.range = 0.0;
        eq.setBand (b, bd);
    }
    const float* pre = preBuf.getReadPointer (0);
    int sw = scope.write.load();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        double wl = 0.0, wr = 0.0;
        const double mix = sRoomMix.getNextValue() * sRoomGain.getNextValue();
        if (mix > 0.0 || roomTail > 0) { room.process (m[i], wl, wr); if (mix <= 0.0) --roomTail; else roomTail = (int) (2.0 * sr); }
        const double g = sOutGain.getNextValue();
        const double dryPart = m[i] * (1.0 - 0.35 * mix);
        float l = (float) (g * cuts.process (dryPart + 1.1 * mix * wl, 0));
        float r = (float) (g * cuts.process (dryPart + 1.1 * mix * wr, 1));
        eq.process (l, r);
        limiter.process (l, r, limitOn);
        scope.pre[(size_t) sw] = pre[i]; scope.post[(size_t) sw] = 0.5f * (l + r);
        sw = (sw + 1) & (kScopeSize - 1);
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = l; buffer.getWritePointer (1)[i] = r; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = 0.5f * (l + r);
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }
    scope.write.store (sw);
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    outLevel.store (peak);
    limitGR.store (limiter.gainReduction());
    tunerFeed.applyMute (buffer);
}

void G257Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    state.setProperty ("irPath", irFile.getFullPathName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void G257Processor::setStateInformation (const void* data, int sizeInBytes)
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

juce::AudioProcessorEditor* G257Processor::createEditor() { return new G257Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new G257Processor(); }
