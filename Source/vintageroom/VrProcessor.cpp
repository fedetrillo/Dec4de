#include "VrProcessor.h"
#include "VrEditor.h"

namespace
{
    constexpr double kMicVolts = 0.05;      // MIC: 0 dBFS from a condenser = 50 mV at the EF86 grid
    constexpr double kRadioVolts = 0.008;   // RADIO: through the input divider, about -16 dB

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Drum Room - Small 70s",   { {"character",0.15f},{"decay",0.6f},{"mix",0.35f},{"mictype",0},{"distance",1.4f},{"spread",0.43f},{"drive",5},{"ratio",1},{"compin",8},{"grit",0.45f} } },
            { "Drum Room - Medium",      { {"character",0.9f},{"decay",1.2f},{"mix",0.3f},{"mictype",1},{"distance",2.4f},{"height",1.6f},{"spread",0.52f},{"drive",4},{"ratio",0},{"compin",4} } },
            { "Drum Smash (All In)",     { {"character",0.3f},{"decay",0.7f},{"mix",0.4f},{"mictype",0},{"distance",1.8f},{"drive",7},{"ratio",4},{"compin",16},{"attack",400},{"release",180},{"grit",0.7f},{"compmix",0.8f} } },
            { "Snare Ribbon Crush",       { {"character",0.2f},{"decay",0.9f},{"mix",0.3f},{"mictype",2},{"distance",1.1f},{"drive",6.5f},{"ratio",3},{"compin",12},{"release",120},{"grit",0.6f},{"hidecay",0.8f} } },
            { "Guitar Amp in the Room",  { {"character",0.25f},{"decay",0.55f},{"mix",0.3f},{"cab",1},{"mictype",0},{"distance",0.9f},{"closemic",0.6f},{"spread",0.37f},{"drive",5.5f},{"ratio",0},{"compin",3} } },
            { "Guitar Room - Ribbons",   { {"character",0.7f},{"decay",0.9f},{"mix",0.35f},{"cab",1},{"mictype",3},{"distance",2.0f},{"spread",0.48f},{"drive",5},{"tone",5.5f},{"ratio",0},{"compin",2} } },
            { "Vocal Booth 70s",         { {"character",0.0f},{"size",0.2f},{"decay",0.35f},{"mix",0.2f},{"mictype",1},{"distance",0.8f},{"early",-3},{"drive",3.5f},{"ratio",0},{"compin",4},{"grit",0.2f} } },
            { "Medium Room - Wide",      { {"character",1.0f},{"size",0.8f},{"decay",1.5f},{"mix",0.3f},{"mictype",1},{"distance",5.5f},{"spread",0.8f},{"height",2.0f},{"diffusion",0.75f},{"drive",3},{"compon",0},{"width",1.3f} } },
            { "Mono Room Mic",           { {"character",0.4f},{"decay",0.7f},{"mix",0.3f},{"mictype",0},{"distance",1.6f},{"micmono",1},{"drive",6},{"ratio",3},{"compin",12},{"grit",0.6f} } },
            { "Radio in the Corner",     { {"character",0.3f},{"decay",0.6f},{"mix",0.4f},{"cab",2},{"push",4},{"mictype",2},{"distance",1.2f},{"drive",6},{"ratio",1},{"compin",8} } },
            { "Gated Drum Room",         { {"character",0.85f},{"size",0.7f},{"decay",1.8f},{"mix",0.45f},{"mictype",1},{"distance",4.0f},{"spread",0.6f},{"drive",5},{"ratio",3},{"compin",14},{"attack",60},{"release",90},{"grit",0.55f},{"gateon",1},{"gthresh",-18},{"ghold",140},{"grelease",60},{"grange",60} } },
            { "Clean Room (No Grit)",    { {"character",0.6f},{"decay",0.9f},{"mix",0.3f},{"mictype",1},{"distance",2.0f},{"preon",0},{"grit",0.0f},{"ratio",0},{"compin",0},{"compmix",0.6f} } },
        };
        return p;
    }

    const char* sectionIds[] { "mix", "character", "decay", "spkon", "cab", "push", "spktone", "aim",
                               "roomon", "size", "early", "diffusion", "predelay", "lodecay", "hidecay", "modes",
                               "micon", "mictype", "distance", "height", "spread", "closemic", "micmono",
                               "preon", "preinput", "drive", "tone", "bias", "level", "order",
                               "compon", "ratio", "compin", "compout", "attack", "release", "knee", "grit", "compmix", "schpf", "comppos", "width",
                               "gateon", "gkey", "gthresh", "ghold", "grelease", "grange" };
}

