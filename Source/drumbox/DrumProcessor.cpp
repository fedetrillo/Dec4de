#include "DrumProcessor.h"
#include "DrumEditor.h"
#include "Kits.h"

using namespace juce;
using decade::DrumVoice;

namespace
{
constexpr float kMix = 0.40f;                                              // a hit at rest leaves room for the others
const double kRateBeats[] { 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };      // 1/8 1/8T 1/16 1/16T 1/32
const double kConvRate[] { 0, 32000, 22050, 26040, 11025 }, kConvBits[] { 16, 16, 14, 12, 8 };
const char* const kPartIds[] { "level", "pan", "tune", "decay", "filter", "cutoff", "reso", "env", "rate", "reverse" };
const char* const kPadIds[] { "level", "penv", "prate", "slev", "stune", "sdec", "scut", "poly", "group", "out" };      // what a kit says of a pad, besides its waves. Which ones go through the pedals stays, as the pedals do
String ownText (const char* t) { if (*t == '~') { const String n (t + 1); for (auto& m : drum::models()) if (n == m.name) return drum::synthKey (n, m.recipe); } return *t == 0 ? String() : "@" + String (t); }      // "~": one of SYNTH
}

AudioProcessorValueTreeState::ParameterLayout DrumProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const String& id, const String& name, float lo, float hi, float def)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.01f), def, AudioParameterFloatAttributes().withStringFromValueFunction ([lo] (float v, int) { return (lo < 0 && v > 0 ? "+" : "") + String (v, 1); }))); };
    auto onoff = [&] (const String& id, const String& name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const String& id, const String& name, StringArray items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto unit = [&] (const String& id, const String& name, float lo, float hi, float def, const char* u, int decimals)
    {
        const String s (u); p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.0f), def,
            AudioParameterFloatAttributes().withLabel (s).withStringFromValueFunction ([s, decimals] (float v, int) { return ((s == "dB" || s == "st") && v > 0 ? "+" : "") + String (v, decimals) + " " + s; })));
    };
    unit ("volume", "Volume", -40.0f, 12.0f, 0.0f, "dB", 1);
    choice ("converter", "Converter", { "Clean", "32 kHz", "22 kHz", "12 bit", "8 bit" }, 0);
    // ---- the wheel
    knob ("wheel", "Wheel", -1, 1, 0); choice ("target", "Wheel Moves", { "Pitch", "Decay", "Pan", "Filter", "Balance" }, 0); choice ("range", "Wheel Range", { "x1", "x2", "x4" }, 1); onoff ("wheelall", "Wheel On All Pads", false);
    // ---- sequencer
    onoff ("run", "Run", false); onoff ("sync", "Host Sync", true); onoff ("rec", "Record", false); onoff ("quant", "Quantise", true);
    unit ("tempo", "Tempo", 40.0f, 300.0f, 120.0f, "bpm", 1); choice ("rate", "Step", { "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 2); unit ("swing", "Swing", 0.0f, 60.0f, 0.0f, "%", 0); knob ("feel", "Feel", 0, 10, 0);
    StringArray names; for (int i = 0; i < drum::kPatterns; ++i) names.add ((i < 8 ? "A" : "B") + String (i % 8 + 1));
    choice ("pattern", "Pattern", names, 0); p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "chain", 1 }, "Chain", 1, 8, 1));
    StringArray st; for (auto& s : drum::styles()) st.add (s.name);
    choice ("style", "Random Style", st, 0); knob ("density", "Random Density", 0, 10, 5); knob ("ghosts", "Random Ghosts", 0, 10, 3);
    onoff ("fill", "Fill", false); choice ("fillauto", "Auto Fill", { "Off", "2 bars", "4 bars", "8 bars", "16 bars" }, 0); choice ("filllen", "Fill Length", { "1 beat", "1/2 bar", "1 bar" }, 1); knob ("fillhot", "Fill Amount", 0, 10, 5); onoff ("fillend", "Fill Crash", true);
    fx::PedalRow::addParameters (p); choice ("fxto", "Pedals On", { "Whole kit", "Chosen pads" }, 0);
    // ---- ADVANCED
    onoff ("limiton", "Limiter", true);
    NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f, AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
    NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f, AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));
    decade::Advanced::addParameters (p);
    // ---- the pads
    StringArray outs { "Main" }; for (int i = 1; i <= kOuts; ++i) outs.add ("Out " + String (i)); StringArray groups { "Off" }; for (int i = 1; i <= 7; ++i) groups.add (String (i));
    for (int k = 0; k < drum::kPads; ++k)
    {
        const String n = "Pad " + String::charToString ((juce_wchar) ('A' + k)) + " "; auto id = [k] (const String& w) { return padId (k, w); };
        unit (id ("level"), n + "Level", -40.0f, 6.0f, 0.0f, "dB", 1); onoff (id ("mute"), n + "Mute", false); onoff (id ("solo"), n + "Solo", false);
        knob (id ("penv"), n + "Pitch Env", -10, 10, 0); knob (id ("prate"), n + "Pitch Env Rate", 0, 10, 5); knob (id ("slev"), n + "Velocity To Level", -7, 7, 4); knob (id ("stune"), n + "Velocity To Pitch", -7, 7, 0); knob (id ("sdec"), n + "Velocity To Decay", -7, 7, 0); knob (id ("scut"), n + "Velocity To Filter", -7, 7, 0);
        onoff (id ("poly"), n + "Poly", true); choice (id ("group"), n + "Alternate Group", groups, 0); choice (id ("out"), n + "Output", outs, 0); knob (id ("fx"), n + "Pedals", 0, 10, 0);
        for (int w = 0; w < 2; ++w)
        {
            const String q = w == 0 ? "a_" : "b_", m = n + (w == 0 ? "Wave 1 " : "Wave 2 ");
            knob (id (q + "level"), m + "Level", 0, 10, 8); knob (id (q + "pan"), m + "Pan", -10, 10, 0); unit (id (q + "tune"), m + "Pitch", -36.0f, 36.0f, 0.0f, "st", 2); knob (id (q + "decay"), m + "Decay", 0, 10, 10);
            choice (id (q + "filter"), m + "Filter", { "Thru", "LP 12", "LP 24", "HP 12", "HP 24" }, 0); knob (id (q + "cutoff"), m + "Cutoff", 0, 10, 10); knob (id (q + "reso"), m + "Resonance", 0, 10, 0); knob (id (q + "env"), m + "Filter Env", -10, 10, 0); knob (id (q + "rate"), m + "Filter Env Rate", 0, 10, 5); onoff (id (q + "reverse"), m + "Reverse", false);
        }
    }
    return { p.begin(), p.end() };
}

