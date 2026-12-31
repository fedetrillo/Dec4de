#include "ClassicProcessor.h"
#include "ClassicEditor.h"

using namespace decade; using namespace juce;

namespace
{
// the common effects, in the order of the front: two knobs each, and a button for each manual
struct Effect { const char* id; const char* name; const char *a, *aName, *b, *bName; float aStart, bStart; };
constexpr Effect kFx[] {
    { "vib", "Vibrato", "speed", "Speed", "depth", "Depth", 5.5f, 5 }, { "perc", "Percussion", "decay", "Decay", "repeat", "Repeat", 5, 0 }, { "sus", "Sustain", "length", "Length", "soft", "Soft", 4, 0 },
    { "glide", "Glide", "range", "Range", "time", "Time", -1, 4 }, { "ens", "Ensemble", "slow", "Slow", "fast", "Fast", 5, 5 }, { "wah", "Wah", "tune", "Tune", "auto", "Auto", 5, 0 }, { "spring", "Springs", "level", "Level", "tone", "Tone", 5, 5 } };

using Stops = std::vector<std::pair<const char*, float>>;      // the tabs and drawbars that are out; the rest are in
struct Preset { const char* name; int upper; Stops up; int lower; Stops low; std::vector<std::pair<const char*, float>> values; std::vector<fx::PedalRow::On> pedals {}; };
enum { Co = combo::compact, Fm = combo::vip, V = combo::vox, Ga = combo::gibson, Ac = combo::ace, W = combo::whitehall, Se = combo::solina, Mx = combo::mix };
const std::vector<std::pair<const char*, float>>& initPatch()
{
    static const std::vector<std::pair<const char*, float>> v {
        { "uoct", 0 }, { "loct", 0 }, { "volume", 0 }, { "balance", 0 }, { "tune", 0 }, { "keys", 0 }, { "split", 60 }, { "hold", 0 }, { "stepsto", 1 }, { "velocity", 0 }, { "enswidth", 6 },
        { "vibspeed", 5.5f }, { "vibdepth", 5 }, { "percdecay", 5 }, { "percrepeat", 0 }, { "suslength", 4 }, { "sussoft", 0 }, { "gliderange", -1 }, { "glidetime", 4 }, { "ensslow", 5 }, { "ensfast", 5 }, { "wahtune", 5 }, { "wahauto", 0 }, { "springlevel", 5 }, { "springtone", 5 },
        { "vibu", 0 }, { "vibl", 0 }, { "percu", 0 }, { "percl", 0 }, { "susu", 0 }, { "susl", 0 }, { "glideu", 0 }, { "glidel", 0 }, { "ensu", 0 }, { "ensl", 0 }, { "wahu", 0 }, { "wahl", 0 }, { "springu", 0 }, { "springl", 0 },
        { "arpmode", 0 }, { "arprate", 3 }, { "arpoct", 1 }, { "arpgate", 50 }, { "arpswing", 0 }, { "arplatch", 0 } };
    return v;
}
const std::vector<Preset>& presets()
{
    static const Stops full { { "16", 7 }, { "8", 10 }, { "4", 7 }, { "iii", 8 }, { "sine", 6 }, { "reed", 9 } }, strings { { "viola", 1 }, { "violin", 1 }, { "cres", 4 }, { "sus", 2 } }, wide { { "viola", 1 }, { "violin", 1 }, { "cres", 4 }, { "sus", 5 } };      // beside an organ they stop soon, or they pass for a reverb
    static const std::vector<Preset> p {
        { "Sixties Strings", V, full, Se, strings, { { "volume", 0.5f }, { "ensl", 1 }, { "vibu", 1 }, { "balance", -1.5f }, { "springu", 1 }, { "springlevel", 3 } } },
        { "Compact Garage", Co, { { "flute8", 1 }, { "trumpet8", 1 }, { "strings8", 1 }, { "strings4", 1 } }, Co, { { "bass16", 1 }, { "flute8", 1 } }, { { "keys", 1 }, { "split", 55 }, { "vibu", 1 }, { "springu", 1 } } },
        { "Compact Flutes", Co, { { "flute8", 1 }, { "flute4", 1 } }, Co, { { "bass16", 1 } }, { { "volume", -5 }, { "vibu", 1 }, { "springu", 1 }, { "springl", 1 }, { "springlevel", 6 } } },
        { "Nasal Oboe", Co, { { "oboe8", 1 }, { "strings8", 1 }, { "piccolo4", 1 } }, Co, { { "flute8", 1 } }, { { "keys", 2 }, { "vibu", 1 }, { "vibdepth", 6 }, { "springu", 1 }, { "volume", -3.5f } } },
        { "All Tabs Down", Co, { { "bass16", 1 }, { "strings16", 1 }, { "flute8", 1 }, { "oboe8", 1 }, { "trumpet8", 1 }, { "strings8", 1 }, { "flute4", 1 }, { "piccolo4", 1 }, { "strings4", 1 }, { "boost", 1 } }, Co, { { "flute8", 1 } }, { { "keys", 2 }, { "vibu", 1 } } },
        { "Continental", V, { { "16", 6 }, { "8", 10 }, { "4", 8 }, { "iii", 10 }, { "sine", 4 }, { "reed", 10 } }, V, { { "8", 10 }, { "sine", 10 } }, { { "volume", -2.5f }, { "keys", 2 }, { "vibu", 1 } } },
        { "Rising Organ", V, { { "16", 8 }, { "8", 10 }, { "4", 5 }, { "ii", 3 }, { "iii", 5 }, { "sine", 10 }, { "reed", 6 } }, V, { { "16", 10 }, { "8", 7 }, { "sine", 10 } }, { { "volume", -0.5f }, { "keys", 1 }, { "split", 55 }, { "vibu", 1 }, { "vibdepth", 6 }, { "springu", 1 } } },
        { "Percussion Jazz", V, { { "16", 8 }, { "8", 8 }, { "sine", 10 }, { "percshort", 1 } }, V, { { "16", 8 }, { "8", 10 }, { "sine", 10 } }, { { "volume", 2.5f }, { "keys", 1 }, { "split", 55 }, { "springu", 1 } } },
        { "Wide Strings", Se, wide, Se, { { "contra", 1 }, { "cello", 1 }, { "cres", 3 }, { "sus", 4 } }, { { "volume", 1 }, { "ensu", 1 }, { "ensl", 1 }, { "enswidth", 8 } } },
        { "Brass And Bass", Se, { { "trumpet", 1 }, { "horn", 1 }, { "cres", 2 }, { "sus", 3 } }, Se, { { "contra", 1 }, { "cello", 1 }, { "sus", 3 } }, { { "volume", -1 }, { "ensu", 1 }, { "ensl", 1 } } },
        { "VIP Flutes", Fm, { { "f16", 6 }, { "f8", 10 }, { "f4", 8 }, { "f2", 8 } }, Fm, { { "f16", 10 }, { "f8", 8 } }, { { "volume", 4.5f }, { "keys", 1 }, { "split", 55 }, { "vibu", 1 }, { "springu", 1 } } },
        { "VIP Sharps", Fm, { { "f16", 7 }, { "f8", 10 }, { "f5", 5 }, { "s4", 10 }, { "s3", 6 }, { "s2", 8 } }, Fm, { { "f8", 10 }, { "f4", 6 } }, { { "volume", 2.5f }, { "keys", 2 }, { "vibu", 1 }, { "vibdepth", 6 }, { "springu", 1 } } },
        { "Gibson Strings On Top", Ga, { { "flute8", 1 }, { "string", 1 }, { "piccolo4", 1 } }, Ga, { { "flute16", 1 }, { "trombone", 1 } }, { { "volume", 4 }, { "keys", 1 }, { "split", 55 }, { "vibu", 1 }, { "springu", 1 } } },
        { "Kinura Smoke", Ga, { { "flute16", 1 }, { "flute8", 1 }, { "kinura", 1 }, { "nazard", 1 }, { "brilliance", 1 } }, Ga, { { "flute8", 1 } }, { { "volume", -2.5f }, { "keys", 2 }, { "vibu", 1 }, { "vibdepth", 4 }, { "springu", 1 } } },
        { "Lowrey Brass", Ga, { { "trombone", 1 }, { "clarinet", 1 }, { "trumpet", 1 } }, Ga, { { "flute16", 1 } }, { { "volume", -4.5f }, { "keys", 2 }, { "vibu", 1 }, { "springu", 1 } } },
        { "Tokyo Garage", Ac, { { "sax8", 1 }, { "string8", 1 }, { "flute4", 1 } }, Ac, { { "bass16", 1 }, { "flute16", 1 } }, { { "volume", 3.5f }, { "keys", 1 }, { "split", 55 }, { "vibu", 1 }, { "springu", 1 } } },
        { "Tokyo Clarinet", Ac, { { "clarinet8", 1 }, { "flute8", 1 } }, Ac, { { "flute16", 1 } }, { { "volume", 2.5f }, { "keys", 2 }, { "vibu", 1 }, { "springu", 1 }, { "springlevel", 6 } } },
        { "Ancona Horn", W, { { "horn8", 1 }, { "violin8", 1 }, { "diapason16", 1 } }, W, { { "clarinet16", 1 }, { "flute8", 1 } }, { { "volume", 3 }, { "keys", 1 }, { "split", 55 }, { "vibu", 1 }, { "springu", 1 } } },
        { "Differential", W, { { "flute8", 1 }, { "diff16", 1 }, { "diff8", 1 }, { "diff4", 1 }, { "diff3", 1 } }, W, { { "diapason16", 1 } }, { { "volume", 2 }, { "keys", 2 }, { "vibu", 1 }, { "springu", 1 } } },
        // ---- what none of them could do alone
        { "Critical Mass", Mx, { { "oboe8", 1 }, { "violin", 1 }, { "sax8", 1 }, { "bar16", 8 }, { "bar3", 5 } }, Mx, { { "trombone16", 1 }, { "clarinet16", 1 }, { "flute16", 10 } }, { { "volume", -1 }, { "keys", 1 }, { "split", 55 }, { "vibu", 1 }, { "springu", 1 } } },
        { "Alloy Choir", Mx, { { "violin", 1 }, { "horn8", 1 }, { "kinura8", 1 }, { "flute16", 8 } }, Se, strings, { { "volume", 1.5f }, { "ensu", 1 }, { "ensl", 1 }, { "enswidth", 8 }, { "susu", 1 }, { "suslength", 4 } } },
        { "Gibson Over Strings", Ga, { { "flute8", 1 }, { "trumpet", 1 }, { "nazard", 1 } }, Se, strings, { { "volume", -0.5f }, { "ensl", 1 }, { "vibu", 1 }, { "springu", 1 } } },
        { "Continental Ensemble", V, full, V, { { "8", 10 }, { "sine", 10 } }, { { "volume", -4.5f }, { "keys", 2 }, { "ensu", 1 }, { "enswidth", 9 }, { "springu", 1 } } },
        { "Banjo Repeat", Co, { { "trumpet8", 1 }, { "strings4", 1 } }, Se, strings, { { "volume", 2 }, { "percu", 1 }, { "percdecay", 3 }, { "percrepeat", 6 }, { "ensl", 1 }, { "balance", -2 } } },
        { "Plucked Compact", Co, { { "strings8", 1 }, { "strings4", 1 }, { "flute4", 1 } }, Co, { { "bass16", 1 } }, { { "percu", 1 }, { "percdecay", 4.5f }, { "susu", 1 }, { "suslength", 5 }, { "springu", 1 }, { "volume", 8 } } },
        { "Wah Combo", Co, { { "trumpet8", 1 }, { "strings8", 1 } }, Co, { { "bass16", 1 } }, { { "volume", -1.5f }, { "wahu", 1 }, { "wahauto", 5 }, { "vibu", 1 } } },
        { "Chord And Lead", V, { { "8", 10 }, { "4", 10 }, { "iii", 6 }, { "reed", 10 } }, Se, strings, { { "volume", -4 }, { "hold", 1 }, { "ensl", 1 }, { "vibu", 1 }, { "glideu", 1 }, { "gliderange", -2 }, { "springu", 1 } } },
        { "Steps Below", V, full, Co, { { "bass16", 1 }, { "strings16", 1 } }, { { "volume", 4 }, { "keys", 1 }, { "split", 55 }, { "hold", 1 }, { "arpmode", 6 }, { "arpgate", 60 }, { "vibu", 1 }, { "pattern", 0 } } },
        { "Radioactive Arp", Co, { { "flute8", 1 }, { "piccolo4", 1 } }, Se, strings, { { "volume", -4 }, { "arpmode", 1 }, { "arpoct", 2 }, { "stepsto", 0 }, { "susu", 1 }, { "suslength", 4 }, { "ensl", 1 }, { "springu", 1 } }, { { fx::champ, { 6, 4, 4 } } } },
        { "Fuzz Continental", V, { { "8", 10 }, { "4", 6 }, { "reed", 10 } }, V, { { "16", 10 }, { "sine", 10 } }, { { "keys", 2 }, { "vibu", 1 }, { "volume", -1 } }, { { fx::foot, { 4, 5, 4 } } } },
        { "Phased Strings", Se, { { "viola", 1 }, { "violin", 1 }, { "cres", 5 }, { "sus", 7 } }, Se, { { "contra", 1 }, { "cres", 5 }, { "sus", 6 } }, { { "volume", 2 }, { "ensu", 1 }, { "ensl", 1 }, { "enswidth", 8 } }, { { fx::tide, { 2.5f, 5, 5 } } } },
    };
    return p;
}
const char* const kPatternText[] { "C C C' C G, G, C . F, F, F C G, G, A#, B,", "C . C' . G . C' . F, . F . G, . B, .", "C C, C C, G C, E C,", "C . . C . . C . F, . . F, . G, . .", "C E G C' E' C' G E", "C G C' D' E' D' C' G", "C ~ ~ ~ A#, ~ ~ ~ F, ~ ~ ~ G, ~ ~ ~", "C C' A# C' G C' F C' D# C' F C' G C' A# C'" };
String manualName (int m) { return m == 0 ? "Upper" : "Lower"; }
String fxId (int e, const char* what) { return String (kFx[e].id) + what; }
}

