#include "NatillaProcessor.h"
#include "NatillaEditor.h"

using namespace decade;

namespace
{
constexpr double kLoud = 0.34;      // one voice at full level, against full scale
struct Preset { const char* name; const char* code; std::vector<std::pair<const char*, float>> values; std::vector<fx::PedalRow::On> pedals {}; std::vector<int> order {}; };
const std::vector<std::pair<const char*, float>>& initPatch()
{
    static const std::vector<std::pair<const char*, float>> v {
        { "own", 255 }, { "octave", 1 }, { "tune", 0 }, { "volume", 0 }, { "keylevel", 0 }, { "balance", 0 }, { "voices", 0 }, { "glide", 0 }, { "velocity", 0 }, { "smooth", 0 }, { "twin", 0 }, { "twinint", 0 }, { "detune", 8 }, { "speaker", 0 }, { "battery", 0 },
        { "drumtune", 0 }, { "drumlen", 1 }, { "drumdrop", 0 }, { "drumfx", 0 }, { "arpmode", 0 }, { "arprate", 3 }, { "arpoct", 1 }, { "arpgate", 50 }, { "arpswing", 0 }, { "arplatch", 0 } };
    return v;
}
// the digits, and what of it is not the original's
const std::vector<Preset>& presets()
{
    static const std::vector<Preset> p {
        { "Piano 1981", "00453200", { { "keylevel", 2.7f } } }, { "Fantasy 1981", "10099630", { { "keylevel", -2 } } }, { "Violin 1981", "23099130", { { "keylevel", -0.5f } } }, { "Flute 1981", "33099130", { { "keylevel", -1.5f } } }, { "Guitar 1981", "41071200", { { "keylevel", 8 } } }, { "Horn 1981", "61079130", { { "keylevel", 4.5f } } }, { "Electro 1981", "70099924", { { "keylevel", 2.5f } } },
        // ---- its sounds with what it never had
        { "Custard Organ", "10099100", { { "keylevel", -6.5f }, { "voices", 3 }, { "twin", 6 }, { "detune", 7 }, { "smooth", 1 } }, { { fx::tide, { 4, 3, 5 } } } },
        { "Biscuit Piano", "00463300", { { "keylevel", -2 }, { "voices", 3 }, { "speaker", 6 }, { "velocity", 40 }, { "twin", 3 }, { "detune", 9 } } },
        { "Flute Quartet", "32099230", { { "keylevel", -8.5f }, { "voices", 2 }, { "twin", 7 }, { "detune", 11 }, { "smooth", 1 } }, { { fx::surf, { 5, 4, 5 }, { 0 } } } },
        { "String Machine", "25099400", { { "keylevel", -7.5f }, { "voices", 3 }, { "twin", 9 }, { "detune", 16 }, { "smooth", 1 } }, { { fx::lover, { 3, 4, 3 } }, { fx::surf, { 5, 5, 5 }, { 0 } } } },
        { "Toy Bass", "00362100", { { "keylevel", 3 }, { "octave", 0 }, { "speaker", 3 }, { "glide", 25 } }, { { fx::rat, { 3, 4, 4 } } } },
        { "Fifth Lead", "30088200", { { "keylevel", -4 }, { "twin", 8 }, { "twinint", 7 }, { "detune", 5 }, { "glide", 60 } }, { { fx::champ, { 6, 4, 4 } } } },
        { "Nasal Lead", "60099230", { { "keylevel", 0.7f }, { "octave", 2 }, { "glide", 40 }, { "twin", 6 }, { "detune", 12 } }, { { fx::champ, { 6, 4.5f, 4 } } } },
        { "Fuzz Guitar", "50083300", { { "keylevel", -2 }, { "octave", 2 } }, { { fx::foot, { 4, 5, 4 } } } },
        { "Chainsaw Toy", "20099200", { { "keylevel", 9 }, { "octave", 0 }, { "twin", 7 }, { "detune", 9 } }, { { fx::saw, { 3, 6, 5, 6 } } } },
        // ---- playing by itself
        { "Arcade", "00352100", { { "keylevel", -1.3f }, { "arpmode", 1 }, { "arprate", 5 }, { "arpoct", 2 }, { "arpgate", 70 }, { "arplatch", 0 } } },
        { "Custard Line", "10052100", { { "keylevel", 2.5f }, { "arpmode", 6 }, { "octave", 0 }, { "arpgate", 60 }, { "pattern", 1 }, { "speaker", 2 } }, { { fx::champ, { 6, 3.5f, 3.5f } } } },
        { "Pocket Sequence", "00352100", { { "keylevel", -1.5f }, { "arpmode", 6 }, { "octave", 0 }, { "arpgate", 45 }, { "pattern", 0 }, { "twin", 5 }, { "detune", 9 } }, { { fx::champ, { 6, 4, 4 } } } },
        { "Four Note Phaser", "30063200", { { "arpmode", 3 }, { "arprate", 3 }, { "arpoct", 2 }, { "arpgate", 60 }, { "voices", 2 } }, { { fx::tide, { 5, 5, 5 } }, { fx::champ, { 6, 4, 4 } }, { fx::surf, { 5, 4, 5 }, { 0 } } } },
        { "One Finger Tune", "33099130", { { "keylevel", -1 }, { "arpmode", 7 }, { "pattern", 7 } } },
        // ---- at the end of the drawer
        { "Flat Batteries", "10099340", { { "keylevel", -7 }, { "battery", 6 }, { "speaker", 7 }, { "voices", 1 } } },
        { "Last Minutes", "00463300", { { "battery", 9.5f }, { "speaker", 9 }, { "voices", 2 } } },
        { "Lost Toy", "33099450", { { "keylevel", -6.5f }, { "battery", 4 }, { "voices", 2 }, { "twin", 6 }, { "detune", 14 }, { "smooth", 1 }, { "speaker", 5 } }, { { fx::champ, { 8, 6, 5 } }, { fx::surf, { 5, 7, 5 }, { 0 } } } },
        { "Telephone Bell", "10099119", { { "keylevel", -6.5f }, { "octave", 2 }, { "voices", 1 }, { "twin", 8 }, { "twinint", 4 }, { "detune", 0 }, { "speaker", 8 } } },
        { "Homemade Wave", "A0463200", { { "keylevel", -0.5f }, { "own", 7479 }, { "voices", 3 }, { "twin", 4 }, { "detune", 8 } } },
    };
    return p;
}
const char* const kPatternText[] {
    "C C' G C A# C G C' C C' G C D# F G A#", "C . C C' . C D# . F . F F' . D# C A#,", "C E G C' E' C' G E A, C E A C' A E C", "C ~ G, . C ~ E . F ~ E . D ~ G, .",
    "C' B A G F E D C D E F G A B C' .", "C . C'! . D# . G . C . A#! . G . D# D", "C C'' G' C C'' D#' C G' C C'' F' C A#' G' D#' C'",
    "E D# E D# E B D C A, ~ . C, E, A, B, ~" };      // the last, for ONE KEY: everybody's first tune
}

