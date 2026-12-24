#pragma once
// Pattern.h - TR31NT4's pattern memory: twelve tracks, and every hit with its strength, its place and what the wheel did to it
#include <juce_core/juce_core.h>
#include <array>

namespace drum
{
constexpr int kPads = 12, kSteps = 64, kPatterns = 16, kFirstKey = 36;
enum Bend { pitch = 0, decay, pan, filter, balance, kBends };      // what the wheel moves
inline const char* const kPadNames[] { "KICK", "RIM", "SNARE", "CLAP", "SNARE 2", "LOW TOM", "HAT", "MID TOM", "RIDE", "HIGH TOM", "OPEN HAT", "CRASH" };

struct Hit
{
    bool on = false; juce::int8 vel = 100, chance = 10, hits = 1, shift = 0;      // 1..127, tenths, 1..4 in the step, -50..50 hundredths of a step
    std::array<juce::int8, kBends> bend {};                                      // -100..100
    bool operator== (const Hit& o) const { return on == o.on && vel == o.vel && chance == o.chance && hits == o.hits && shift == o.shift && bend == o.bend; }
};
using Track = std::array<Hit, kSteps>;
struct Pattern
{
    int length = 16, from = 0; std::array<Track, kPads> tracks {};      // from: only for a fill, where it starts
    bool operator== (const Pattern& o) const { return length == o.length && from == o.from && tracks == o.tracks; }