juce::AudioProcessorValueTreeState::ParameterLayout VrProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto flt = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, std::function<String (float)> txt, const char* label = "")
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withLabel (label).withStringFromValueFunction ([txt] (float v, int) { return txt (v); })));
    };
    auto skew = [] (float lo, float hi, float step, float centre) { NormalisableRange<float> r (lo, hi, step); r.setSkewForCentre (centre); return r; };
    auto dbTxt = [] (float v) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; };
    auto pct = [] (float v) { return String (roundToInt (v * 100.0f)) + " %"; };
    auto knob = [&] (const char* id, const char* name, float def)
    { flt (id, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def, [] (float v) { return String (v, 1); }); };
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def) { flt (id, name, NormalisableRange<float> (lo, hi, 0.1f), def, dbTxt, "dB"); };
    auto unit = [&] (const char* id, const char* name, float def) { flt (id, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def, pct); };
    auto onoff = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto hz = [&] (const char* id, const char* name, float lo, float hi, float centre, float def)
    {
        flt (id, name, skew (lo, hi, 1.0f, centre), def, [] (float v)
        { return v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; }, "Hz");
    };
    auto mult = [&] (const char* id, const char* name, float lo, float hi)
    { flt (id, name, skew (lo, hi, 0.01f, 1.0f), 1.0f, [] (float v) { return String (v, 2) + String (CharPointer_UTF8 ("\xc3\x97")); }); };

    // top bar + output (shared ids)
    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
    onoff ("hq", "HQ", false);
    hz ("lowcut", "Low Cut", 20.0f, 400.0f, 80.0f, 20.0f);
    hz ("highcut", "High Cut", 1500.0f, 20000.0f, 6000.0f, 20000.0f);

    // stage
    flt ("character", "Room Character", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.35f, [] (float v)
    {
        if (v < 0.02f) return String ("Small 70s");
        if (v > 0.98f) return String ("Medium");
        return String (v < 0.5f ? "Small 70s" : "Medium") + String (CharPointer_UTF8 (" \xc2\xb7 ")) + String (roundToInt (v * 100.0f)) + " %";
    });
    flt ("decay", "Decay", skew (0.15f, 4.0f, 0.01f, 0.8f), 0.8f, [] (float v) { return String (v, 2) + " s"; }, "s");
    unit ("mix", "Wet/Dry", 0.35f);
    choice ("meter", "Meter", { "GR", "OUT", "OFF" }, 0);

    // SPEAKER
    onoff ("spkon", "Speaker", true);
    choice ("cab", "Speaker Cabinet", { "MONITOR", "1x12", "RADIO" }, 0);
    db ("push", "Speaker Push", -12.0f, 12.0f, 0.0f);
    flt ("spktone", "Speaker Tone", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f, [] (float v)
    { const float d = (v - 0.5f) * 12.0f; return std::abs (d) < 0.15f ? String ("FLAT") : (d > 0 ? "+" : "") + String (d, 1) + " dB"; });
    flt ("aim", "Speaker Aim", NormalisableRange<float> (0.0f, 60.0f, 0.1f), 0.0f, [] (float v) { return String (roundToInt (v)) + String (CharPointer_UTF8 ("\xc2\xb0")); });

    // ROOM
    onoff ("roomon", "Room", true);
    unit ("size", "Room Size", 0.5f);
    db ("early", "Early Reflections", -18.0f, 6.0f, 0.0f);
    unit ("diffusion", "Diffusion", 0.55f);
    flt ("predelay", "Pre-Delay", skew (0.0f, 80.0f, 0.1f, 15.0f), 0.0f, [] (float v) { return String (roundToInt (v)) + " ms"; }, "ms");
    mult ("lodecay", "Low Decay", 0.5f, 2.0f);
    mult ("hidecay", "High Decay", 0.25f, 2.0f);
    unit ("modes", "Room Modes", 0.5f);

    // MICS
    onoff ("micon", "Mics", true);
    choice ("mictype", "Mic Type", { "DYNAMIC", "CONDENSER", "RIBBON 121", "RIBBON 4038" }, 0);
    flt ("distance", "Mic Distance", skew (0.3f, (float) kMaxDistance, 0.01f, 2.0f), 1.4f, [] (float v) { return String (v, 1) + " m"; }, "m");
    flt ("height", "Mic Height", NormalisableRange<float> (0.3f, 2.5f, 0.01f), 1.2f, [] (float v) { return String (v, 1) + " m"; }, "m");
    flt ("spread", "Mic Spread", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.41f, [] (float v)
    { return String (decade::VrRoom::spreadMetres (v), 1) + " m"; });
    flt ("closemic", "Close Mic", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.0f, [] (float v)
    { return v < 0.005f ? String ("OFF") : String (roundToInt (v * 100.0f)) + " %"; });
    onoff ("micmono", "Mics Mono", false);

    // TK46 PREAMP
    onoff ("preon", "Preamp", true);
    choice ("preinput", "Preamp Input", { "MIC", "RADIO" }, 0);
    knob ("drive", "Preamp Drive", 4.0f);
    flt ("tone", "Preamp Tone", NormalisableRange<float> (0.0f, 10.0f, 0.01f), 5.0f, [] (float v)
    { const float d = (float) decade::Tk46Tone::tiltDb (v / 10.0); return (d > 0.05f ? "+" : "") + String (d, 1) + " dB"; });
    flt ("bias", "Preamp Bias", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.5f, [] (float v)
    {
        const int d = roundToInt ((v - 0.5f) * 200.0f);
        return std::abs (d) < 3 ? String ("NORM") : String (d < 0 ? "COLD " : "HOT ") + String (std::abs (d)) + "%";
    });
    db ("level", "Preamp Level", -12.0f, 12.0f, 0.0f);
    choice ("order", "Preamp Order", { "BEFORE COMP", "AFTER COMP" }, 0);

    // FET COMPRESSOR
    onoff ("compon", "Compressor", true);
    choice ("ratio", "Ratio", { "4:1", "8:1", "12:1", "20:1", "ALL" }, 0);
    db ("compin", "Comp Input", -12.0f, 30.0f, 6.0f);
    db ("compout", "Comp Output", -18.0f, 18.0f, 0.0f);
    flt ("attack", "Attack", skew (20.0f, 800.0f, 1.0f, 200.0f), 250.0f, [] (float v)
    { return v < 1000.0f ? String (v / 1000.0f, v < 100.0f ? 3 : 2) + " ms" : String (v / 1000.0f, 1) + " ms"; }, "us");
    flt ("release", "Release", skew (50.0f, 1100.0f, 1.0f, 300.0f), 300.0f, [] (float v) { return String (roundToInt (v)) + " ms"; }, "ms");
    flt ("knee", "Knee", NormalisableRange<float> (0.0f, 1.0f, 0.001f), 0.3f, [] (float v)
    { return v < 0.15f ? String ("HARD") : (v > 0.85f ? String ("SOFT") : String (roundToInt (v * 100.0f)) + " %"); });
    unit ("grit", "Grit", 0.4f);
    unit ("compmix", "Comp Mix", 1.0f);
    choice ("schpf", "Side-chain HPF", { "OFF", "60 Hz", "100 Hz", "150 Hz", "250 Hz" }, 2);
    choice ("comppos", "Comp Position", { "ROOM FEED", "RETURN" }, 1);
    flt ("width", "Width", NormalisableRange<float> (0.0f, 2.0f, 0.001f), 1.0f, pct);

    // GATE (on the return, after the compressor)
    onoff ("gateon", "Gate", false);
    choice ("gkey", "Gate Key", { "DRY", "ROOM" }, 0);
    flt ("gthresh", "Gate Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -30.0f, [] (float v) { return String (v, 1) + " dB"; }, "dB");
    flt ("ghold", "Gate Hold", skew (0.0f, 500.0f, 1.0f, 100.0f), 80.0f, [] (float v) { return String (roundToInt (v)) + " ms"; }, "ms");
    flt ("grelease", "Gate Release", skew (5.0f, 1000.0f, 1.0f, 150.0f), 160.0f, [] (float v) { return String (roundToInt (v)) + " ms"; }, "ms");
    flt ("grange", "Gate Range", NormalisableRange<float> (0.0f, 80.0f, 0.1f), 40.0f, [] (float v) { return "-" + String (roundToInt (v)) + " dB"; }, "dB");

    decade::Advanced::addParameters (p);
    return { p.begin(), p.end() };
}

