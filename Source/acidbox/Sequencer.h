#pragma once
// Sequencer.h - CH1CL3's pattern memory and what writes into it by itself (RANDOM, MUTATE). The clock is the processor's.
#include <juce_core/juce_core.h>
#include <array>

namespace acid
{

constexpr int kSteps = 64, kPatterns = 16;

struct Step
{
    enum Kind : juce::int8 { rest = 0, play = 1, tie = 2 };      // tie: the note before goes on
    juce::int8 kind = rest, note = 0, octave = 0;                // note 0..12 (C to C), octave -1..1
    bool accent = false, slide = false;                          // slide: into the next step
    juce::int8 chance = 10, hits = 1;                            // 1..10 tenths, 1..4 hits in the step
    int pitch() const { return note + 12 * octave; }
    bool operator== (const Step& o) const { return kind == o.kind && note == o.note && octave == o.octave && accent == o.accent && slide == o.slide && chance == o.chance && hits == o.hits; }
};

struct Pattern
{
    int length = 16;
    std::array<Step, kSteps> steps {};

    juce::String toText() const        // "16:p0n5o0..." as numbers: one group of 7 per step, only up to the last one used
    {
        int last = kSteps; while (last > length && steps[(size_t) last - 1] == Step()) --last;
        juce::StringArray t; t.add (juce::String (length));
        for (int i = 0; i < last; ++i)
        {
            const auto& s = steps[(size_t) i];
            t.add (juce::String (s.kind) + "," + juce::String (s.note) + "," + juce::String (s.octave) + "," + juce::String ((s.accent ? 1 : 0) + (s.slide ? 2 : 0)) + "," + juce::String (s.chance) + "," + juce::String (s.hits));
        }
        return t.joinIntoString (" ");
    }
    static Pattern fromText (const juce::String& text)
    {
        Pattern p; auto t = juce::StringArray::fromTokens (text, " ", ""); if (t.isEmpty()) return p;
        p.length = juce::jlimit (1, kSteps, t[0].getIntValue());
        for (int i = 1; i < t.size() && i <= kSteps; ++i)
        {
            auto v = juce::StringArray::fromTokens (t[i], ",", ""); if (v.size() < 6) continue;
            auto& s = p.steps[(size_t) i - 1]; const int f = v[3].getIntValue();
            s.kind = (juce::int8) juce::jlimit (0, 2, v[0].getIntValue()); s.note = (juce::int8) juce::jlimit (0, 12, v[1].getIntValue()); s.octave = (juce::int8) juce::jlimit (-1, 1, v[2].getIntValue());
            s.accent = (f & 1) != 0; s.slide = (f & 2) != 0; s.chance = (juce::int8) juce::jlimit (1, 10, v[4].getIntValue()); s.hits = (juce::int8) juce::jlimit (1, 4, v[5].getIntValue());
        }
        return p;
    }
    // compact, for the factory ones: notes "C . D# ~", with ' an octave up, , an octave down, ! accent, / slide
    static Pattern parse (const char* text)
    {
        Pattern p; auto t = juce::StringArray::fromTokens (text, " ", ""); t.removeEmptyStrings(); p.length = juce::jlimit (1, kSteps, t.size());
        for (int i = 0; i < p.length; ++i)
        {
            auto& s = p.steps[(size_t) i]; const auto& c = t[i];
            if (c[0] == '.') continue;
            if (c[0] == '~') { s.kind = Step::tie; s.slide = c.containsChar ('/'); continue; }
            s.kind = Step::play; s.note = (juce::int8) (juce::String ("C D EF G A B").indexOfChar (c[0]) + (c.containsChar ('#') ? 1 : 0));
            s.octave = (juce::int8) (c.containsChar ('\'') ? 1 : c.containsChar (',') ? -1 : 0); s.accent = c.containsChar ('!'); s.slide = c.containsChar ('/');
        }
        return p;
    }
};

struct Scale { const char* name; std::vector<int> notes; };
inline const std::vector<Scale>& scales()
{
    static const std::vector<Scale> s {
        { "Minor", { 0, 2, 3, 5, 7, 8, 10 } }, { "Phrygian", { 0, 1, 3, 5, 7, 8, 10 } }, { "Minor pentatonic", { 0, 3, 5, 7, 10 } }, { "Blues", { 0, 3, 5, 6, 7, 10 } },
        { "Harmonic minor", { 0, 2, 3, 5, 7, 8, 11 } }, { "Spanish", { 0, 1, 4, 5, 7, 8, 10 } }, { "Dorian", { 0, 2, 3, 5, 7, 9, 10 } }, { "Major", { 0, 2, 4, 5, 7, 9, 11 } },
        { "Root and fifth", { 0, 7 } }, { "Chromatic", { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 } } };
    return s;
}

// density, accents, slides: 0..1
struct Dice { int scale = 0; double density = 0.75, accents = 0.35, slides = 0.3; };

inline Step randomStep (juce::Random& r, const Dice& d, bool first)
{
    Step s; const auto& n = scales()[(size_t) d.scale].notes;
    if (! first && r.nextDouble() > d.density) { s.kind = r.nextInt (6) == 0 ? Step::tie : Step::rest; return s; }
    s.kind = Step::play;
    // these lines live on the root: it comes back a third of the time
    s.note = (juce::int8) (first || r.nextInt (3) == 0 ? 0 : n[(size_t) r.nextInt ((int) n.size())]);
    const int o = r.nextInt (10); s.octave = (juce::int8) (o < 2 ? 1 : o < 4 ? -1 : 0);
    s.accent = r.nextDouble() < d.accents; s.slide = r.nextDouble() < d.slides;
    return s;
}
inline void randomise (Pattern& p, juce::Random& r, const Dice& d)
{
    for (int i = 0; i < p.length; ++i) p.steps[(size_t) i] = randomStep (r, d, i == 0);
    // longer ones answer themselves: the second half repeats the first with a few changes
    if (p.length >= 16 && p.length % 2 == 0)
        for (int i = p.length / 2; i < p.length; ++i) if (r.nextInt (10) < 6) p.steps[(size_t) i] = p.steps[(size_t) (i - p.length / 2)];
}
inline void mutate (Pattern& p, juce::Random& r, const Dice& d)      // about one step in six, one thing at a time
{
    for (int k = juce::jmax (1, p.length / 6); --k >= 0;)
    {
        auto& s = p.steps[(size_t) r.nextInt (p.length)];
        switch (r.nextInt (5))
        {
            case 0: s.accent = ! s.accent; break;
            case 1: s.slide = ! s.slide; break;
            case 2: s.octave = (juce::int8) (r.nextInt (3) - 1); break;
            default: { const auto keep = s; s = randomStep (r, d, false); s.chance = keep.chance; s.hits = keep.hits; } break;
        }
    }
}

inline const std::array<const char*, kPatterns>& factory()
{
    static const std::array<const char*, kPatterns> f {
        "C C' C!/ D# C . C'! A#,/ C C G!/ G# C' . D#!/ D",
        "C! . C . C'/ C . A#, C! . D#/ F C . A#!/ G",
        "C C C'!/ C . C D#! C C/ C' . C G#! G/ C .",
        "C, C'/ C! ~ C, D# . F!/ F# C, . C' G!/ G D# C",
        "C! C# C C# . E!/ F C C! C# . G/ G# G! F E",
        "C . . C! . . C'/ C . . D#! . . A#,/ C .",
        "C/ G C'! C G,/ C D#'! D' C/ G A#! C . C' G,!/ C",
        "C C C C! C C C C'!/ C C C C! D# D# F F#!/",
        "C! ~ ~ C'/ A#! ~ G ~/ C ~ . D#!/ F ~/ D# C",
        "C D#! F G/ G#! G F D#/ C' A#! G# G/ F! D# D C",
        "C, . C,! . C . C,/ C . C,! D#, . F, . G,!/ A#,",
        "C!/ C' C/ C' C!/ D#' C/ D' C!/ C' C/ A# C!/ G# C/ G",
        "C . C# . C! . G/ F# . C' . C! D# . C#/ C",
        "A#, C! . C A#,/ C . D#! C . C'!/ A# . G F!/ D#",
        "C C'! C G/ C A# C! G C C'/ C F! C D#/ C C#!/ C . C'! C G#/ G C! D# C C'/ C! F# F D#/ C! A#,",
        "C! . . . ~ . C'/ C! . . . . G,/ C ." };
    return f;
}

} // namespace acid