const char* const NatillaProcessor::kDigit[kDigits] { "wave", "attack", "decay", "level", "time", "release", "vibrato", "tremolo" };
const char* NatillaProcessor::factoryCode (int w) { static const char* c[] { "00453200", "10099630", "23099130", "33099130", "41071200", "51071200", "61079130", "70099924", "80099914", "90099914" }; return c[juce::jlimit (0, 9, w)]; }
juce::String NatillaProcessor::code() const
{
    juce::String t; for (auto* id : kDigit) { const int v = juce::roundToInt (apvts.getRawParameterValue (id)->load()); t += v > 9 ? juce::String ("A") : juce::String (v); } return t;
}
void NatillaProcessor::setCode (const juce::String& t)
{
    for (int i = 0; i < kDigits && i < t.length(); ++i) if (auto* p = apvts.getParameter (kDigit[i])) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 (t[i] == 'A' ? 10.0f : (float) juce::jlimit (0, 9, (int) t[i] - '0'))); p->endChangeGesture(); }
}

juce::AudioProcessorValueTreeState::ParameterLayout NatillaProcessor::createLayout()
{
    using namespace juce; std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto real = [&] (const char* id, const char* name, float lo, float hi, float step, float def, const char* unit, int decimals, float centre = 0.0f, bool sign = false)
    {
        NormalisableRange<float> r (lo, hi, step); if (centre > 0.0f) r.setSkewForCentre (centre); const String u (unit);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withLabel (u).withStringFromValueFunction ([u, decimals, sign] (float v, int) { return (sign && v > 0 ? "+" : "") + (decimals > 0 ? String (v, decimals) : String (roundToInt (v))) + (u.isEmpty() ? "" : " " + u); })));
    };
    auto knob = [&] (const char* id, const char* name, float def) { real (id, name, 0, 10, 0.01f, def, "", 1); };
    auto whole = [&] (const char* id, const char* name, int lo, int hi, int def) { p.push_back (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def)); };
    auto onoff = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const char* id, const char* name, const StringArray& items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    // ---- the sound
    choice ("wave", "Sound", { "Piano", "Fantasy", "Violin", "Flute", "Guitar 1", "Guitar 2", "Horn", "Electro 1", "Electro 2", "Electro 3", "Own" }, 0);
    { static const char* names[] { "Attack", "Decay", "Sustain Level", "Sustain Time", "Release", "Vibrato", "Tremolo" }; static constexpr int def[] { 0, 4, 5, 3, 2, 0, 0 }; for (int i = 0; i < 7; ++i) whole (kDigit[i + 1], names[i], 0, 9, def[i]); }
    whole ("own", "Own Wave", 0, 65535, 255); choice ("octave", "Octave", { "Low", "Mid", "High" }, 1); real ("tune", "Tune", -100, 100, 1, 0, "ct", 0, 0, true); real ("volume", "Volume", -40, 12, 0.1f, 0, "dB", 1, 0, true); real ("keylevel", "Keys Level", -20, 12, 0.1f, 0, "dB", 1, 0, true); real ("balance", "Balance", -10, 10, 0.1f, 0, "", 1, 0, true);
    choice ("voices", "Voices", { "1", "2", "4", "8" }, 0); real ("glide", "Glide", 0, 1500, 0, 0, "ms", 0, 120); real ("velocity", "Velocity", 0, 100, 1, 0, "%", 0); whole ("bendrange", "Bend Range", 0, 24, 2); onoff ("smooth", "Smooth Envelope", false);
    knob ("twin", "Twin", 0); whole ("twinint", "Twin Interval", -12, 12, 0); real ("detune", "Detune", 0, 50, 0.1f, 8, "ct", 1);
    knob ("speaker", "Speaker", 0); knob ("battery", "Battery", 0);
    // ---- the drums
    { StringArray n; for (auto& r : toy::rhythms()) n.add (r.name); n.add ("OWN"); choice ("rhythm", "Rhythm", n, 4); } onoff ("rhythmon", "Rhythm On", false); real ("drumtune", "Drum Tune", -24, 24, 0.1f, 0, "st", 1, 0, true); real ("drumlen", "Drum Length", 0.25f, 6, 0.01f, 1, "x", 2, 1); knob ("drumdrop", "Drum Drop", 0);
    whole ("ownpo", "Own Rhythm Po", 0, 65535, 0x0411); whole ("ownpi", "Own Rhythm Pi", 0, 65535, 0x9000); whole ("ownsha", "Own Rhythm Sha", 0, 65535, 0x5555); whole ("ownlen", "Own Rhythm Length", 1, 16, 16);
    onoff ("drumfx", "Drums To Pedals", false); onoff ("sync", "Sync", true); real ("tempo", "Tempo", 40, 400, 1, 131, "bpm", 0, 140);
    // ---- arpeggiator and steps
    choice ("arpmode", "Arp Mode", steps::modeNames(), 0); choice ("arprate", "Arp Rate", steps::rateNames(), 3); whole ("arpoct", "Arp Octaves", 1, 4, 1); real ("arpgate", "Arp Gate", 5, 100, 0.1f, 50, "%", 0); real ("arpswing", "Arp Swing", 0, 60, 0.1f, 0, "%", 0); onoff ("arplatch", "Arp Hold", false);
    { StringArray n; for (int i = 0; i < acid::kPatterns; ++i) n.add (steps::Bank::name (i)); choice ("pattern", "Pattern", n, 0); } { StringArray n; for (auto& c : acid::scales()) n.add (c.name); choice ("scale", "Random Scale", n, 7); }
    knob ("density", "Random Density", 7.5f); knob ("rndacc", "Random Accents", 1.5f); knob ("rndslide", "Random Slides", 1.0f);
    // ---- ADVANCED and the pedals
    onoff ("limiton", "Limiter", true);
    {
        NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f); NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f, AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f, AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));
    }
    Advanced::addParameters (p); fx::PedalRow::addParameters (p);
    return { p.begin(), p.end() };
}

