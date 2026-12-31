#include "Mixer.h"
#include "SceneData.h"
#include <regex>
using namespace mix;

// ---------------------------------------------------------------- names
juce::String plainName (const juce::String& name)
{
    static const juce::String from = juce::String::fromUTF8 ("áàäâãéèëêíìïîóòöôõúùüûñçÁÀÄÂÃÉÈËÊÍÌÏÎÓÒÖÔÕÚÙÜÛÑÇ"), to = "aaaaaeeeeiiiiooooouuuuncaaaaaeeeeiiiiooooouuuunc";
    juce::String s;
    for (auto c : name.toLowerCase())
    {
        if (c >= 0x300 && c < 0x370) continue;                  // a Mac can send the accent as a letter of its own
        const int i = from.indexOfChar (c); if (i >= 0) c = to[i];
        const bool digit = c >= '0' && c <= '9', letter = c >= 'a' && c <= 'z';
        const auto prev = s.isEmpty() ? juce::juce_wchar (' ') : s.getLastCharacter();
        if (digit && prev >= 'a' && prev <= 'z') s << ' ';
        if (digit || letter) s << juce::String::charToString (c); else if (prev != ' ') s << ' ';
    }
    return s.trim();
}
int kindOf (const juce::String& name)
{
    static const auto words = [] { std::vector<std::regex> v; for (auto& k : scene::kinds) v.emplace_back ("\\b(?:" + std::string (k.words) + ")\\b"); return v; }();
    const auto t = plainName (name).toStdString();
    for (int i = 0; i < scene::numKinds - 1; ++i) if (std::regex_search (t, words[(size_t) i])) return i;
    return scene::numKinds - 1;
}
const char* kindId (int k) { return scene::kinds[juce::jlimit (0, scene::numKinds - 1, k)].id; }
static bool among (int k, std::initializer_list<const char*> l) { for (auto* s : l) if (juce::String (kindId (k)) == s) return true; return false; }
bool isAir (int k) { return among (k, { "verb", "delay", "fx" }); }
bool isKit (int k) { return among (k, { "drums", "kick", "snare", "toms", "cymbals", "room" }); }
bool isHits (int k) { return among (k, { "drums", "kick", "snare", "toms", "perc" }); }
static int kindFrom (const juce::String& id) { for (int i = 0; i < scene::numKinds; ++i) if (id == scene::kinds[i].id) return i; return -1; }

float mix::inside (const Duck& d, float o)
{
    const auto side = [] (float x, bool open) { return 1.0f / (1.0f + std::exp (x * (open ? 99.0f : 9.0f))); };
    return side (d.low - o, d.low <= kLow + 0.001f) * side (o - d.high, d.high >= kHigh - 0.02f);
}
bool Plan::operator== (const Plan& o) const
{
    if (count != o.count || halo != o.halo || dryRoom != o.dryRoom || haloX != o.haloX || haloZ != o.haloZ) return false;
    for (int i = 0; i < count; ++i)
    {
        const auto &a = links[(size_t) i], &b = o.links[(size_t) i]; const auto &p = a.duck, &q = b.duck;
        if (a.key != b.key || p.amount != q.amount || p.low != q.low || p.high != q.high || p.attack != q.attack || p.release != q.release || p.side != q.side || p.hits != q.hits || p.ms != q.ms || p.freeze != q.freeze || p.held != q.held) return false;
    }
    return true;
}

// ---------------------------------------------------------------- hub
Hub& Hub::get() { static Hub h; return h; }
Slot* Hub::take()
{
    const juce::ScopedLock sl (lock);
    for (auto& s : slots) if (! s->taken) { s->track.clear(); s->silent = false; s->wanted = false; s->heardAt = 0; for (auto& c : s->usual) for (auto& v : c) v = 0; for (auto& v : s->level) v = 0; s->taken = true; return s.get(); }
    slots.push_back (std::make_unique<Slot>()); slots.back()->taken = true; return slots.back().get();
}
void Hub::giveBack (Slot* s) { if (ear == s || source == s) stopListening(); s->taken = false; }
MixerProcessor* Hub::find (const juce::String& uid) const { for (auto* c : copies) if (c->uid() == uid) return c; return nullptr; }
juce::String Hub::picture() const
{
    juce::XmlElement x ("ROOM"); x.setAttribute ("style", style);
    for (auto* c : copies) { auto* e = x.createNewChildElement ("BUS"); e->setAttribute ("uid", c->uid()); e->addTextElement (c->picture()); }
    return x.toString (juce::XmlElement::TextFormat().singleLine());
}
void Hub::restore (const juce::String& s)
{
    if (auto x = juce::parseXML (s)) { style = x->getStringAttribute ("style", style); for (auto* e : x->getChildIterator()) if (auto* c = find (e->getStringAttribute ("uid"))) c->restore (e->getAllSubText()); }
    touch();
}
void Hub::save() { const juce::ScopedLock sl (lock); auto p = picture(); if (past.empty() || past.back() != p) past.push_back (p); if (past.size() > 60) past.erase (past.begin()); next.clear(); }
bool Hub::undo() { const juce::ScopedLock sl (lock); const auto n = picture(); while (! past.empty() && past.back() == n) past.pop_back(); if (past.empty()) return false; next.push_back (n); const auto p = past.back(); past.pop_back(); restore (p); return true; }
bool Hub::redo() { const juce::ScopedLock sl (lock); if (next.empty()) return false; past.push_back (picture()); const auto p = next.back(); next.pop_back(); restore (p); return true; }
static juce::PropertiesFile::Options prefs() { juce::PropertiesFile::Options o; o.applicationName = "L4 S4L4"; o.folderName = "Zurra"; o.filenameSuffix = "settings"; o.osxLibrarySubFolder = "Application Support"; return o; }
void Hub::loadPrefs() { juce::PropertiesFile f (prefs()); look = juce::jlimit (0, 3, f.getIntValue ("look", 0)); width = juce::jlimit (960, 2400, f.getIntValue ("width", 1360)); }
void Hub::savePrefs() const { juce::PropertiesFile f (prefs()); f.setValue ("look", look); f.setValue ("width", width); f.saveIfNeeded(); }

