#include "SixProcessor.h"
#include "SixEditor.h"

using namespace juce;

namespace
{
constexpr double kOut = 34.0;                                             // the voice board's level to full scale: a chord of six near the top
const double kArpBeats[] { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 }; // 1/4 1/8 1/8T 1/16 1/16T 1/32

using Values = std::vector<std::pair<const char*, float>>;
struct Preset { const char* name; Values values; std::vector<fx::PedalRow::On> pedals {}; std::vector<int> order {}; };
enum { off = 0, saw, pulse, both };                                       // the two buttons of each oscillator
const Values& rest()        // FREE with everything the instrument never had asleep
{
    static const Values v {
        { "awave", saw }, { "afoot", 1 }, { "awidth", 0 }, { "alevel", 10 }, { "apwm", 0 }, { "alfo", 1 }, { "abend", 1 },
        { "bwave", saw }, { "bfoot", 1 }, { "bwidth", 0 }, { "blevel", 10 }, { "bpwm", 0 }, { "blfo", 1 }, { "bbend", 1 },
        { "tune", 0 }, { "coarse", 0 }, { "fine", 6 }, { "noise", 0 }, { "cutoff", 7 }, { "reso", 0 }, { "track", 5 }, { "envamt", 3 }, { "lfo3vcf", 0 },
        { "speed12", 5 }, { "depth12", 0 }, { "speed3", 4 }, { "depth3", 0 }, { "shape3", 0 }, { "wheel12", 1 }, { "wheel3", 0 },
        { "attack", 1 }, { "decay", 6 }, { "sustain", 7 }, { "release", 4 }, { "envto", 2 }, { "vellevel", 1 }, { "velattack", 0 }, { "bendrange", 2 },
        { "second", 0 }, { "attack2", 1 }, { "decay2", 6 }, { "sustain2", 3 }, { "release2", 4 }, { "voices", 1 }, { "unison", 0 }, { "detune", 3 }, { "spread", 0 }, { "vintage", 2 },
        { "arp", 0 }, { "arprate", 3 }, { "arpoct", 0 }, { "arpgate", 50 }, { "hold", 0 }, { "volume", 0 }, { "echosync", 3 } };
    return v;
}
const std::vector<Preset>& presets()
{
    using namespace fx;
    static const std::vector<Preset> p {
        { "Free", { { "volume", -2 } } },
        { "Six Of One", { { "voices", 0 }, { "volume", -2.5f }, { "bfoot", 1 }, { "fine", 9 }, { "cutoff", 5.6f }, { "envamt", 4 }, { "attack", 5 }, { "decay", 7.5f }, { "sustain", 6 }, { "release", 7 }, { "spread", 6 } } },
        { "Half A Dozen Of The Other", { { "volume", -4 }, { "unison", 1 }, { "detune", 5 }, { "fine", 9 }, { "cutoff", 5.6f }, { "envamt", 4 }, { "attack", 5 }, { "decay", 7.5f }, { "sustain", 6 }, { "release", 7 }, { "spread", 9 } } },
        { "Adriatic Brass", { { "fine", 7 }, { "cutoff", 4.4f }, { "envamt", 5.5f }, { "attack", 4.6f }, { "decay", 7 }, { "sustain", 6 }, { "release", 4.5f }, { "reso", 1 } } },
        { "Opening Night", { { "volume", -4 }, { "awave", both }, { "bwave", saw }, { "bfoot", 0 }, { "fine", 8 }, { "cutoff", 3.8f }, { "envamt", 6 }, { "attack", 5.4f }, { "decay", 8 }, { "sustain", 7 }, { "release", 6 }, { "spread", 5 } }, { { surf, { 5, 4, 5 }, { 0 } } } },
        { "Second Balcony", { { "volume", -5 }, { "awave", pulse }, { "bwave", pulse }, { "awidth", 2 }, { "bwidth", 3 }, { "apwm", 1 }, { "bpwm", 1 }, { "depth3", 5.5f }, { "speed3", 3.6f }, { "fine", 10 }, { "cutoff", 5.8f }, { "envamt", 2 }, { "attack", 7.6f }, { "decay", 8 }, { "sustain", 8 }, { "release", 8.4f }, { "spread", 8 } }, { { surf, { 6, 5, 5 }, { 0 } } } },
        { "Velvet Curtain", { { "volume", -3.5f }, { "awave", saw }, { "bwave", pulse }, { "bpwm", 1 }, { "bwidth", 2 }, { "depth3", 5 }, { "speed3", 3 }, { "depth12", 1.4f }, { "speed12", 5.2f }, { "fine", 12 }, { "cutoff", 5 }, { "envamt", 2.5f }, { "attack", 7 }, { "decay", 8 }, { "sustain", 7 }, { "release", 8 }, { "spread", 8 } }, { { tide, { 6, 1, 4 } } } },
        { "Strings Attached", { { "bfoot", 2 }, { "blevel", 6.3f }, { "depth12", 1.6f }, { "speed12", 5.4f }, { "fine", 7 }, { "cutoff", 6.6f }, { "envamt", 1 }, { "attack", 6 }, { "sustain", 9 }, { "release", 6.8f }, { "spread", 7 } }, { { lover, { 3, 6, 2 } } } },
        { "Prompter's Organ", { { "volume", -6 }, { "awave", pulse }, { "bwave", pulse }, { "bfoot", 2 }, { "afoot", 0 }, { "fine", 3 }, { "cutoff", 6 }, { "envamt", 0 }, { "envto", 1 }, { "vellevel", 0 } }, { { tide, { 8, 4, 3 } } } },
        { "Cloakroom Keys", { { "volume", -1 }, { "awave", pulse }, { "awidth", 5 }, { "bwave", saw }, { "blevel", 5 }, { "cutoff", 5 }, { "envamt", 5 }, { "attack", 0 }, { "decay", 7.4f }, { "sustain", 1.5f }, { "release", 5 }, { "track", 8 } } },
        { "Tight Shoes Funk", { { "volume", 8 }, { "awave", both }, { "awidth", 4 }, { "bwave", off }, { "cutoff", 3.8f }, { "reso", 5.5f }, { "envamt", 6 }, { "attack", 0 }, { "decay", 5.4f }, { "sustain", 1 }, { "release", 3 } } },
        { "Orchestra Pit Bass", { { "volume", 6 }, { "afoot", 0 }, { "bfoot", 0 }, { "bwave", pulse }, { "fine", 5 }, { "cutoff", 3 }, { "reso", 3 }, { "envamt", 5 }, { "attack", 0 }, { "decay", 6 }, { "sustain", 3 }, { "release", 3 }, { "unison", 1 }, { "detune", 2 } } },
        { "Fat Lady Sings", { { "volume", 7 }, { "unison", 4 }, { "detune", 6 }, { "bfoot", 0 }, { "cutoff", 5.6f }, { "reso", 2 }, { "envamt", 4 }, { "decay", 7 }, { "spread", 8 }, { "depth12", 1.2f } }, { { champ, { 5, 4, 5 } } } },
        { "Glass Slipper", { { "volume", 3 }, { "awave", pulse }, { "awidth", 7 }, { "afoot", 2 }, { "bwave", saw }, { "bfoot", 1 }, { "coarse", 7 }, { "blevel", 4 }, { "cutoff", 5 }, { "envamt", 5.5f }, { "attack", 0 }, { "decay", 7 }, { "sustain", 0 }, { "release", 7 }, { "track", 10 }, { "spread", 9 } }, { { champ, { 6, 4, 5 } }, { surf, { 5, 5, 6 }, { 0 } } } },
        { "Whistling Is Bad Luck", { { "volume", 5 }, { "awave", off }, { "bwave", off }, { "noise", 2.5f }, { "cutoff", 5 }, { "reso", 8.6f }, { "track", 10 }, { "envamt", 0 }, { "attack", 5 }, { "sustain", 10 }, { "release", 6 }, { "spread", 6 } }, { { champ, { 6, 5, 6 } } } },
        { "Six Little Steps", { { "volume", 8 }, { "arp", 1 }, { "arpoct", 1 }, { "awave", both }, { "bfoot", 0 }, { "cutoff", 4 }, { "reso", 4 }, { "envamt", 5 }, { "attack", 0 }, { "decay", 5.6f }, { "sustain", 2 }, { "release", 4.5f }, { "spread", 9 } }, { { champ, { 6, 5, 5 } } } },
        { "Tram To Rimini", { { "volume", 5 }, { "arp", 3 }, { "arpoct", 1 }, { "arprate", 3 }, { "awave", pulse }, { "bwave", pulse }, { "awidth", 4 }, { "apwm", 1 }, { "depth3", 5 }, { "speed3", 2.5f }, { "cutoff", 5 }, { "reso", 3 }, { "envamt", 4 }, { "attack", 0 }, { "decay", 6 }, { "sustain", 2 }, { "release", 5 }, { "spread", 8 } }, { { lover, { 5, 5, 1.5f } }, { champ, { 5, 4, 5 } } } },
        { "Slow Applause", { { "volume", 2 }, { "second", 1 }, { "noise", 2 }, { "fine", 14 }, { "cutoff", 2.4f }, { "reso", 3.5f }, { "envamt", 6 }, { "attack", 5.6f }, { "sustain", 9 }, { "release", 8.6f }, { "attack2", 9.6f }, { "decay2", 9.4f }, { "sustain2", 4 }, { "release2", 9 }, { "spread", 9 } }, { { tide, { 7, 1, 4 } }, { surf, { 6, 5, 5 }, { 0 } } } },
        { "Harder You Hit", { { "volume", -3 }, { "velattack", 1 }, { "fine", 8 }, { "cutoff", 4.4f }, { "envamt", 5 }, { "attack", 8 }, { "decay", 7 }, { "sustain", 6 }, { "release", 6 }, { "spread", 5 } } },
        { "Stage Door Riot", { { "volume", 3 }, { "awave", both }, { "bwave", saw }, { "coarse", 7 }, { "cutoff", 5 }, { "reso", 4 }, { "envamt", 4 }, { "sustain", 8 } }, { { rat, { 4, 5, 3.5f } }, { surf, { 4, 3, 5 }, { 0 } } } },
        { "Nobody Home", { { "volume", 8 }, { "awave", saw }, { "bwave", off }, { "noise", 4 }, { "lfo3vcf", 1 }, { "shape3", 1 }, { "depth3", 5 }, { "speed3", 7 }, { "cutoff", 4 }, { "reso", 7.4f }, { "envamt", 2 }, { "attack", 6 }, { "release", 8 }, { "depth12", 4 }, { "speed12", 2 }, { "spread", 10 }, { "vintage", 10 } }, { { champ, { 7, 7, 7 } } } },
    };
    return p;
}
}