NatillaProcessor::NatillaProcessor() : PluginBase (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)), apvts (*this, nullptr, "PARAMS", createLayout())
{
    pWave = P ("wave"); for (size_t i = 0; i < pDigit.size(); ++i) pDigit[i] = P (kDigit[i + 1]); pOwn = { P ("ownpo"), P ("ownpi"), P ("ownsha") };
    pOwnWave = P ("own"); pOctave = P ("octave"); pTune = P ("tune"); pVolume = P ("volume"); pLevel = P ("keylevel"); pBalance = P ("balance"); pVoices = P ("voices"); pGlide = P ("glide"); pVel = P ("velocity"); pBend = P ("bendrange"); pSmooth = P ("smooth"); pTwin = P ("twin"); pInterval = P ("twinint"); pDetune = P ("detune"); pSpeaker = P ("speaker"); pBattery = P ("battery");
    pRhythm = P ("rhythm"); pRhythmOn = P ("rhythmon"); pDrumTune = P ("drumtune"); pDrumLen = P ("drumlen"); pDrumDrop = P ("drumdrop"); pOwnLen = P ("ownlen"); pDrumFx = P ("drumfx"); pSync = P ("sync"); pTempo = P ("tempo");
    pArpMode = P ("arpmode"); pArpRate = P ("arprate"); pArpOct = P ("arpoct"); pArpGate = P ("arpgate"); pArpSwing = P ("arpswing"); pArpHold = P ("arplatch"); pPattern = P ("pattern"); pScale = P ("scale"); pDensity = P ("density"); pRndAcc = P ("rndacc"); pRndSlide = P ("rndslide"); pLimit = P ("limiton");
    held.reserve (32); row.bind (apvts, *this); adv.bind (apvts); for (size_t i = 0; i < std::size (kPatternText); ++i) bank.set ((int) i, steps::Bank::written (kPatternText[i]));
    compare.save = [this] (juce::ValueTree& t) { t.setProperty ("bank", bank.text(), nullptr); t.setProperty ("order", row.orderText(), nullptr); t.setProperty ("program", currentProgram, nullptr); };
    compare.load = [this] (const juce::ValueTree& t) { bank.fromText (t["bank"].toString()); row.orderFrom (t["order"].toString()); currentProgram = t.getProperty ("program", 0); };
    compare.leave = [] (const juce::String& id) { return id == "rhythmon"; };      // the rhythm goes on, or stays still, while you compare
}

int NatillaProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String NatillaProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, getNumPrograms()) ? juce::String (presets()[(size_t) i].name) : juce::String(); }
void NatillaProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return; currentProgram = i; const auto& p = presets()[(size_t) i];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    for (auto& [id, v] : initPatch()) set (id, v); for (auto& [id, v] : p.values) set (id, v);      // the patterns and the rhythm stay as they are
    for (int k = 0; k < kDigits; ++k) set (kDigit[k], p.code[k] == 'A' ? 10.0f : (float) (p.code[k] - '0')); row.apply (p.pedals, p.order);
}
bool NatillaProcessor::isBusesLayoutSupported (const BusesLayout& l) const { const auto o = l.getMainOutputChannelSet(); return l.getMainInputChannelSet().isDisabled() && (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()); }

void NatillaProcessor::prepareDsp (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; oversampler.reset(); oversampler.initProcessing ((size_t) kChunk); const double os = sr * (double) oversampler.getOversamplingFactor();
    for (auto& v : voices) v.prepare (os); for (auto& d : drums) d.prepare (os); battery.prepare (os); box.prepare (os); drumBox.prepare (os); row.prepare (os); adv.prepare (sr);
    keyOf.fill (-1); kept.fill (false); held.clear(); sustain = false; fromNote = -1.0; arp.voice = -1; player.reset(); lastTick = -1; wasOn = false; power = 0.0f; mono.setSize (1, juce::jmax (samplesPerBlock, kChunk));
    sVol.reset (sr, 0.03); sVol.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pVolume->load(), -40.0f)); sTone.reset (os, 0.02); sLevel.reset (os, 0.03); sLevel.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pLevel->load())); sDrum.reset (os, 0.02);
    const float b = 0.1f * pBalance->load(); sTone.setCurrentAndTargetValue (juce::jmin (1.0f, 1.0f - b)); sDrum.setCurrentAndTargetValue (juce::jmin (1.0f, 1.0f + b));
    keyboardState.reset(); setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + adv.latency());
}