AudioProcessor::BusesProperties DrumProcessor::buses()
{
    auto b = BusesProperties().withOutput ("Main", AudioChannelSet::stereo(), true); for (int i = 1; i <= DrumProcessor::kOuts; ++i) b = b.withOutput ("Out " + String (i), AudioChannelSet::stereo(), true); return b;
}
DrumProcessor::DrumProcessor() : PluginBase (buses()), apvts (*this, nullptr, "PARAMS", createLayout())
{
    pVol = P ("volume"); pRun = P ("run"); pSync = P ("sync"); pTempo = P ("tempo"); pRate = P ("rate"); pSwing = P ("swing"); pPattern = P ("pattern"); pChain = P ("chain"); pRec = P ("rec"); pQuant = P ("quant"); pWheel = P ("wheel"); pTarget = P ("target"); pRange = P ("range"); pAll = P ("wheelall"); pConv = P ("converter"); pLimit = P ("limiton"); pFeel = P ("feel"); pFxTo = P ("fxto"); pFill = P ("fill"); pFillAuto = P ("fillauto"); pFillLen = P ("filllen"); pFillHot = P ("fillhot"); pFillEnd = P ("fillend"); pStyle = P ("style"); fills.fill (noFill()); liveFills = fills; fillSeed = lastSeed = Random::getSystemRandom().nextInt (1 << 20) + 1; for (int i = 0; i < fx::kPedals; ++i) pPedalOn[(size_t) i] = P (("s" + String (i + 1) + "on").toRawUTF8());
    for (int k = 0; k < drum::kPads; ++k)
    {
        auto& q = pp[(size_t) k]; auto at = [this, k] (const String& w) { return P (padId (k, w)); };
        q.level = at ("level"); q.pitchEnv = at ("penv"); q.pitchRate = at ("prate"); q.toLevel = at ("slev"); q.toPitch = at ("stune"); q.toDecay = at ("sdec"); q.toCutoff = at ("scut"); q.poly = at ("poly"); q.group = at ("group"); q.out = at ("out"); q.fx = at ("fx"); q.mute = at ("mute"); q.solo = at ("solo");
        for (int w = 0; w < 2; ++w) { auto& a = q.part[w]; const String x = w == 0 ? "a_" : "b_"; std::atomic<float>** to[] { &a.level, &a.pan, &a.tune, &a.decay, &a.filter, &a.cutoff, &a.reso, &a.env, &a.rate, &a.reverse }; for (int i = 0; i < 10; ++i) *to[i] = at (x + kPartIds[i]); }
    }
    adv.bind (apvts); row.bind (apvts, *this); right.bind (apvts, *this); events.reserve (512);
    for (int i = 0; i < drum::kPatterns; ++i) bank[(size_t) i] = drum::Pattern::parse (drum::factory()[(size_t) i].first, drum::factory()[(size_t) i].second);
    liveBank = bank; seed = (uint32) Random::getSystemRandom().nextInt(); setCurrentProgram (0);
    compare.save = [this] (ValueTree& t) { t.setProperty ("bank", bankText(), nullptr); t.setProperty ("fills", fillsText(), nullptr); t.setProperty ("order", row.orderText(), nullptr); t.setProperty ("program", program, nullptr); t.setProperty ("waves", keysText(), nullptr); t.setProperty ("kit", ownKit, nullptr); };
    compare.load = [this] (const ValueTree& t) { bankFrom (t["bank"].toString()); fillsFrom (t["fills"].toString()); row.orderFrom (t["order"].toString()); program = t.getProperty ("program", 0); ownKit = t["kit"].toString(); keysFrom (t["waves"].toString()); };
    compare.leave = [] (const String& id) { return id == "run" || id == "rec" || id == "wheel" || id == "fill"; };       // A / B while it plays
}

// ------------------------------------------------------------------ waves and kits
void DrumProcessor::put (const String& id, float v) { if (auto* q = apvts.getParameter (id)) { const float x = q->convertTo0to1 (v); if (std::abs (x - q->getValue()) > 1.0e-6f) q->setValueNotifyingHost (x); } }
void DrumProcessor::publish()       // to the audio thread; what it may still be playing is kept until nobody has it
{
    for (auto& a : waves) for (auto& w : a) if (w != nullptr && std::find (kept.begin(), kept.end(), w) == kept.end()) kept.push_back (w);
    { const SpinLock::ScopedLockType l (waveLock); shared = waves; } ++waveVersion; ++soundVersion;
    kept.erase (std::remove_if (kept.begin(), kept.end(), [] (const drum::Wave::Ptr& w) { return w->getReferenceCount() <= (w->synth ? 1 : 2); }), kept.end()); library.tidy();
}
void DrumProcessor::setWave (int k, int w, const String& key)
{
    keys[(size_t) k][(size_t) w] = key; waves[(size_t) k][(size_t) w] = library.load (key); publish(); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}
