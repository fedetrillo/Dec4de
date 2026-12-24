#pragma once
// SixSeq.h - 2SIX's sequencer: eight patterns of up to 64 steps, each note with its place, its length and its force, as many at once as there are voices.
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

namespace seq
{
constexpr int kPatterns = 8, kSteps = 64, kNotes = 256, kRoot = 60;      // kRoot: the key that plays a pattern as it is written
constexpr double kBeats[] { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };      // the same steps as the arpeggiator

struct Note { int key = 60, start = 0, length = 1, vel = 100; bool operator== (const Note& o) const { return key == o.key && start == o.start && length == o.length && vel == o.vel; } };
struct Pattern
{
    int length = 16, count = 0; std::array<Note, kNotes> notes {};
    bool operator== (const Pattern& o) const { return length == o.length && count == o.count && std::equal (notes.begin(), notes.begin() + count, o.notes.begin()); }
    int at (int key, int step) const { for (int i = 0; i < count; ++i) if (const auto& n = notes[(size_t) i]; n.key == key && step >= n.start && step < n.start + n.length) return i; return -1; }
    void take (int i) { if (juce::isPositiveAndBelow (i, count)) notes[(size_t) i] = notes[(size_t) --count]; }
    // a note goes over whatever that key had there
    void put (Note n)
    {
        n.key = juce::jlimit (0, 127, n.key); n.start = juce::jlimit (0, kSteps - 1, n.start); n.length = juce::jlimit (1, kSteps - n.start, n.length); n.vel = juce::jlimit (1, 127, n.vel);
        for (int i = count; --i >= 0;)
        {
            auto& o = notes[(size_t) i]; if (o.key != n.key || o.start + o.length <= n.start || o.start >= n.start + n.length) continue;
            if (o.start < n.start) o.length = n.start - o.start; else take (i);
        }
        if (count < kNotes) notes[(size_t) count++] = n;
    }
    juce::String toText() const { auto s = juce::String (length); for (int i = 0; i < count; ++i) { const auto& n = notes[(size_t) i]; s << ' ' << n.key << ',' << n.start << ',' << n.length << ',' << n.vel; } return s; }
    static Pattern fromText (const juce::String& text)
    {
        Pattern p; const auto parts = juce::StringArray::fromTokens (text, " ", ""); p.length = juce::jlimit (1, kSteps, parts[0].getIntValue());
        for (int i = 1; i < parts.size(); ++i) { const auto v = juce::StringArray::fromTokens (parts[i], ",", ""); if (v.size() == 4) p.put ({ v[0].getIntValue(), v[1].getIntValue(), v[2].getIntValue(), v[3].getIntValue() }); }
        return p;
    }
};

// what the bank brings: chords for the most part, since that is what twelve voices are for
inline Pattern factory (int which)
{
    Pattern p; auto chord = [&p] (std::initializer_list<int> keys, int start, int length, int vel) { int less = 0; for (int k : keys) { p.put ({ k, start, length, vel - less }); less += 3; } };
    const std::initializer_list<int> am { 57, 60, 64, 67 }, f { 57, 60, 64, 65 }, c { 55, 60, 64, 71 }, g { 55, 59, 62, 69 }, dm { 57, 60, 62, 65 }, em { 55, 59, 62, 64 };
    if (which == 0) { p.length = 32; int s = 0; for (auto* k : { &am, &f, &c, &g }) { for (int at : { 0, 3, 6 }) chord (*k, s + at, at == 6 ? 2 : 1, at == 0 ? 112 : 88); s += 8; } for (auto [k, at] : { std::pair { 45, 0 }, { 41, 8 }, { 48, 16 }, { 43, 24 } }) { p.put ({ k, at, 3, 110 }); p.put ({ k, at + 6, 2, 90 }); } }
    if (which == 1) { p.length = 64; int s = 0; for (auto* k : { &am, &em, &f, &g }) { chord (*k, s, 16, 92); s += 16; } for (auto [k, at] : { std::pair { 33, 0 }, { 40, 16 }, { 41, 32 }, { 43, 48 } }) p.put ({ k, at, 16, 96 }); }
    if (which == 2) { p.length = 16; for (int i = 0; i < 16; ++i) { const int k[] { 45, 57, 60, 64, 45, 57, 67, 64 }; p.put ({ k[i % 8] - (i >= 8 && i % 4 == 0 ? 4 : 0), i, 1, i % 4 == 0 ? 116 : 84 }); } }
    if (which == 3) { p.length = 32; for (int i = 0; i < 16; ++i) p.put ({ (i < 8 ? 38 : i < 12 ? 34 : 36) + (i % 2) * 12, i * 2, 1, i % 4 == 0 ? 115 : 90 }); chord (dm, 4, 2, 100); chord (dm, 14, 1, 84); chord ({ 58, 62, 65, 69 }, 20, 2, 100); chord ({ 55, 60, 64, 67 }, 28, 3, 104); }
    if (which == 4) { p.length = 24; int s = 0; for (auto* k : { &c, &am }) { for (int i = 0; i < 4; ++i) p.put ({ *(k->begin() + i) + 12, s + i * 2, 8 - i * 2 + 4, 96 - 4 * i }); p.put ({ k == &c ? 36 : 45, s, 11, 100 }); s += 12; } }
    if (which == 5) { p.length = 16; for (int at : { 2, 6, 10, 14 }) chord (at < 8 ? am : dm, at, 1, at % 8 == 2 ? 112 : 96); }
    if (which == 6) { p.length = 32; const int k[] { 69, 72, 76, 74, 72, 67, 69, 64 }, at[] { 0, 3, 6, 12, 16, 19, 22, 28 }, len[] { 3, 3, 6, 4, 3, 3, 6, 4 }; for (int i = 0; i < 8; ++i) { p.put ({ k[i], at[i], len[i], 108 }); p.put ({ k[i] - (i == 3 || i == 5 ? 3 : 4) - (i % 3 == 0 ? 1 : 0), at[i], len[i], 78 }); } p.put ({ 45, 0, 16, 90 }); p.put ({ 41, 16, 16, 90 }); }
    return p;      // the eighth is empty
}
}