AudioProcessorValueTreeState::ParameterLayout SixProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const String& id, const String& name, float def)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def)); };
    auto onoff = [&] (const String& id, const String& name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const String& id, const String& name, StringArray items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto unit = [&] (const char* id, const char* name, float lo, float hi, float centre, float def, const char* u, int decimals)
    {
        NormalisableRange<float> r (lo, hi, 0.0f); if (centre > lo) r.setSkewForCentre (centre); const String s (u);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withLabel (s).withStringFromValueFunction ([s, decimals] (float v, int) { return ((s == "dB" || s == "st" || s == "ct") && v > 0 ? "+" : "") + String (v, decimals) + " " + s; })));
    };
    auto time = [&] (const String& id, const String& name, float def)     // the 2056's times, as its trimmer leaves them
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { const double s = 0.001 * std::pow (5800.0, 0.1 * v); return s < 0.1 ? String (1000.0 * s, s < 0.01 ? 1 : 0) + " ms" : String (s, 2) + " s"; })));
    };
    // ---- the instrument
    for (const String o : { "a", "b" })
    {
        const String n = o == "a" ? "A " : "B ";
        choice (o + "wave", n + "Waves", { "Off", "Saw", "Pulse", "Saw + Pulse" }, 1); choice (o + "foot", n + "Footage", { "16'", "8'", "4'" }, 1);
        knob (o + "width", n + "Pulse Width", 0); knob (o + "level", n + "Level", 10); onoff (o + "pwm", n + "PWM (LFO III)", false);
        onoff (o + "lfo", n + (o == "a" ? "Vibrato (LFO I)" : "Vibrato (LFO II)"), true); onoff (o + "bend", n + "Pitch Wheel", true);
    }
    unit ("tune", "Master Tune", -2.0f, 2.0f, 0, 0.0f, "st", 2); unit ("coarse", "B Coarse", 0.0f, 7.0f, 0, 0.0f, "st", 1); unit ("fine", "B Fine", -50.0f, 50.0f, 0, 6.0f, "ct", 1);
    knob ("noise", "Noise", 0); knob ("cutoff", "Cutoff", 7); knob ("reso", "Resonance", 0); knob ("track", "Key Track", 5); knob ("envamt", "ADSR Amount", 3); onoff ("lfo3vcf", "LFO III To VCF", false);
    knob ("speed12", "LFO I II Speed", 5); knob ("depth12", "LFO I II Depth", 0); knob ("speed3", "LFO III Speed", 4); knob ("depth3", "LFO III Depth", 0);
    choice ("shape3", "LFO III Shape", { "Triangle", "Square" }, 0); onoff ("wheel12", "Wheel To LFO I II", true); onoff ("wheel3", "Wheel To LFO III", false);
    time ("attack", "Attack", 1); time ("decay", "Decay", 6); knob ("sustain", "Sustain", 7); time ("release", "Release", 4);
    choice ("envto", "ADSR To", { "VCA", "VCF", "VCF + VCA" }, 2); onoff ("vellevel", "Velocity To Level", true); onoff ("velattack", "Velocity To Attack", false);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "bendrange", 1 }, "Bend Range", 1, 12, 2));
    unit ("volume", "Volume", -40.0f, 12.0f, 0, 0.0f, "dB", 1);
    // ---- what it never had
    onoff ("second", "Filter Envelope", false); time ("attack2", "Filter Attack", 1); time ("decay2", "Filter Decay", 6); knob ("sustain2", "Filter Sustain", 3); time ("release2", "Filter Release", 4);
    choice ("unison", "Unison", { "Off", "2", "3", "6", "12" }, 0); choice ("voices", "Voices", { "6", "12" }, 1); knob ("detune", "Unison Detune", 3); knob ("spread", "Spread", 0); knob ("vintage", "Vintage", 2);
    choice ("arp", "Arpeggiator", { "Off", "Up", "Down", "Up Down", "Random", "As Played" }, 0); choice ("arprate", "Arp Step", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3);
    choice ("arpoct", "Arp Octaves", { "1", "2", "3", "4" }, 0); unit ("arpgate", "Arp Gate", 10.0f, 100.0f, 0, 50.0f, "%", 0); onoff ("hold", "Arp Hold", false);
    onoff ("sync", "Host Sync", true); unit ("tempo", "Tempo", 40.0f, 300.0f, 0, 120.0f, "bpm", 1);
    onoff ("seq", "Sequencer", false); choice ("seqpat", "Seq Pattern", { "1", "2", "3", "4", "5", "6", "7", "8" }, 0); choice ("seqmode", "Seq Plays With", { "Keys", "Host" }, 0); onoff ("seqrun", "Seq Run", false);
    choice ("seqrate", "Seq Step", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3); unit ("seqgate", "Seq Gate", 10.0f, 100.0f, 0, 80.0f, "%", 0); unit ("seqswing", "Seq Swing", 50.0f, 75.0f, 0, 50.0f, "%", 0);
    fx::PedalRow::addParameters (p);
    // ---- ADVANCED
    onoff ("limiton", "Limiter", true);
    NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
    NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));
    decade::Advanced::addParameters (p);
    return { p.begin(), p.end() };
}