VrProcessor::VrProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pIn = P ("input"); pOut = P ("output"); pLimit = P ("limiton"); pHQ = P ("hq"); pMix = P ("mix"); pChar = P ("character"); pDecay = P ("decay");
    pSpkOn = P ("spkon"); pCab = P ("cab"); pPush = P ("push"); pSpkTone = P ("spktone"); pAim = P ("aim");
    pRoomOn = P ("roomon"); pSize = P ("size"); pEarly = P ("early"); pDiff = P ("diffusion"); pPreDly = P ("predelay");
    pLoDec = P ("lodecay"); pHiDec = P ("hidecay"); pModes = P ("modes");
    pMicOn = P ("micon"); pMicType = P ("mictype"); pDist = P ("distance"); pHeight = P ("height"); pSpread = P ("spread"); pClose = P ("closemic"); pMono = P ("micmono");
    pPreOn = P ("preon"); pPreIn = P ("preinput"); pDrive = P ("drive"); pTone = P ("tone"); pBias = P ("bias"); pLevel = P ("level"); pOrder = P ("order");
    pCompOn = P ("compon"); pRatio = P ("ratio"); pCompIn = P ("compin"); pCompOut = P ("compout"); pAttack = P ("attack"); pRelease = P ("release");
    pKnee = P ("knee"); pGrit = P ("grit"); pCompMix = P ("compmix"); pScHpf = P ("schpf"); pCompPos = P ("comppos"); pWidth = P ("width");
    pGateOn = P ("gateon"); pGKey = P ("gkey"); pGThr = P ("gthresh"); pGHold = P ("ghold"); pGRel = P ("grelease"); pGRange = P ("grange");
    adv.bind (apvts);
}

int VrProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String VrProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String();
}
void VrProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto* id : sectionIds)
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->getDefaultValue());
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}

bool VrProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto in = layouts.getMainInputChannelSet();
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    if (in != juce::AudioChannelSet::mono() && in != juce::AudioChannelSet::stereo()) return false;
    return true;
}

void VrProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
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
    dryPad.prepare ({ sampleRate, (juce::uint32) maxBlock, 2 });
    dryPad.setMaximumDelayInSamples (juce::jmax (8, latMax + 4));
    lastQ = -1;

    for (auto& t : tone) { t.prepare (sampleRate); t.set (pTone->load() / 10.0); }
    speaker.prepare (sampleRate);
    closeMic.prepare (sampleRate);
    lastMic = -1;
    comp.prepare (sampleRate);
    roomComp.prepare (sampleRate);
    gate.prepare (sampleRate);
    gateMix = pGateOn->load() > 0.5f ? 1.0f : 0.0f;
    for (auto& d : dcBlock) { d.setLowPass (sampleRate, 8.0); d.reset(); }

    for (auto* s : { &sInGain, &sOutGain, &sMix, &sLevel, &sWidth, &sClose }) s->reset (sampleRate, 0.03);
    for (auto* s : { &sDrive, &sChar, &sSize, &sDecay, &sDist, &sHeight, &sSpread, &sEarly }) s->reset (sampleRate, 0.08);
    sInGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sMix.setCurrentAndTargetValue (pMix->load());
    sLevel.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pLevel->load()));
    sWidth.setCurrentAndTargetValue (pWidth->load());
    sClose.setCurrentAndTargetValue (pClose->load());
    sDrive.setCurrentAndTargetValue (pDrive->load() / 10.0f);
    sChar.setCurrentAndTargetValue (pChar->load()); sSize.setCurrentAndTargetValue (pSize->load()); sDecay.setCurrentAndTargetValue (pDecay->load());
    sDist.setCurrentAndTargetValue (pDist->load()); sHeight.setCurrentAndTargetValue (pHeight->load()); sSpread.setCurrentAndTargetValue (pSpread->load());
    sEarly.setCurrentAndTargetValue (pEarly->load());
    preGain = pPreOn->load() > 0.5f ? 1.0f : 0.0f;
    compGain = pCompOn->load() > 0.5f ? 1.0f : 0.0f;
    spkGain = pSpkOn->load() > 0.5f ? 1.0f : 0.0f;

    room.prepare (sampleRate);
    wetNorm = wetNormT = 1.0;

    adv.prepare (sampleRate);
    work.setSize (2, maxBlock);
    dryBuf.setSize (2, maxBlock);
    preBuf.setSize (1, maxBlock);

    setLatencySamples (latMax + adv.latency());
}