// ---------------------------------------------------------------- parameters
static juce::String percentPan (float v) { const int n = juce::roundToInt (v); return n == 0 ? juce::String ("C") : (n < 0 ? "L " : "R ") + juce::String (std::abs (n)); }
juce::AudioProcessorValueTreeState::ParameterLayout MixerProcessor::layout()
{
    using F = juce::AudioParameterFloat; using B = juce::AudioParameterBool; using A = juce::AudioParameterFloatAttributes;
    const auto f = [] (const char* id, const char* name, float lo, float hi, float step, float def, const char* unit) { return std::make_unique<F> (juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, step), def, A().withLabel (unit)); };
    const auto b = [] (const char* id, const char* name, bool def) { return std::make_unique<B> (juce::ParameterID { id, 1 }, name, def); };
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<F> (juce::ParameterID { "pan", 1 }, "Pan", juce::NormalisableRange<float> (-100, 100, 0.1f), 0.0f, A().withStringFromValueFunction ([] (float v, int) { return percentPan (v); })));
    l.add (f ("distance", "Distance", 0, 100, 0.1f, 0, "%"), f ("width", "Width", 0, 100, 0.1f, 100, "%"), f ("limit", "Limit", 20, 100, 0.1f, 100, "%"), f ("punch", "Punch", 0, 9, 0.1f, 0, "dB"),
           f ("trim", "Level", -12, 12, 0.1f, 0, "dB"), b ("keep", "Keep level", false), f ("sum", "Max sum", 1, 18, 0.1f, 8, "dB"), b ("lead", "Everyone yields", false), f ("leadamt", "Everyone yields amount", 0, 12, 0.1f, 3, "dB"),
           b ("mute", "Mute", false), b ("solo", "Solo", false), b ("yield", "Yield", true));
    return l;
}

// ---------------------------------------------------------------- a copy
MixerProcessor::MixerProcessor()
    : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo()).withOutput ("Out", juce::AudioChannelSet::stereo())),
      state (*this, nullptr, "BUS", layout()), slot (Hub::get().take())
{
    const auto p = [this] (const char* id) { return state.getRawParameterValue (id); };
    pPan = p ("pan"); pDist = p ("distance"); pWidth = p ("width"); pLimit = p ("limit"); pPunch = p ("punch"); pTrim = p ("trim"); pKeep = p ("keep"); pSum = p ("sum"); pMute = p ("mute"); pSolo = p ("solo"); pYield = p ("yield");
    setLatencySamples (kLatency);
    auto& hub = Hub::get();
    {
        const juce::ScopedLock sl (hub.lock);
        if (! hub.copies.empty() && hub.copies.front()->get ("yield") < 0.5f) if (auto* y = state.getParameter ("yield")) y->setValue (0.0f);
        state.state.setProperty ("uid", juce::Uuid().toString(), nullptr);
        hub.copies.push_back (this);
    }
    for (auto* q : getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q)) state.addParameterListener (r->paramID, this);
    hub.touch(); startTimerHz (20);
}
MixerProcessor::~MixerProcessor()
{
    stopTimer();
    for (auto* q : getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (q)) state.removeParameterListener (r->paramID, this);
    auto& hub = Hub::get();
    { const juce::ScopedLock sl (hub.lock); hub.copies.erase (std::remove (hub.copies.begin(), hub.copies.end(), this), hub.copies.end()); }
    hub.giveBack (slot); hub.touch();
}
void MixerProcessor::ensureUid()
{
    // a duplicated track brings the same name tag along: the newcomer gets its own
    const juce::ScopedLock sl (Hub::get().lock);
    const auto mine = uid(); bool clash = mine.isEmpty();
    for (auto* c : Hub::get().copies) clash = clash || (c != this && c->uid() == mine);
    if (clash) state.state.setProperty ("uid", juce::Uuid().toString(), nullptr);
}
void MixerProcessor::changed() { Hub::get().touch(); updateHostDisplay (ChangeDetails().withNonParameterStateChanged (true)); }
void MixerProcessor::begin (const char* id) { state.getParameter (id)->beginChangeGesture(); }
void MixerProcessor::end (const char* id) { state.getParameter (id)->endChangeGesture(); }
void MixerProcessor::move (const char* id, float v) { auto* p = state.getParameter (id); const float n = p->convertTo0to1 (v); if (std::abs (n - p->getValue()) > 1.0e-6f) p->setValueNotifyingHost (n); fresh = false; Hub::get().touch(); }
void MixerProcessor::set (const char* id, float v) { begin (id); move (id, v); end (id); }
void MixerProcessor::note (const juce::Identifier& id, const juce::var& v) { if (v.isVoid() || v.toString().isEmpty()) state.state.removeProperty (id, nullptr); else state.state.setProperty (id, v, nullptr); fresh = false; changed(); }