SixProcessor::SixProcessor()
    : PluginBase (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)), apvts (*this, nullptr, "PARAMS", createLayout())
{
    pA = { P ("awave"), P ("afoot"), P ("awidth"), P ("alevel"), P ("apwm"), P ("alfo"), P ("abend") }; pB = { P ("bwave"), P ("bfoot"), P ("bwidth"), P ("blevel"), P ("bpwm"), P ("blfo"), P ("bbend") };
    pE1 = { P ("attack"), P ("decay"), P ("sustain"), P ("release") }; pE2 = { P ("attack2"), P ("decay2"), P ("sustain2"), P ("release2") };
    pTune = P ("tune"); pCoarse = P ("coarse"); pFine = P ("fine"); pNoise = P ("noise"); pCut = P ("cutoff"); pRes = P ("reso"); pTrack = P ("track"); pAmt = P ("envamt"); pLfo3Vcf = P ("lfo3vcf");
    pSpeed12 = P ("speed12"); pDepth12 = P ("depth12"); pSpeed3 = P ("speed3"); pDepth3 = P ("depth3"); pShape3 = P ("shape3"); pWheel12 = P ("wheel12"); pWheel3 = P ("wheel3");
    pEnvTo = P ("envto"); pVelLev = P ("vellevel"); pVelAtt = P ("velattack"); pBendRange = P ("bendrange"); pSecond = P ("second"); pUnison = P ("unison"); pVoices = P ("voices"); pDetune = P ("detune"); pSpread = P ("spread"); pVintage = P ("vintage");
    pArp = P ("arp"); pArpRate = P ("arprate"); pArpOct = P ("arpoct"); pArpGate = P ("arpgate"); pHold = P ("hold"); pTempo = P ("tempo"); pSync = P ("sync"); pVol = P ("volume"); pLimit = P ("limiton");
    pSeq = P ("seq"); pSeqMode = P ("seqmode"); pSeqRate = P ("seqrate"); pSeqGate = P ("seqgate"); pSeqSwing = P ("seqswing"); pSeqRun = P ("seqrun"); for (int i = 0; i < seq::kPatterns; ++i) patterns[(size_t) i] = seq::factory (i);
    adv.bind (apvts); keys.reserve (128); latched.reserve (128);
    row.bind (apvts, *this); right.bind (apvts, *this);
    compare.save = [this] (ValueTree& t) { t.setProperty ("order", row.orderText(), nullptr); t.setProperty ("program", program, nullptr); t.setProperty ("seq", seqText(), nullptr); };
    compare.load = [this] (const ValueTree& t) { row.orderFrom (t["order"].toString()); program = t.getProperty ("program", 0); seqFrom (t["seq"].toString()); };
}

