#include "Tk46Processor.h"
#include "Tk46Editor.h"

namespace
{
    constexpr double kMicVolts = 0.05;      // MIC: 0 dBFS = 50 mV at the EF86 grid
    constexpr double kRadioVolts = 0.008;   // RADIO: through the input divider, about -16 dB
    constexpr double kTapeRef = 0.25;       // 0 VU on the tape = -12 dBFS

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Warm Tracks",        { {"preon",1},{"preinput",0},{"drive",5},{"tone",5},{"boost",0},{"bias",0.5f},{"tapeon",1},{"speed",1},{"head",0},{"tapebias",0.5f},{"wow",0.2f},{"flutter",0.1f},{"hiss",0.1f},{"echoon",0} } },
            { "Vocal Glue",         { {"preon",1},{"preinput",1},{"drive",6},{"tone",5.6f},{"boost",0},{"bias",0.5f},{"tapeon",1},{"speed",2},{"head",0},{"tapebias",0.55f},{"wow",0.1f},{"flutter",0.08f},{"hiss",0.05f},{"echoon",0} } },
            { "Drum Crush",         { {"preon",1},{"preinput",0},{"drive",9},{"tone",5.5f},{"boost",9},{"bias",0.75f},{"tapeon",1},{"speed",1},{"tapebias",0.35f},{"wow",0.1f},{"flutter",0.1f},{"hiss",0.1f},{"echoon",0} } },
            { "Bright 19",          { {"preon",1},{"preinput",1},{"drive",4},{"tone",6.2f},{"tapeon",1},{"speed",2},{"head",0},{"tapebias",0.45f},{"wow",0.08f},{"flutter",0.05f},{"hiss",0.05f},{"echoon",0} } },
            { "Lo-Fi 4 3/4",        { {"preon",1},{"preinput",0},{"drive",6.5f},{"tone",4.2f},{"tapeon",1},{"speed",0},{"head",1},{"tapebias",0.65f},{"wow",0.55f},{"flutter",0.35f},{"hiss",0.45f},{"echoon",0} } },
            { "Into the Amp",       { {"preon",1},{"preinput",0},{"drive",8},{"tone",6},{"boost",18},{"bias",0.85f},{"level",-3},{"tapeon",0},{"echoon",0} } },
            { "Slap 1/8",           { {"preon",1},{"drive",5},{"tapeon",1},{"speed",1},{"echoon",1},{"echomode",0},{"echodiv",4},{"feedback",0.12f},{"echomix",0.3f},{"echoout",0},{"echolow",120},{"echohigh",5000},{"wear",0.25f} } },
            { "Dotted 1/8 Stereo",  { {"preon",1},{"drive",5},{"tapeon",1},{"echoon",1},{"echomode",0},{"echodiv",3},{"feedback",0.38f},{"spread",0.25f},{"echomix",0.25f},{"echoout",1},{"echolow",150},{"echohigh",4500},{"wear",0.3f} } },
            { "Ping-Pong 1/4",      { {"preon",1},{"drive",4},{"tapeon",1},{"echoon",1},{"echomode",0},{"echodiv",2},{"feedback",0.5f},{"echomix",0.28f},{"echoout",2},{"echolow",200},{"echohigh",3800},{"wear",0.35f} } },
            { "Dub Throw 1/2",      { {"preon",1},{"drive",6},{"tapeon",1},{"speed",0},{"echoon",1},{"echomode",0},{"echodiv",1},{"feedback",0.82f},{"echomix",0.35f},{"echoout",1},{"spread",0.1f},{"echolow",300},{"echohigh",2200},{"wear",0.6f} } },
            { "Tired Reel Echo",    { {"preon",1},{"drive",6},{"tapeon",1},{"speed",0},{"head",1},{"wow",0.6f},{"flutter",0.4f},{"hiss",0.35f},{"echoon",1},{"echomode",1},{"echoms",280},{"feedback",0.55f},{"echomix",0.3f},{"echoout",0},{"echolow",180},{"echohigh",2800},{"wear",0.8f} } },
        };
        return p;
    }
}