// ------------------------------------------------------------------ notes
int NatillaProcessor::voiceOn (double note, float vel, bool accent, bool slides, int which)
{
    if (which < 0)      // the one that already plays it, a free one, one that is dying away, or the oldest
    {
        if (count == 1) which = 0;
        else
        {
            juce::uint32 best = 0; for (int i = 0; i < count; ++i)
            {
                const auto& v = voices[(size_t) i]; const juce::uint32 old = juce::jmin (clock - age[(size_t) i], 0x0fffffffu); const juce::uint32 score = v.sounding() && std::abs (v.note() - note) < 0.01 ? 0x40000000u : ! v.sounding() ? 0x30000000u - (juce::uint32) i : ! v.held() ? 0x10000000u + old : old;
                if (which < 0 || score > best) { which = i; best = score; }
            }
        }
    }
    const float k = 0.01f * pVel->load(), gain = (1.0f - k + k * vel) * (accent ? 1.3f : 1.0f); const auto w = (size_t) which;
    voices[w].on (note, gain, tone, slides, fromNote); fromNote = note; age[w] = ++clock; kept[w] = false; lastNote.store (juce::roundToInt (note)); return which;
}
void NatillaProcessor::voiceOff (int note) { for (size_t i = 0; i < voices.size(); ++i) if (keyOf[i] == note) { keyOf[i] = -1; if (sustain) kept[i] = true; else voices[i].off (tone); } }
void NatillaProcessor::allOff() { held.clear(); for (size_t i = 0; i < voices.size(); ++i) { voices[i].off (tone); keyOf[i] = -1; kept[i] = false; } }
void NatillaProcessor::Arp::play (double note, float vel, bool accent, bool slides)
{
    if (! slides) release(); voice = proc.voiceOn (note, vel, accent, slides, slides ? voice : -1); proc.keyOf[(size_t) voice] = -1;
}
void NatillaProcessor::Arp::release() { if (voice >= 0) proc.voices[(size_t) voice].off (proc.tone); voice = -1; }
bool NatillaProcessor::Arp::playing() const { return voice >= 0 && proc.voices[(size_t) voice].held(); }

