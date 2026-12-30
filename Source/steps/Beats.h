#pragma once
// Beats.h - patterns of drums for a synth with a few drum sounds of its own: a lane for each, up to 32 steps, every hit with its level, its repeats
// and how often it comes. First in CU4SIT0N3. BeatGrid.h draws them. Threads as in Bank.h.
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>

namespace steps
{
constexpr int kLanes = 8, kBeatSteps = 32, kBeats = 16;
struct Hit { juce::int8 level = 0, hits = 1, chance = 10; bool operator== (const Hit& o) const { return level == o.level && hits == o.hits && chance == o.chance; } };      // level: 0 nothing, 1 soft, 2 as it is, 3 accent
struct Beat
{
    int length = 16; std::array<std::array<Hit, kBeatSteps>, kLanes> lanes {};
    bool operator== (const Beat& o) const { return length == o.length && lanes == o.lanes; } bool operator!= (const Beat& o) const { return ! (*this == o); }
    juce::String toText() const { juce::String t (length); for (auto& l : lanes) for (auto& h : l) t << " " << (h.level * 1000 + h.hits * 100 + h.chance); return t; }
    static Beat fromText (const juce::String& text)
    {
        Beat b; const auto t = juce::StringArray::fromTokens (text, " ", ""); if (t.size() < 1 + kLanes * kBeatSteps) return b; b.length = juce::jlimit (1, kBeatSteps, t[0].getIntValue());
        for (int l = 0; l < kLanes; ++l) for (int i = 0; i < kBeatSteps; ++i) { const int v = t[1 + l * kBeatSteps + i].getIntValue(); b.lanes[(size_t) l][(size_t) i] = { (juce::int8) juce::jlimit (0, 3, v / 1000), (juce::int8) juce::jlimit (1, 4, v / 100 % 10), (juce::int8) juce::jlimit (1, 10, v % 100) }; } return b;
    }
    // a lane written out: "x" a hit, "-" a soft one, "X" an accent, 2 to 4 that many in the step, anything else nothing
    void write (int lane, const char* s) { for (int i = 0; i < kBeatSteps && s[i] != 0; ++i) { auto& h = lanes[(size_t) lane][(size_t) i]; h = {}; const char c = s[i]; h.level = (juce::int8) (c == 'x' ? 2 : c == '-' ? 1 : c == 'X' ? 3 : c >= '2' && c <= '4' ? 2 : 0); if (c >= '2' && c <= '4') h.hits = (juce::int8) (c - '0'); } }
};
class BeatBank
{
public:
    Beat get (int i) const { const juce::SpinLock::ScopedLockType l (lock); return bank[(size_t) i]; }
    void set (int i, const Beat& b) { { const juce::SpinLock::ScopedLockType l (lock); bank[(size_t) i] = b; } ++version; }
    std::atomic<int> version { 0 };
    juce::String text() const { juce::StringArray t; for (int i = 0; i < kBeats; ++i) t.add (get (i).toText()); return t.joinIntoString ("|"); }
    void fromText (const juce::String& s) { const auto t = juce::StringArray::fromTokens (s, "|", ""); if (t.size() == kBeats) for (int i = 0; i < kBeats; ++i) set (i, Beat::fromText (t[i])); }
    // the lanes, in the order of toy::Drum: Po, Pi, Sha, kick, snare, open hat, clap, bell
    static void randomise (Beat& b, double density)
    {
        auto& r = juce::Random::getSystemRandom(); const auto d = (float) density; for (auto& l : b.lanes) l = {}; const bool claps = r.nextInt (3) == 0, toy = r.nextInt (3) > 0, rings = r.nextInt (3) == 0;
        for (int i = 0; i < b.length; ++i)
        {
            const bool beat = i % 4 == 0, half = i % 8 == 4, off = i % 2 == 1; auto put = [&] (int lane, float chance) { if (r.nextFloat() < chance) { auto& h = b.lanes[(size_t) lane][(size_t) i]; h.level = (juce::int8) (beat && r.nextInt (3) == 0 ? 3 : off && r.nextInt (2) == 0 ? 1 : 2); if (lane == 2 && r.nextInt (12) == 0) h.hits = 2; } };
            put (3, i == 0 ? 1.0f : beat ? 0.55f * (0.4f + d) : 0.28f * d); put (claps ? 6 : 4, half ? 0.85f : 0.14f * d); put (2, off ? 0.55f * d : 0.25f + 0.7f * d); put (5, i % 4 == 2 ? 0.3f * d : 0.0f); if (toy) { put (0, 0.22f * d); put (1, 0.18f * d); } if (rings) put (7, 0.2f * d);
        }
    }
    static void mutate (Beat& b)
    {
        auto& r = juce::Random::getSystemRandom(); std::array<bool, kLanes> used {}; for (size_t l = 0; l < kLanes; ++l) for (int i = 0; i < b.length; ++i) used[l] = used[l] || b.lanes[l][(size_t) i].level > 0;
        for (int k = juce::jmax (1, b.length / 6); --k >= 0;) { auto l = (size_t) r.nextInt (kLanes); for (int tries = 4; ! used[l] && --tries >= 0;) l = (size_t) r.nextInt (kLanes); auto& h = b.lanes[l][(size_t) r.nextInt (b.length)]; if (h.level == 0) h.level = 2; else if (r.nextInt (2) == 0) h = {}; else h.level = (juce::int8) (1 + r.nextInt (3)); }
    }
    juce::File exportMidi (int i, const juce::String& plugin, double stepBeats, const std::array<int, kLanes>& notes, double swing = 0.0) const
    {
        const auto b = get (i); juce::MidiMessageSequence q; const double step = 480.0 * stepBeats;
        for (int l = 0; l < kLanes; ++l) for (int s = 0; s < b.length; ++s) { const auto& h = b.lanes[(size_t) l][(size_t) s]; if (h.level > 0) for (int k = 0; k < h.hits; ++k) { const double at = (s + (s % 2) * swing + (double) k / h.hits) * step; static constexpr int v[] { 0, 55, 90, 127 }; q.addEvent (juce::MidiMessage::noteOn (10, notes[(size_t) l], (juce::uint8) v[h.level]), at); q.addEvent (juce::MidiMessage::noteOff (10, notes[(size_t) l]), at + 0.5 * step / h.hits); } }
        q.sort(); q.updateMatchedPairs(); q.addEvent (juce::MidiMessage::endOfTrack(), b.length * step); juce::MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack (q);
        auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (plugin + " drums " + juce::String (i + 1) + ".mid"); file.deleteFile(); if (juce::FileOutputStream o (file); o.openedOk()) f.writeTo (o); return file;
    }
    // ---- audio thread
    void refresh() { if (const int v = version.load(); v != liveVersion) { const juce::SpinLock::ScopedTryLockType l (lock); if (l.isLocked()) { live = bank; liveVersion = v; } } }
    std::array<Beat, kBeats> live; std::atomic<int> nowStep { -1 };
private:
    std::array<Beat, kBeats> bank; mutable juce::SpinLock lock; int liveVersion = -1;
};
}