void DrumProcessor::hear (int k, int part, drum::Wave::Ptr w)
{
    if (w == nullptr && heard.wave == nullptr) return; if (w != nullptr && std::find (kept.begin(), kept.end(), w) == kept.end()) kept.push_back (w); { const SpinLock::ScopedLockType l (waveLock); heard = { w, jlimit (0, drum::kPads - 1, k), jlimit (0, 1, part) }; } ++heardVersion;
    kept.erase (std::remove_if (kept.begin(), kept.end(), [] (const drum::Wave::Ptr& q) { return q->getReferenceCount() <= (q->synth ? 1 : 2); }), kept.end()); library.tidy();
}
void DrumProcessor::setFolder (const File& f, bool keep) { library.setFolder (f, keep); for (size_t k = 0; k < drum::kPads; ++k) for (size_t w = 0; w < 2; ++w) if (keys[k][w].isNotEmpty() && waves[k][w] == nullptr) waves[k][w] = library.load (keys[k][w]); publish(); }
String DrumProcessor::keysText() const { StringArray t; for (auto& a : keys) for (auto& k : a) t.add (k); return t.joinIntoString ("|"); }
void DrumProcessor::keysFrom (const String& text)
{
    auto t = StringArray::fromTokens (text, "|", ""); if (t.size() != 2 * drum::kPads) return;
    for (int i = 0; i < t.size(); ++i) { auto& k = keys[(size_t) i / 2][(size_t) i % 2]; auto& w = waves[(size_t) i / 2][(size_t) i % 2]; if (k == t[i] && w != nullptr) continue; k = t[i]; w = library.load (k); } publish();
}
void DrumProcessor::padToRest (int k)
{
    auto rest = [this, k] (const String& w) { if (auto* q = apvts.getParameter (padId (k, w))) if (q->getValue() != q->getDefaultValue()) q->setValueNotifyingHost (q->getDefaultValue()); };
    for (auto* id : kPadIds) rest (id); for (auto* id : kPartIds) { rest ("a_" + String (id)); rest ("b_" + String (id)); }
}
void DrumProcessor::pedalsOnAll() { put ("fxto", 0); }
void DrumProcessor::pedalsOn (int k)
{
    if (wholeKit()) { for (int i = 0; i < drum::kPads; ++i) put (padId (i, "fx"), i == k ? 10.0f : 0.0f); put ("fxto", 1); return; }
    put (padId (k, "fx"), pp[(size_t) k].fx->load() > 0 ? 0.0f : 10.0f); for (auto& q : pp) if (q.fx->load() > 0) return;
    put ("fxto", 0);      // nobody left: all of them again
}
int DrumProcessor::getNumPrograms() { return (int) drum::kits().size(); }
const String DrumProcessor::getProgramName (int i) { return isPositiveAndBelow (i, getNumPrograms()) ? drum::kits()[(size_t) i].name : ""; }
void DrumProcessor::setCurrentProgram (int i)
{
    if (! isPositiveAndBelow (i, getNumPrograms())) return; program = i; ownKit = {}; const auto& kit = drum::kits()[(size_t) i];
    for (int k = 0; k < drum::kPads; ++k)
    {
        const auto& s = kit.pads[(size_t) k]; padToRest (k); for (auto& [id, v] : s.values) put (padId (k, id), v);
        if (kit.trim != 0) put (padId (k, "level"), apvts.getRawParameterValue (padId (k, "level"))->load() + kit.trim);
        keys[(size_t) k] = { ownText (s.a), ownText (s.b) }; for (size_t w = 0; w < 2; ++w) waves[(size_t) k][w] = library.load (keys[(size_t) k][w]);
    }
    put ("converter", kit.converter); publish();
}
bool DrumProcessor::kitFromFolder (const String& part, bool any)
{
    const auto kit = library.kitFrom (part, any ? &Random::getSystemRandom() : nullptr); int n = 0; for (auto& k : kit) n += k.isNotEmpty(); if (n == 0) return false;
    for (int k = 0; k < drum::kPads; ++k) { if (kit[(size_t) k].isEmpty()) continue; padToRest (k); if (k == 6 || k == 10) put (padId (k, "group"), 1); keys[(size_t) k] = { kit[(size_t) k], String() }; waves[(size_t) k] = { library.load (kit[(size_t) k]), nullptr }; }
    ownKit = part.isEmpty() ? library.folder().getFileName() : part.trimCharactersAtEnd ("/").fromLastOccurrenceOf ("/", false, false); if (part.isEmpty() || ! part.containsChar ('/')) ownKit = library.folder().getFileName(); put ("converter", 0); publish(); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); return true;
}
// of what is not in a pad, what belongs to a kit: the pedals, ADVANCED and the volume. Not the pattern, nor the tempo, nor the wheel
static const StringArray& mixIds()
{
    static const StringArray all = [] { StringArray t { "volume", "fxto" }; std::vector<std::unique_ptr<RangedAudioParameter>> p; fx::PedalRow::addParameters (p); for (auto& q : p) t.add (q->paramID); for (auto& id : decade::Advanced::ids()) t.addIfNotAlreadyThere (id); return t; }(); return all;
}
bool DrumProcessor::saveKit (const File& f)
{
    XmlElement x ("TR31NT4KIT"); x.setAttribute ("waves", keysText()); x.setAttribute ("converter", pConv->load());
    { auto* m = x.createNewChildElement ("MIX"); m->setAttribute ("order", row.orderText()); for (auto& id : mixIds()) m->setAttribute (id, apvts.getRawParameterValue (id)->load()); for (int k = 0; k < drum::kPads; ++k) for (auto* id : { "fx", "mute" }) m->setAttribute (padId (k, id), apvts.getRawParameterValue (padId (k, id))->load()); }
    for (int k = 0; k < drum::kPads; ++k) { auto* e = x.createNewChildElement ("PAD"); auto one = [&] (const String& id) { e->setAttribute (id, apvts.getRawParameterValue (padId (k, id))->load()); }; for (auto* id : kPadIds) one (id); for (auto* id : kPartIds) { one ("a_" + String (id)); one ("b_" + String (id)); } }
    if (f.getParentDirectory().createDirectory().failed() || ! x.writeTo (f)) return false; ownKit = f.getFileNameWithoutExtension(); return true;
}
bool DrumProcessor::loadKit (const File& f)
{
    const auto x = parseXML (f); if (x == nullptr || ! x->hasTagName ("TR31NT4KIT")) return false; int k = 0;
    for (auto* e : x->getChildWithTagNameIterator ("PAD")) { if (k >= drum::kPads) break; padToRest (k); for (int i = 0; i < e->getNumAttributes(); ++i) if (const float v = e->getAttributeValue (i).getFloatValue(); std::isfinite (v)) put (padId (k, e->getAttributeName (i)), v); ++k; }
    if (const auto* m = x->getChildByName ("MIX"); m != nullptr && kitsWhole())      // the kits of before have none: what there is stays
    {
        auto one = [&] (const String& id) { if (m->hasAttribute (id)) if (const float v = m->getStringAttribute (id).getFloatValue(); std::isfinite (v)) put (id, v); }; for (auto& id : mixIds()) one (id); for (int i = 0; i < drum::kPads; ++i) for (auto* id : { "fx", "mute" }) one (padId (i, id)); row.orderFrom (m->getStringAttribute ("order"));
    }
    put ("converter", (float) x->getDoubleAttribute ("converter")); keysFrom (x->getStringAttribute ("waves")); ownKit = f.getFileNameWithoutExtension(); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); return true;
}