// ------------------------------------------------------------------ programs and state
int SixProcessor::getNumPrograms() { return (int) presets().size(); }
const String SixProcessor::getProgramName (int i) { return isPositiveAndBelow (i, getNumPrograms()) ? presets()[(size_t) i].name : ""; }
void SixProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, getNumPrograms())) return;
    program = i; auto v = rest(); const auto& q = presets()[(size_t) i];
    for (auto& [id, x] : q.values) for (auto& [id2, x2] : v) if (std::strcmp (id, id2) == 0) x2 = x;
    for (auto& [id, x] : v) if (auto* k = apvts.getParameter (id)) k->setValueNotifyingHost (k->convertTo0to1 (x));
    row.apply (q.pedals, q.order);
}
void SixProcessor::getStateInformation (MemoryBlock& mb)
{
    auto s = apvts.copyState(); s.setProperty ("stateVersion", zurra::kStateVersion, nullptr); s.setProperty ("program", program, nullptr); s.setProperty ("order", row.orderText(), nullptr); s.setProperty ("seq", seqText(), nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, mb);
}
void SixProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) if (xml->hasTagName (apvts.state.getType()))
    { auto s = ValueTree::fromXml (*xml); apvts.replaceState (s); program = s.getProperty ("program", 0); row.orderFrom (s["order"].toString()); seqFrom (s["seq"].toString()); }
}
String SixProcessor::seqText() const { StringArray a; for (int i = 0; i < seq::kPatterns; ++i) a.add (pattern (i).toText()); return a.joinIntoString ("|"); }
void SixProcessor::seqFrom (const String& text) { const auto a = StringArray::fromTokens (text, "|", ""); if (a.size() == seq::kPatterns) for (int i = 0; i < seq::kPatterns; ++i) setPattern (i, seq::Pattern::fromText (a[i])); }