String ClassicProcessor::stopId (int manual, int machine, int stop) { const auto& m = combo::machine (machine); return String (manual == 0 ? "u_" : "l_") + m.id() + "_" + m.stop (stop).id; }

AudioProcessorValueTreeState::ParameterLayout ClassicProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto real = [&] (const String& id, const String& name, float lo, float hi, float step, float def, const char* unit, int decimals, float centre = 0.0f, bool sign = false)
    {
        NormalisableRange<float> r (lo, hi, step); if (centre > 0.0f) r.setSkewForCentre (centre); const String u (unit);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withLabel (u).withStringFromValueFunction ([u, decimals, sign] (float v, int) { return (sign && v > 0 ? "+" : "") + (decimals > 0 ? String (v, decimals) : String (roundToInt (v))) + (u.isEmpty() ? "" : " " + u); })));
    };
    auto knob = [&] (const String& id, const String& name, float def) { real (id, name, 0, 10, 0.01f, def, "", 1); };
    auto whole = [&] (const String& id, const String& name, int lo, int hi, int def) { p.push_back (std::make_unique<AudioParameterInt> (ParameterID { id, 1 }, name, lo, hi, def)); };
    auto onoff = [&] (const String& id, const String& name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const String& id, const String& name, const StringArray& items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    // ---- the manuals
    StringArray machines; for (int i = 0; i < combo::kMachines; ++i) machines.add (combo::machine (i).name());
    for (int m = 0; m < 2; ++m)
    {
        const String n = manualName (m) + " ", c (m == 0 ? "u" : "l"); choice (c + "machine", n + "Machine", machines, m == 0 ? V : Se); whole (c + "oct", n + "Octave", -2, 2, 0);
        for (int i = 0; i < combo::kMachines; ++i) for (int s = 0; s < combo::machine (i).stopCount(); ++s) { const auto& q = combo::machine (i).stop (s); const String name = n + combo::machine (i).name() + " " + q.name; if (q.bar) knob (stopId (m, i, s), name, q.start); else onoff (stopId (m, i, s), name, q.start > 0.5f); }
    }
    // ---- what both have
    for (int e = 0; e < kEffects; ++e)
    {
        const auto& f = kFx[e]; const String n = String (f.name) + " "; onoff (fxId (e, "u"), n + "Upper", false); onoff (fxId (e, "l"), n + "Lower", false);
        if (e == 3) real (fxId (e, f.a), n + f.aName, -12, 12, 0.01f, f.aStart, "st", 1, 0, true); else knob (fxId (e, f.a), n + f.aName, f.aStart); knob (fxId (e, f.b), n + f.bName, f.bStart);
    }
    knob ("enswidth", "Ensemble Width", 6);
    choice ("keys", "Keys", { "Both", "Split", "Upper", "Lower" }, 0); onoff ("hold", "Hold Lower", false); choice ("channels", "MIDI Channels", { "One Keyboard", "Ch 1 Upper, Ch 2 Lower" }, 0);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "split", 1 }, "Split", 24, 96, 60, AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int) { return MidiMessage::getMidiNoteName (v, true, true, 3); })));
    real ("balance", "Balance", -10, 10, 0.1f, 0, "", 1, 0, true); real ("volume", "Volume", -40, 12, 0.1f, 0, "dB", 1, 0, true); real ("tune", "Tune", -100, 100, 1, 0, "ct", 0, 0, true); real ("velocity", "Velocity", 0, 100, 1, 0, "%", 0); whole ("bendrange", "Bend Range", 0, 24, 2);
    // ---- arpeggiator and steps
    choice ("stepsto", "Steps Play", { "Upper", "Lower", "Both" }, 1); onoff ("sync", "Sync", true); real ("tempo", "Tempo", 40, 300, 1, 120, "bpm", 0, 120);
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