// ------------------------------------------------------------------ patterns and state
void DrumProcessor::setPattern (int i, const drum::Pattern& p)
{
    { const SpinLock::ScopedLockType l (bankLock); bank[(size_t) i] = p; }
    ++bankVersion; updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
}
drum::Dice DrumProcessor::dice() const { auto v = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); }; return { (int) v ("style"), v ("density") / 10.0, v ("ghosts") / 10.0 }; }
String DrumProcessor::bankText() const { StringArray t; for (int i = 0; i < drum::kPatterns; ++i) t.add (pattern (i).toText()); return t.joinIntoString ("|"); }
void DrumProcessor::bankFrom (const String& text)
{
    auto t = StringArray::fromTokens (text, "|", ""); if (t.size() != drum::kPatterns) return; std::array<drum::Pattern, drum::kPatterns> b; for (int i = 0; i < drum::kPatterns; ++i) b[(size_t) i] = drum::Pattern::fromText (t[i]);
    { const SpinLock::ScopedLockType l (bankLock); std::copy (b.begin(), b.end(), bank.begin()); } ++bankVersion;
}
String DrumProcessor::fillsText() const { StringArray t; for (int i = 0; i < drum::kPatterns; ++i) t.add (hasFill (i) ? fill (i).toText() : String()); return t.joinIntoString ("|"); }
void DrumProcessor::fillsFrom (const String& text)      // a session of before had none
{
    auto t = StringArray::fromTokens (text, "|", ""); std::array<drum::Pattern, drum::kPatterns> b; for (int i = 0; i < drum::kPatterns; ++i) b[(size_t) i] = t[i].isEmpty() ? noFill() : drum::Pattern::fromText (t[i]);
    { const SpinLock::ScopedLockType l (bankLock); fills = b; } ++bankVersion;
}
drum::Pattern DrumProcessor::fill (int i) const
{
    { const SpinLock::ScopedLockType l (bankLock); if (fills[(size_t) i].length > 0) return fills[(size_t) i]; }
    const auto p = pattern (i); auto ask = fillAsk(); if (! running.load()) { ask.pads = 0; for (int k = 0; k < drum::kPads; ++k) if (waves[(size_t) k][0] != nullptr || waves[(size_t) k][1] != nullptr) ask.pads |= 1u << k; } ask.seed = lastSeed.load();
    return drum::makeFill (p, drum::barOf (p.length, barSteps(), jlimit (0, p.length - 1, lastBar.load())), ask);
}
void DrumProcessor::setFill (int i, const drum::Pattern& p) { { const SpinLock::ScopedLockType l (bankLock); fills[(size_t) i] = p; } ++bankVersion; updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
void DrumProcessor::dropFill (int i) { setFill (i, noFill()); }
void DrumProcessor::newFill() { const int s = Random::getSystemRandom().nextInt (1 << 20) + 1; fillSeed = s; lastSeed = s; updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
void DrumProcessor::hearFill()      // with nothing playing: the bar with its fill, once
{
    const int i = chosen(); const auto p = pattern (i); auto q = drum::inBar (fill (i), p, lastBarOf (p)); q.from = 0; drum::Pattern end; end.length = drum::kSteps; if (pFillEnd->load() > 0.5f) for (int k : { 0, 11 }) end.tracks[(size_t) k][0] = drum::landing (k); audition ({ q, end }); hearing = true;
}
void DrumProcessor::endHearing() { if (hearing && (running.load() || ! isAuditioning() || (nowPattern.load() == drum::kPatterns + 1 && nowStep.load() >= 1))) { hearing = false; audition ({}); } }
File DrumProcessor::exportFill (int i, bool wholeBar) const
{
    const auto p = pattern (i); auto q = drum::inBar (fill (i), p, lastBarOf (p)); if (wholeBar) q.from = 0;
    auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("TR31NT4 " + nameOf (i) + (wholeBar ? " bar with fill.mid" : " fill.mid")); writeMidi (q, f); return f;
}
void DrumProcessor::getStateInformation (MemoryBlock& mb)
{
    auto s = apvts.copyState(); s.setProperty ("stateVersion", zurra::kStateVersion, nullptr); s.setProperty ("program", program, nullptr); s.setProperty ("bank", bankText(), nullptr); s.setProperty ("fills", fillsText(), nullptr); s.setProperty ("fillseed", fillSeed.load(), nullptr); s.setProperty ("order", row.orderText(), nullptr); s.setProperty ("waves", keysText(), nullptr); s.setProperty ("kit", ownKit, nullptr); s.setProperty ("pad", pad.load(), nullptr);
    if (auto xml = s.createXml()) copyXmlToBinary (*xml, mb);
}
void DrumProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size)) if (xml->hasTagName (apvts.state.getType()))
    {
        auto s = ValueTree::fromXml (*xml); apvts.replaceState (s); program = s.getProperty ("program", 0); ownKit = s["kit"].toString(); pad = jlimit (0, drum::kPads - 1, (int) s.getProperty ("pad", 0));
        fillsFrom (s["fills"].toString()); if (s.hasProperty ("fillseed")) fillSeed = lastSeed = (int) s["fillseed"]; bankFrom (s["bank"].toString()); row.orderFrom (s["order"].toString()); keysFrom (s["waves"].toString()); put ("rec", 0); put ("wheel", 0); put ("fill", 0);
    }
}
std::vector<drum::Pattern> DrumProcessor::patternsOf (const drum::Clip& c, double speed, int most) const { return drum::patternsOf (c, speed, kRateBeats[(int) pRate->load()], 0.005 * pSwing->load(), most); }
void DrumProcessor::audition (const std::vector<drum::Pattern>& p)
{
    hearing = false; if (p.empty() && trialCount.load() == 0) return; { const SpinLock::ScopedLockType l (bankLock); const int n = jmin (kTrials, (int) p.size()); for (int i = 0; i < n; ++i) bank[(size_t) (drum::kPatterns + i)] = p[(size_t) i]; trialCount = n; ++trialVersion; } ++bankVersion;
}
File DrumProcessor::exportMidi (int i) const { auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("TR31NT4 " + nameOf (i) + ".mid"); writeMidi (i, f); return f; }
bool DrumProcessor::writeMidi (int i, const File& file) const { return writeMidi (pattern (i), file); }
bool DrumProcessor::writeMidi (const drum::Pattern& p, const File& file) const      // of a fill, from where it starts
{
    MidiMessageSequence seq; seq.addEvent (MidiMessage::textMetaEvent (3, drum::kMidiMark), 0); if (p.from == 0) seq.addEvent (MidiMessage::textMetaEvent (1, drum::kWholeMark + String (kRateBeats[(int) pRate->load()], 6) + " " + String (0.005 * pSwing->load(), 4) + " " + p.toText()), 0); const double step = 480.0 * kRateBeats[(int) pRate->load()], swing = 0.005 * pSwing->load();
    for (int k = 0; k < drum::kPads; ++k) for (int n = p.from; n < p.length; ++n) if (const auto& s = p.tracks[(size_t) k][(size_t) n]; s.on) for (int h = 0; h < s.hits; ++h)
    { const double on = jmax (0.0, step * (n - p.from + (n & 1 ? swing : 0.0) + 0.01 * s.shift + (double) h / s.hits)); seq.addEvent (MidiMessage::noteOn (10, drum::kFirstKey + k, (uint8) s.vel), on); seq.addEvent (MidiMessage::noteOff (10, drum::kFirstKey + k), on + 0.4 * step / s.hits); }
    seq.sort(); seq.updateMatchedPairs(); seq.addEvent (MidiMessage::endOfTrack(), jmax ((p.length - p.from) * step, seq.getEndTime())); MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack (seq);
    file.getParentDirectory().createDirectory(); file.deleteFile(); FileOutputStream o (file); return o.openedOk() && f.writeTo (o);
}
void DrumProcessor::handleAsyncUpdate()      // what the audio thread asked for
{
    auto one = [this] (const char* id, float v) { auto* q = apvts.getParameter (id); q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 (v)); q->endChangeGesture(); };
    if (stopRun.exchange (false)) { one ("run", 0.0f); runHeld = false; }
    if (const int n = askedByKey.load(); n >= 0) { one ("pattern", (float) n); int same = n; askedByKey.compare_exchange_strong (same, -1); }
    if (const int n = writtenFifo.getNumReady(); n > 0)
    {
        { const SpinLock::ScopedLockType l (bankLock); const auto s = writtenFifo.read (n); s.forEach ([this] (int i) { const auto& w = written[(size_t) i]; bank[(size_t) w.pat].tracks[(size_t) w.pad][(size_t) w.step] = w.hit; }); }
        ++bankVersion; updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true));
    }
}