const juce::StringArray& Tk46Processor::divisionNames()
{
    static const juce::StringArray n { "1/1", "1/2", "1/4", "1/8 dotted", "1/8", "1/8 triplet", "1/16" };
    return n;
}

double Tk46Processor::divisionBeats (int i)
{
    static const double b[] { 4.0, 2.0, 1.0, 0.75, 0.5, 1.0 / 3.0, 0.25 };
    return b[juce::jlimit (0, 6, i)];
}

juce::AudioProcessorValueTreeState::ParameterLayout Tk46Processor::createLayout()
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
    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    {
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def));
    };
    auto hz = [&] (const char* id, const char* name, float lo, float hi, float centre, float def)
    {
        NormalisableRange<float> r (lo, hi, 1.0f); r.setSkewForCentre (centre);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; })));
    };
    auto trim = [&] (const char* id, const char* name, const char* lo, const char* hi)
    {
        const String l (lo), h (hi);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([l, h] (float v, int)
            {
                const int d = roundToInt ((v - 0.5f) * 200.0f);
                return std::abs (d) < 3 ? String ("NORM") : (d < 0 ? l : h) + " " + String (std::abs (d)) + "%";
            })));
    };

    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
    onoff ("hq", "HQ", false);
    hz ("lowcut", "Low Cut", 20.0f, 400.0f, 80.0f, 20.0f);
    hz ("highcut", "High Cut", 1500.0f, 20000.0f, 6000.0f, 20000.0f);

    // PREAMP
    onoff ("preon", "Preamp", true);
    choice ("preinput", "Preamp Input", { "MIC", "RADIO" }, 0);
    knob ("drive", "Drive", 5.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "tone", 1 }, "Tone", NormalisableRange<float> (0.0f, 10.0f, 0.01f), 5.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        { const float d = (float) decade::Tk46Tone::tiltDb (v / 10.0); return (d > 0.05f ? "+" : "") + String (d, 1) + " dB"; })));
    db ("boost", "Boost", 0.0f, 24.0f, 0.0f);
    trim ("bias", "Tube Bias", "COLD", "HOT");
    db ("level", "Preamp Level", -12.0f, 12.0f, 0.0f);

    // TAPE
    onoff ("tapeon", "Tape", true);
    choice ("speed", "Tape Speed", { "4.75 cm/s", "9.5 cm/s", "19 cm/s" }, 1);
    choice ("head", "Playback Head", { "REPRO", "SYNC" }, 0);
    trim ("tapebias", "Tape Bias", "UNDER", "OVER");
    unit ("wow", "Wow", 0.3f);
    unit ("flutter", "Flutter", 0.15f);
    unit ("hiss", "Hiss", 0.2f);

    // ECHO
    onoff ("echoon", "Echo", false);
    choice ("echomode", "Echo Mode", { "SYNC", "MS" }, 0);
    choice ("echodiv", "Echo Division", divisionNames(), 3);
    {
        NormalisableRange<float> t (20.0f, 4000.0f, 1.0f); t.setSkewForCentre (400.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "echoms", 1 }, "Echo Time", t, 375.0f,
            AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
    }
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "feedback", 1 }, "Feedback", NormalisableRange<float> (0.0f, 1.1f, 0.001f), 0.38f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "spread", 1 }, "Spread", NormalisableRange<float> (-0.5f, 0.5f, 0.001f), 0.25f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int)
        { const int d = roundToInt (v * 100.0f); return (d > 0 ? "+" : "") + String (d) + " %"; })));
    unit ("wear", "Wear", 0.3f);
    hz ("echolow", "Echo Low Cut", 20.0f, 1000.0f, 150.0f, 150.0f);
    hz ("echohigh", "Echo High Cut", 1000.0f, 16000.0f, 4500.0f, 4500.0f);
    unit ("echomix", "Echo Mix", 0.25f);
    choice ("echoout", "Echo Output", { "MONO", "STEREO", "PING" }, 1);

    decade::Advanced::addParameters (p);
    return { p.begin(), p.end() };
}

