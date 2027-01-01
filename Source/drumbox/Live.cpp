#include "Live.h"
#include <map>

using namespace juce;

namespace drum
{
int padOfName (const String& name)
{
    // in words, also those written together, as "ClosedHH"
    String s; juce_wchar before = 0; for (auto p = name.getCharPointer(); ! p.isEmpty(); ++p) { const auto c = *p; if (CharacterFunctions::isUpperCase (c) && CharacterFunctions::isLowerCase (before)) s << ' '; s << String::charToString (CharacterFunctions::isLetter (c) ? c : (juce_wchar) ' '); before = c; }
    const auto words = StringArray::fromTokens (s.toLowerCase().replace ("hi hat", "hihat").replace ("side stick", "sidestick").replace ("rim shot", "rimshot"), " ", {});
    static const std::map<String, int> what { { "kick", 0 }, { "kicks", 0 }, { "bd", 0 }, { "boom", 0 }, { "rim", 1 }, { "rims", 1 }, { "sidestick", 1 }, { "stick", 1 }, { "clave", 1 }, { "claves", 1 }, { "snare", 2 }, { "snares", 2 }, { "sd", 2 }, { "rimshot", 2 }, { "clap", 3 }, { "claps", 3 }, { "snap", 3 }, { "slap", 3 },
        { "hihat", 6 }, { "hihats", 6 }, { "hh", 6 }, { "hat", 6 }, { "hats", 6 }, { "tom", 7 }, { "toms", 7 }, { "conga", 7 }, { "congas", 7 }, { "bongo", 7 }, { "bongos", 7 }, { "ride", 8 }, { "crash", 11 }, { "cymbal", 11 }, { "cymbals", 11 }, { "splash", 11 }, { "china", 11 },
        { "perc", kPerc }, { "percussion", kPerc }, { "cowbell", kPerc }, { "bell", kPerc }, { "bells", kPerc }, { "agogo", kPerc }, { "wood", kPerc }, { "woodblock", kPerc }, { "block", kPerc }, { "metallic", kPerc }, { "triangle", kPerc },
        { "shaker", kShaker }, { "cabasa", kShaker }, { "cabassa", kShaker }, { "maracas", kShaker }, { "maraca", kShaker }, { "tamb", kShaker }, { "tambo", kShaker }, { "tambourine", kShaker }, { "tamborine", kShaker }, { "tambourin", kShaker },
        { "bass", -1 }, { "synth", -1 }, { "chord", -1 }, { "organ", -1 }, { "vox", -1 }, { "arp", -1 }, { "fx", -1 }, { "noise", -1 } };
    for (auto& w : words) if (const auto it = what.find (w); it != what.end())      // the first word that says something
    {
        if (it->second == 6) return words.contains ("open") ? 10 : 6; if (it->second == 2 && words.contains ("sidestick")) return 1; return it->second;
    }
    return -1;
}

namespace
{
constexpr int kMostBytes = 64 * 1024 * 1024;
struct Unzipped { FileInputStream file; std::unique_ptr<GZIPDecompressorInputStream> in; explicit Unzipped (const File& f) : file (f) { if (file.openedOk()) in = std::make_unique<GZIPDecompressorInputStream> (&file, false, GZIPDecompressorInputStream::gzipFormat); } };
double value (const XmlElement& x, const char* name, double otherwise) { const auto* c = x.getChildByName (name); const double v = c != nullptr ? c->getDoubleAttribute ("Value", otherwise) : otherwise; return std::isfinite (v) ? v : otherwise; }
template <typename F> void each (const XmlElement& x, const char* tag, const F& f, int deep = 0) { if (deep < 200) for (auto* c : x.getChildIterator()) { if (c->hasTagName (tag)) f (*c); each (*c, tag, f, deep + 1); } }
}

Clip readLive (const File& f)
{
    Clip c; c.name = f.getFileNameWithoutExtension(); Unzipped u (f); if (u.in == nullptr) return c; MemoryBlock text; u.in->readIntoMemoryBlock (text, kMostBytes); if (text.isEmpty() || (int) text.getSize() >= kMostBytes) return c;
    const auto xml = parseXML (text.toString()); text.reset(); if (xml == nullptr || ! xml->hasTagName ("Ableton")) return c;
    const XmlElement* clip = nullptr; each (*xml, "MidiClip", [&] (const XmlElement& x) { if (clip != nullptr) return; bool any = false; each (x, "MidiNoteEvent", [&any] (const XmlElement&) { any = true; }); if (any) clip = &x; }); if (clip == nullptr) return c;
    std::map<int, String> names; each (*xml, "DrumBranch", [&] (const XmlElement& b)      // a rack counts its notes from the top down
    {
        const auto* info = b.getChildByName ("BranchInfo"); const auto* n = b.getChildByName ("Name"); if (info == nullptr || n == nullptr) return; const int note = 128 - roundToInt (value (*info, "ReceivingNote", -1)); if (! isPositiveAndBelow (note, 128)) return;
        String t; for (auto* k : { "UserName", "EffectiveName" }) if (const auto* e = n->getChildByName (k); e != nullptr && t.isEmpty()) t = e->getStringAttribute ("Value"); names.emplace (note, t);
    });
    // what part of it goes round
    double from = value (*clip, "CurrentStart", 0), to = value (*clip, "CurrentEnd", 0); if (const auto* l = clip->getChildByName ("Loop")) if (const auto* on = l->getChildByName ("LoopOn"); on != nullptr && on->getBoolAttribute ("Value")) { from = value (*l, "LoopStart", from); to = value (*l, "LoopEnd", to); }
    if (! (to > from) || to - from > 4096) return c;
    double bar = 4; bool signedIt = false; each (*clip, "RemoteableTimeSignature", [&] (const XmlElement& s) { const double n = value (s, "Numerator", 4), d = value (s, "Denominator", 4); if (! signedIt && n >= 1 && n <= 32 && d >= 1 && d <= 32) bar = 4 * n / d; signedIt = true; });
    c.beats = jmax (0.25, std::ceil ((to - from) / bar - 1.0e-6) * bar);
    // the tempo it was made for is in its name, "groove 02_133 bpm"; if not, the one of its set
    if (c.name.endsWithIgnoreCase ("bpm")) { const auto head = c.name.dropLastCharacters (3).trimEnd(); const int at = jmax (head.lastIndexOfChar ('_'), head.lastIndexOfChar (' ')); if (const double v = head.substring (at + 1).getDoubleValue(); at > 0 && v >= 20 && v <= 400) { c.bpm = v; c.name = head.substring (0, at).trimEnd(); } }
    if (c.bpm <= 0) each (*xml, "Tempo", [&c] (const XmlElement& t) { if (const double v = value (t, "Manual", 0); c.bpm <= 0 && v >= 20 && v <= 400) c.bpm = v; });

    struct Raw { double beat; int vel; }; struct Line { int note, pad; std::vector<Raw> hits; }; std::vector<Line> lines; int total = 0;
    each (*clip, "KeyTrack", [&] (const XmlElement& k)
    {
        Line l; l.note = (int) value (k, "MidiKey", -1); if (! isPositiveAndBelow (l.note, 128)) return; const auto n = names.find (l.note); l.pad = n == names.end() || n->second.isEmpty() || n->second.endsWith ("Rack") ? padOfDrum (l.note) : padOfName (n->second);
        each (k, "MidiNoteEvent", [&] (const XmlElement& e)
        {
            const double at = e.getDoubleAttribute ("Time", -1.0e9) - from, v = e.getDoubleAttribute ("Velocity", 100); if (! e.getBoolAttribute ("IsEnabled", true) || ! std::isfinite (at) || at < -1.0e-6 || at >= to - from - 1.0e-6 || ! (v > 0) || ++total > 100000) return;
            l.hits.push_back ({ jmax (0.0, at), jlimit (1, 127, roundToInt (v)) });
        });
        if (! l.hits.empty()) lines.push_back (std::move (l));
    });
    // twelve pads for what may be a rack of sixty four
    std::sort (lines.begin(), lines.end(), [] (const Line& a, const Line& b) { return a.note < b.note; }); auto has = [&lines] (int pad) { for (auto& l : lines) if (l.pad == pad) return true; return false; };
    {   // the snare that plays most is the snare; the others, the second one. The toms, from high to low
        Line* most = nullptr; for (auto& l : lines) if (l.pad == 2 && (most == nullptr || l.hits.size() > most->hits.size())) most = &l; for (auto& l : lines) if (l.pad == 2 && &l != most) l.pad = 4;
        std::vector<Line*> toms; for (auto& l : lines) if (l.pad == 5 || l.pad == 7 || l.pad == 9) toms.push_back (&l); for (size_t i = 0; i < toms.size(); ++i) toms[i]->pad = toms.size() == 1 ? 7 : i == 0 ? 5 : i + 1 == toms.size() ? 9 : 7;
    }
    const int perc = ! has (1) ? 1 : ! has (3) ? 3 : -1, shaker = ! has (6) ? 6 : ! has (8) ? 8 : -1;      // what has no pad takes one that is free; if there is none, it stays out
    for (auto& l : lines) { const int k = l.pad == kPerc ? perc : l.pad == kShaker ? shaker : l.pad; if (k < 0) c.lost += (int) l.hits.size(); else for (auto& h : l.hits) c.notes.push_back ({ h.beat, k, h.vel }); }
    std::stable_sort (c.notes.begin(), c.notes.end(), [] (const Clip::Note& a, const Clip::Note& b) { return a.beat < b.beat; }); return c;
}

bool holdsNotes (const File& f)
{
    static CriticalSection lock; static std::map<String, bool> known; const auto id = f.getFullPathName() + "|" + String (f.getLastModificationTime().toMilliseconds()); { const ScopedLock l (lock); if (const auto it = known.find (id); it != known.end()) return it->second; }
    bool is = false; if (Unzipped u (f); u.in != nullptr)
    {
        static constexpr char mark[] = "<MidiNoteEvent "; static constexpr size_t n = sizeof (mark) - 1, kPiece = 65536; std::vector<char> b (kPiece + n); size_t carried = 0;
        for (size_t read = 0; read < (size_t) kMostBytes && ! is;) { const int got = u.in->read (b.data() + carried, (int) kPiece); if (got <= 0) break; read += (size_t) got; const auto end = b.begin() + (std::ptrdiff_t) (carried + (size_t) got); is = std::search (b.begin(), end, mark, mark + n) != end; carried = jmin (n - 1, carried + (size_t) got); std::copy (end - (std::ptrdiff_t) carried, end, b.begin()); }
    }
    const ScopedLock l (lock); return known[id] = is;
}

bool isLivePack (const File& f) { return f.getChildFile ("Ableton Folder Info").isDirectory(); }
String livePackName (const File& p)
{
    const auto info = p.getChildFile ("Ableton Folder Info/Properties.cfg"); if (info.getSize() <= 0 || info.getSize() > 1000000) return p.getFileName();
    const auto t = info.loadFileAsString().fromFirstOccurrenceOf ("PackDisplayName", false, false).upToFirstOccurrenceOf (";", false, false).fromFirstOccurrenceOf ("\"", false, false).upToLastOccurrenceOf ("\"", false, false).trim(); return t.isNotEmpty() && t.length() < 100 ? t : p.getFileName();
}
std::vector<File> livePacksIn (const File& folder)
{
    std::vector<File> v; const std::function<void (const File&, int)> look = [&] (const File& d, int deep) { if (isLivePack (d)) { v.push_back (d); return; } if (deep < 3) for (const auto& e : RangedDirectoryIterator (d, false, "*", File::findDirectories | File::ignoreHiddenFiles)) look (e.getFile(), deep + 1); }; look (folder, 0);
    std::sort (v.begin(), v.end(), [] (const File& a, const File& b) { return a.getFileName().compareNatural (b.getFileName()) < 0; }); return v;
}
}