void NatillaProcessor::keyDown (int note, float vel)
{
    if (recording.load()) { const auto w = ring.write (1); if (w.blockSize1 > 0) notes[(size_t) w.startIndex1] = note; else if (w.blockSize2 > 0) notes[(size_t) w.startIndex2] = note; }
    for (auto it = held.begin(); it != held.end(); ++it) if (it->note == note) { held.erase (it); break; }
    if (held.size() < 32) held.push_back ({ note, vel }); if (player.active()) { player.keyDown (note, vel); return; }
    const int v = voiceOn (note, vel, false, false); keyOf[(size_t) v] = note;
}
void NatillaProcessor::keyUp (int note)
{
    for (auto it = held.begin(); it != held.end(); ++it) if (it->note == note) { held.erase (it); break; }
    if (player.active()) { player.keyUp (note); return; }
    if (count == 1 && ! held.empty() && keyOf[0] == note) { const auto k = held.back(); voiceOn (k.note, k.vel, false, true, 0); keyOf[0] = k.note; return; }      // back to the one still down
    voiceOff (note);
}
void NatillaProcessor::drum (int which, float vel) { drums[(size_t) which].hit (which, vel); }
void NatillaProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn() && m.getChannel() == 10) { const int n = m.getNoteNumber(); drum (n == 35 || n == 36 || n == 41 || n == 43 || n == 45 ? toy::po : n == 42 || n == 44 || n == 46 || n >= 49 ? toy::sha : toy::pi, m.getFloatVelocity()); }
    else if (m.isNoteOn()) keyDown (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) { if (m.getChannel() != 10) keyUp (m.getNoteNumber()); }
    else if (m.isPitchWheel()) bend = (m.getPitchWheelValue() - 8192) / 8192.0;
    else if (m.isSustainPedalOn()) sustain = true;
    else if (m.isSustainPedalOff()) { sustain = false; for (size_t i = 0; i < voices.size(); ++i) if (std::exchange (kept[i], false)) voices[i].off (tone); }
    else if (m.isAllNotesOff() || m.isAllSoundOff()) { player.allOff(); allOff(); }
}
// an eighth of a beat goes by
void NatillaProcessor::drumTick (juce::int64 tick)
{
    const int r = (int) pRhythm->load();
    if (r >= (int) toy::rhythms().size())      // one's own: sixteenths
    {
        const int n = juce::jlimit (1, kOwnSteps, (int) pOwnLen->load()), k = (int) ((tick / 2) % n); if (tick % 2 != 0) return; ownStep.store (k); beatNow.store (k / 4);
        for (int d = 0; d < toy::kDrums; ++d) if (((int) pOwn[(size_t) d]->load() >> k & 1) != 0) drum (d, 1.0f); return;
    }
    const auto& q = toy::rhythms()[(size_t) r]; const int at = (int) (tick % q.length); beatNow.store (at / 8); ownStep.store (-1); for (int i = 0; i < q.count; ++i) if (q.beats[(size_t) i].at == at) drum (q.beats[(size_t) i].drum, 1.0f);
}
void NatillaProcessor::pressStart()
{
    const bool go = ! rhythmGoes(); waits.store (false); if (auto* p = apvts.getParameter ("rhythmon")) { p->beginChangeGesture(); p->setValueNotifyingHost (go ? 1.0f : 0.0f); p->endChangeGesture(); }
}
acid::Dice NatillaProcessor::dice() const { return { (int) pScale->load(), pDensity->load() * 0.1, pRndAcc->load() * 0.1, pRndSlide->load() * 0.1 }; }

// ------------------------------------------------------------------ RECORD (message thread, but for keyDown)
void NatillaProcessor::record (bool on)
{
    if (on == recording.load()) return; collect(); recording.store (on); firstNote = on; recordInto = chosen();
}
void NatillaProcessor::collect()
{
    const int n = ring.getNumReady(); if (n == 0) return; const auto r = ring.read (n); auto p = bank.get (recordInto); bool full = false;
    r.forEach ([&] (int i)
    {
        if (std::exchange (firstNote, false)) { p.steps = {}; p.length = 0; } if (p.length >= acid::kSteps) { full = true; return; }
        int v = juce::jlimit (-24, 36, notes[(size_t) i] - 60), o = v >= 0 ? v / 12 : -((11 - v) / 12); if (o > 2) { o = 2; v = 36; } auto& s = p.steps[(size_t) p.length++]; s = {}; s.kind = acid::Step::play; s.octave = (juce::int8) o; s.note = (juce::int8) (v - 12 * o);
    });
    if (p.length > 0) bank.set (recordInto, p); if (full) recording.store (false);
}

