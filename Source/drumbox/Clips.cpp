#include "Live.h"
#include "Settings.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <map>
#include <set>

using namespace juce;

namespace drum
{
int padOfDrum (int n)
{
    switch (n)
    {
        case 35: case 36: return 0; case 37: return 1; case 38: return 2; case 39: return 3; case 40: return 4; case 41: case 43: return 5; case 42: case 44: return 6; case 45: case 47: return 7;
        case 51: case 53: case 59: return 8; case 48: case 50: return 9; case 46: return 10; case 49: case 52: case 55: case 57: return 11; default: return -1;
    }
}

std::vector<Pattern> patternsOf (const Clip& c, double speed, double stepBeats, double swing, int most)
{
    if (c.whole.isNotEmpty() && speed == 1.0 && std::abs (c.wholeStep - stepBeats) < 1.0e-6) return { Pattern::fromText (c.whole) };
    const double scale = 1.0 / (speed * stepBeats); const int total = jlimit (1, jmax (1, most) * kSteps, roundToInt (c.beats * scale)); const int each = total <= kSteps ? total : kSteps, n = (total + each - 1) / each;
    std::vector<Pattern> out ((size_t) n); for (int i = 0; i < n; ++i) out[(size_t) i].length = jmin (each, total - i * each);
    auto at = [&] (int k, int step) -> Hit& { return out[(size_t) (step / each)].tracks[(size_t) k][(size_t) (step % each)]; };
    for (int k = 0; k < kPads; ++k)
    {
        struct One { double at; int vel; bool used = false; }; std::vector<One> v; for (auto& q : c.notes) if (q.pad == k) v.push_back ({ q.beat * scale, jlimit (1, 127, q.vel) });
        std::sort (v.begin(), v.end(), [] (const One& a, const One& b) { return a.at < b.at; });
        // a roll: two, three or four of them that share a step evenly
        for (size_t i = 0; i < v.size(); ++i)
        {
            if (v[i].used) continue; const int s = (int) std::floor (v[i].at + 0.06); const double late = (s & 1) ? swing : 0.0; if (std::abs (v[i].at - s - late) > 0.06 || s >= total) continue; size_t e = i; while (e < v.size() && v[e].at < s + late + 0.94) ++e; int m = jmin (4, (int) (e - i)), loud = 0;
            auto even = [&] { for (int j = 1; j < m; ++j) if (std::abs (v[i + (size_t) j].at - v[i].at - (double) j / m) >= 0.05) return false; return true; }; while (m >= 2 && ! even()) --m; if (m < 2) continue; e = i + (size_t) m; for (size_t j = i; j < e; ++j) loud = jmax (loud, v[j].vel);
            auto& h = at (k, s); h = {}; h.on = true; h.hits = (int8) m; h.vel = (int8) loud; for (size_t j = i; j < e; ++j) v[j].used = true;
        }
        for (auto& q : v)
        {
            if (q.used) continue; auto offset = [swing] (int s) { return (s & 1) ? swing : 0.0; }; int s = roundToInt (q.at); if (std::abs (q.at - s - offset (s)) > 0.5 || (at (k, jlimit (0, total - 1, s)).on && q.at > s)) { const int other = q.at > s ? s + 1 : s - 1; if (std::abs (q.at - other - offset (other)) <= 0.5) s = other; }
            double off = q.at - s - offset (s); if (s < 0) { s = 0; off = -0.5; } if (s >= total) { if (at (k, 0).on) { s = total - 1; off = 0.5; } else s = 0; }      // just before the end is early for the next turn
            auto& h = at (k, s); if (h.on && h.vel >= q.vel) continue; h = {}; h.on = true; h.vel = (int8) q.vel; const int shift = roundToInt (100.0 * off); h.shift = (int8) (std::abs (shift) <= 1 ? 0 : jlimit (-50, 50, shift));
        }
    }
    return out;
}
Clip clipOf (const Pattern& p, const String& name, double stepBeats, double swing)
{
    Clip c; c.name = name; c.beats = p.length * stepBeats;
    for (int k = 0; k < kPads; ++k) for (int i = 0; i < p.length; ++i) if (const auto& h = p.tracks[(size_t) k][(size_t) i]; h.on) for (int n = 0; n < h.hits; ++n) c.notes.push_back ({ jmax (0.0, (i + (i & 1 ? swing : 0.0) + 0.01 * h.shift + (double) n / h.hits) * stepBeats), k, h.vel });
    return c;
}

Clip readMidi (const File& f)
{
    Clip c; c.name = f.getFileNameWithoutExtension(); MidiFile m; FileInputStream in (f); if (! in.openedOk() || f.getSize() > 4000000 || ! m.readFrom (in)) return c;
    const int ppq = m.getTimeFormat(); if (ppq <= 0) return c;      // in frames, not in beats
    struct Raw { double beat; int note, vel, channel; }; std::vector<Raw> raw; double off = 0, end = 0, bar = 4; bool own = false, sign = false; String whole; std::set<int> drums;
    for (int t = 0; t < m.getNumTracks(); ++t) for (auto* e : *m.getTrack (t))
    {
        const auto& q = e->message; const double b = q.getTimeStamp() / ppq;
        if (q.isNoteOn()) { raw.push_back ({ b, q.getNoteNumber(), q.getVelocity(), q.getChannel() }); if (q.getChannel() == 10) drums.insert (q.getNoteNumber()); }
        else if (q.isNoteOff()) off = jmax (off, b); else if (q.isEndOfTrackMetaEvent()) end = jmax (end, b); else if (q.isTrackNameEvent()) own = own || q.getTextFromTextMetaEvent() == kMidiMark;
        else if (q.isTextMetaEvent() && q.getTextFromTextMetaEvent().startsWith (kWholeMark)) whole = q.getTextFromTextMetaEvent().fromFirstOccurrenceOf (kWholeMark, false, false);
        else if (q.isTempoMetaEvent() && c.bpm <= 0) c.bpm = 60.0 / jmax (0.01, q.getTempoSecondsPerQuarterNote()); else if (q.isTimeSignatureMetaEvent() && ! sign) { int n = 4, d = 4; q.getTimeSignatureInfo (n, d); if (n > 0 && d > 0) { bar = 4.0 * n / d; sign = true; } }
    }
    if (! drums.empty()) raw.erase (std::remove_if (raw.begin(), raw.end(), [] (const Raw& r) { return r.channel != 10; }), raw.end());      // a whole song: only its drums
    if (raw.empty()) return c; std::sort (raw.begin(), raw.end(), [] (const Raw& a, const Raw& b) { return a.beat < b.beat; });
    // which pad each note is. Its own order, if nothing of the file goes beyond it; if not, General MIDI; and if that says nothing, the notes from the lowest up
    int high = 0; bool any = false; std::set<int> all; for (auto& r : raw) { high = jmax (high, r.note); any = any || padOfDrum (r.note) >= 0; all.insert (r.note); } const bool mine = own || (high < kFirstKey + kPads && *all.begin() >= kFirstKey);
    std::map<int, int> to; int place = 0; for (int n : all) to[n] = mine ? n - kFirstKey : any ? padOfDrum (n) : place < kPads ? place++ : -1;
    const double lead = std::floor (raw.front().beat / bar + 0.02) * bar; for (auto& r : raw) if (const int k = to[r.note]; isPositiveAndBelow (k, kPads)) c.notes.push_back ({ jmax (0.0, r.beat - lead), k, r.vel }); else ++c.lost;
    // how long: where it says it ends, if that is not just its last note; if not, whole bars
    const double last = raw.back().beat - lead; const bool said = end > off + 0.01 && end > raw.back().beat + 0.01; const double e = (said ? end : jmax (off, raw.back().beat + 0.01)) - lead, sixteenths = e * 4;
    c.beats = said && std::abs (sixteenths - std::round (sixteenths)) < 0.02 ? std::round (sixteenths) / 4 : std::ceil (jmax (last + 0.01, said ? e : last + 0.01) / bar - 0.01) * bar; c.beats = jmax (0.25, c.beats);
    if (own && whole.isNotEmpty())      // its own pattern, if nobody has changed the notes since
    {
        const auto t = StringArray::fromTokens (whole, " ", ""); const double step = t[0].getDoubleValue(), swing = t[1].getDoubleValue(); const auto text = whole.fromFirstOccurrenceOf (" ", false, false).fromFirstOccurrenceOf (" ", false, false); const auto p = Pattern::fromText (text); const auto q = step > 0 ? clipOf (p, c.name, step, swing) : Clip();
        auto list = [] (const Clip& x) { std::vector<std::array<int, 3>> v; for (auto& n : x.notes) v.push_back ({ n.pad, roundToInt (240 * n.beat), n.vel }); std::sort (v.begin(), v.end()); return v; }; const auto x = list (c), y = list (q); bool same = x.size() == y.size() && std::abs (q.beats - c.beats) < 0.01;
        for (size_t i = 0; same && i < x.size(); ++i) same = x[i][0] == y[i][0] && std::abs (x[i][1] - y[i][1]) < 3 && x[i][2] == y[i][2]; if (same) { c.whole = text; c.wholeStep = step; }
    }
    return c;
}

// ------------------------------------------------------------------ the shelf
File ClipShelf::myPatterns() { auto f = File::getSpecialLocation (File::userApplicationDataDirectory); if ((SystemStats::getOperatingSystemType() & SystemStats::MacOSX) != 0) f = f.getChildFile ("Application Support"); return f.getChildFile ("Zurra/TR31NT4 patterns"); }
String ClipShelf::nameOf (const File& root) { return root == myPatterns() ? String ("My patterns") : isLivePack (root) ? livePackName (root) : root.getFileName(); }
std::vector<File> ClipShelf::roots() const
{
    auto v = keptFolders ("patternfolders"); if (kept ("patternfolders", "?") == "?") { const auto was = kept ("patterns"); v = { was.isNotEmpty() && File::isAbsolutePath (was) ? File (was) : first }; }      // the versions of before had only one
    v.erase (std::remove_if (v.begin(), v.end(), [] (const File& f) { return f == myPatterns() || ! f.isDirectory(); }), v.end()); return v;
}
void ClipShelf::add (const File& f) { auto v = roots(); if (std::find (v.begin(), v.end(), f) == v.end()) v.push_back (f); keepFolders ("patternfolders", v); }
void ClipShelf::remove (const File& f) { auto v = roots(); v.erase (std::remove (v.begin(), v.end(), f), v.end()); keepFolders ("patternfolders", v); }
void ClipShelf::scan (const File& fallback)
{
    first = fallback; auto v = roots(); v.insert (v.begin(), myPatterns()); { const ScopedLock l (lock); wanted = std::move (v); } looking = again = true; if (isThreadRunning()) notify(); else startThread (Priority::low); gather();
}
bool ClipShelf::take() { if (! fresh.exchange (false)) return false; gather(); return true; }
void ClipShelf::wait() { for (int i = 0; i < 6000 && looking.load(); ++i) Thread::sleep (5); take(); }
Clip ClipShelf::read (const File& f) { return f.hasFileExtension ("alc") ? readLive (f) : readMidi (f); }

namespace      // the clips of Live already read, for every window
{
struct Known { CriticalSection lock; std::map<String, std::shared_ptr<const Clip>> all; }; Known& known() { static Known k; return k; }
std::shared_ptr<const Clip> knownOf (const File& f) { auto& k = known(); const ScopedLock l (k.lock); const auto it = k.all.find (f.getFullPathName()); return it != k.all.end() ? it->second : nullptr; }
std::shared_ptr<const Clip> learn (const File& f) { if (auto c = knownOf (f)) return c; auto c = std::make_shared<const Clip> (ClipShelf::read (f)); auto& k = known(); const ScopedLock l (k.lock); if (k.all.size() > 20000) k.all.clear(); return k.all[f.getFullPathName()] = c; }
}
const Clip& ClipShelf::clip (Item& i, bool now)
{
    if (i.read) return i.clip; if (! i.file.hasFileExtension ("alc")) { i.clip = readMidi (i.file); i.read = true; return i.clip; }
    if (auto c = now ? learn (i.file) : knownOf (i.file)) { i.clip = *c; i.read = true; return i.clip; }
    if (! i.clip.waits) { i.clip.waits = true; i.clip.name = i.name; { const ScopedLock l (lock); toRead.push_front (i.file); } notify(); } return i.clip;
}
void ClipShelf::run()
{
    while (! threadShouldExit())
    {
        if (again.exchange (false))
        {
            std::vector<File> list; { const ScopedLock l (lock); list = wanted; } for (auto& r : list) { if (threadShouldExit() || again.load()) break; auto v = look (r, this); const ScopedLock l (lock); found[r.getFullPathName()] = std::move (v); fresh = true; }
            if (! again.load()) looking = false; continue;
        }
        File f; { const ScopedLock l (lock); if (! toRead.empty()) { f = toRead.front(); toRead.pop_front(); } } if (f == File()) { Thread::wait (-1); continue; } learn (f);
    }
}
std::vector<ClipShelf::Folder> ClipShelf::look (const File& root, const Thread* t)
{
    std::map<String, Folder> dirs; int n = 0; const auto title = nameOf (root); const bool pack = isLivePack (root);
    const std::function<void (const File&, int)> go = [&] (const File& dir, int deep)
    {
        for (const auto& e : RangedDirectoryIterator (dir, false, "*", File::findFilesAndDirectories | File::ignoreHiddenFiles))
        {
            const auto f = e.getFile(); if (n >= 20000 || (t != nullptr && t->threadShouldExit())) return; if (e.isDirectory()) { if (deep < 12 && ! f.isSymbolicLink() && (pack || ! isLivePack (f))) go (f, deep + 1); continue; }      // a pack inside another folder is chosen by itself
            if (! isClip (f) || f.getFileName().startsWith ("._") || (f.hasFileExtension ("alc") && ! holdsNotes (f))) continue; const auto path = dir == root ? String() : dir.getRelativePathFrom (root).replaceCharacter ('\\', '/');
            auto& d = dirs[path]; d.name = path.isEmpty() ? title : path; d.group = title; d.root = root; d.items.push_back ({ f.getFileNameWithoutExtension(), f, {}, false }); ++n;
        }
    };
    if (root.isDirectory()) go (root, 0); std::vector<Folder> v; if (dirs.empty()) { Folder d; d.name = d.group = title; d.root = root; v.push_back (std::move (d)); return v; }
    for (auto& [path, d] : dirs) { std::sort (d.items.begin(), d.items.end(), [] (const Item& a, const Item& b) { return a.name.compareNatural (b.name) < 0; }); v.push_back (std::move (d)); }
    std::sort (v.begin(), v.end(), [] (const Folder& a, const Folder& b) { return a.name.compareNatural (b.name) < 0; }); return v;
}
void ClipShelf::gather()      // what there is now: the user's, and what it brings
{
    folders.clear(); { const ScopedLock l (lock); for (auto& r : wanted) if (const auto it = found.find (r.getFullPathName()); it != found.end()) folders.insert (folders.end(), it->second.begin(), it->second.end()); }
    if (brought.empty())
    {
        // what it brings: the memory it comes with, and eight of each style, always the same ones
        static const char* const names[] { "Front Door", "Warehouse Clock", "Loading Bay", "Slow Lift", "Back Stairs", "Forge", "Night Bus", "Two Chords", "Tresillo", "Half Awake", "Long Corridor", "Loose Tile", "Relay", "Too Much Coffee", "Three Legs" };
        Folder f; f.name = "Classics"; f.own = true; for (int i = 0; i < 15; ++i) { Item it { names[i], {}, clipOf (Pattern::parse (factory()[(size_t) i].first, factory()[(size_t) i].second), names[i]), true }; f.items.push_back (std::move (it)); } brought.push_back (std::move (f));
        for (int s = 0; s < (int) styles().size(); ++s)
        {
            const auto& st = styles()[(size_t) s]; Folder d; d.name = st.name; d.own = true;
            for (int i = 0; i < 12; ++i) { Random r (1000 * s + 77 * i + 5); Pattern q; q.length = i < 8 ? 16 : 32; randomise (q, r, { s, 0.25 + 0.07 * (i % 8), 0.2 + 0.05 * (i % 5) }); for (auto& t : q.tracks) for (int k = 1; k < q.length; k += 2) if (t[(size_t) k].on) t[(size_t) k].shift = (int8) (st.swing / 2); const auto name = String (st.name) + " " + String (i + 1); d.items.push_back ({ name, {}, clipOf (q, name), true }); }
            brought.push_back (std::move (d));
        }
    }
    folders.insert (folders.end(), brought.begin(), brought.end());
}
}