// a pattern to a track of the host, and the other way round
File SixProcessor::exportMidi (int which) const
{
    const auto p = pattern (which); MidiMessageSequence line; const double step = 480.0 * seq::kBeats[(int) pSeqRate->load()], gate = 0.01 * pSeqGate->load();
    for (int i = 0; i < p.count; ++i)
    {
        const auto& n = p.notes[(size_t) i]; if (n.start >= p.length) continue; const double from = n.start * step, to = jmin (n.start + n.length, p.length) * step - (1.0 - gate) * step;
        line.addEvent (MidiMessage::noteOn (1, n.key, (uint8) n.vel), from); line.addEvent (MidiMessage::noteOff (1, n.key), to);
    }
    line.updateMatchedPairs(); line.addEvent (MidiMessage::endOfTrack(), p.length * step);
    MidiFile file; file.setTicksPerQuarterNote (480); file.addTrack (line); const auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("2SIX pattern " + String (which + 1) + ".mid"); f.deleteFile(); FileOutputStream out (f); if (out.openedOk()) file.writeTo (out); return f;
}
bool SixProcessor::importMidi (int which, const File& f)
{
    FileInputStream in (f); MidiFile file; if (! in.openedOk() || ! file.readFrom (in) || file.getTimeFormat() <= 0) return false;
    seq::Pattern p; const double step = file.getTimeFormat() * seq::kBeats[(int) pSeqRate->load()]; int end = 0;
    for (int t = 0; t < file.getNumTracks(); ++t)
    {
        MidiMessageSequence line (*file.getTrack (t)); line.updateMatchedPairs();
        for (auto* e : line)
        {
            if (! e->message.isNoteOn() || e->message.getChannel() == 10) continue; const int from = roundToInt (e->message.getTimeStamp() / step); if (from >= seq::kSteps) continue;
            const double to = e->noteOffObject != nullptr ? e->noteOffObject->message.getTimeStamp() / step : from + 1.0; const int length = jlimit (1, seq::kSteps - from, roundToInt (to) - from); p.put ({ e->message.getNoteNumber(), from, length, e->message.getVelocity() }); end = jmax (end, from + length);
        }
    }
    if (p.count == 0) return false;
    p.length = jmin (seq::kSteps, (end + 15) / 16 * 16); setPattern (which, p); return true;
}
bool SixProcessor::nextKey (int& note, int& vel)
{
    const auto r = typed.read (1); if (r.blockSize1 + r.blockSize2 == 0) return false; std::tie (note, vel) = typedKeys[(size_t) (r.blockSize1 > 0 ? r.startIndex1 : r.startIndex2)]; return true;
}

// ------------------------------------------------------------------ audio
bool SixProcessor::isBusesLayoutSupported (const BusesLayout& l) const { return l.getMainOutputChannelSet() == AudioChannelSet::stereo() || l.getMainOutputChannelSet() == AudioChannelSet::mono(); }

void SixProcessor::prepareDsp (double rate, int)
{
    sr = rate;
    os = std::make_unique<dsp::Oversampling<float>> (2, kOrder, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true); os->initProcessing (kChunk);
    osRate = rate * (double) os->getOversamplingFactor(); synth.prepare (osRate); row.prepare (osRate); right.prepare (osRate);
    adv.prepare (rate); wide.setSize (2, kChunk); sVol.reset (rate, 0.03); sVol.setCurrentAndTargetValue (pVol->load() <= -39.9f ? 0.0f : Decibels::decibelsToGain (pVol->load()));
    sBend.reset (rate / kChunk, 0.008); sWheel.reset (rate / kChunk, 0.02); sBend.setCurrentAndTargetValue (0.0f); sWheel.setCurrentAndTargetValue (0.0f); wideFade = 0.0f; fresh = true;
    keys.clear(); latched.clear(); taken = pedalDown = false; startOver = true; ringing.fill ({}); seqCount = -1; seqRuns = false; nowStep.store (-1); sounding = -1; offIn = -1.0; lastCount = -1; freeBeat = 0.0; keyboard.reset();
    setLatencySamples (roundToInt (os->getLatencyInSamples()) + adv.latency());
}