void VrProcessor::runPreamp (float* L, float* R, int numSamples, bool preOn)
{
    const double inVolts = (pPreIn->load() > 0.5f ? kRadioVolts : kMicVolts)
                         * (pMicOn->load() > 0.5f ? decade::vr::dbToGain (decade::vr::micSpec ((int) pMicType->load()).sensDb) : 1.0);
    const double bias = pBias->load();
    const int q = (isNonRealtime() || pHQ->load() > 0.5f) ? 1 : 0;
    if (q != lastQ) { amp[q].reset(); latPad.reset(); lastQ = q; }
    auto& A = amp[q];
    auto& os = q == 1 ? os4 : os2;
    const float fadeStep = (float) kChunk / (float) (0.04 * sr);
    float recPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        sDrive.skip (juce::jmax (0, n - 1));
        const double drive = sDrive.getNextValue();
        for (auto& c : A.ch) c.set (drive, bias, inVolts);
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
                    recPeak = juce::jmax (recPeak, std::abs (u[i]));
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
    preLevel.store (recPeak * (float) (inVolts / kMicVolts));

    // TONE and LEVEL belong to the preamp; give back what DRIVE eats on a full signal
    const double dr = pDrive->load() / 10.0;
    const double makeup = juce::Decibels::decibelsToGain (1.5 * dr * dr);
    for (auto& t : tone) t.set (pTone->load() / 10.0);
    for (int i = 0; i < numSamples; ++i)
    {
        const float lv = sLevel.getNextValue();
        if (preGain > 0.0f)
        {
            const double tl = tone[0].process (L[i]) * lv * makeup, tr = tone[1].process (R[i]) * lv * makeup;
            L[i] = (float) (preGain * tl + (1.0f - preGain) * L[i]);
            R[i] = (float) (preGain * tr + (1.0f - preGain) * R[i]);
        }
    }
}

void VrProcessor::runComp (float* L, float* R, int numSamples, bool compOn)
{
    const float step = 1.0f / (float) (0.03 * sr);
    for (int i = 0; i < numSamples; ++i)
    {
        compGain = compOn ? juce::jmin (1.0f, compGain + step) : juce::jmax (0.0f, compGain - step);
        if (compGain <= 0.0f) continue;
        double l = L[i], r = R[i];
        comp.process (l, r);
        L[i] = (float) (compGain * l + (1.0f - compGain) * L[i]);
        R[i] = (float) (compGain * r + (1.0f - compGain) * R[i]);
    }
}

void VrProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    if (numSamples > work.getNumSamples()) { work.setSize (2, numSamples); dryBuf.setSize (2, numSamples); preBuf.setSize (1, numSamples); }

    // ---- parameters
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load()));
    sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sMix.setTargetValue (pMix->load());
    sLevel.setTargetValue (juce::Decibels::decibelsToGain (pLevel->load()));
    sWidth.setTargetValue (pWidth->load());
    sClose.setTargetValue (pClose->load());
    sDrive.setTargetValue (pDrive->load() / 10.0f);
    sChar.setTargetValue (pChar->load()); sSize.setTargetValue (pSize->load()); sDecay.setTargetValue (pDecay->load());
    sDist.setTargetValue (pDist->load()); sHeight.setTargetValue (pHeight->load()); sSpread.setTargetValue (pSpread->load());
    sEarly.setTargetValue (pEarly->load());

    const bool spkOn = pSpkOn->load() > 0.5f, micOn = pMicOn->load() > 0.5f, preOn = pPreOn->load() > 0.5f, compOn = pCompOn->load() > 0.5f;
    const bool compInRoom = pCompPos->load() < 0.5f;
    const int micType = micOn ? (int) pMicType->load() : decade::vr::omniFlat;
    {
        decade::vr::VrSpeaker::Params sp;
        sp.cab = (int) pCab->load(); sp.pushDb = pPush->load(); sp.tone = pSpkTone->load(); sp.aimDeg = pAim->load(); sp.on = true;
        speaker.set (sp);
        decade::vr::VrFetComp::Params cp;
        cp.inDb = pCompIn->load(); cp.outDb = pCompOut->load(); cp.ratio = (int) pRatio->load();
        cp.attackUs = pAttack->load(); cp.releaseMs = pRelease->load(); cp.knee = pKnee->load(); cp.grit = pGrit->load();
        cp.mix = pCompMix->load(); cp.scHpf = (int) pScHpf->load();
        comp.set (cp);
        roomComp.set (cp);
        decade::vr::VrGate::Params gp;
        gp.threshDb = pGThr->load(); gp.holdMs = pGHold->load(); gp.releaseMs = pGRel->load(); gp.rangeDb = pGRange->load();
        gate.set (gp);
        if (micType != lastMic)
        {
            lastMic = micType;
            closeMic.set (micType);
            proxShelf.setLowShelf (sr, 150.0, decade::vr::micSpec (micType).proxDb, 0.7);
        }
    }

    // ---- input, dry copy, mono feed for the speaker
    float* L = work.getWritePointer (0);
    float* R = work.getWritePointer (1);
    float* pre = preBuf.getWritePointer (0);
    float inPeak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = sInGain.getNextValue();
        const float rawL = numIn > 0 ? buffer.getReadPointer (0)[i] : 0.0f;
        const float rawR = numIn > 1 ? buffer.getReadPointer (1)[i] : rawL;
        const float l = rawL * g, r = rawR * g;
        dryBuf.setSample (0, i, l); dryBuf.setSample (1, i, r);
        pre[i] = 0.5f * (l + r);
        inPeak = juce::jmax (inPeak, std::abs (l), std::abs (r));
    }

    // ---- speaker -> room -> mics (the room is re-aimed every 32 samples from the smoothed controls)
    const float spkStep = 1.0f / (float) (0.03 * sr);
    const bool mono = pMono->load() > 0.5f;
    float wetPk = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        for (auto* s : { &sChar, &sSize, &sDecay, &sDist, &sHeight, &sSpread, &sEarly }) s->skip (juce::jmax (0, n - 1));
        decade::VrRoom::Params rp;
        rp.character = sChar.getNextValue(); rp.size = sSize.getNextValue(); rp.decay = sDecay.getNextValue();
        rp.micDist = sDist.getNextValue(); rp.micHeight = sHeight.getNextValue(); rp.micSpread = sSpread.getNextValue();
        rp.earlyDb = sEarly.getNextValue();
        rp.loMul = pLoDec->load(); rp.hiMul = pHiDec->load(); rp.diffusion = pDiff->load(); rp.preDelayMs = pPreDly->load();
        rp.modes = pModes->load(); rp.micType = micType; rp.roomOn = pRoomOn->load() > 0.5f; rp.cab = (int) pCab->load();
        room.set (rp);
        // keep the wet level steady whatever the room, distance and decay (the close mic rides on top)
        wetNormT = 1.4 / std::sqrt (juce::jmax (1e-6, room.wetEnergy()));
        const double kn = 1.0 - std::exp (-1.0 / (0.05 * sr));

        for (int i = start; i < start + n; ++i)
        {
            double m = pre[i];
            if (compInRoom)
            {
                compGain = compOn ? juce::jmin (1.0f, compGain + spkStep) : juce::jmax (0.0f, compGain - spkStep);
                if (compGain > 0.0f) { double a = m, b = m; roomComp.process (a, b); m = compGain * a + (1.0f - compGain) * m; }
            }
            spkGain = spkOn ? juce::jmin (1.0f, spkGain + spkStep) : juce::jmax (0.0f, spkGain - spkStep);
            const double s = spkGain > 0.0f ? spkGain * speaker.process (m) + (1.0f - spkGain) * m : m;
            double wl, wr;
            room.process (s, wl, wr);
            wetNorm += kn * (wetNormT - wetNorm);
            wl *= wetNorm; wr *= wetNorm;
            const float cl = sClose.getNextValue();
            if (cl > 0.0005f)
            {
                const double c = closeMic.process (proxShelf.process (s)) * 0.9 * cl;
                wl += c; wr += c;
            }
            if (mono) { const double mm = 0.5 * (wl + wr); wl = wr = mm; }
            L[i] = (float) wl; R[i] = (float) wr;
            wetPk = juce::jmax (wetPk, (float) std::abs (wl), (float) std::abs (wr));
        }
    }
    wetLevel.store (wetPk);

    // ---- the return: TK46 preamp and FET compressor, in the chosen order
    const bool preFirst = pOrder->load() < 0.5f;
    if (compInRoom)
    {
        runPreamp (L, R, numSamples, preOn);
        compGR.store (compOn ? (float) roomComp.gainReductionDb() : 0.0f);
    }
    else
    {
        if (preFirst) { runPreamp (L, R, numSamples, preOn); runComp (L, R, numSamples, compOn); }
        else          { runComp (L, R, numSamples, compOn); runPreamp (L, R, numSamples, preOn); }
        compGR.store (compOn ? (float) comp.gainReductionDb() : 0.0f);
    }

    // ---- width, wet / dry (dry delayed by the preamp's oversampling latency), output, ADVANCED
    const bool limitOn = pLimit->load() > 0.5f;
    const bool gateOn = pGateOn->load() > 0.5f, keyDry = pGKey->load() < 0.5f;
    const float gStep = 1.0f / (float) (0.02 * sr);
    bool gOpen = false;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        double wl = dcBlock[0].highPass (L[i]), wr = dcBlock[1].highPass (R[i]);
        for (int c = 0; c < 2; ++c) dryPad.pushSample (c, dryBuf.getSample (c, i));
        const double dl = dryPad.popSample (0, (float) latMax), drr = dryPad.popSample (1, (float) latMax);
        // gate after the compressor, keyed from the dry track or from the room
        gateMix = gateOn ? juce::jmin (1.0f, gateMix + gStep) : juce::jmax (0.0f, gateMix - gStep);
        {
            const double key = keyDry ? juce::jmax (std::abs (dl), std::abs (drr)) : juce::jmax (std::abs (wl), std::abs (wr));
            const double gg = gate.process (key);
            gOpen = gOpen || gate.isOpen();
            if (gateMix > 0.0f) { const double k = 1.0 - gateMix * (1.0 - gg); wl *= k; wr *= k; }
        }
        const double w = sWidth.getNextValue();
        const double mid = 0.5 * (wl + wr), side = 0.5 * (wl - wr) * w;
        wl = mid + side; wr = mid - side;
        const double mx = sMix.getNextValue();
        const double dg = std::cos (mx * juce::MathConstants<double>::halfPi), wg = std::sin (mx * juce::MathConstants<double>::halfPi);
        const double g = sOutGain.getNextValue();
        float l = (float) (g * adv.cut (dl * dg + wl * wg, 0));
        float r = (float) (g * adv.cut (drr * dg + wr * wg, 1));
        adv.finish (l, r, limitOn, pre[i]);
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = l; buffer.getWritePointer (1)[i] = r; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = 0.5f * (l + r);
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }
    adv.endBlock();
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);

    const auto& gm = room.geometry();
    geo.Lx = (float) gm.Lx; geo.Ly = (float) gm.Ly; geo.Lz = (float) gm.Lz; geo.sx = (float) gm.sx; geo.sy = (float) gm.sy;
    geo.mx = (float) gm.mx[0]; geo.my0 = (float) gm.my[0]; geo.my1 = (float) gm.my[1]; geo.mz = (float) gm.mz[0];
    auto keepMax = [] (std::atomic<float>& a, float v) { float c = a.load(); while (v > c && ! a.compare_exchange_weak (c, v)) {} };
    keepMax (inLevel, inPeak);
    keepMax (outLevel, peak);
    gateOpenFlag.store (gateOn && gOpen);
    limitGR.store (adv.gainReduction());
}

void VrProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void VrProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (state);
            currentProgram = (int) state.getProperty ("program", 0);
        }
}

juce::AudioProcessorEditor* VrProcessor::createEditor() { return new VrEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VrProcessor(); }