juce::String MixerProcessor::busName() const
{
    const auto n = state.state["name"].toString(); if (n.isNotEmpty()) return n;
    if (trackName.isNotEmpty()) return trackName;
    const auto old = state.state["track"].toString(); if (old.isNotEmpty()) return old;
    const juce::ScopedLock sl (Hub::get().lock); int i = 1; for (auto* c : Hub::get().copies) { if (c == this) break; ++i; } return "Bus " + juce::String (i);
}
int MixerProcessor::kind() const
{
    if (const int k = kindFrom (iconId()); k >= 0) return k;
    const auto n = busName(); if (n != kindFor || kindIs < 0) { kindFor = n; kindIs = kindOf (n); } return kindIs;
}
juce::Colour MixerProcessor::busColour() const
{
    const auto c = state.state["colour"].toString(); if (c.isNotEmpty()) return juce::Colour::fromString (c);
    if (! trackColour.isTransparent()) return trackColour;
    // the DAW doesn't say: one that suits what it is
    static const juce::uint32 own[scene::numKinds] { 0xfff4a698, 0xff58d0d8, 0xffc8d0d6, 0xff5fd08a, 0xffeea33b, 0xffd9b48a, 0xffe8604c, 0xfff07f8f, 0xffd98a5c, 0xffe9b84a, 0xff9fd36a, 0xffe8604c, 0xffb183f0, 0xff9fd36a, 0xff4fb3e8, 0xffd58cf0, 0xff7f9cf5, 0xffd9b48a, 0xffeea33b, 0xffec8fc4, 0xffe9d64a, 0xffc8d0d6 };
    return juce::Colour (own[kind()]);
}
std::vector<MixerProcessor*> MixerProcessor::owners() const
{
    // "drumverb" belongs to the drums: a reverb named after another bus is its halo until it is pulled away
    std::vector<MixerProcessor*> out;
    if (juce::String (kindId (kind())) != "verb" || (bool) state.state["loose"]) return out;
    static const std::regex tail ("(reverbs?|verbs?|rvb|rev|plate|hall|placa)\\b");
    const auto w = juce::String (std::regex_replace (plainName (busName()).toStdString(), tail, " ")).trim(); if (w.isEmpty()) return out;
    const juce::ScopedLock sl (Hub::get().lock);
    for (auto* c : Hub::get().copies) if (c != this && ! isAir (c->kind()) && plainName (c->busName()) == w) out.push_back (c);
    if (! out.empty()) return out;
    const int k = kindOf (w); if (k == scene::numKinds - 1) return out;
    for (auto* c : Hub::get().copies) if (c != this && c->kind() == k) out.push_back (c);
    if (out.empty() && isKit (k)) for (auto* c : Hub::get().copies) if (juce::String (kindId (c->kind())) == "drums") out.push_back (c);
    return out;
}
static Place placeFrom (float pan, float dist, float width, float limit, float trim, float keep)
{
    Place p; p.limit = limit; p.width = std::min (width, limit); const float m = limit * 0.01f * Place::wall; p.x = juce::jlimit (-m, m, pan * 0.01f * Place::wall); p.z = dist * 0.01f; p.trim = trim; p.keepLevel = keep > 0.5f; return p;
}
Place MixerProcessor::place() const
{
    auto p = placeFrom (*pPan, *pDist, *pWidth, *pLimit, *pTrim, *pKeep);
    const auto o = owners(); if (o.empty()) return p;
    float x = 0, z = 0; for (auto* c : o) { const auto q = c->place(); x += q.x; z += q.z; }
    p.x = x / (float) o.size(); p.z = std::min (1.0f, z / (float) o.size() + 0.12f); return p;
}
void MixerProcessor::setPlace (float x, float z) { const float m = get ("limit") * 0.01f * Place::wall; move ("pan", juce::jlimit (-m, m, x) / Place::wall * 100.0f); move ("distance", juce::jlimit (0.0f, 1.0f, z) * 100.0f); }

