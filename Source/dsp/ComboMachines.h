// ComboMachines.h - the machines inside CL4SSICB04RD: what each one's generator gives, which notes its keys reach and the drawing of its filters.
// They share the engine (ComboBoard.h); a new one is a new struct here and its place in machine().
//
// C0B4LT0, Farfisa Compact (1964-68), from its service drawings SE-10 to SE-28:
//   twelve LC oscillators and five germanium dividers each. The top octave is a rounded square; the dividers stay high for some 70 % of the turn
//   47k at each contact; the notes of each octave go to a filter of their own, six in all (FD 10): ladders of 33k / 15k with 33n down to 1n: the flutes
//   15k from each to a common point: the sharp voices (FA 10), with two coils of 2 H: trumpet and piccolo, oboe, strings
//   A tab closes the contacts of its length and opens its filter. Two tabs share all of it: OBOE 8 with FLUTE 4 gives an oboe of 4 too, as in the organ
//   TONE BOOST is its Multi-Tone Booster (that common point, unfiltered) added to the tabs. In the organ it takes their place
// V4N4D10, Vox Continental, from the drawings of the V301H (drawbars, tone filters) and of the 300 (generator, contacts, percussion):
//   square waves, 27k and a capacitor for each four notes of each octave: a different corner every octave, from 65 Hz to 3.9 kHz
//   drawbars 16', 8', 4', II (5 1/3 + 1 3/5) and III (2 2/3 + 2 + 1) on a chain of resistors, nine places; two more for the sine and the reed
//   percussion on 4', only from the first key down, LONG or SHORT (270k with 0.27u or 0.49u)
// S3L3N10, Solina String Ensemble, from its signal flow diagram. The values of its schematic cannot be read in the copy there is, so its filters
//   are chosen by ear and by what is told of it: one master for all the notes, saws, viola 8' and violin 4', a formant for trumpet and horn,
//   contrabass and cello for the lowest key only and only on the twenty at the bottom, one crescendo for all the keys, a sustain for each.
#pragma once
#include "LinearNet.h"
#include <cstdint>