// ------------------------------------------------------------------ audio
bool DrumProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    if (l.getMainOutputChannelSet() != AudioChannelSet::stereo() && l.getMainOutputChannelSet() != AudioChannelSet::mono()) return false;
    for (int i = 1; i < l.outputBuses.size(); ++i) if (! l.outputBuses[i].isDisabled() && l.outputBuses[i] != AudioChannelSet::stereo()) return false; return true;
}
void DrumProcessor::prepareDsp (double rate, int)
{
    sr = rate; os = std::make_unique<dsp::Oversampling<float>> (2, kOrder, dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true); os->initProcessing (kChunk); row.prepare (rate * (double) os->getOversamplingFactor()); right.prepare (rate * (double) os->getOversamplingFactor());
    adv.prepare (rate); osDelay = roundToInt (os->getLatencyInSamples()); auxDelay = osDelay + adv.latency(); fxBuf.setSize (2, kChunk); fxRest = 1 << 30; fxWide = false; fxSide = 0; scratch.setSize (2, kChunk); dry.setSize (2, osDelay + 1); dry.clear(); aux.setSize (2 * kOuts, auxDelay + 1); aux.clear(); dryAt = 0; converter.prepare (rate); converterMix = 0;
    sVol.reset (rate, 0.03); sVol.setCurrentAndTargetValue (Decibels::decibelsToGain (pVol->load(), -40.0f)); for (auto& v : voices) v = {}; for (auto& t : tapped) t = 0; wheelNow = {}; midiWheel = 0; fxNow = {}; events.clear();
    wasRunning = hostWas = false; runHeld = false; freeBeat = doneTo = 0; lastPattern = wanted = (int) pPattern->load(); latched = -1; skip.fill (std::numeric_limits<int64>::min()); liveWaves = liveVersion = -1; setLatencySamples (auxDelay);
}
// the twelve pads from C1 up, and the rest of the drums of General MIDI where they are missed
int DrumProcessor::padOfKey (int n)
{
    if (n >= drum::kFirstKey && n < drum::kFirstKey + drum::kPads) return n - drum::kFirstKey;
    switch (n) { case 35: return 0; case 48: case 50: return 9; case 49: case 52: case 55: case 57: return 11; case 51: case 53: case 59: return 8; default: return -1; }
}
void DrumProcessor::handle (const MidiMessage& m, int at)
{
    if (m.isNoteOn())
    {
        const int n = m.getNoteNumber(), k = padOfKey (n);
        if (n >= kPatternKeys && n < kPatternKeys + drum::kPatterns) { wanted = n - kPatternKeys; askedByKey = wanted; triggerAsyncUpdate(); }
        else if (n == kFillKey) fillAsked = true;
        else if (k >= 0) { drum::Hit h; h.on = true; h.vel = (int8) m.getVelocity(); events.push_back ({ at, k, m.getFloatVelocity(), h, true }); }
    }
    else if (m.isPitchWheel()) midiWheel = (float) (m.getPitchWheelValue() - 8192) / 8192.0f;
    else if (m.isAllSoundOff() || m.isAllNotesOff()) for (auto& v : voices) v.v.stop();
}
int DrumProcessor::chainLength (int first) const { int n = 0; if (first >= drum::kPatterns) { for (int i = 0; i < jmax (1, liveTrial); ++i) n += liveBank[(size_t) (drum::kPatterns + i)].length; return jmax (1, n); } for (int i = 0, c = (int) pChain->load(); i < c; ++i) n += liveBank[(size_t) ((first + i) % drum::kPatterns)].length; return jmax (1, n); }
// which pattern and which of its steps a step of the song is, and in which bar. The chosen one waits for the end of the one that sounds
DrumProcessor::Spot DrumProcessor::spotOf (int64 count)
{
    int first = playing; int total = chainLength (first); int64 at = count - cycleStart;
    if (at < 0) { at %= total; if (at < 0) at += total; } else if (at >= total) { if (first < drum::kPatterns) { if (latched < 0) latched = wanted; first = latched; } at -= total; total = chainLength (first); at %= total; }
    Spot s; const int64 round = count - at; const int steps = barSteps(); int before = 0; s.pat = first; while (at >= liveBank[(size_t) s.pat].length) { const int len = liveBank[(size_t) s.pat].length; at -= len; before += drum::barsOf (len, steps); s.pat = first >= drum::kPatterns ? drum::kPatterns + (s.pat + 1 - drum::kPatterns) % jmax (1, liveTrial) : (s.pat + 1) % drum::kPatterns; } s.index = (int) at;
    int bars = 0; if (first < drum::kPatterns) for (int i = 0, c = (int) pChain->load(); i < c; ++i) bars += drum::barsOf (liveBank[(size_t) ((first + i) % drum::kPatterns)].length, steps);
    s.bar = drum::barOf (liveBank[(size_t) s.pat].length, steps, s.index); s.start = count - (s.index - s.bar.from); s.number = (int64) std::floor ((double) round / total + 1.0e-9) * bars + before + s.bar.from / steps; return s;
}