void SixProcessor::type (int note, int vel) { if (! recording.load()) return; const auto w = typed.write (1); if (w.blockSize1 + w.blockSize2 > 0) typedKeys[(size_t) (w.blockSize1 > 0 ? w.startIndex1 : w.startIndex2)] = { note, vel }; }
void SixProcessor::keyOn (int note, float vel)
{
    const bool first = keys.empty(); type (note, jmax (1, roundToInt (127.0f * vel)));
    keys.erase (std::remove_if (keys.begin(), keys.end(), [note] (const Held& h) { return h.note == note; }), keys.end()); if (keys.size() < 128) keys.push_back ({ note, vel });
    if (! taken) { synth.noteOn (note, vel); return; }
    if (first) { const bool was = ! latched.empty(); latched.clear(); if (! was) startOver = true; }                       // HOLD: the next chord takes the place of the last
    latched.erase (std::remove_if (latched.begin(), latched.end(), [note] (const Held& h) { return h.note == note; }), latched.end()); if (latched.size() < 128) latched.push_back ({ note, vel });
}
void SixProcessor::keyOff (int note)
{
    keys.erase (std::remove_if (keys.begin(), keys.end(), [note] (const Held& h) { return h.note == note; }), keys.end());
    type (note, 0); if (! taken) synth.noteOff (note);
}
void SixProcessor::handle (const MidiMessage& m)
{
    if (m.isNoteOn()) keyOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) keyOff (m.getNoteNumber());
    else if (m.isPitchWheel()) sBend.setTargetValue ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isController() && m.getControllerNumber() == 1) sWheel.setTargetValue ((float) m.getControllerValue() / 127.0f);
    else if (m.isSustainPedalOn()) { pedalDown = true; if (! taken) synth.sustain (true); }
    else if (m.isSustainPedalOff()) { pedalDown = false; if (! taken) synth.sustain (false); }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) { keys.clear(); latched.clear(); arpStop(); seqStop(); synth.allOff(); }
}

void SixProcessor::arpStop() { if (sounding >= 0) synth.noteOff (sounding); sounding = -1; offIn = -1.0; startOver = true; }
void SixProcessor::arpStep()
{
    const auto& from = pHold->load() > 0.5f || pedalDown ? latched : keys;
    if (sounding >= 0) { synth.noteOff (sounding); sounding = -1; }
    offIn = -1.0; if (from.empty()) { startOver = true; return; }
    std::array<Held, 128> line; int n = jmin (128, (int) from.size()); std::copy (from.begin(), from.begin() + n, line.begin());
    const int mode = (int) pArp->load(), total = n * (1 + (int) pArpOct->load());
    if (mode != 5) std::sort (line.begin(), line.begin() + n, [] (const Held& a, const Held& b) { return a.note < b.note; });
    if (startOver) { arpAt = mode == 2 ? total - 1 : 0; arpDir = 1; startOver = false; }
    else if (mode == 2) arpAt = arpAt <= 0 ? total - 1 : jmin (arpAt, total) - 1;
    else if (mode == 3) { if (arpAt >= total - 1) arpDir = -1; if (arpAt <= 0) arpDir = 1; arpAt = jlimit (0, total - 1, arpAt + arpDir); }
    else if (mode == 4) { const int last = arpAt; arpAt = rng.nextInt (total); if (arpAt == last && total > 1) arpAt = (arpAt + 1) % total; }
    else arpAt = (arpAt + 1) % total;
    arpAt = jlimit (0, total - 1, arpAt);
    const auto& k = line[(size_t) (arpAt % n)]; int note = k.note + 12 * (arpAt / n); while (note > 127) note -= 12;
    synth.noteOn (note, k.vel); sounding = note; const float g = 0.01f * pArpGate->load(); offIn = g >= 0.995f ? -1.0 : jmax (1.0, stepSamples * g);
}

// ---- the sequencer: a step's notes come in, each with the time it has left
void SixProcessor::seqStop() { for (auto& r : ringing) if (r.note >= 0) { synth.noteOff (r.note); r.note = -1; } nowStep.store (-1); seqCount = -1; }
void SixProcessor::seqStep (int step, int shift)
{
    const double gate = 0.01 * pSeqGate->load();
    for (int i = 0; i < playing.count; ++i)
    {
        const auto& n = playing.notes[(size_t) i]; if (n.start != step) continue; const int key = n.key + shift; if (! isPositiveAndBelow (key, 128)) continue;
        Ringing* place = nullptr; for (auto& r : ringing) { if (r.note == key) { place = &r; synth.noteOff (key); break; } if (r.note < 0 && place == nullptr) place = &r; }
        if (place == nullptr) continue; synth.noteOn (key, (float) n.vel / 127.0f); *place = { key, jmax (1.0, seqSamples * (jmin (n.length, playing.length - n.start) - 1.0 + jmin (gate, 0.98))) };
    }
    nowStep.store (step);
}