namespace decade
{
namespace combo
{
constexpr int kStops = 12, kRanks = 9, kBuses = 8, kIns = LinearNet::kIns, kLowest = 12, kTones = 97, kBassTop = 56;      // tones from C0 to C8
enum Id { compact, vox, solina, kMachines };

struct Stop { const char* id; const char* name; bool bar; int colour; float start; };      // bar: a drawbar, 0..10, else a tab. Colour: 0 dark, 1 ivory, 2 grey
struct Rank { int semis = 0, bus = 0; bool byOctave = false, folds = true, bass = false, first = false; };      // byOctave: a bus for each octave. bass: the lowest key only. first: the percussion of the first key
struct Wave { bool saw = false; double duty = 0.5, corner = 20000.0; };
using Stops = std::array<float, kStops>; using Gains = std::array<std::array<float, kBuses>, kIns>;

struct Machine
{
    virtual ~Machine() = default;
    virtual const char* id() const = 0; virtual const char* name() const = 0; virtual int stopCount() const = 0; virtual const Stop& stop (int) const = 0;
    virtual int rankCount() const = 0; virtual Rank rank (int) const = 0; virtual float level (int rank, const Stops&) const = 0;
    virtual int buses() const = 0; virtual int inputs() const = 0; virtual void gains (const Stops&, Gains&) const = 0;      // what of each bus goes into each input of the filters
    virtual unsigned wiring (const Stops&) const { return 0; } virtual void build (LinearNet&, const Stops&) const = 0;       // drawn again when wiring changes
    virtual Wave wave (int tone) const = 0; virtual double loading() const { return 0.0; }                                     // how much the keys of a bus rob each other
    virtual double spread() const { return 1.5; } virtual double loud() const = 0; virtual double lowCut() const { return 28.0; } virtual double percussion (const Stops&) const { return 0.0; }      // cents between its oscillators; seconds of the first key's
    virtual bool strings() const { return false; }                                                                            // it has a crescendo and a sustain of its own
};
inline bool on (float v) { return v > 0.5f; }
inline double toneHz (int tone) { return 440.0 * std::exp2 ((tone + kLowest - 69) / 12.0); }

struct Compact final : Machine
{
    enum { bass16, strings16, flute8, oboe8, trumpet8, strings8, flute4, piccolo4, strings4, boost, count };
    const char* id() const override { return "co"; } const char* name() const override { return "C0B4LT0"; } int stopCount() const override { return count; }
    const Stop& stop (int i) const override
    {
        static constexpr Stop s[] { { "bass16", "BASS 16'", false, 0, 0 }, { "strings16", "STRINGS 16'", false, 0, 0 }, { "flute8", "FLUTE 8'", false, 1, 1 }, { "oboe8", "OBOE 8'", false, 1, 0 }, { "trumpet8", "TRUMPET 8'", false, 1, 0 }, { "strings8", "STRINGS 8'", false, 1, 1 },
            { "flute4", "FLUTE 4'", false, 2, 0 }, { "piccolo4", "PICCOLO 4'", false, 2, 0 }, { "strings4", "STRINGS 4'", false, 2, 0 }, { "boost", "TONE BOOST", false, 0, 0 } };
        return s[i];
    }
    int rankCount() const override { return 3; } Rank rank (int i) const override { return { 12 * i - 12, 0, true }; }
    float level (int r, const Stops& s) const override { const bool any = r == 0 ? on (s[bass16]) || on (s[strings16]) : r == 1 ? on (s[flute8]) || on (s[oboe8]) || on (s[trumpet8]) || on (s[strings8]) : on (s[flute4]) || on (s[piccolo4]) || on (s[strings4]); return any ? 1.0f : 0.0f; }
    int buses() const override { return 6; } int inputs() const override { return 6; } void gains (const Stops&, Gains& g) const override { for (size_t i = 0; i < 6; ++i) g[i][i] = 1.0f; }
    Wave wave (int tone) const override { const double f = toneHz (tone); return tone >= 84 ? Wave { false, 0.46, 4.0 * f } : Wave { false, 0.71, 11.0 * f }; }
    double loading() const override { return 1.9; } double loud() const override { return 3.4; } double lowCut() const override { return 72.0; }      // 22n into the 100k of its first valve
    unsigned wiring (const Stops& s) const override { unsigned w = 0; for (int i = 0; i < count; ++i) w |= on (s[(size_t) i]) ? 1u << i : 0u; return w; }
    void build (LinearNet& n, const Stops& s) const override
    {
        constexpr int gnd = LinearNet::gnd; auto sw = [] (bool closed, double ohms = 0.0) { return LinearNet::sw (closed, ohms); }; auto tab = [&s] (int i) { return on (s[(size_t) i]); };
        const int sum = n.node(), out10 = n.node(), out11 = n.node(), out12 = n.node(); static constexpr double farads[] { 33e-9, 15e-9, 6.8e-9, 3.9e-9, 1.8e-9, 1e-9 }, last[] { 22e3, 22e3, 22e3, 3.9e3, 33e3, 3.9e3 };
        for (int k = 0; k < 6; ++k)
        {
            const int a = n.node(); n.source (k, a, 47e3); n.r (a, sum, 15e3); int from = a; const int steps = k == 0 ? 4 : k < 4 ? 3 : 2;
            for (int i = 0; i < steps; ++i) { const int b = n.node(); n.r (from, b, i == 1 ? 15e3 : 33e3); n.c (b, gnd, farads[k]); from = b; } n.r (from, k == 0 ? out10 : k == 1 ? out11 : out12, last[k]);
        }
        n.r (out10, out11, tab (flute8) ? 1.0 : 15e3); n.r (out11, out12, tab (flute4) ? 1.0 : 15e3);
        const int sweet = n.node(), out = n.node(); n.c (out10, sweet, 22e-9); n.c (sweet, gnd, 6.8e-9); n.r (sweet, out, sw (tab (flute4) || tab (flute8) || tab (strings16), 47e3)); n.r (sweet, out, sw (tab (bass16), 22e3)); n.r (out, gnd, 50e3); n.c (out, gnd, 3.9e-9);
        // trumpet, piccolo and the bright half of the strings of 16
        const int p1 = n.node(), p2 = n.node(), white = n.node(), y = n.node(), grey = n.node(); n.c (sum, p1, 10e-9); n.c (p1, p2, 4.7e-9); n.r (p1, p2, 4.7e3); n.l (p2, white, 2.0, 400.0); n.c (white, gnd, 10e-9); n.r (white, y, 22e3);
        const int red = n.node(); n.r (white, red, sw (tab (piccolo4))); n.c (red, y, 2.2e-9); n.r (y, out, sw (tab (trumpet8) || tab (piccolo4), 22e3)); n.r (y, grey, 47e3); n.r (grey, out, sw (tab (strings16)));
        // oboe
        const int violet = n.node(), brown = n.node(), o = n.node(), o2 = n.node(); n.c (sum, violet, 10e-9); n.r (violet, brown, tab (strings8) && tab (strings4) ? 1.0 : 47e3); n.r (grey, brown, sw (tab (strings16), 100e3)); n.l (brown, gnd, 2.0, 400.0); n.c (brown, gnd, 10e-9);
        n.r (brown, o, 22e3); n.c (o, o2, 22e-9); n.r (o2, gnd, 22e3); n.r (o, out, sw (tab (oboe8), 47e3));
        // strings of 8 and 4
        const int t1 = n.node(), t2 = n.node(), orange = n.node(); n.c (sum, t1, 1.8e-9); n.r (t1, gnd, 22e3); n.c (t1, t2, 1.8e-9); n.r (sum, t2, 220e3); n.r (t2, gnd, 100e3); n.c (t2, orange, 4.7e-9); n.r (orange, out, sw (tab (strings8) || tab (strings4)));
        const int b = n.node(); n.c (sum, b, 3.9e-9); n.r (b, out, sw (tab (boost), 22e3)); n.out (out);
    }
};

struct Vox final : Machine
{
    enum { bar16, bar8, bar4, bar2, bar3, sine, reed, percLong, percShort, count };
    const char* id() const override { return "v"; } const char* name() const override { return "V4N4D10"; } int stopCount() const override { return count; }
    const Stop& stop (int i) const override
    {
        static constexpr Stop s[] { { "16", "16'", true, 1, 6 }, { "8", "8'", true, 1, 8 }, { "4", "4'", true, 1, 5 }, { "ii", "II", true, 1, 0 }, { "iii", "III", true, 1, 6 }, { "sine", "SINE", true, 2, 8 }, { "reed", "REED", true, 2, 6 }, { "perclong", "PERC LONG", false, 0, 0 }, { "percshort", "PERC SHORT", false, 0, 0 } };
        return s[i];
    }
    int rankCount() const override { return 9; }
    Rank rank (int i) const override { static constexpr int semis[] { -12, 0, 12, 7, 28, 19, 24, 36, 12 }; Rank r { semis[i], i == 8 ? 1 : 0 }; r.folds = i < 3; r.first = i == 8; return r; }
    // the chain of resistors of the drawbars, from pushed in to all the way out
    static float drawn (float v)
    {
        static constexpr double chain[] { 0, 1.0, 1.33, 2.33, 3.83, 6.03, 9.33, 14.03, 19.63 }; const double at = std::clamp (0.8 * (double) v, 0.0, 8.0); const int i = std::min (7, (int) at); return (float) ((chain[i] + (at - i) * (chain[i + 1] - chain[i])) / 19.63);
    }
    float level (int r, const Stops& s) const override { if (r == 8) return on (s[percLong]) || on (s[percShort]) ? 1.0f : 0.0f; return drawn (s[(size_t) (r < 3 ? r : r < 5 ? bar2 : bar3)]); }
    int buses() const override { return 2; } int inputs() const override { return 3; } void gains (const Stops& s, Gains& g) const override { g[0][0] = drawn (s[sine]); g[1][0] = drawn (s[reed]); g[2][1] = 0.8f; }
    Wave wave (int tone) const override
    {
        static constexpr double nf[3][7] { { 91, 47, 27, 12, 6.8, 3.3, 1.5 }, { 82, 43, 22, 10, 5, 2.2, 1 }, { 68, 33, 15, 6.8, 3.3, 1.5, 0.68 } };      // from 33 Hz up
        const int oct = tone / 12 - 1, group = (tone % 12) / 4; double c = nf[group][std::clamp (oct, 0, 6)]; if (oct < 0) c *= 2.0; if (oct > 6) c *= 0.5; return { false, 0.5, 1.0 / (6.283185307 * 28.5e3 * c * 1e-9) };
    }
    double loud() const override { return 19.0; } double percussion (const Stops& s) const override { return on (s[percLong]) ? 270e3 * 0.487e-6 : 270e3 * 0.267e-6; }
    void build (LinearNet& n, const Stops&) const override
    {
        constexpr int gnd = LinearNet::gnd; const int out = n.node(), s0 = n.node(), s1 = n.node(), s2 = n.node(), r0 = n.node(), r1 = n.node(), r2 = n.node(), p = n.node();
        n.source (0, s0, 2.2e3); n.r (s0, s1, 10e3); n.c (s1, gnd, 0.05e-6); n.r (s1, s2, 10e3); n.c (s2, gnd, 0.05e-6); n.r (s2, out, 10e3);
        n.source (1, r0, 2.2e3); n.r (r0, r1, 10e3); n.r (r1, gnd, 47e3); n.r (r1, r2, 10e3); n.r (r2, gnd, 47e3); n.r (r2, out, 10e3);
        n.source (2, p, 8.2e3); n.r (p, out, 15e3); n.c (p, out, 1e-9); n.r (out, gnd, 100.0); n.out (out);      // 100 ohms: where the feedback of the amplifier holds the sum still
    }
};

struct Solina final : Machine
{
    enum { contra, cello, viola, violin, trumpet, horn, crescendo, sustain, count };
    const char* id() const override { return "se"; } const char* name() const override { return "S3L3N10"; } int stopCount() const override { return count; }
    const Stop& stop (int i) const override
    {
        static constexpr Stop s[] { { "contra", "CONTRA BASS", false, 0, 0 }, { "cello", "CELLO", false, 0, 0 }, { "viola", "VIOLA", false, 1, 1 }, { "violin", "VIOLIN", false, 1, 1 }, { "trumpet", "TRUMPET", false, 2, 0 }, { "horn", "HORN", false, 2, 0 }, { "cres", "CRES", true, 1, 3 }, { "sus", "SUS", true, 1, 4 } };
        return s[i];
    }
    int rankCount() const override { return 5; }
    Rank rank (int i) const override { static constexpr int semis[] { 0, 12, 0, -12, 0 }; Rank r { semis[i], i }; r.bass = i > 2; return r; }      // viola, violin, the brass of both tabs, contrabass, cello
    float level (int r, const Stops& s) const override { return on (s[(size_t) (r == 0 ? viola : r == 1 ? violin : r == 3 ? contra : r == 4 ? cello : on (s[trumpet]) ? trumpet : horn)]) ? 1.0f : 0.0f; }
    int buses() const override { return 5; } int inputs() const override { return 6; }
    void gains (const Stops& s, Gains& g) const override { g[0][0] = 0.8f; g[1][1] = 0.9f; g[2][2] = on (s[trumpet]) ? 0.8f : 0.0f; g[3][2] = on (s[horn]) ? 1.4f : 0.0f; g[4][3] = 2.6f; g[5][4] = 1.6f; }
    Wave wave (int) const override { return { true, 0.5, 15000.0 }; } double spread() const override { return 0.0; } double loud() const override { return 4.2; } bool strings() const override { return true; }
    void build (LinearNet& n, const Stops&) const override
    {
        constexpr int gnd = LinearNet::gnd; const int out = n.node(); n.r (out, gnd, 1e3); n.out (out);
        { const int a = n.node(), b = n.node(), c = n.node(); n.source (0, a, 10e3); n.c (a, b, 22e-9); n.r (b, gnd, 33e3); n.r (b, c, 10e3); n.c (c, gnd, 4.7e-9); n.r (c, out, 47e3); }                                    // viola
        { const int a = n.node(), b = n.node(), c = n.node(); n.source (1, a, 10e3); n.c (a, b, 6.8e-9); n.r (b, gnd, 22e3); n.r (b, c, 10e3); n.c (c, gnd, 2.2e-9); n.r (c, out, 47e3); }                                   // violin
        { const int a = n.node(), b = n.node(); n.source (2, a, 10e3); n.c (a, gnd, 1e-9); n.l (a, b, 1.6, 500.0); n.c (b, gnd, 10e-9); n.r (b, gnd, 47e3); n.r (b, out, 47e3); }                                             // trumpet: a bump near 1.2 kHz
        { const int a = n.node(), b = n.node(); n.source (3, a, 4.7e3); n.l (a, b, 1.6, 500.0); n.c (b, gnd, 47e-9); n.r (b, gnd, 22e3); n.r (b, out, 68e3); }                                                                 // horn: near 600 Hz
        { const int a = n.node(), b = n.node(); n.source (4, a, 22e3); n.c (a, gnd, 33e-9); n.r (a, b, 22e3); n.c (b, gnd, 22e-9); n.r (b, out, 47e3); }                                                                       // contrabass
        { const int a = n.node(), b = n.node(); n.source (5, a, 22e3); n.c (a, gnd, 10e-9); n.r (a, b, 22e3); n.c (b, gnd, 4.7e-9); n.r (b, out, 47e3); }                                                                      // cello
    }
};

inline const Machine& machine (int i) { static const Compact c; static const Vox v; static const Solina s; static const Machine* const all[kMachines] { &c, &v, &s }; return *all[std::clamp (i, 0, kMachines - 1)]; }
}
}