// ------------------------------------------------------------------ the fills
int DrumProcessor::barSteps() const { return roundToInt (4.0 / kRateBeats[(int) pRate->load()]); }
drum::FillAsk DrumProcessor::fillAsk() const { drum::FillAsk a; a.length = (int) pFillLen->load(); a.hot = 0.1 * pFillHot->load(); a.style = (int) pStyle->load(); a.pads = heardPads.load(); return a; }
bool DrumProcessor::hasFillAt (const Spot& s) const
{
    if (liveTrial > 0 || s.pat >= drum::kPatterns) return false; if (s.start == fillStart) return true;
    if (const int n = (int) pFillAuto->load(); n > 0 && s.number >= 0 && (s.number + 1) % (1 << n) == 0) return true;
    return fillShown.load() == s.pat && s.bar.to == liveBank[(size_t) s.pat].length && ! isNonRealtime();
}
const drum::Pattern& DrumProcessor::fillFor (const Spot& s)      // the same place of the song has the same fill, until one asks for a new one
{
    if (const auto& own = liveFills[(size_t) s.pat]; own.length > 0) return own; auto ask = fillAsk(); const float key = (float) ask.length * 1000 + (float) ask.style * 100 + pFillHot->load(); const int64 seed = (int64) fillSeed.load() * 1000003 + s.start * 31 + s.pat;
    for (auto& m : made) if (m.start == s.start && m.pat == s.pat && m.version == liveVersion && m.seed == seed && m.key == key) return m.p;
    ask.seed = (int64) (int) (seed ^ (seed >> 32)); auto& m = made[(size_t) (madeNext ^= 1)]; m.start = s.start; m.seed = seed; m.pat = s.pat; m.version = liveVersion; m.key = key; m.p = drum::makeFill (liveBank[(size_t) s.pat], s.bar, ask); lastSeed = (int) ask.seed; lastBar = s.bar.from; return m.p;
}
// the bar that plays ends in one; too close to its end, the next
void DrumProcessor::askFill (double at, bool held)
{
    const auto s = spotOf ((int64) std::floor (at + 1.0e-6)); if (held) { if (s.start != fillEdge) fillStart = fillEdge = s.start; return; }
    fillEdge = s.start; const int64 end = s.start + (s.bar.to - s.bar.from); fillStart = (double) end - at < 0.125 * s.bar.steps ? end : s.start;
}
// the hits between two places of the song, in steps
void DrumProcessor::gather (double from, double to, int at, int n)
{
    const double swing = 0.005 * pSwing->load(), feel = 0.1 * pFeel->load(), odds = to > from ? n / (to - from) : 0.0;
    for (int64 count = (int64) std::floor (from) - 2; count <= (int64) std::floor (to) + 1; ++count)
    {
        if (count < 0 && ! hostWas) continue; const auto spot = spotOf (count); const int pat = spot.pat, index = spot.index; const drum::Pattern* own = nullptr; int in = 0;
        if (hasFillAt (spot)) { const auto& f = fillFor (spot); in = f.length - (spot.bar.to - index); if (in >= f.from && in >= 0) { own = &f; landAt = spot.start + (spot.bar.to - spot.bar.from); } } const bool lands = count == landAt && own == nullptr && pFillEnd->load() > 0.5f && liveTrial <= 0;
        for (int k = 0; k < drum::kPads; ++k)
        {
            auto s = own != nullptr ? own->tracks[(size_t) k][(size_t) in] : liveBank[(size_t) pat].tracks[(size_t) k][(size_t) index]; if (lands && (k == 0 || k == 11) && ! s.on) s = drum::landing (k); if (! s.on || skip[(size_t) k] == count) continue;
            auto dice = [&] (uint32 salt) { uint32 x = seed ^ (uint32) count * 2654435761u ^ (uint32) (k + 1) * 40503u ^ salt; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16; return (double) x / 4294967296.0; };      // the same answer for every hit of the step
            if (s.chance < 10 && dice (1) >= 0.1 * s.chance) continue; const double loose = feel > 0 ? feel * 0.12 * (dice (7) - 0.5) : 0.0;
            for (int h = 0; h < s.hits; ++h)
            {
                const double when = (double) count + ((count & 1) ? swing : 0.0) + 0.01 * s.shift + loose + (double) h / s.hits; if (when < from || when >= to) continue;
                const float v = jlimit (0.02f, 1.0f, (float) s.vel / 127.0f * (feel > 0 ? (float) (1.0 + feel * 0.35 * (dice (11 + (uint32) h) - 0.5)) : 1.0f));
                events.push_back ({ at + jlimit (0, n - 1, (int) ((when - from) * odds)), k, v, s, false });
                // the wheel, held while it records, goes into what plays
                if (pRec->load() > 0.5f && liveTrial <= 0 && own == nullptr && ! lands && (wheelHeld.load() || std::abs (midiWheel) > 0.01f) && wheelTouches (k))
                { auto w = s; const auto t = (size_t) pTarget->load(); w.bend[t] = (int8) jlimit (-100, 100, roundToInt (100.0 * wheelNow[t])); events.back().hit = w; write (pat, index, k, w); }
            }
        }
    }
}
void DrumProcessor::write (int pat, int step, int k, const drum::Hit& h)
{
    liveBank[(size_t) pat].tracks[(size_t) k][(size_t) step] = h; const auto s = writtenFifo.write (1); s.forEach ([&] (int i) { written[(size_t) i] = { pat, step, k, h }; }); triggerAsyncUpdate();
}
static decade::DrumWave view (const drum::Wave::Ptr& p) { decade::DrumWave d; if (p == nullptr) return d; d.channels = p->channels(); d.length = p->length(); d.rate = p->rate; d.loops = p->loops; if (p->synth) { d.synth = &p->recipe; return d; } for (int c = 0; c < d.channels; ++c) d.data[c] = p->data.getReadPointer (c); return d; }
void DrumProcessor::playHeard()
{
    { const SpinLock::ScopedTryLockType l (waveLock); if (! l.isLocked()) return; heardSeen = heardVersion.load(); heardLive = heard; }
    for (auto& v : voices) if (v.trial && v.v.isLive()) v.v.stop(); if (heardLive.wave == nullptr) return; Voice* to = nullptr; for (auto& v : voices) { if (! v.v.isLive()) { to = &v; break; } if (to == nullptr || v.v.age > to->v.age) to = &v; }
    const size_t p = (size_t) heardLive.part; to->trial = true; to->pad = heardLive.pad; to->hit = {}; to->w = {}; to->w[p] = heardLive.wave; to->v.start (view (to->w[0]), view (to->w[1]), 0.79, sr); ++strikes[(size_t) heardLive.pad];
}
void DrumProcessor::strike (const Event& e, double step)
{
    const auto k = (size_t) e.pad; auto hit = e.hit;
    if (e.byHand && pRec->load() > 0.5f && running.load() && liveTrial <= 0)      // where it falls in the pattern
    {
        const double swing = 0.005 * pSwing->load(); int64 count = (int64) std::floor (step + 0.5); double off = step - (double) count - ((count & 1) ? swing : 0.0); if (off < -0.5) { --count; off = step - (double) count - ((count & 1) ? swing : 0.0); }
        if (count >= 0) { int pat = 0, index = 0; locate (count, pat, index); hit.shift = pQuant->load() > 0.5f ? (int8) 0 : (int8) jlimit (-50, 50, roundToInt (100.0 * off)); if (std::abs (wheelNow[(size_t) pTarget->load()]) > 0.01 && wheelTouches (e.pad)) hit.bend[(size_t) pTarget->load()] = (int8) jlimit (-100, 100, roundToInt (100.0 * wheelNow[(size_t) pTarget->load()])); write (pat, index, e.pad, hit); skip[k] = count; }
    }
    ++strikes[k]; if (now[k].silent) return; const auto& w = live[k]; if (w[0] == nullptr && w[1] == nullptr) return;
    for (auto& v : voices) if (v.v.isLive() && ((v.pad == e.pad && ! now[k].poly) || (now[k].group > 0 && v.pad >= 0 && now[(size_t) v.pad].group == now[k].group))) v.v.stop();
    Voice* to = nullptr; for (auto& v : voices) { if (! v.v.isLive()) { to = &v; break; } if (to == nullptr || v.v.age > to->v.age) to = &v; }
    to->trial = false; to->pad = e.pad; to->hit = e.byHand ? drum::Hit() : hit; to->w = w; to->v.start (view (w[0]), view (w[1]), e.vel, sr);
}
void DrumProcessor::readPads()
{
    bool solo = false; for (auto& q : pp) solo = solo || q.solo->load() > 0.5f; auto one = [] (std::atomic<float>* v, double by) { return v->load() * by; };
    for (size_t k = 0; k < drum::kPads; ++k)
    {
        const auto& q = pp[k]; auto& n = now[k]; auto& v = n.voice; const float db = q.level->load(); v.level = db <= -39.9f ? 0.0 : Decibels::decibelsToGain ((double) db); v.pitchEnv = one (q.pitchEnv, 0.1); v.pitchRate = one (q.pitchRate, 0.1); v.toLevel = one (q.toLevel, 1.0 / 7); v.toPitch = one (q.toPitch, 1.0 / 7); v.toDecay = one (q.toDecay, 1.0 / 7); v.toCutoff = one (q.toCutoff, 1.0 / 7);
        n.poly = q.poly->load() > 0.5f; n.group = (int) q.group->load(); n.out = (int) q.out->load(); n.fx = 0.1f * q.fx->load(); n.silent = q.mute->load() > 0.5f || (solo && q.solo->load() <= 0.5f);
        for (size_t w = 0; w < 2; ++w) { const auto& a = q.part[w]; auto& b = v.part[w]; b.level = one (a.level, 0.1); b.pan = one (a.pan, 0.1); b.tune = a.tune->load(); b.decay = one (a.decay, 0.1); b.filter = (int) a.filter->load(); b.cutoff = one (a.cutoff, 0.1); b.reso = one (a.reso, 0.1); b.env = one (a.env, 0.1); b.envRate = one (a.rate, 0.1); b.reverse = a.reverse->load() > 0.5f; }
    }
}