ClassicProcessor::ClassicProcessor() : PluginBase (BusesProperties().withOutput ("Output", AudioChannelSet::stereo(), true)), apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (int m = 0; m < 2; ++m)
    {
        auto& s = side[(size_t) m]; const String c (m == 0 ? "u" : "l"); s.machine = P (c + "machine"); s.octave = P (c + "oct"); for (int i = 0; i < combo::kMachines; ++i) for (int k = 0; k < combo::machine (i).stopCount(); ++k) s.stops[(size_t) i][(size_t) k] = P (stopId (m, i, k));
        for (int e = 0; e < kEffects; ++e) s.fx[(size_t) e] = P (fxId (e, m == 0 ? "u" : "l"));
    }
    for (int e = 0; e < kEffects; ++e) { pFx[(size_t) (2 * e)] = P (fxId (e, kFx[e].a)); pFx[(size_t) (2 * e + 1)] = P (fxId (e, kFx[e].b)); }
    pVolume = P ("volume"); pBalance = P ("balance"); pTune = P ("tune"); pBend = P ("bendrange"); pVel = P ("velocity"); pWidth = P ("enswidth"); pKeys = P ("keys"); pSplit = P ("split"); pHold = P ("hold"); pChannels = P ("channels"); pStepsTo = P ("stepsto"); pSync = P ("sync"); pTempo = P ("tempo");
    pArpMode = P ("arpmode"); pArpRate = P ("arprate"); pArpOct = P ("arpoct"); pArpGate = P ("arpgate"); pArpSwing = P ("arpswing"); pArpHold = P ("arplatch"); pPattern = P ("pattern"); pLimit = P ("limiton"); pScale = P ("scale"); pDensity = P ("density"); pRndAcc = P ("rndacc"); pRndSlide = P ("rndslide");
    row.bind (apvts, *this); right.bind (apvts, *this); adv.bind (apvts); for (size_t i = 0; i < std::size (kPatternText); ++i) bank.set ((int) i, steps::Bank::written (kPatternText[i]));
    compare.save = [this] (ValueTree& t) { t.setProperty ("bank", bank.text(), nullptr); t.setProperty ("order", row.orderText(), nullptr); t.setProperty ("program", currentProgram, nullptr); };
    compare.load = [this] (const ValueTree& t) { bank.fromText (t["bank"].toString()); row.orderFrom (t["order"].toString()); currentProgram = t.getProperty ("program", 0); };
    for (auto& m : played) m.fill (-1); stepPlayed.fill (-1); setCurrentProgram (0);
}