// ---------------------------------------------------------------- arrows
juce::ValueTree MixerProcessor::linkList() { return state.state.getOrCreateChildWithName ("YIELDS", nullptr); }
juce::ValueTree MixerProcessor::linkTo (const juce::String& o) const { return state.state.getChildWithName ("YIELDS").getChildWithProperty ("to", o); }
juce::ValueTree MixerProcessor::leadTree() { return state.state.getOrCreateChildWithName ("LEAD", nullptr); }
Duck MixerProcessor::duckOf (const juce::ValueTree& t) const
{
    Duck d = Duck::forHits (t.getProperty ("hits", false));
    d.amount = t.getProperty ("amt", d.amount); d.low = t.getProperty ("lo", d.low); d.high = t.getProperty ("hi", d.high); d.attack = t.getProperty ("atk", d.attack); d.release = t.getProperty ("rel", d.release); d.side = t.getProperty ("side", d.side);
    d.ms = t.getProperty ("ms", false); d.freeze = t.getProperty ("freeze", false);
    const auto v = juce::StringArray::fromTokens (t.getProperty ("held").toString(), " ", {}); if (v.size() == 2 * kBands) for (int i = 0; i < v.size(); ++i) d.held[(size_t) i] = juce::jlimit (0.0f, 1.0f, v[i].getFloatValue());
    return d;
}
Duck MixerProcessor::leadDuck() const { auto d = duckOf (state.state.getChildWithName ("LEAD")); d.amount = get ("leadamt"); d.hits = false; return d; }
void MixerProcessor::setDuck (juce::ValueTree t, const Duck& d)
{
    t.setProperty ("amt", d.amount, nullptr); t.setProperty ("hits", d.hits, nullptr); t.setProperty ("lo", d.low, nullptr); t.setProperty ("hi", d.high, nullptr); t.setProperty ("atk", d.attack, nullptr); t.setProperty ("rel", d.release, nullptr);
    t.setProperty ("side", d.side, nullptr); t.setProperty ("ms", d.ms, nullptr); t.setProperty ("freeze", d.freeze, nullptr);
    if (d.freeze) { juce::StringArray v; for (float x : d.held) v.add (juce::String (x, 3)); t.setProperty ("held", v.joinIntoString (" "), nullptr); } else t.removeProperty ("held", nullptr);
    fresh = false; changed();
}
juce::ValueTree MixerProcessor::makeLink (MixerProcessor& o, const Duck& d)
{
    if (&o == this) return {};
    o.dropLink (uid()); dropLink (o.uid());                     // two buses never yield to each other
    juce::ValueTree t ("TO"); t.setProperty ("to", o.uid(), nullptr); linkList().appendChild (t, nullptr); setDuck (t, d); return t;
}
void MixerProcessor::dropLink (const juce::String& o) { auto l = linkList(); if (auto t = l.getChildWithProperty ("to", o); t.isValid()) { l.removeChild (t, nullptr); changed(); } }
void MixerProcessor::clearLinks() { linkList().removeAllChildren (nullptr); state.state.removeChild (state.state.getChildWithName ("LEAD"), nullptr); changed(); }

void MixerProcessor::applyKind()
{
    const auto& k = scene::kinds[kind()]; const bool kit = isKit (kind());
    float x = k.x;
    if (! isAir (kind()))
    {
        const juce::ScopedLock sl (Hub::get().lock);
        for (int i = 0; i < 8; ++i)
        {
            bool busy = false; for (auto* c : Hub::get().copies) if (c != this) { const auto p = c->place(); busy = busy || (std::abs (p.x - x) < 0.12f && std::abs (p.z - k.z) < 0.08f); }
            if (! busy) break; x = x > 0.6f ? -0.8f : x + 0.26f;
        }
    }
    set ("limit", kit ? 85.0f : 100.0f); set ("width", std::min (k.width, kit ? 85.0f : 100.0f)); setPlace (x, k.z); set ("punch", k.punch); set ("keep", k.keep ? 1.0f : 0.0f); set ("trim", k.trim);
}