void DrumProcessor::render (AudioBuffer<float>& buffer, MidiBuffer& midi)
{
    bool turned = false; ScopedNoDenormals nd; const int total = buffer.getNumSamples(); buffer.clear();
    if (bankVersion.load() != liveVersion) { const SpinLock::ScopedTryLockType l (bankLock); if (l.isLocked()) { liveVersion = bankVersion.load(); liveBank = bank; liveFills = fills; liveTrial = trialCount.load(); if (trialVersion != liveTrialVersion) { liveTrialVersion = trialVersion; turned = true; } } }
    if (waveVersion.load() != liveWaves) { const SpinLock::ScopedTryLockType l (waveLock); if (l.isLocked()) { liveWaves = waveVersion.load(); live = shared; } }
    if (const int p = (int) pPattern->load(); p != lastPattern) { lastPattern = p; if (askedByKey.load() < 0) wanted = p; }
    readPads(); { uint32 m = 0; for (size_t k = 0; k < drum::kPads; ++k) if (! now[k].silent && (live[k][0] != nullptr || live[k][1] != nullptr)) m |= 1u << k; heardPads = m; }

    // ---- who goes through the pedals. The chosen ones come out by their own out if they all share it; the whole kit is what goes to the mix
    bool pedalsOnNow = false; for (auto* v : pPedalOn) pedalsOnNow = pedalsOnNow || v->load() > 0.5f;
    if (right.getOrder() != row.getOrder()) right.setOrder (row.getOrder());

    // ---- the clock
    const bool sync = pSync->load() > 0.5f; double bpm = pTempo->load(), ppq = 0.0; bool host = false;
    if (auto* ph = getPlayHead()) if (auto pos = ph->getPosition())
    {
        const bool plays = pos->getIsPlaying(); if (hostWas && ! plays && pRun->load() > 0.5f) { runHeld = true; stopRun = true; triggerAsyncUpdate(); }      // the DAW stops, and so does RUN
        hostWas = plays; if (sync) { if (auto b = pos->getBpm()) bpm = jlimit (20.0, 400.0, *b); if (auto q = pos->getPpqPosition()) { ppq = *q; host = plays; } }
    }
    if (pRun->load() <= 0.5f) runHeld = false;
    const double beats = kRateBeats[(int) pRate->load()], perSample = bpm / 60.0 / sr / beats; const bool plays = host || (pRun->load() > 0.5f && ! runHeld), runs = plays || liveTrial > 0;      // perSample: steps
    if (turned && ! plays) wasRunning = false;      // heard by itself, a clip starts at its start
    if (runs && ! wasRunning) freeBeat = 0.0;
    const double begin = host ? ppq / beats : freeBeat;
    if (runs && (! wasRunning || std::abs (begin - doneTo) > 0.05)) { doneTo = begin; playing = liveTrial > 0 ? drum::kPatterns : wanted; latched = -1; const int len = chainLength (playing); cycleStart = (int64) std::floor (std::floor (begin + 1.0e-6) / len) * len; skip.fill (kNever); fillStart = fillEdge = landAt = kNever; }      // it starts, or the song jumped
    else if (runs && turned) { playing = liveTrial > 0 ? drum::kPatterns : wanted; latched = -1; const int len = chainLength (playing); cycleStart = (int64) std::floor (std::floor (doneTo + 1.0e-6) / len) * len; skip.fill (std::numeric_limits<int64>::min()); }      // over what plays, in its time
    if (! runs) nowStep.store (-1); if (! plays) { fillAsked = false; fillWas = pFill->load() > 0.5f; fillState = 0; } if (! runs) fillStart = fillEdge = landAt = kNever;
    wasRunning = runs; running.store (plays);

    sVol.setTargetValue (pVol->load() <= -39.9f ? 0.0f : Decibels::decibelsToGain (pVol->load())); const bool limit = pLimit->load() > 0.5f; adv.update(); const int factor = (int) os->getOversamplingFactor(); const int conv = (int) pConv->load();
    AudioBuffer<float> mainOut = getBusBuffer (buffer, false, 0); std::array<float*, 2 * kOuts> outPtr {}; for (int b = 0; b < kOuts; ++b) if (b + 1 < getBusCount (false) && getBus (false, b + 1)->isEnabled()) { auto o = getBusBuffer (buffer, false, b + 1); if (o.getNumChannels() == 2) { outPtr[(size_t) (2 * b)] = o.getWritePointer (0); outPtr[(size_t) (2 * b + 1)] = o.getWritePointer (1); } }
    auto ownOut = [&outPtr] (int o) { return o > 0 && outPtr[(size_t) (2 * (o - 1))] != nullptr; };
    auto it = midi.cbegin(); float peak = 0.0f; const double range = std::array<double, 3> { 0.25, 0.5, 1.0 }[(size_t) pRange->load()];

    for (int start = 0; start < total; start += kChunk)
    {
        const int n = jmin (kChunk, total - start); events.clear(); double from = 0;
        // ---- the wheel: it glides, and what it does not move goes back to rest
        for (int t = 0; t < drum::kBends; ++t) { const double want = t == (int) pTarget->load() ? jlimit (-1.0, 1.0, range * (pWheel->load() + midiWheel)) : 0.0; wheelNow[(size_t) t] += (1.0 - std::exp (-n / (0.006 * sr))) * (want - wheelNow[(size_t) t]); }
        if (heardVersion.load() != heardSeen) playHeard();
        for (size_t k = 0; k < drum::kPads; ++k) if (const int v = tapped[k].exchange (0); v > 0) { drum::Hit h; h.on = true; h.vel = (int8) v; events.push_back ({ 0, (int) k, (float) v / 127.0f, h, true }); }
        for (; it != midi.cend() && (*it).samplePosition < start + n; ++it) handle ((*it).getMessage(), jlimit (0, n - 1, (*it).samplePosition - start));
        if (runs)
        {
            from = doneTo; const double to = begin + (start + n) * perSample; int len = chainLength (playing);
            while (from >= (double) (cycleStart + len) - 1.0e-9) { cycleStart += len; if (liveTrial <= 0) playing = latched >= 0 ? latched : wanted; latched = -1; len = chainLength (playing); }
            if (liveTrial <= 0 && wanted != playing && latched < 0 && from - (double) cycleStart < 0.5) playing = wanted;      // a change drawn on the bar line may come a hair late: it still goes in
            int pat = 0, index = 0; locate ((int64) std::floor (from + 1.0e-6), pat, index); nowStep.store (index); nowPattern.store (pat);
            if (plays && liveTrial <= 0)
            {
                const bool on = pFill->load() > 0.5f, edge = fillAsked.exchange (false) || (on && ! fillWas); fillWas = on; if (edge) askFill (from, false); else if (on) askFill (from, true);
                const auto s = spotOf ((int64) std::floor (from + 1.0e-6)); int state = fillStart != kNever && fillStart > s.start ? 1 : 0; if (hasFillAt (s)) { const auto& f = fillFor (s); state = f.length - (s.bar.to - s.index) >= f.from ? 2 : 1; } fillState = state;
            }
            if (to > from) { gather (from, to, 0, n); doneTo = to; }
        }
        for (size_t i = 1; i < events.size(); ++i)      // by hand: std::stable_sort asks for memory
        {
            const Event e = events[i]; size_t j = i;
            for (; j > 0 && e.at < events[j - 1].at; --j) events[j] = events[j - 1];
            events[j] = e;
        }

        // ---- the voices, cut where something starts
        float* mixL = mainOut.getWritePointer (0, start); float* mixR = mainOut.getNumChannels() > 1 ? mainOut.getWritePointer (1, start) : nullptr; float sum[2][kChunk] {}, out[2 * kOuts][kChunk] {}; fxBuf.clear(); auto* wetL = fxBuf.getWritePointer (0); auto* wetR = fxBuf.getWritePointer (1); size_t next = 0;
        for (int at = 0; at < n;)
        {
            while (next < events.size() && events[next].at <= at) { strike (events[next], from + events[next].at * perSample); ++next; }
            const int end = next < events.size() ? jmin (n, events[next].at) : n, m = end - at;
            for (auto& v : voices)
            {
                if (! v.v.isLive()) continue; const auto k = (size_t) v.pad; const auto& q = now[k]; float l[kChunk] {}, r[kChunk] {}; std::array<double, drum::kBends> b; const bool w = wheelTouches (v.pad); for (size_t t = 0; t < b.size(); ++t) b[t] = jlimit (-1.0, 1.0, 0.01 * v.hit.bend[t] + (w ? wheelNow[t] : 0.0));
                v.v.process (q.voice, { b[0], b[1], b[2], b[3], b[4] }, l, r, m); const int o = q.out - 1; const bool own = ownOut (q.out); float* tl = own ? out[2 * o] : sum[0]; float* tr = own ? out[2 * o + 1] : sum[1]; const float f = fxNow[k];
                for (int i = 0; i < m; ++i) { tl[at + i] += (1 - f) * l[i]; tr[at + i] += (1 - f) * r[i]; wetL[at + i] += f * l[i]; wetR[at + i] += f * r[i]; }
            }
            at = end;
        }
        for (size_t k = 0; k < drum::kPads; ++k) { const float to = ! pedalsOnNow ? 0.0f : ! wholeKit() ? now[k].fx : ownOut (now[k].out) ? 0.0f : 1.0f; fxNow[k] = std::abs (to - fxNow[k]) < 0.001f ? to : fxNow[k] + 0.15f * (to - fxNow[k]); }

        // ---- the pedals, and everything else as late as they are
        fxRest = pedalsOnNow ? 0 : jmin (fxRest + n, 1 << 30);
        if (fxRest < (int) (0.3 * sr))      // a while after the last one goes off they rest, and cost nothing
        {
            if (! fxWide) for (int i = 0; i < n; ++i) if (std::abs (wetL[i] - wetR[i]) > 1.0e-5f) { fxWide = true; if (fxLoud < 0.01f) fxSide = 1; break; }      // over a tail the other side comes in little by little; out of silence, at once
            fxBuf.applyGain (0, n, kMix); dsp::AudioBlock<float> block (fxBuf.getArrayOfWritePointers(), 2, (size_t) n); auto up = os->processSamplesUp (block); const int m = n * factor; auto* a = up.getChannelPointer (0); auto* b = up.getChannelPointer (1);
            row.process (a, m, bpm);
            if (fxWide) { right.process (b, m, bpm); const float by = (float) (1.0 / (0.01 * sr * factor)); for (int i = 0; i < m; ++i) { fxSide = jmin (1.0f, fxSide + by); b[i] = a[i] + fxSide * (b[i] - a[i]); } } else std::copy (a, a + m, b);
            fxLoud = FloatVectorOperations::findMaximum (a, m) - FloatVectorOperations::findMinimum (a, m); os->processSamplesDown (block); resting = false;
        }
        else { if (! resting) os->reset(); resting = true; fxWide = false; fxSide = fxLoud = 0; fxBuf.clear(); }
        int wetOut = -1; if (! wholeKit()) for (auto& q : now) if (q.fx > 0) { if (! ownOut (q.out) || (wetOut >= 0 && wetOut != q.out - 1)) { wetOut = -1; break; } wetOut = q.out - 1; }
        for (int i = 0; i < n; ++i)
        {
            const int w = (dryAt + i) % dry.getNumSamples(), rd = (w + 1) % dry.getNumSamples(), aw = (dryAt + i) % aux.getNumSamples(), ar = (aw + 1) % aux.getNumSamples();
            dry.setSample (0, w, kMix * sum[0][i]); dry.setSample (1, w, kMix * sum[1][i]); float l = dry.getSample (0, rd), r = dry.getSample (1, rd); if (wetOut < 0) { l += wetL[i]; r += wetR[i]; }
            converterMix = jlimit (0.0f, 1.0f, converterMix + (conv > 0 ? 0.005f : -0.005f)); if (conv > 0 || converterMix > 0) { float cl = l, cr = r; converter.process (cl, cr, kConvRate[jmax (1, conv)], kConvBits[jmax (1, conv)]); l += converterMix * (cl - l); r += converterMix * (cr - r); }
            const float g = sVol.getNextValue(); float fl = (float) adv.cut (g * l, 0), fr = (float) adv.cut (g * r, 1); adv.finish (fl, fr, limit, 0.5f * (l + r));
            if (mixR != nullptr) { mixL[i] = fl; mixR[i] = fr; } else mixL[i] = 0.5f * (fl + fr); peak = jmax (peak, std::abs (fl), std::abs (fr));
            for (int c = 0; c < 2 * kOuts; ++c) { aux.setSample (c, aw, kMix * g * out[c][i]); if (wetOut == c / 2) aux.addSample (c, (aw + aux.getNumSamples() - osDelay) % aux.getNumSamples(), g * (c % 2 ? wetR[i] : wetL[i])); if (outPtr[(size_t) c] != nullptr) outPtr[(size_t) c][start + i] = aux.getSample (c, ar); }
        }
        dryAt = (dryAt + n) % (dry.getNumSamples() * aux.getNumSamples());
    }
    if (runs) freeBeat = begin + total * perSample;
    adv.endBlock(); outLevel.store (peak); limitGR.store (adv.gainReduction());
}

AudioProcessorEditor* DrumProcessor::createEditor() { return new DrumEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DrumProcessor(); }