int ClassicProcessor::getNumPrograms() { return (int) presets().size(); }
const String ClassicProcessor::getProgramName (int i) { return isPositiveAndBelow (i, getNumPrograms()) ? String (presets()[(size_t) i].name) : String(); }
void ClassicProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, getNumPrograms())) return; currentProgram = i; const auto& p = presets()[(size_t) i];
    auto set = [this] (const String& id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    for (auto& [id, v] : initPatch()) set (id, v); for (auto& [id, v] : p.values) set (id, v);      // the patterns stay as they are
    for (int m = 0; m < 2; ++m)
    {
        const int which = m == 0 ? p.upper : p.lower; const auto& machine = combo::machine (which); set (m == 0 ? "umachine" : "lmachine", (float) which);
        for (int s = 0; s < machine.stopCount(); ++s) { float v = 0.0f; for (auto& [id, out] : m == 0 ? p.up : p.low) if (String (id) == machine.stop (s).id) v = out; set (stopId (m, which, s), v); }
    }
    row.apply (p.pedals, {});
}
bool ClassicProcessor::isBusesLayoutSupported (const BusesLayout& l) const { const auto o = l.getMainOutputChannelSet(); return l.getMainInputChannelSet().isDisabled() && (o == AudioChannelSet::mono() || o == AudioChannelSet::stereo()); }