// ------------------------------------------------------------------ audio
void NatillaProcessor::render (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals; const int numSamples = buffer.getNumSamples(), numOut = getTotalNumOutputChannels(); keyboardState.processNextMidiBuffer (midi, 0, numSamples, true); if (numSamples > mono.getNumSamples()) mono.setSize (1, numSamples);
    bank.refresh();
    // ---- the time: the host's while its song runs, else its own
    double bpm = pTempo->load(), ppq = 0.0; bool playing = false; const bool sync = pSync->load() > 0.5f;
    if (auto* ph = getPlayHead(); ph != nullptr && sync) if (auto pos = ph->getPosition()) { if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 400.0, *b); if (auto q = pos->getPpqPosition()) { ppq = *q; playing = pos->getIsPlaying(); } }
    const double perSample = bpm / 60.0 / sr; if (playing) waits.store (false); const bool rhythmOn = pRhythmOn->load() > 0.5f && ! waits.load();
    if (rhythmOn && ! wasOn && ! playing) freeBeat = 0.0; if (rhythmOn != wasOn || playing != wasLocked) lastTick = -1; wasOn = rhythmOn; wasLocked = playing; if (! rhythmOn) { beatNow.store (-1); ownStep.store (-1); }
    // ---- what the controls say
    tone.wave = (int) pWave->load(); int* const digits[] { &tone.attack, &tone.decay, &tone.level, &tone.time, &tone.release, &tone.vibrato, &tone.tremolo }; for (size_t i = 0; i < pDigit.size(); ++i) *digits[i] = (int) pDigit[i]->load();
    tone.own = (std::uint32_t) pOwnWave->load(); tone.smooth = pSmooth->load() > 0.5f; tone.twin = 0.1 * pTwin->load(); tone.twinRatio = std::exp2 ((pInterval->load() + 0.01 * pDetune->load()) / 12.0); tone.glideMs = pGlide->load();
    kit.tune = std::exp2 (pDrumTune->load() / 12.0); kit.length = pDrumLen->load(); kit.drop = 0.3 * pDrumDrop->load(); const double speaker = 0.1 * pSpeaker->load(), tired = 0.1 * pBattery->load(); box.set (speaker); drumBox.set (speaker);
    if (const int n = 1 << (int) pVoices->load(); n != count) { count = n; for (int i = count; i < kVoices; ++i) { voices[(size_t) i].off (tone); keyOf[(size_t) i] = -1; if (arp.voice == i) arp.voice = -1; } }
    const bool drumFx = pDrumFx->load() > 0.5f; const float b = 0.1f * pBalance->load(); sLevel.setTargetValue (juce::Decibels::decibelsToGain (pLevel->load())); sTone.setTargetValue (juce::jmin (1.0f, 1.0f - b)); sDrum.setTargetValue (juce::jmin (1.0f, 1.0f + b));
    const double base = 440.0 * std::exp2 (((int) pOctave->load() - 1) + 0.01 * pTune->load() / 12.0), bendSt = pBend->load();
    steps::Settings s; s.mode = recording.load() ? steps::off : (int) pArpMode->load(); s.octaves = (int) pArpOct->load(); s.chosen = chosen(); s.stepBeats = steps::beatsOf ((int) pArpRate->load()); s.gate = 0.01 * pArpGate->load(); s.swing = 0.01 * pArpSwing->load(); s.hold = pArpHold->load() > 0.5f;
    if (const bool on = s.mode != steps::off; on != player.active()) { for (size_t i = 0; i < voices.size(); ++i) if (keyOf[i] >= 0) { voices[i].off (tone); keyOf[i] = -1; } }
    player.set (s, 1.0 / perSample, playing || rhythmOn, playing ? ppq : freeBeat);

    auto it = midi.cbegin(); float* m = mono.getWritePointer (0);
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start); float* chans[] { m + start }; juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n); block.clear(); auto up = oversampler.processSamplesUp (block); float* u = up.getChannelPointer (0);
        const int factor = (int) oversampler.getOversamplingFactor(), all = n * factor; bool drumming = false; double hz = base;
        for (int i = 0; i < n; ++i)
        {
            const int pos = start + i; while (it != midi.cend() && (*it).samplePosition <= pos) { handleMidi ((*it).getMessage()); ++it; }
            const double beat = playing ? ppq + pos * perSample : freeBeat; if (! playing) freeBeat += perSample;
            if (rhythmOn) if (const auto tick = (juce::int64) std::floor (beat * 8.0 + 1.0e-6); tick != lastTick) { lastTick = tick; if (tick >= 0) drumTick (tick); }
            player.tick(); const bool jump = ((juce::int64) std::floor (beat * 4.0) & 1) != 0;
            if (i % 8 == 0) hz = base * std::exp2 (bend * bendSt / 12.0) * battery.tick (tired, power, 8 * factor);
            const double give = battery.gain();
            for (int k = 0; k < factor; ++k)
            {
                double y = 0.0, d = 0.0; for (auto& v : voices) if (v.sounding()) y += v.next (tone, hz, jump);
                for (auto& q : drums) if (q.sounding()) d += q.next (kit);
                y *= kLoud * sTone.getNextValue(); d *= 1.15 * kLoud * sDrum.getNextValue(); power += 0.004f * ((float) std::abs (y + d) * 2.0f - power); const auto at = (size_t) (i * factor + k);
                if (drumFx) { u[at] = (float) (give * box.next (y + d)); drumOut[at] = (float) drumBox.next (0.0); } else { u[at] = (float) (give * box.next (y)); drumOut[at] = (float) (give * drumBox.next (d)); }
                drumming = drumming || std::abs (drumOut[at]) > 1.0e-7f;
            }
        }
        row.process (u, all, bpm); for (int i = 0; i < all; ++i) u[i] *= sLevel.getNextValue(); if (drumming) for (int i = 0; i < all; ++i) u[i] += drumOut[(size_t) i]; oversampler.processSamplesDown (block);
    }
    while (it != midi.cend()) { handleMidi ((*it).getMessage()); ++it; }

    sVol.setTargetValue (pVolume->load() <= -39.9f ? 0.0f : juce::Decibels::decibelsToGain (pVolume->load())); const bool limitOn = pLimit->load() > 0.5f; adv.update(); float peak = 0.0f; float* const l = numOut > 0 ? buffer.getWritePointer (0) : nullptr; float* const r = numOut > 1 ? buffer.getWritePointer (1) : nullptr;
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = sVol.getNextValue(); float a = (float) (g * adv.cut (m[i], 0)), c = (float) (g * adv.cut (m[i], 1)); adv.finish (a, c, limitOn, m[i]); if (r != nullptr) { l[i] = a; r[i] = c; } else if (l != nullptr) l[i] = 0.5f * (a + c); peak = juce::jmax (peak, std::abs (a), std::abs (c));
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples); adv.endBlock(); outLevel.store (peak); limitGR.store (adv.gainReduction());
}

// ------------------------------------------------------------------ state
void NatillaProcessor::getStateInformation (juce::MemoryBlock& out)
{
    auto s = apvts.copyState(); s.setProperty ("stateVersion", zurra::kStateVersion, nullptr); s.setProperty ("program", currentProgram, nullptr); s.setProperty ("bank", bank.text(), nullptr); s.setProperty ("order", row.orderText(), nullptr); if (auto xml = s.createXml()) copyXmlToBinary (*xml, out);
}
void NatillaProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size); xml != nullptr && xml->hasTagName (apvts.state.getType()))
    {
        const auto s = juce::ValueTree::fromXml (*xml); waits.store (true); apvts.replaceState (s); currentProgram = juce::jlimit (0, getNumPrograms() - 1, (int) s.getProperty ("program", 0)); bank.fromText (s["bank"].toString()); row.orderFrom (s["order"].toString());
    }
}
juce::AudioProcessorEditor* NatillaProcessor::createEditor() { return new NatillaEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new NatillaProcessor(); }