// ---------------------------------------------------------------- state
static const char* const kStored[] { "pan", "distance", "width", "limit", "punch", "trim", "keep", "sum", "lead", "leadamt" };
juce::String MixerProcessor::picture()
{
    auto t = state.copyState(); juce::ValueTree v ("P"); for (auto* id : kStored) v.setProperty (id, get (id), nullptr);
    for (int i = t.getNumChildren(); --i >= 0;) if (t.getChild (i).hasType ("PARAM")) t.removeChild (i, nullptr);
    t.removeProperty ("track", nullptr); t.appendChild (v, nullptr); return t.toXmlString (juce::XmlElement::TextFormat().singleLine());
}
void MixerProcessor::restore (const juce::String& s)
{
    auto t = juce::ValueTree::fromXml (s); if (! t.isValid()) return;
    for (auto* id : kStored) if (const float v = t.getChildWithName ("P").getProperty (id, get (id)); std::abs (v - get (id)) > 1.0e-4f) set (id, v);
    for (auto id : { "name", "icon", "colour", "loose" }) if (t.hasProperty (id)) state.state.setProperty (id, t[id], nullptr); else state.state.removeProperty (id, nullptr);
    for (auto id : { "YIELDS", "LEAD" }) { state.state.removeChild (state.state.getChildWithName (id), nullptr); if (auto c = t.getChildWithName (id); c.isValid()) state.state.appendChild (c.createCopy(), nullptr); }
    changed();
}
void MixerProcessor::getStateInformation (juce::MemoryBlock& m)
{
    auto t = state.copyState(); if (trackName.isNotEmpty()) t.setProperty ("track", trackName, nullptr); t.setProperty ("style", Hub::get().style, nullptr);
    if (fresh) t.setProperty ("placed", placedAs, nullptr); else t.removeProperty ("placed", nullptr);
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, m);
}
void MixerProcessor::setStateInformation (const void* d, int size)
{
    auto xml = getXmlFromBinary (d, size); if (xml == nullptr || ! xml->hasTagName (state.state.getType())) return;
    state.replaceState (juce::ValueTree::fromXml (*xml));
    fresh = state.state.hasProperty ("placed"); placedAs = state.state.getProperty ("placed", -1);      // still untouched when it was saved
    if (const auto s = state.state["style"].toString(); s.isNotEmpty()) Hub::get().style = s;
    ensureUid(); Hub::get().touch();
    if (juce::MessageManager::existsAndIsCurrentThread()) plan();
}
void MixerProcessor::updateTrackProperties (const TrackProperties& p)
{
    // some hosts send only what changed: an empty name or a see-through colour then means "as before"
    const auto nm = p.name.value_or (juce::String()); const auto col = p.colour.value_or (juce::Colour());
    juce::MessageManager::callAsync ([ref = juce::WeakReference<MixerProcessor> (this), nm, col]
    {
        if (ref == nullptr) return;
        if (! col.isTransparent()) ref->trackColour = col.withAlpha (1.0f);
        if (nm.isNotEmpty() && nm != ref->trackName)
        {
            ref->trackName = nm; const int k = ref->kind();
            // a copy nobody has touched yet goes to the usual place of its instrument
            if (ref->fresh && k != scene::numKinds - 1 && k != ref->placedAs) { ref->applyKind(); ref->placedAs = k; ref->fresh = true; }
        }
        Hub::get().touch();
    });
}

void MixerProcessor::timerCallback()
{
    if (planned != Hub::get().version.load()) plan();
}
void MixerProcessor::plan()
{
    auto& hub = Hub::get(); const juce::ScopedLock sl (hub.lock);
    planned = hub.version.load();
    Plan p; const bool on = get ("yield") > 0.5f;
    const auto add = [&p, on] (MixerProcessor* c, const Duck& d) { if (on && p.count < Plan::most) { auto& l = p.links[(size_t) p.count++]; l.key = c->slot; l.duck = d; } };
    for (auto t : state.state.getChildWithName ("YIELDS")) if (auto* c = hub.find (t["to"].toString()); c != nullptr && c != this) add (c, duckOf (t));
    bool solo = false, wanted = hub.windows.load() > 0;
    for (auto* c : hub.copies)
    {
        solo = solo || c->get ("solo") > 0.5f;
        if (c != this && c->isLead() && ! linkTo (c->uid()).isValid()) add (c, c->leadDuck());
        if (c != this && (isLead() || c->linkTo (uid()).isValid())) wanted = true;
    }
    hub.anySolo = solo; slot->wanted = wanted; slot->silent = get ("mute") > 0.5f;
    if (! owners().empty()) { const auto q = place(); p.halo = true; p.haloX = q.x; p.haloZ = q.z; }
    p.dryRoom = isAir (kind());
    { const juce::SpinLock::ScopedLockType l (planLock); nextPlan = p; planReady = true; }
}