void ClassicProcessor::prepareDsp (double sampleRate, int)
{
    sr = sampleRate; over = std::make_unique<dsp::Oversampling<float>> (2, sr > 80000.0 ? 0 : 1, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true); over->initProcessing ((size_t) kChunk); const double rate = sr * (double) over->getOversamplingFactor();
    board.prepare (rate); adv.prepare (sr); row.prepare (rate); right.prepare (rate); wide.setSize (2, kChunk); router.allOff(); player.reset(); for (auto& m : played) m.fill (-1); stepPlayed.fill (-1); stepNote = -1; stepsNow = 0; waiting.reset(); showKeys(); bendNow = bend; wheelNow = wheel;
    sVol.reset (sr, 0.03); sVol.setCurrentAndTargetValue (Decibels::decibelsToGain (pVolume->load(), -40.0f)); sSwell.reset (rate, 0.03); sSwell.setCurrentAndTargetValue (swell); setLatencySamples ((int) std::round (over->getLatencyInSamples()) + adv.latency() + kGrain); grainAt = 0; for (auto& g : grain) g.fill (0.0f);
}

// ------------------------------------------------------------------ notes
float ClassicProcessor::force (float vel, bool accent) const { const float k = 0.01f * pVel->load(); return (1.0f - k + k * vel) * (accent ? 1.35f : 1.0f); }      // an organ does not know how hard: only if VELOCITY says so
void ClassicProcessor::sound (int manual, int key, float gain, short& place)
{
    if (place >= 0) board.manual (manual).off (place); const int note = jlimit (0, 127, key + 12 * (int) side[(size_t) manual].octave->load()); place = (short) note; board.manual (manual).on (note, gain);
}
void ClassicProcessor::keyOn (int manual, int key, float vel) { sound (manual, key, force (vel, false), played[(size_t) manual][(size_t) key]); }
void ClassicProcessor::keyOff (int manual, int key) { auto& place = played[(size_t) manual][(size_t) key]; if (place >= 0) board.manual (manual).off (place); place = -1; }
void ClassicProcessor::play (double note, float vel, bool accent, bool slides)
{
    const auto was = stepPlayed; if (! slides) release(); else stepPlayed.fill (-1); stepNote = roundToInt (note); const int to = 1 + (int) pStepsTo->load();
    for (int m = 0; m < 2; ++m) if ((to & (1 << m)) != 0) sound (m, stepNote, force (vel, accent), stepPlayed[(size_t) m]);
    if (slides) for (int m = 0; m < 2; ++m) if (was[(size_t) m] >= 0) board.manual (m).off (was[(size_t) m]);
}
void ClassicProcessor::release() { for (int m = 0; m < 2; ++m) { auto& place = stepPlayed[(size_t) m]; if (place >= 0) board.manual (m).off (place); place = -1; } stepNote = -1; }
void ClassicProcessor::handleMidi (const MidiMessage& m)
{
    if (m.isNoteOn()) router.keyDown (m.getNoteNumber(), m.getFloatVelocity(), m.getChannel()); else if (m.isNoteOff()) router.keyUp (m.getNoteNumber());
    else if (m.isPitchWheel()) bend = (m.getPitchWheelValue() - 8192) / 8192.0;
    else if (m.isSustainPedalOn() || m.isSustainPedalOff()) router.sustain (m.isSustainPedalOn());
    else if (m.isAllNotesOff() || m.isAllSoundOff()) { router.allOff(); player.allOff(); for (int i = 0; i < 2; ++i) board.manual (i).allOff(); for (auto& q : played) q.fill (-1); stepPlayed.fill (-1); }
    else if (m.isController() && m.getControllerNumber() == 1) wheel = m.getControllerValue() / 127.0;
    else if (m.isController() && m.getControllerNumber() == 11) { const float v = (float) m.getControllerValue() / 127.0f; swell = v * v; }      // the swell pedal
}