    // "16;0:0,100,10,1,0,0,0,0,0,0 4,...;2:..." only the hits
    juce::String toText() const
    {
        juce::String t (length); if (from > 0) t << "/" << from;
        for (int k = 0; k < kPads; ++k)
        {
            juce::StringArray h;
            for (int i = 0; i < kSteps; ++i) { const auto& s = tracks[(size_t) k][(size_t) i]; if (! s.on) continue; juce::String q; q << i << "," << (int) s.vel << "," << (int) s.chance << "," << (int) s.hits << "," << (int) s.shift; for (auto b : s.bend) q << "," << (int) b; h.add (q); }
            if (! h.isEmpty()) t << ";" << k << ":" << h.joinIntoString (" ");
        }
        return t;
    }
    static Pattern fromText (const juce::String& text)
    {
        Pattern p; auto parts = juce::StringArray::fromTokens (text, ";", ""); if (parts.isEmpty()) return p; p.length = juce::jlimit (1, kSteps, parts[0].getIntValue()); p.from = juce::jlimit (0, p.length - 1, parts[0].fromFirstOccurrenceOf ("/", false, false).getIntValue());
        for (int n = 1; n < parts.size(); ++n)
        {
            const int k = parts[n].getIntValue(); if (! juce::isPositiveAndBelow (k, kPads)) continue;
            for (auto& q : juce::StringArray::fromTokens (parts[n].fromFirstOccurrenceOf (":", false, false), " ", ""))
            {
                auto v = juce::StringArray::fromTokens (q, ",", ""); if (v.size() < 5 + kBends || ! juce::isPositiveAndBelow (v[0].getIntValue(), kSteps)) continue; auto& s = p.tracks[(size_t) k][(size_t) v[0].getIntValue()];
                auto in = [&v] (int i, int lo, int hi) { return (juce::int8) juce::jlimit (lo, hi, v[i].getIntValue()); }; s.on = true; s.vel = in (1, 1, 127); s.chance = in (2, 1, 10); s.hits = in (3, 1, 4); s.shift = in (4, -50, 50); for (int b = 0; b < kBends; ++b) s.bend[(size_t) b] = in (5 + b, -100, 100);
            }
        }
        return p;
    }
    // the factory ones: "0 9...9.. | 2 ....8..." a pad and how hard, 1..9; what is short repeats
    static Pattern parse (const char* text, int length)
    {
        Pattern p; p.length = length;
        for (auto& part : juce::StringArray::fromTokens (text, "|", ""))
        {
            const auto t = part.trim(); const int k = t.getIntValue(); const auto line = t.fromFirstOccurrenceOf (" ", false, false).removeCharacters (" "); if (line.isEmpty() || ! juce::isPositiveAndBelow (k, kPads)) continue;
            for (int i = 0; i < length; ++i) { const int v = juce::String ("123456789").indexOfChar (line[i % line.length()]); if (v >= 0) { auto& s = p.tracks[(size_t) k][(size_t) i]; s.on = true; s.vel = (juce::int8) (15 + 14 * v); } }
        }
        return p;
    }
};

// how likely each pad is in each of sixteen steps, 0..9, in the order of kPadNames
struct Style { const char* name; int swing; std::array<const char*, kPads> odds; };
inline const std::vector<Style>& styles()
{
    static const char* const no = "0000000000000000";
    static const std::vector<Style> s {
        { "House", 12, { "9000900090009001", "0010001000200010", no, "0000900000009000", "0001001000010020", no, "4141414141414141", no, "1000200010002000", no, "0090009000900090", "1000000000000000" } },
        { "Techno", 0, { "9000900090019010", "0020010200200102", no, "0000300000003000", no, "0010002001000210", "5252525252525252", "0001000200100020", "0060006000600060", no, "0050005000500050", no } },
        { "Electro", 0, { "9002003070300200", "0010020010020010", "0000900000009000", "0000300000003000", "0000000200000012", "0000000000100120", "8383838383838383", no, no, "0000000000000210", "0020000000200020", no } },
        { "Hip hop", 25, { "9000001080700010", "0001000000100000", "0000900000009000", "0000400000004000", "0000000101000003", no, "8181818381818183", no, no, no, "0000000200000020", "1000000000000000" } },
        { "Break", 10, { "9070000000870000", no, "0000900301009003", no, "0002000201010020", "0000000000000011", "8080808080808080", "0000000000000100", "2020202020202020", "0000000000001000", "0000003000000030", "2000000000000000" } },
        { "Industrial", 0, { "9020900390209042", "2001020010020102", "0000900000009010", "0000500000005000", "0010000100100010", "0021001200210032", "5050505050505050", "0000002100000120", "0020002000200020", "0000000200010002", "0000003000000030", "2000000000000000" } },
        { "Latin", 8, { "9002900290029002", "9002002000202000", "0000000200000020", "0000200000002000", no, "0020001200200031", "6464646464646464", "0002002000020020", "2020202020202020", "0100020001000210", "0030003000300030", no } },
        { "Punk", 0, { "9000001090100010", no, "0000900000009000", no, "0000000000000022", "0000000000000021", "9080908090809080", "0000000000000210", no, "0000000000002100", "0000002000000020", "4000000000000000" } } };
    return s;
}
struct Dice { int style = 0; double density = 0.5, ghosts = 0.3; };
inline void roll (Hit& h, juce::Random& r, const Dice& d, int pad, int step, int length)
{
    const int odds = styles()[(size_t) d.style].odds[(size_t) pad][step % 16] - '0'; const auto keep = h; h = {};
    // the pillars of a style stay; density opens the rest
    const double p = odds >= 9 ? 1.0 : odds * 0.1 * (0.25 + 2.2 * d.density) + (odds > 0 ? 0.0 : 0.03 * juce::jmax (0.0, d.density - 0.5));
    if (r.nextDouble() >= p) return; h.on = true;
    const bool beat = step % 4 == 0 || odds >= 7; h.vel = (juce::int8) (beat ? 104 + r.nextInt (20) : r.nextDouble() < d.ghosts ? 34 + r.nextInt (24) : 74 + r.nextInt (34));
    if (! beat && (pad == 6 || pad == 1) && r.nextDouble() < 0.10 * d.density) h.hits = (juce::int8) (2 + r.nextInt (2));
    if (step >= length - 2 && r.nextInt (6) == 0) h.hits = 2; juce::ignoreUnused (keep);
}
// pad -1: all of them
inline void randomise (Pattern& p, juce::Random& r, const Dice& d, int pad = -1)
{
    for (int k = 0; k < kPads; ++k) if (pad < 0 || k == pad) for (int i = 0; i < p.length; ++i)
    {
        auto& t = p.tracks[(size_t) k]; roll (t[(size_t) i], r, d, k, i, p.length);
        if (i >= 16 && r.nextInt (10) < 7) t[(size_t) i] = t[(size_t) (i - 16)];      // each bar answers the one before
    }
}
inline void mutate (Pattern& p, juce::Random& r, const Dice& d, int pad = -1)
{
    for (int n = juce::jmax (2, p.length / 3); --n >= 0;)
    {
        const int k = pad < 0 ? r.nextInt (kPads) : pad, i = r.nextInt (p.length); auto& h = p.tracks[(size_t) k][(size_t) i];
        if (h.on && r.nextBool()) h.vel = (juce::int8) juce::jlimit (25, 127, h.vel + r.nextInt (61) - 30); else if (! (h.on && k == 0 && i % 4 == 0)) roll (h, r, d, k, i, p.length);
    }
}

inline const std::array<std::pair<const char*, int>, kPatterns>& factory()
{
    static const std::array<std::pair<const char*, int>, kPatterns> f { {
        { "0 9... | 3 ....8... | 6 4.6. | 10 ..7. | 1 ...4..5. ..4...5.", 16 },                                                            // house
        { "0 9... 9... 9... 9..5 | 6 5252 | 10 ..6. | 8 ..5. | 5 ......5. ...4.... | 1 ..4..5.. ..4..5.4", 16 },                             // techno
        { "0 9.....7. ..9..... | 2 ....9... | 6 8484 8484 8488 8484 | 10 ........ ......6. | 4 .......3 .......4", 16 },                     // electro
        { "0 9......5 ..98.... | 2 ....9... | 3 ....5... | 6 8.6.8.63 8.6.8.6. | 10 ........ ......6. | 4 .......2 .3......", 16 },            // slow
        { "0 9.8..... ..98.... | 2 ....9..4 .4..9..4 | 6 8.6. | 11 7............... | 10 ........ ......6.", 16 },                             // break
        { "0 9.4.9..7 9.4.9.6. | 2 ....9... | 3 ....6... | 5 ..5....6 ..5...76 | 1 5..5.... 5..5.5.. | 6 6.6.", 16 },                          // iron
        { "0 9..8 | 1 8..8..8. ..8.8... | 6 7464 | 5 ..6..... ..6...76 | 7 .....6.. ........ | 9 ...5.... ...5.4..", 16 },                     // latin
        { "0 9.....8. 9.8..... | 2 ....9... | 6 9.7. | 11 9............... ................ | 9 ................ ............87.. | 7 ................ ..............8. | 5 ................ ...............9", 32 },   // punk
        { "0 9..9..9. | 2 ....9... | 6 5555 | 10 ......6. | 3 ............7..7", 16 },
        { "0 9......9 ..9..... | 2 ........ 9....... | 6 84648464 84648488 | 4 .......3 ......34", 16 },                                      // half time
        { "0 9... | 2 ....8..3 ....8.3. | 6 .5.5 | 10 ..8. | 8 7... | 3 ....7...", 16 },
        { "0 9..5..8. ..7..... | 4 ....9..2 .2..9... | 6 7373 | 1 ..5...5. .5...5..", 16 },
        { "0 9.......9....... | 1 ...6...6 ...6..6. | 6 6.4.6.4. | 5 ....7... ........ | 7 ........ ....7... | 9 ........ ......6.", 16 },
        { "0 9.8.9.8. | 2 ....9..9 | 6 9999 | 11 8...............", 16 },                                                                      // fast
        { "0 9.....9..... | 2 ......9..... | 6 8.6.8.8.6.8. | 10 ..........5.", 12 },                                                         // in three
        { "", 16 } } };                                                                                                                          // for a new one
    return f;
}
}