void SixProcessor::readKnobs()
{
    auto k = [] (std::atomic<float>* v) { return v->load() * 0.1; }; auto on = [] (std::atomic<float>* v) { return v->load() > 0.5f; };
    auto osc = [&] (const OscP& o, decade::SixVoices::Params::Osc& q)
    { const int w = (int) o.wave->load(); q.saw = (w & 1) != 0; q.pulse = (w & 2) != 0; q.foot = (int) o.foot->load(); q.width = k (o.width); q.level = k (o.level); q.pwm = on (o.pwm); q.lfo = on (o.lfo); q.bend = on (o.bend); };
    auto env = [&] (const EnvP& e, decade::SixVoices::Env& q) { q = { k (e.a), k (e.d), k (e.s), k (e.r) }; };
    osc (pA, want.a); osc (pB, want.b); env (pE1, want.env); env (pE2, want.env2);
    want.tune = pTune->load(); want.coarse = pCoarse->load(); want.fine = 0.01 * pFine->load(); want.noise = k (pNoise); want.cutoff = k (pCut); want.reso = k (pRes); want.track = k (pTrack); want.envAmt = k (pAmt);
    want.lfo3Vcf = on (pLfo3Vcf); want.speed12 = k (pSpeed12); want.depth12 = k (pDepth12); want.speed3 = k (pSpeed3); want.depth3 = k (pDepth3); want.square3 = on (pShape3); want.wheel12 = on (pWheel12); want.wheel3 = on (pWheel3);
    want.envTo = (int) pEnvTo->load(); want.velLevel = on (pVelLev); want.velAttack = on (pVelAtt); want.bendRange = pBendRange->load(); want.second = on (pSecond);
    static constexpr int voices[] { 1, 2, 3, 6, 12 }; want.voices = pVoices->load() > 0.5f ? 12 : 6; want.unison = voices[jlimit (0, 4, (int) pUnison->load())]; want.detune = k (pDetune); want.spread = k (pSpread); want.vintage = k (pVintage);
}