// ---------------------------------------------------------------- audio
bool MixerProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet(), out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() && (in == out || in == juce::AudioChannelSet::mono());
}
void MixerProcessor::prepareToPlay (double sr, int block)
{
    rate = sr; setLatencySamples (kLatency);
    for (auto& l : line) l.assign (kLatency, 0.0f);
    when.assign (kLatency, -1); at = 0;
    ears.prepare (sr); dipsLR.prepare (sr); dipsMS.prepare (sr); punch.prepare (sr); room.prepare (sr);
    // a little head start on what triggers a cut, as long as every bus has had time to hand over its block
    ahead = juce::jlimit (0, (int) (0.004 * sr), kLatency - block - kHop);
    depth = {}; depthOf = {}; outCount = inCount = usualCount = 0; gFresh = true; airLp[0] = airLp[1] = 0; for (auto& c : earState) for (auto& v : c) v = 0;
    airK = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 3500.0f / (float) sr); glideK = 1.0f - std::exp (-1.0f / (0.012f * (float) sr));
    if (juce::MessageManager::existsAndIsCurrentThread()) plan();
}
void MixerProcessor::processBlockBypassed (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    if (line[0].empty()) return;
    const int n = b.getNumSamples(), in = getMainBusNumInputChannels();
    for (int i = 0; i < n; ++i)
    {
        const float x[2] { b.getSample (0, i), b.getSample (in > 1 ? 1 : 0, i) };
        for (int c = 0; c < 2; ++c) { std::swap (line[c][(size_t) at], const_cast<float&> (x[c])); b.setSample (c, i, x[c]); }
        when[(size_t) at] = -1; if (++at == kLatency) at = 0;
    }
}

void MixerProcessor::hop (std::int64_t t) noexcept
{
    float lr[2][kBands] {}, ms[2][kBands] {}; Reading r;
    const float tick = (float) (1000.0 * kHop / rate);
    for (int i = 0; i < now.count; ++i)
    {
        const auto& l = now.links[(size_t) i]; const auto& d = l.duck; auto& dep = depth[(size_t) i]; auto& s = shown[(size_t) i];
        if (depthOf[(size_t) i] != l.key) { dep = {}; depthOf[(size_t) i] = l.key; s.key = l.key; }
        const bool got = t >= 0 && l.key->track.get ((t + ahead) >> 6, r);
        const float up = 1.0f - std::exp (-tick / std::exp2 (d.attack)), down = 1.0f - std::exp (-tick / std::exp2 (d.release));
        const float w[2] { d.side > 0 ? 1.0f - d.side * 0.01f : 1.0f, d.side < 0 ? 1.0f + d.side * 0.01f : 1.0f };
        const size_t first = d.ms ? (size_t) mid : (size_t) left;
        for (size_t c = 0; c < 2; ++c)
            for (size_t b = 0; b < kBands; ++b)
            {
                const float raw = got ? r.shape[first + c][b] : 0.0f, aim = d.freeze ? d.held[c * kBands + b] : raw * (d.hits ? r.hit * (got ? 1.0f : 0.0f) : 1.0f);
                auto& v = dep[c][b]; v += (aim - v) * (aim > v ? up : down);
                const float cut = v * d.amount * w[c] * inside (d, std::log2 ((float) bandHz ((int) b)));
                (d.ms ? ms : lr)[c][b] += cut;
            }
        for (size_t b = 0; b < kBands; ++b) s.cut[b].store (std::max (dep[0][b] * w[0], dep[1][b] * w[1]) * d.amount, std::memory_order_relaxed);
    }
    const float most = pSum->load();
    for (size_t b = 0; b < kBands; ++b)
    {
        const float sum = std::max (lr[0][b], lr[1][b]) + std::max (ms[0][b], ms[1][b]);
        if (sum > most) for (auto* a : { &lr[0][b], &lr[1][b], &ms[0][b], &ms[1][b] }) *a *= most / sum;
    }
    for (int c = 0; c < 2; ++c) { dipsLR.aim (c, lr[c]); dipsMS.aim (c, ms[c]); }
}

void MixerProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = buf.getNumSamples(), in = getMainBusNumInputChannels(); if (n == 0 || line[0].empty() || buf.getNumChannels() < 2) return;
    if (planReady) { const juce::SpinLock::ScopedTryLockType l (planLock); if (l.isLocked()) { now = nextPlan; planReady = false; } }
    auto& hub = Hub::get();
    std::int64_t pos = -1;
    if (auto* ph = getPlayHead()) if (auto p = ph->getPosition()) if (p->getIsPlaying() || p->getIsRecording()) if (auto t = p->getTimeInSamples()) pos = *t;
    running = pos >= 0;

    auto place = placeFrom (*pPan, *pDist, *pWidth, *pLimit, *pTrim, *pKeep); if (now.halo) { place.x = now.haloX; place.z = now.haloZ; }
    const auto sp = Spread::of (place); const float level = fromDb (place.levelDb());
    const bool solo = hub.anySolo.load(), mute = *pMute > 0.5f || (solo && *pSolo < 0.5f);
    const auto listen = isNonRealtime() ? Listen::off : hub.listen.load(); const bool mine = hub.ear.load() == slot; auto* source = hub.source.load();
    Glide to; to.ll = sp.ll * level; to.lr = sp.lr * level; to.rl = sp.rl * level; to.rr = sp.rr * level; to.air = fromDb (-7.0f * place.z);
    to.wet = now.dryRoom ? 0.0f : 0.45f * place.z * place.z; to.on = (listen != Listen::off ? ! mine : mute) ? 0.0f : 1.0f;
    if (gFresh) { g = to; gFresh = false; }
    const float lift = *pPunch; const bool hear = slot->wanted.load();
    // the two cuts of the arrow you are listening to
    const auto svf = [this] (float octave) { return std::tan (juce::MathConstants<double>::pi * std::min ((double) std::exp2 (octave), rate * 0.45) / rate); };
    const double gLo = svf (hub.earLow), gHi = svf (hub.earHigh);

    auto* outL = buf.getWritePointer (0); auto* outR = buf.getWritePointer (1); const auto* inR = in > 1 ? buf.getReadPointer (1) : outL;
    for (int i = 0; i < n; ++i)
    {
        float x = outL[i], y = inR[i]; if (! std::isfinite (x)) x = 0; if (! std::isfinite (y)) y = 0;
        for (auto m : { &Glide::ll, &Glide::lr, &Glide::rl, &Glide::rr, &Glide::air, &Glide::wet, &Glide::on }) g.*m += (to.*m - g.*m) * glideK;
        const std::int64_t p = pos >= 0 ? pos + i : -1;

        // what the others hear of this bus, ahead of time
        if (hear)
        {
            const float a = x * g.ll + y * g.rl, b = x * g.lr + y * g.rr;
            ears.feed (a, b); if (p >= 0) slot->track.putSound (p, a, b);
            if (p >= 0 ? ((p + 1) & (kHop - 1)) == 0 : ++inCount % kHop == 0)
            {
                auto r = ears.read(); bool sounds = false;
                for (size_t k = 0; k < kBands; ++k) { const float v = std::max (r.shape[left][k], r.shape[right][k]); sounds = sounds || v > 0.05f; slot->level[k].store (v, std::memory_order_relaxed); }
                if (sounds && ++usualCount % 8 == 0) for (size_t c = 0; c < numChannels; ++c) for (size_t k = 0; k < kBands; ++k) { auto& u = slot->usual[c][k]; const float v = u.load (std::memory_order_relaxed); u.store (v + (r.shape[c][k] - v) * 0.004f, std::memory_order_relaxed); }
                if (slot->silent) r = {};
                if (p >= 0) slot->track.put (p >> 6, r);
            }
        }
        std::swap (x, line[0][(size_t) at]); std::swap (y, line[1][(size_t) at]);
        const auto t = when[(size_t) at]; when[(size_t) at] = p; if (++at == kLatency) at = 0;

        if (++outCount >= kHop) { outCount = 0; hop (t); }
        const float up = lift > 0.05f ? punch.gain (x, y, lift) : 1.0f;
        float a = (x * g.ll + y * g.rl) * up, b = (x * g.lr + y * g.rr) * up;
        const float da = a, db = b;
        if (! dipsLR.sleeping()) dipsLR.process (a, b);
        if (! dipsMS.sleeping()) { float m = (a + b) * 0.5f, s = (a - b) * 0.5f; dipsMS.process (m, s); a = m + s; b = m - s; }
        if (listen == Listen::cut && mine) { a = da - a; b = db - b; }
        airLp[0] += (a - airLp[0]) * airK; airLp[1] += (b - airLp[1]) * airK;
        a = airLp[0] + (a - airLp[0]) * g.air; b = airLp[1] + (b - airLp[1]) * g.air;
        if (g.wet > 1.0e-5f || to.wet > 0) { const float ra = a, rb = b; room.process (ra, rb, g.wet, place.z, a, b); }
        if (listen == Listen::key && mine && source != nullptr)
        {
            a = b = 0; if (t >= 0) source->track.getSound (t, a, b);
            float* io[2] { &a, &b };
            for (int c = 0; c < 2; ++c)
            {
                double v = *io[c]; auto& s = earState[c];
                const auto run = [&v] (double& s1, double& s2, double gg, bool high) { const double k = 1.414, h = (v - (gg + k) * s1 - s2) / (1.0 + gg * (gg + k)), bp = gg * h + s1, lp = gg * bp + s2; s1 = gg * h + bp; s2 = gg * bp + lp; v = high ? h : lp; };
                if (hub.earLow > kLow + 0.001f) run (s[0], s[1], gLo, true);
                if (hub.earHigh < kHigh - 0.02f) run (s[2], s[3], gHi, false);
                *io[c] = (float) v;
            }
        }
        outL[i] = a * g.on; outR[i] = b * g.on;
    }
}