Tk46Processor::Tk46Processor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pLimit = P ("limiton"); pHQ = P ("hq");
    pPreOn = P ("preon"); pInput = P ("preinput"); pDrive = P ("drive"); pTone = P ("tone"); pBoost = P ("boost"); pBias = P ("bias"); pLevel = P ("level");
    pTapeOn = P ("tapeon"); pSpeed = P ("speed"); pHead = P ("head"); pTapeBias = P ("tapebias"); pWow = P ("wow"); pFlutter = P ("flutter"); pHiss = P ("hiss");
    pEchoOn = P ("echoon"); pEchoMode = P ("echomode"); pEchoDiv = P ("echodiv"); pEchoMs = P ("echoms"); pFeedback = P ("feedback");
    pSpread = P ("spread"); pWear = P ("wear"); pLowCut = P ("echolow"); pHighCut = P ("echohigh"); pEchoMix = P ("echomix"); pEchoOut = P ("echoout");
    adv.bind (apvts);
}

int Tk46Processor::getNumPrograms() { return (int) presets().size(); }
const juce::String Tk46Processor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void Tk46Processor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    // every preset starts from the defaults of the sections it touches
    for (auto* id : { "preon", "preinput", "drive", "tone", "boost", "bias", "level", "tapeon", "speed", "head", "tapebias", "wow", "flutter", "hiss",
                      "echoon", "echomode", "echodiv", "echoms", "feedback", "spread", "wear", "echolow", "echohigh", "echomix", "echoout" })
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->getDefaultValue());
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool Tk46Processor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void Tk46Processor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    tunerFeed.prepare (sampleRate);
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    os2.reset(); os2.initProcessing ((size_t) kChunk);
    os4.reset(); os4.initProcessing ((size_t) kChunk);
    amp[0].prepare (sampleRate * 2.0);
    amp[1].prepare (sampleRate * 4.0);
    const int l2 = (int) std::round (os2.getLatencyInSamples()), l4 = (int) std::round (os4.getLatencyInSamples());
    latMax = juce::jmax (l2, l4);
    padSamples[0] = latMax - l2; padSamples[1] = latMax - l4;
    latPad.prepare ({ sampleRate, (juce::uint32) maxBlock, 2 });
    latPad.setMaximumDelayInSamples (juce::jmax (8, latMax + 4));
    lastQ = -1;

    for (auto& t : tone) { t.prepare (sampleRate); t.set (pTone->load() / 10.0); }
    tape.prepare (sampleRate);
    for (auto& d : tapeBypass) d.prepare ((int) std::ceil (tape.latencySamples()) + 8);
    echo.prepare (sampleRate);
    for (auto& d : dcBlock) { d.setLowPass (sampleRate, 8.0); d.reset(); }
    echoTail = 0;

    for (auto* s : { &sInGain, &sOutGain, &sLevel, &sMix }) s->reset (sampleRate, 0.03);
    for (auto* s : { &sDrive, &sBoost }) s->reset (sampleRate, 0.05);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sLevel.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pLevel->load()));
    sMix.setCurrentAndTargetValue (pEchoMix->load());
    sDrive.setCurrentAndTargetValue (pDrive->load() / 10.0f);
    sBoost.setCurrentAndTargetValue (pBoost->load());
    preGain = pPreOn->load() > 0.5f ? 1.0f : 0.0f;
    tapeGain = pTapeOn->load() > 0.5f ? 1.0f : 0.0f;
    echoGain = pEchoOn->load() > 0.5f ? 1.0f : 0.0f;

    adv.prepare (sampleRate);
    work.setSize (2, maxBlock);
    preBuf.setSize (1, maxBlock);

    setLatencySamples (latMax + (int) std::round (tape.latencySamples()) + adv.latency());
}