void SixProcessor::render (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals nd; const int total = buffer.getNumSamples(), outs = getTotalNumOutputChannels();
    keyboard.processNextMidiBuffer (midi, 0, total, true);

    if (handMoved.exchange (false)) { sBend.setTargetValue (handBend.load()); sWheel.setTargetValue (handMod.load()); }

    // ---- the clock of the arpeggiator
    const bool sync = pSync->load() > 0.5f, arp = pArp->load() > 0.5f; double bpm = pTempo->load(), ppq = 0.0; bool host = false;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition()) if (sync)
    { if (auto b = pos->getBpm()) bpm = jlimit (20.0, 400.0, *b); if (auto q = pos->getPpqPosition()) { ppq = *q; host = pos->getIsPlaying(); } }
    const double beats = kArpBeats[jlimit (0, 5, (int) pArpRate->load())], perSample = bpm / 60.0 / sr; stepSamples = beats / perSample;
    const bool seqOn = pSeq->load() > 0.5f && ! recording.load(), byKeys = seqOn && pSeqMode->load() < 0.5f, arpRuns = arp && ! byKeys && ! recording.load(), take = arpRuns || byKeys;      // who has the keys
    const double seqBeats = seq::kBeats[jlimit (0, 5, (int) pSeqRate->load())], swing = 0.02 * pSeqSwing->load() - 1.0; seqSamples = seqBeats / perSample;
    if (const int which = chosen(), version = seqVersion.load(); which != playingIndex || version != playingVersion) if (const SpinLock::ScopedTryLockType l (seqLock); l.isLocked()) { playing = patterns[(size_t) which]; playingIndex = which; playingVersion = version; }
    if (take != taken || arpRuns != arping) { arpStop(); seqStop(); synth.allOff(); if (take && ! taken) latched = keys; taken = take; arping = arpRuns; if (! take) for (auto& h : keys) synth.noteOn (h.note, h.vel); }
    readKnobs(); if (right.getOrder() != row.getOrder()) right.setOrder (row.getOrder());
    sVol.setTargetValue (pVol->load() <= -39.9f ? 0.0f : Decibels::decibelsToGain (pVol->load())); const bool limit = pLimit->load() > 0.5f, open = want.spread > 0.001 && outs >= 2; adv.update();
    const int factor = (int) os->getOversamplingFactor(); auto it = midi.cbegin(); float peak = 0.0f;
    for (int start = 0; start < total; start += kChunk)
    {
        const int n = jmin (kChunk, total - start); const double glide = fresh ? 1.0 : 1.0 - std::exp (-n / (0.006 * sr)); fresh = false;
        auto next = want; auto near = [&] (double decade::SixVoices::Params::* m) { next.*m = now.*m + glide * (want.*m - now.*m); };
        using V = decade::SixVoices::Params; for (auto m : { &V::tune, &V::coarse, &V::fine, &V::noise, &V::cutoff, &V::reso, &V::track, &V::envAmt, &V::depth12, &V::depth3, &V::detune, &V::spread, &V::vintage }) near (m);
        next.a.width = now.a.width + glide * (want.a.width - now.a.width); next.b.width = now.b.width + glide * (want.b.width - now.b.width);
        next.a.level = now.a.level + glide * (want.a.level - now.a.level); next.b.level = now.b.level + glide * (want.b.level - now.b.level);
        now = next; synth.set (now); synth.setBend (sBend.getNextValue()); synth.setWheel (sWheel.getNextValue());

        wide.clear(); dsp::AudioBlock<float> block (wide.getArrayOfWritePointers(), 2, (size_t) n); auto up = os->processSamplesUp (block); float* l = up.getChannelPointer (0); float* r = up.getChannelPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const int pos = start + i;
            for (; it != midi.cend() && (*it).samplePosition <= pos; ++it) handle ((*it).getMessage());
            if (arping)
            {
                if (offIn > 0.0 && (offIn -= 1.0) <= 0.0) { if (sounding >= 0) synth.noteOff (sounding); sounding = -1; offIn = -1.0; }
                const bool waiting = startOver && ! (pHold->load() > 0.5f || pedalDown ? latched : keys).empty();
                if (! host && waiting) { freeBeat = 0.0; lastCount = -1; }                       // on its own it starts with the hand
                const double beat = host ? ppq + pos * perSample : freeBeat; if (! host) freeBeat += perSample;
                if (const auto count = (int64) std::floor (beat / beats + 1.0e-9); count != lastCount) { lastCount = count; arpStep(); }
            }
            for (auto& r : ringing) if (r.note >= 0 && (r.left -= 1.0) <= 0.0) { synth.noteOff (r.note); r.note = -1; }
            const auto& held = pHold->load() > 0.5f || pedalDown ? latched : keys; const bool runs = seqOn && (byKeys ? ! held.empty() : host || pSeqRun->load() > 0.5f);
            if (runs != seqRuns) { seqRuns = runs; seqStop(); seqBeat = 0.0; }
            if (runs)
            {
                const double at = (host ? ppq + pos * perSample : seqBeat) / seqBeats + 1.0e-9; seqBeat += perSample; auto count = (int64) std::floor (at); if ((count & 1) != 0 && at - (double) count < swing) --count;
                if (count != seqCount) { const bool begins = seqCount < 0; seqCount = count; if (! begins || ! host || at - (double) count < 0.1) seqStep ((int) (((count % playing.length) + playing.length) % playing.length), byKeys ? held.back().note - seq::kRoot : 0); }
            }
            for (int j = 0; j < factor; ++j) { double a, b; synth.process (a, b); l[i * factor + j] = (float) (kOut * a); r[i * factor + j] = (float) (kOut * b); }
        }
        // one row while the voices are in the middle; two, a few milliseconds one into the other, when they open
        const int m = n * factor; const float from = wideFade; wideFade = jlimit (0.0f, 1.0f, wideFade + (open ? 1.0f : -1.0f) * (float) (n / (0.02 * sr)));
        if (from > 0.0f || wideFade > 0.0f)
        {
            row.process (l, m, bpm); right.process (r, m, bpm);
            for (int i = 0; i < m; ++i) { const float g = from + (wideFade - from) * (float) i / (float) m; r[i] = l[i] + g * (r[i] - l[i]); }
        }
        else { row.process (l, m, bpm); std::copy (l, l + m, r); }
        os->processSamplesDown (block);
        const auto* wl = wide.getReadPointer (0); const auto* wr = wide.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const double g = sVol.getNextValue(); float fl = (float) (g * adv.cut (wl[i], 0)), fr = (float) (g * adv.cut (wr[i], 1)); adv.finish (fl, fr, limit, 0.5f * (wl[i] + wr[i]));
            if (outs >= 2) { buffer.setSample (0, start + i, fl); buffer.setSample (1, start + i, fr); } else if (outs == 1) buffer.setSample (0, start + i, 0.5f * (fl + fr));
            peak = jmax (peak, std::abs (fl), std::abs (fr));
        }
    }
    for (; it != midi.cend(); ++it) handle ((*it).getMessage());
    shownBend.store (sBend.getTargetValue()); shownMod.store (sWheel.getTargetValue()); adv.endBlock(); outLevel.store (peak); limitGR.store (adv.gainReduction());
    for (int i = 0; i < decade::SixVoices::kVoices; ++i) lamps[(size_t) i].store (synth.level (i)); for (int i = 0; i < 3; ++i) lfoLamps[(size_t) i].store ((float) synth.lfoValue (i));
}

AudioProcessorEditor* SixProcessor::createEditor() { return new SixEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SixProcessor(); }