// ---------------------------------------------------------------- starting rooms
namespace
{
struct Spot { const char* id; float x, z, width, punch; bool keep; float trim, limit; };
struct Pull { const char *from, *to; float amount; bool hits; };
struct Style { const char* name; std::vector<Spot> spots; std::vector<Pull> pulls; float vox; };
const std::vector<Style>& styles()
{
    static const std::vector<Style> s {
        { "Rock", { { "drums", 0, .28f, 80, 4, true, 0, 85 }, { "bass", 0, .55f, 10, 0, true, -3, 100 }, { "gtrl", -.855f, .42f, 7, 0, false, 1.5f, 100 }, { "gtrr", .855f, .42f, 7, 0, false, 1.5f, 100 }, { "keys", .52f, .68f, 40, 0, false, 0, 100 }, { "vox", 0, .05f, 5, 0, false, 0, 100 }, { "bvs", 0, .95f, 85, 0, false, 0, 100 } },
          { { "bass", "drums", 5, true }, { "gtrl", "drums", 3, true }, { "gtrr", "drums", 3, true }, { "keys", "gtrr", 4, false } }, 3 },
        { "Pop", { { "drums", 0, .28f, 80, 5, true, 0, 85 }, { "bass", 0, .55f, 5, 0, true, -3, 100 }, { "gtrl", -.855f, .6f, 7, 0, false, 0, 100 }, { "gtrr", .855f, .6f, 7, 0, false, 0, 100 }, { "keys", .55f, .45f, 45, 0, false, 0, 100 }, { "vox", 0, .05f, 5, 0, false, 0, 100 }, { "bvs", 0, .98f, 95, 0, false, 0, 100 } },
          { { "bass", "drums", 5, true }, { "keys", "drums", 3, true }, { "gtrl", "keys", 4, false } }, 3 },
        { "Indie", { { "drums", 0, .32f, 80, 2.5f, true, 0, 85 }, { "bass", 0, .6f, 12, 0, true, -3, 100 }, { "gtrl", -.855f, .4f, 7, 0, false, 0, 100 }, { "gtrr", .855f, .45f, 7, 0, false, 0, 100 }, { "keys", .56f, .72f, 45, 0, false, 0, 100 }, { "vox", 0, .05f, 15, 0, false, 0, 100 }, { "bvs", 0, .98f, 80, 0, false, 0, 100 } },
          { { "bass", "drums", 3, true }, { "keys", "gtrr", 3, false } }, 2 },
        { "Punk", { { "drums", 0, .26f, 80, 6, true, 0, 85 }, { "bass", 0, .55f, 10, 0, true, -2, 100 }, { "gtrl", -.855f, .16f, 7, 0, false, 0, 100 }, { "gtrr", .855f, .16f, 7, 0, false, 0, 100 }, { "keys", .6f, .98f, 30, 0, false, 0, 100 }, { "vox", 0, .05f, 5, 0, false, 0, 100 }, { "bvs", 0, .78f, 70, 0, false, 0, 100 } },
          { { "bass", "drums", 4, true }, { "gtrl", "drums", 4, true }, { "gtrr", "drums", 4, true } }, 2 } };
    return s;
}
}
void startRoom (const juce::String& name, bool everything)
{
    auto& hub = Hub::get(); const juce::ScopedLock sl (hub.lock);
    hub.save(); hub.style = name; hub.stopListening();
    const Style* st = &styles().front(); for (auto& s : styles()) if (name == s.name) st = &s;
    // what each bus plays in the band
    std::vector<std::pair<juce::String, MixerProcessor*>> cast; int guitars = 0; bool drums = false;
    for (auto* c : hub.copies) drums = drums || juce::String (kindId (c->kind())) == "drums";
    for (auto* c : hub.copies)
    {
        if (everything) { for (auto id : { "name", "icon", "colour", "loose" }) c->note (id, {}); c->set ("mute", 0); c->set ("solo", 0); c->set ("sum", 8); }
        juce::String id = kindId (c->kind());
        if (id == "amp") { const auto n = " " + plainName (c->busName()).replace ("gtrl", "gtr l").replace ("gtrr", "gtr r") + " "; const bool l = n.contains (" l ") || n.contains (" left ") || n.contains (" izq"), r = n.contains (" r ") || n.contains (" right ") || n.contains (" der"); id = l || (! r && guitars % 2 == 0) ? "gtrl" : "gtrr"; ++guitars; }
        if (id == "kick" && ! drums) id = "drumkick";
        cast.push_back ({ id, c });
    }
    std::vector<juce::String> used;
    for (auto& [id, c] : cast)
    {
        c->clearLinks(); c->set ("lead", id == "vox" ? 1.0f : 0.0f); if (id == "vox") c->set ("leadamt", st->vox);
        const Spot* s = nullptr; for (auto& q : st->spots) if (id == q.id) s = &q;
        // a second bus of the same kind finds its own place beside the first
        if (s != nullptr && std::find (used.begin(), used.end(), id) == used.end())
        { c->set ("limit", s->limit); c->set ("width", s->width); c->setPlace (s->x, s->z); c->set ("punch", s->punch); c->set ("keep", s->keep ? 1.0f : 0.0f); c->set ("trim", s->trim); used.push_back (id); }
        else c->applyKind();
    }
    for (auto& p : st->pulls) for (auto& [a, c] : cast) if (a == p.from) for (auto& [b, d] : cast) if (b == p.to || (b == "drumkick" && juce::String (p.to) == "drums")) { auto k = Duck::forHits (p.hits); k.amount = p.amount; c->makeLink (*d, k); }
    hub.touch();
}