bool ClassicProcessor::press (int manual, int key, float vel) { const auto w = waiting.write (1); if (w.blockSize1 + w.blockSize2 < 1) return false; presses[(size_t) (w.blockSize1 > 0 ? w.startIndex1 : w.startIndex2)] = { manual, key, vel }; return true; }
void ClassicProcessor::showKeys()
{
    for (int m = 0; m < 2; ++m) { std::array<uint64, 2> b {}; for (int k = 0; k < 128; ++k) if (played[(size_t) m][(size_t) k] >= 0) b[(size_t) (k >> 6)] |= (uint64) 1 << (k & 63); if (stepPlayed[(size_t) m] >= 0 && isPositiveAndBelow (stepNote, 128)) b[(size_t) (stepNote >> 6)] |= (uint64) 1 << (stepNote & 63); for (size_t i = 0; i < 2; ++i) down[(size_t) m][i].store (b[i], std::memory_order_relaxed); }
}

// ------------------------------------------------------------------ audio
void ClassicProcessor::readControls()
{
    for (int m = 0; m < 2; ++m)
    {
        const auto& s = side[(size_t) m]; auto& q = want.manual[m]; q.machine = jlimit (0, combo::kMachines - 1, (int) s.machine->load()); const int n = combo::machine (q.machine).stopCount(); for (int i = 0; i < n; ++i) q.stops[(size_t) i] = s.stops[(size_t) q.machine][(size_t) i]->load();
        auto fxOn = [&s] (int e) { return s.fx[(size_t) e]->load() > 0.5f; }; q.vibrato = fxOn (0); q.perc = fxOn (1); q.sustain = fxOn (2); q.glide = fxOn (3); want.ensemble[m] = fxOn (4); want.wah[m] = fxOn (5); want.spring[m] = fxOn (6);
    }
    auto k = [this] (int i) { return 0.1 * pFx[(size_t) i]->load(); }; want.vibSpeed = k (0); want.vibDepth = k (1); want.percDecay = k (2); want.percRepeat = k (3); want.susLength = k (4); want.susSoft = k (5); want.glideRange = pFx[6]->load(); want.glideTime = k (7); want.ensSlow = k (8); want.ensFast = k (9); want.wahTune = k (10); want.wahAuto = k (11); want.springs = k (12); want.springTone = k (13);
    want.ensWidth = 0.1 * pWidth->load(); want.balance = 0.1 * pBalance->load(); want.tune = 0.01 * pTune->load();
}
void ClassicProcessor::render (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    ScopedNoDenormals noDenormals; const int total = buffer.getNumSamples(), outs = getTotalNumOutputChannels(); bank.refresh(); readControls(); if (right.getOrder() != row.getOrder()) right.setOrder (row.getOrder());
    // ---- the time: the host's while its song runs, else its own
    double bpm = pTempo->load(), ppq = 0.0; bool host = false;
    if (auto* ph = getPlayHead(); ph != nullptr && pSync->load() > 0.5f) if (auto pos = ph->getPosition()) { if (auto b = pos->getBpm()) bpm = jlimit (20.0, 400.0, *b); if (auto q = pos->getPpqPosition()) { ppq = *q; host = pos->getIsPlaying(); } }
    const double perSample = bpm / 60.0 / sr; if (host) freeBeat = ppq;
    steps::Settings s; s.mode = (int) pArpMode->load(); s.octaves = (int) pArpOct->load(); s.chosen = chosen(); s.stepBeats = steps::beatsOf ((int) pArpRate->load()); s.gate = 0.01 * pArpGate->load(); s.swing = 0.01 * pArpSwing->load(); s.hold = pArpHold->load() > 0.5f; player.set (s, 1.0 / perSample, host, freeBeat);
    classic::KeyRouter::Settings k; k.mode = (int) pKeys->load(); k.splitAt = (int) pSplit->load(); k.hold = pHold->load() > 0.5f; k.twoChannels = pChannels->load() > 0.5f; k.steps = s.mode == steps::off ? 0 : 1 + (int) pStepsTo->load(); if (s.mode != modeNow) { modeNow = s.mode; auto none = k; none.steps = 0; if (stepsNow != 0 && k.steps != 0) router.set (none); } router.set (k); stepsNow = k.steps;
    waiting.read (waiting.getNumReady()).forEach ([this] (int i) { const auto& q = presses[(size_t) i]; if (q.vel > 0.0f) router.keyDown (q.key, q.vel, q.manual == 0 ? classic::screenUpper : classic::screenLower); else router.keyUp (q.key); });

    sVol.setTargetValue (pVolume->load() <= -39.9f ? 0.0f : Decibels::decibelsToGain (pVolume->load())); const bool limit = pLimit->load() > 0.5f; adv.update(); const int factor = (int) over->getOversamplingFactor(); auto it = midi.cbegin(); float peak = 0.0f; const double range = pBend->load();
    for (int start = 0; start < total; start += kChunk)
    {
        const int n = jmin (kChunk, total - start); wide.clear(); dsp::AudioBlock<float> block (wide.getArrayOfWritePointers(), 2, (size_t) n); auto up = over->processSamplesUp (block); float *l = up.getChannelPointer (0), *r = up.getChannelPointer (1);
        // the organ is made in grains that take no notice of the blocks of the host: what comes in during one is heard in the next, so any size of block sounds the same
        for (int i = 0; i < n; ++i)
        {
            for (; it != midi.cend() && (*it).samplePosition <= start + i; ++it) handleMidi ((*it).getMessage());
            player.tick(); freeBeat += perSample;
            for (int q = 0; q < factor; ++q) { l[i * factor + q] = grain[0][(size_t) (grainAt * factor + q)]; r[i * factor + q] = grain[1][(size_t) (grainAt * factor + q)]; }
            if (++grainAt < kGrain) continue;
            grainAt = 0; const double near = 1.0 - quick::exp (-kGrain / (0.004 * sr)); bendNow += near * (bend - bendNow); wheelNow += near * (wheel - wheelNow); want.bend = bendNow * range; want.wheel = wheelNow;
            static_assert (2 * kGrain <= combo::Board::kStep); board.process (grain[0].data(), grain[1].data(), kGrain * factor, want);
        }
        sSwell.setTargetValue (swell); for (int i = 0; i < n * factor; ++i) { const float g = sSwell.getNextValue(); l[i] *= g; r[i] *= g; }
        row.process (l, n * factor, bpm); right.process (r, n * factor, bpm); over->processSamplesDown (block); const auto *a = wide.getReadPointer (0), *b = wide.getReadPointer (1);
        for (int i = 0; i < n; ++i)
        {
            const double g = sVol.getNextValue(); float x = (float) (g * adv.cut (a[i], 0)), y = (float) (g * adv.cut (b[i], 1)); adv.finish (x, y, limit, 0.5f * (a[i] + b[i])); peak = jmax (peak, std::abs (x), std::abs (y));
            if (outs >= 2) { buffer.setSample (0, start + i, x); buffer.setSample (1, start + i, y); } else if (outs == 1) buffer.setSample (0, start + i, 0.5f * (x + y));
        }
    }
    for (; it != midi.cend(); ++it) handleMidi ((*it).getMessage()); adv.endBlock(); outLevel.store (peak); limitGR.store (adv.gainReduction()); showKeys();
}

// ------------------------------------------------------------------ state
void ClassicProcessor::getStateInformation (MemoryBlock& out)
{
    auto s = apvts.copyState(); s.setProperty ("stateVersion", zurra::kStateVersion, nullptr); s.setProperty ("program", currentProgram, nullptr); s.setProperty ("bank", bank.text(), nullptr); s.setProperty ("order", row.orderText(), nullptr); if (auto xml = s.createXml()) copyXmlToBinary (*xml, out);
}
void ClassicProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size); xml != nullptr && xml->hasTagName (apvts.state.getType()))
    { const auto s = ValueTree::fromXml (*xml); apvts.replaceState (s); currentProgram = jlimit (0, getNumPrograms() - 1, (int) s.getProperty ("program", 0)); bank.fromText (s["bank"].toString()); row.orderFrom (s["order"].toString()); }
}
AudioProcessorEditor* ClassicProcessor::createEditor() { return new ClassicEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClassicProcessor(); }
