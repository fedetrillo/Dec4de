#include "Sounds.h"
#include "Settings.h"
#include <set>

using namespace juce;

namespace drum
{
std::vector<File> SoundShelf::folders() const { std::vector<File> v; if (library.folder().isDirectory()) v.push_back (library.folder()); for (auto& f : keptFolders ("soundfolders")) if (f.isDirectory() && std::find (v.begin(), v.end(), f) == v.end()) v.push_back (f); return v; }
void SoundShelf::add (const File& f) { auto v = keptFolders ("soundfolders"); if (std::find (v.begin(), v.end(), f) == v.end()) v.push_back (f); keepFolders ("soundfolders", v); }
void SoundShelf::remove (const File& f) { auto v = keptFolders ("soundfolders"); v.erase (std::remove (v.begin(), v.end(), f), v.end()); keepFolders ("soundfolders", v); }
void SoundShelf::scan()
{
    stars = keptList ("starredsounds"); sources = { { "Everything", {}, 0 }, { "Favourites", {}, 0 }, { "Synth", {}, 0 }, { "Made by TR31NT4", {}, 0 } }; std::vector<Place> v; for (auto& f : folders()) { v.push_back ({ f, (int) sources.size() }); sources.push_back ({ f.getFileName(), f, 0 }); }
    { const ScopedLock l (lock); wanted = std::move (v); } count(); looking = again = true; if (isThreadRunning()) notify(); else startThread (Priority::low);
}
bool SoundShelf::take() { if (! fresh.exchange (false)) return false; { const ScopedLock l (lock); sounds = ready; } shut = shutNow.load(); count(); return true; }
void SoundShelf::wait() { for (int i = 0; i < 12000 && looking.load(); ++i) Thread::sleep (5); take(); }
void SoundShelf::count() { for (auto& s : sources) s.count = 0; for (auto& s : sounds) { ++sources[All].count; if (isPositiveAndBelow (s.source, (int) sources.size())) ++sources[(size_t) s.source].count; if (isStarred (s.key)) ++sources[Starred].count; } }
String SoundShelf::starKey (const String& key) const { if (isSynth (key)) return "~" + Library::nameOf (key); if (key.isEmpty() || key.startsWithChar ('@') || File::isAbsolutePath (key)) return key; return library.folder().getChildFile (key).getFullPathName(); }
void SoundShelf::star (const String& key) { const auto k = starKey (key); stars = keptList ("starredsounds"); if (stars.contains (k)) stars.removeString (k); else stars.add (k); keepList ("starredsounds", stars); count(); }

String SoundShelf::kindOf (const String& name, const String& folder)
{
    static const char* const kinds[] { "Kick", "Rim", "Snare", "Clap", "Snare", "Tom", "Hat", "Tom", "Ride", "Tom", "Open hat", "Crash" };
    auto of = [] (const String& text) -> String
    {
        const auto t = " " + text.toLowerCase().replaceCharacters ("_-.()[]/0123456789", "                  ") + " "; auto has = [&t] (std::initializer_list<const char*> l) { for (auto* w : l) if (t.contains (w)) return true; return false; };
        if (has ({ "loop", " bpm" })) return "Loop"; if (const int r = Library::roleOf (text); r >= 0) return kinds[r];
        if (has ({ "perc", "conga", "bongo", "cowbell", "clave", "shaker", "tamb", "cabas", "marac", "timbal", "agogo", "triangle", "wood", "block", "guiro", "bell", "snap", "cuica", "whistle" })) return "Perc"; if (has ({ " fx", "effect", "noise", "zap", "laser", "sweep", "riser", "impact", "glitch", "scratch" })) return "FX"; if (has ({ "bass", " synth", "chord", "stab", "vox", "voc", "voice", "lead", " pad " })) return "Tone"; return {};
    };
    const auto k = of (name); return k.isNotEmpty() ? k : of (folder.fromLastOccurrenceOf ("/", false, false));
}
bool SoundShelf::goesWith (const String& k, int pad)
{
    static const char* const kinds[] { "Kick", "Rim", "Snare", "Clap", "Snare", "Tom", "Hat", "Tom", "Ride", "Tom", "Open hat", "Crash" }; return isPositiveAndBelow (pad, 12) && k == kinds[pad];
}
std::vector<const Sound*> SoundShelf::list (int source, const String& search, int pad, Column by, bool down) const
{
    auto words = StringArray::fromTokens (search.toLowerCase(), " ", ""); words.removeEmptyStrings(); std::vector<const Sound*> v; std::set<String> twice;      // a folder inside another: each file once
    for (auto& s : sounds)
    {
        if (source == Starred ? ! isStarred (s.key) : source != All && s.source != source) continue; if (pad >= 0 && ! goesWith (s.kind, pad)) continue; if (source <= Starred && s.file != File() && ! twice.insert (s.file.getFullPathName()).second) continue;
        bool ok = true; if (! words.isEmpty()) { const auto t = (s.name + " " + s.file.getFileNameWithoutExtension() + " " + s.kind + " " + s.where).toLowerCase(); for (auto& w : words) ok = ok && t.contains (w); } if (ok) v.push_back (&s);
    }
    std::stable_sort (v.begin(), v.end(), [by, down] (const Sound* a, const Sound* b)
    {
        int c = 0; if (by == Kind) { if (a->kind.isEmpty() != b->kind.isEmpty()) return b->kind.isEmpty(); c = a->kind.compare (b->kind); } else if (by == Where) c = a->where.compareNatural (b->where); else if (by == Length) c = a->seconds < b->seconds ? -1 : a->seconds > b->seconds ? 1 : 0;      // no kind: always last
        if (c == 0 && by != Name) return a->name.compareNatural (b->name) < 0; if (by == Name) c = a->name.compareNatural (b->name); return down ? c > 0 : c < 0;
    });
    return v;
}
void SoundShelf::run()
{
    while (! threadShouldExit())
    {
        if (! again.exchange (false)) { Thread::wait (-1); continue; } std::vector<Place> places; { const ScopedLock l (lock); places = wanted; } std::vector<Sound> v; shutNow = 0; auto give = [&] { const ScopedLock l (lock); ready = v; fresh = true; }; auto stop = [this] { return threadShouldExit() || again.load(); };
        static const std::pair<const char*, const char*> kinds[] { { "Kicks", "Kick" }, { "Snares", "Snare" }, { "Hats", "Hat" }, { "Cymbals", "Crash" }, { "Toms", "Tom" }, { "Percussion", "Perc" }, { "Effects", "FX" }, { "Synth", "Tone" }, { "Metal", "Perc" } };
        auto kind = [] (const String& name, const String& group) -> String { if (const auto k = kindOf (name, {}); k.isNotEmpty() && group != "Percussion" && group != "Effects" && group != "Synth") return k; for (auto& [g, k] : kinds) if (group == g) return k; return {}; };
        for (auto& m : models()) v.push_back ({ synthKey (m.name, m.recipe), m.name, "Synth / " + String (m.group), kind (m.name, m.group), {}, Synth, 0 }); for (auto& b : builtins()) v.push_back ({ "@" + String (b.name), b.name, "TR31NT4 / " + String (b.group), kind (b.name, b.group), {}, Own, 0 });
        for (size_t i = 0; i < v.size() && ! stop(); ++i) if (v[i].source == Own && String (v[i].where) != "TR31NT4 / Synth") if (auto w = makeBuiltin (v[i].name)) v[i].seconds = w->length() / w->rate;
        const size_t first = v.size(); give();
        for (size_t p = 0; p < places.size() && ! stop(); ++p)
        {
            const auto& root = places[p].folder; int n = 0; std::map<String, std::map<String, String>> names; for (const auto& e : RangedDirectoryIterator (root, true, "*", File::findFiles | File::ignoreHiddenFiles))
            {
                if (stop() || n >= 40000) break; const auto f = e.getFile(); if (! Library::isAudio (f) || f.getFileName().startsWith ("._")) continue; ++n; const auto dir = f.getParentDirectory(); const auto where = dir == root ? root.getFileName() : root.getFileName() + "/" + dir.getRelativePathFrom (root).replaceCharacter ('\\', '/'); const auto path = f.getFullPathName().replaceCharacter ('\\', '/');
                Sound s { p == 0 && places[p].source == FirstFolder ? f.getRelativePathFrom (root).replaceCharacter ('\\', '/') : path, f.getFileNameWithoutExtension(), where, {}, f, places[p].source, -1 }; auto it = names.find (where); if (it == names.end()) it = names.emplace (where, Library::namesIn (dir)).first; if (const auto l = it->second.find (f.getFileName()); l != it->second.end() && l->second.isNotEmpty()) s.name = l->second; s.kind = kindOf (s.name, where); v.push_back (std::move (s));
            }
            give();
        }
        // then, how long each one is; what nobody can open goes away
        auto last = Time::getMillisecondCounter(); size_t to = first; for (size_t i = first; i < v.size(); ++i)
        {
            if (stop()) break; auto s = v[i]; s.seconds = library.secondsOf (s.file); if (s.seconds <= 0) { ++shutNow; continue; } v[to++] = std::move (s);
            if (Time::getMillisecondCounter() - last > 1200) { std::vector<Sound> now (v.begin(), v.begin() + (std::ptrdiff_t) to); now.insert (now.end(), v.begin() + (std::ptrdiff_t) i + 1, v.end()); { const ScopedLock l (lock); ready = std::move (now); fresh = true; } last = Time::getMillisecondCounter(); }
        }
        if (! stop()) { v.resize (to); give(); } if (! again.load()) looking = false;
    }
    looking = false;
}
}