void Tk46Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    tunerFeed.push (buffer, numIn);
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > work.getNumSamples()) { work.setSize (2, numSamples); preBuf.setSize (1, numSamples); }

    // ---- parameters
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sLevel.setTargetValue (juce::Decibels::decibelsToGain (pLevel->load()));
    sMix.setTargetValue (pEchoMix->load());
    sDrive.setTargetValue (pDrive->load() / 10.0f);
    sBoost.setTargetValue (pBoost->load());
    for (auto& t : tone) t.set (pTone->load() / 10.0);
    const bool preOn = pPreOn->load() > 0.5f, tapeOn = pTapeOn->load() > 0.5f, echoOn = pEchoOn->load() > 0.5f;
    const double inVolts = pInput->load() > 0.5f ? kRadioVolts : kMicVolts;
    const double bias = pBias->load();

    {
        decade::Tk46Tape::Params tp;
        tp.speed = (int) pSpeed->load(); tp.head = (int) pHead->load(); tp.bias = pTapeBias->load();
        tp.wow = pWow->load(); tp.flutter = pFlutter->load(); tp.hiss = pHiss->load();
        // the record level pot drives the tape too (only when the record amp is in)
        tp.driveDb = preOn ? -4.0 + 10.0 * (pDrive->load() / 10.0) : 0.0;
        tape.set (tp);
    }
    {
        double bpm = 0.0;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
                if (auto b = pos->getBpm()) bpm = *b;
        hostBpm.store ((float) bpm);
        const bool syncMode = pEchoMode->load() < 0.5f;
        double ms = pEchoMs->load();
        if (syncMode) ms = 60000.0 / (bpm > 1.0 ? bpm : 120.0) * divisionBeats ((int) pEchoDiv->load());
        ms = juce::jlimit (5.0, decade::Tk46Echo::kMaxSeconds * 1000.0, ms);
        synced.store (syncMode && bpm > 1.0);
        echoMs.store ((float) ms);
        decade::Tk46Echo::Params ep;
        ep.timeMs = ms; ep.feedback = pFeedback->load(); ep.spread = pSpread->load(); ep.wear = pWear->load();
        ep.lowCut = pLowCut->load(); ep.highCut = pHighCut->load(); ep.output = (int) pEchoOut->load();
        echo.set (ep);
    }

    // ---- input (mono hosts: the one channel feeds both sides)
    float* L = work.getWritePointer (0);
    float* R = work.getWritePointer (1);
    float* pre = preBuf.getWritePointer (0);
    float inPeak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = sInGain.getNextValue();
        const float l = numIn > 0 ? buffer.getReadPointer (0)[i] : 0.0f;
        const float r = numIn > 1 ? buffer.getReadPointer (1)[i] : l;
        L[i] = l * g; R[i] = r * g;
        pre[i] = 0.5f * (L[i] + R[i]);
        inPeak = juce::jmax (inPeak, std::abs (L[i]), std::abs (R[i]));
    }

    // ---- preamp, oversampled (2x playing, 4x in HQ and on export; latency padded to the longest)
    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;
    if (q != lastQ) { amp[q].reset(); latPad.reset(); lastQ = q; }
    auto& A = amp[q];
    auto& os = q == 1 ? os4 : os2;
    const float fadeStep = (float) kChunk / (float) (0.04 * sr);
    float recPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        sDrive.skip (juce::jmax (0, n - 1)); sBoost.skip (juce::jmax (0, n - 1));
        const double drive = sDrive.getNextValue();
        const double vin = inVolts * juce::Decibels::decibelsToGain ((double) sBoost.getNextValue());
        for (auto& c : A.ch) c.set (drive, bias, vin);
        const double recScale = vin / inVolts;   // BOOST raises the record amp level but not the output

        const float p0 = preGain;
        preGain = preOn ? juce::jmin (1.0f, preGain + fadeStep) : juce::jmax (0.0f, preGain - fadeStep);
        float* chans[] = { L + start, R + start };
        juce::dsp::AudioBlock<float> block (chans, 2, (size_t) n);
        auto up = os.processSamplesUp (block);
        const int un = (int) up.getNumSamples();
        for (int c = 0; c < 2; ++c)
        {
            float* u = up.getChannelPointer ((size_t) c);
            for (int i = 0; i < un; ++i)
            {
                const float pg = p0 + (preGain - p0) * (float) (i + 1) / (float) un;
                if (pg > 0.0f)
                {
                    const double y = A.ch[c].process (u[i]);
                    recPeak = juce::jmax (recPeak, (float) std::abs (u[i] * recScale));
                    u[i] = (float) (pg * y + (1.0f - pg) * u[i]);
                }
            }
        }
        os.processSamplesDown (block);
        for (int i = 0; i < n; ++i)
            for (int c = 0; c < 2; ++c)
            {
                float* x = chans[c];
                latPad.pushSample (c, x[i]);
                x[i] = latPad.popSample (c, (float) padSamples[q]);
            }
    }
    recLevel.store (recPeak);

    // ---- tone and level (part of the preamp), tape, echo
    const float tStep = 1.0f / (float) (0.04 * sr);
    // saturation eats level: give back roughly what DRIVE and BOOST take on a full mix
    const double dr = pDrive->load() / 10.0;
    const double makeup = juce::Decibels::decibelsToGain (0.25 * pBoost->load() + 1.5 * dr * dr);
    for (int i = 0; i < numSamples; ++i)
    {
        const float pg = preGain;   // already settled for this block (crossfaded inside the oversampled loop)
        const float lv = sLevel.getNextValue();
        double l = L[i], r = R[i];
        if (pg > 0.0f)
        {
            const double tl = tone[0].process (l) * lv * makeup, tr = tone[1].process (r) * lv * makeup;
            l = pg * tl + (1.0f - pg) * l; r = pg * tr + (1.0f - pg) * r;
        }
        // tape: one transport for both tracks; switched off it is a plain delay of the same length
        tapeGain = tapeOn ? juce::jmin (1.0f, tapeGain + tStep) : juce::jmax (0.0f, tapeGain - tStep);
        tapeBypass[0].push (l); tapeBypass[1].push (r);
        const double dl = tapeBypass[0].read (tape.latencySamples()), dr = tapeBypass[1].read (tape.latencySamples());
        if (tapeGain > 0.0f)
        {
            double tl = l / kTapeRef, tr = r / kTapeRef;
            tape.process (tl, tr);
            l = tapeGain * tl * kTapeRef + (1.0f - tapeGain) * dl;
            r = tapeGain * tr * kTapeRef + (1.0f - tapeGain) * dr;
        }
        else { l = dl; r = dr; }
        l = dcBlock[0].highPass (l); r = dcBlock[1].highPass (r);

        // echo: wet added on top of the dry track, which dips a little as the mix goes up
        echoGain = echoOn ? juce::jmin (1.0f, echoGain + tStep) : juce::jmax (0.0f, echoGain - tStep);
        const float mix = sMix.getNextValue();
        if (echoGain > 0.0f || echoTail > 0)
        {
            double wl, wr;
            echo.process (l * echoGain, r * echoGain, wl, wr);
            const double dry = 1.0 - 0.25 * mix * echoGain;
            l = l * dry + 1.1 * mix * wl;
            r = r * dry + 1.1 * mix * wr;
            if (echoGain > 0.0f) echoTail = (int) (sr * 8.0); else --echoTail;
        }
        L[i] = (float) l; R[i] = (float) r;
    }

    // ---- output, ADVANCED (cuts, EQ, limiter / clipper)
    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const double g = sOutGain.getNextValue();
        float l = (float) (g * adv.cut (L[i], 0));
        float r = (float) (g * adv.cut (R[i], 1));
        adv.finish (l, r, limitOn, pre[i]);
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = l; buffer.getWritePointer (1)[i] = r; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = 0.5f * (l + r);
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }
    adv.endBlock();
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    inLevel.store (inPeak);
    outLevel.store (peak);
    limitGR.store (adv.gainReduction());
    tunerFeed.applyMute (buffer);
}

void Tk46Processor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void Tk46Processor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (state);
            currentProgram = (int) state.getProperty ("program", 0);
        }
}

juce::AudioProcessorEditor* Tk46Processor::createEditor() { return new Tk46Editor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Tk46Processor(); }
