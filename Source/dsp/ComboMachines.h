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
// F3RM10, Farfisa VIP 600 (1974), its upper manual, from drawings 5 to 13 of its service manual:
//   square waves, 68k at each contact and three buses for each length (the keys up to F#, up to C, the rest), each with a filter of its own before its drawbar
//   flutes 16' 8' 5 1/3' 4' 2 2/3' 2' into a common network; sharps 4' 2 2/3' 2' straight from the buses into a coil (its value is not written: 2 H, as in the Compact)
// G4L10, Gibson G-101 (Lowrey, 1966), from its drawings 1 to 5:
//   square waves by diodes, six groups of keys for each length; each flute sends each group to one of eight filters with a transistor (150 to 1700 Hz) or two double coils (2400, 3400)
//   the reeds are all the groups together: trombone, clarinet and trumpet by those same filters, string, kinura and mixture past them. The resistor that the factory
//   chose for each filter is the one that puts it on its note. Its 150 Hz network reads .022 / .047, which would be 27 Hz: taken as .0047 / .01
//   The reeds are evened against the flutes by ear: with the drawing alone the clarinet is 16 dB over them
//   Its two coils are "doublers", an octave over their notes, which a square does not have: here the last groups of 4' and 2 2/3' go also to the filters of 1200 and 1700
//   Which tabs leave the 4' in the reeds is a reading of its contacts: here STRING and KINURA
// 4CT1N10, Ace Tone TOP-7 (1968), from figures 1, 4 and 6 of its service manual:
//   square waves, a bus for each octave from F to E; ladders of 10k for the flutes, half a ladder for the clarinet; 16', 8' and 4' bleed into each other for bass, sax, trumpet and strings
// W0LFR4M10, Whitehall Grand Prix (CRB 5001, Ancona, 1967), from its one sheet:
//   10k and a capacitor for each note, 100k at each contact; seven voices on two rails, coils of 4 H and 0.25 H; the DIFFERENTIAL tabs are the plain lengths, by an amplifier of their own
// 4L34C10N: ten registers taken out of the seven, each with its own wave and its own filters.
#pragma once
#include "LinearNet.h"
#include <cstdint>

namespace decade
{
namespace combo
{
constexpr int kStops = 12, kRanks = 12, kBuses = 24, kIns = 44, kStages = 10, kKinds = 5, kLowest = 12, kTones = 97, kVoices = kKinds * kTones, kBassTop = 56;      // tones from C0 to C8
enum Id { compact, vip, vox, gibson, ace, whitehall, solina, mix, kMachines };      // this order is kept in the songs: new ones, at the end

struct Stop { const char* id; const char* name; bool bar; int colour; float start; };      // bar: a drawbar, 0..10, else a tab. Colour: 0 dark, 1 ivory, 2 grey
struct Rank { int semis = 0, bus = 0; bool byOctave = false, folds = true, bass = false, first = false; int kind = 0; };      // byOctave: a bus for each octave. bass: the lowest key only. first: the percussion of the first key
struct Stage { int first, inputs, to; float gain; };      // a network: its inputs, a run of the common list, and where its output goes: another place of that list, or -1, out
struct Wave { bool saw = false; double duty = 0.5, corner = 20000.0; };
using Stops = std::array<float, kStops>; using Gains = std::array<std::array<float, kBuses>, kIns>;

struct Machine
{
    virtual ~Machine() = default;
    virtual const char* id() const = 0; virtual const char* name() const = 0; virtual int stopCount() const = 0; virtual const Stop& stop (int) const = 0;
    virtual int rankCount() const = 0; virtual Rank rank (int) const = 0; virtual float level (int rank, const Stops&) const = 0;
    virtual int buses() const = 0; virtual int inputs() const = 0; virtual void gains (const Stops&, Gains&) const = 0;      // what of each bus goes into each input of the filters
    virtual int stages() const { return 1; } virtual Stage stage (int) const { return { 0, inputs(), -1, 1.0f }; }
    virtual unsigned wiring (const Stops&, int) const { return 0; } virtual void build (LinearNet&, const Stops&, int stage) const = 0;       // drawn again when its wiring changes
    virtual int kinds() const { return 1; } virtual Wave wave (int kind, int tone) const = 0; virtual int busOf (int r, int note, int tone) const { const auto k = rank (r); (void) note; return k.byOctave ? std::clamp (tone / 12 - 2, 0, 5) : k.bus; }
    virtual double loading (int) const { return 0.0; }                                                                         // how much the keys of a bus rob each other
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
    Wave wave (int, int tone) const override { const double f = toneHz (tone); return tone >= 84 ? Wave { false, 0.46, 4.0 * f } : Wave { false, 0.71, 11.0 * f }; }
    double loading (int) const override { return 1.9; } double loud() const override { return 3.4; } double lowCut() const override { return 72.0; }      // 22n into the 100k of its first valve
    unsigned wiring (const Stops& s, int) const override { unsigned w = 0; for (int i = 0; i < count; ++i) w |= on (s[(size_t) i]) ? 1u << i : 0u; return w; }
    void build (LinearNet& n, const Stops& s, int) const override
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
    Wave wave (int, int tone) const override
    {
        static constexpr double nf[3][7] { { 91, 47, 27, 12, 6.8, 3.3, 1.5 }, { 82, 43, 22, 10, 5, 2.2, 1 }, { 68, 33, 15, 6.8, 3.3, 1.5, 0.68 } };      // from 33 Hz up
        const int oct = tone / 12 - 1, group = (tone % 12) / 4; double c = nf[group][std::clamp (oct, 0, 6)]; if (oct < 0) c *= 2.0; if (oct > 6) c *= 0.5; return { false, 0.5, 1.0 / (6.283185307 * 28.5e3 * c * 1e-9) };
    }
    double loud() const override { return 19.0; } double percussion (const Stops& s) const override { return on (s[percLong]) ? 270e3 * 0.487e-6 : 270e3 * 0.267e-6; }
    void build (LinearNet& n, const Stops&, int) const override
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
    Wave wave (int, int) const override { return { true, 0.5, 15000.0 }; } double spread() const override { return 0.0; } double loud() const override { return 4.2; } bool strings() const override { return true; }
    void build (LinearNet& n, const Stops&, int) const override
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

struct Vip final : Machine
{
    enum { flute16, flute8, flute5, flute4, flute3, flute2, sharp4, sharp3, sharp2, count };
    const char* id() const override { return "fm"; } const char* name() const override { return "F3RM10"; } int stopCount() const override { return count; }
    const Stop& stop (int i) const override
    {
        static constexpr Stop s[] { { "f16", "FLUTE 16'", true, 0, 5 }, { "f8", "FLUTE 8'", true, 1, 10 }, { "f5", "FLUTE 5 1/3'", true, 2, 0 }, { "f4", "FLUTE 4'", true, 1, 7.5f }, { "f3", "FLUTE 2 2/3'", true, 2, 0 }, { "f2", "FLUTE 2'", true, 1, 5 }, { "s4", "SHARP 4'", true, 1, 0 }, { "s3", "SHARP 2 2/3'", true, 2, 0 }, { "s2", "SHARP 2'", true, 1, 0 } };
        return s[i];
    }
    int rankCount() const override { return 6; } Rank rank (int i) const override { static constexpr int semis[] { -12, 0, 7, 12, 19, 24 }; return { semis[i], 3 * i }; }
    static int third (int note) { return note < 55 ? 0 : note < 73 ? 1 : 2; } int busOf (int r, int note, int) const override { return 3 * r + third (note); }
    static float drawn (float v) { static constexpr double chain[] { 0, 2.2, 6.9, 13.7, 23.7 }; const double at = std::clamp (0.4 * (double) v, 0.0, 4.0); const int i = std::min (3, (int) at); return (float) ((chain[i] + (at - i) * (chain[i + 1] - chain[i])) / 23.7); }      // five places, and here all between them
    static float fluted (float v) { const float r = 23.7f * drawn (v); return 2.983f * r / (47.0f + r); }                       // the flutes come into the chain by the slider, and leave it by its end
    float level (int r, const Stops& s) const override { return s[(size_t) r] > 0.0f || (r > 2 && s[(size_t) (r + 3)] > 0.0f) ? 1.0f : 0.0f; }
    // 0..17 the buses into the filter of their length, 18 the sharps, 19..24 the flutes into the common network
    int buses() const override { return 18; } int inputs() const override { return 19; } int stages() const override { return 8; }
    void gains (const Stops& s, Gains& g) const override { for (size_t b = 0; b < 18; ++b) g[b][b] = fluted (s[b / 3]); for (size_t b = 9; b < 18; ++b) g[18][b] = drawn (s[b / 3 + 3]); }
    Stage stage (int k) const override { static constexpr float gain[] { 4.7f, 4.7f, 62.0f, 62.0f, 26.0f, 26.0f }; return k < 6 ? Stage { 3 * k, 3, 19 + k, 0.335f * gain[k] } : k == 6 ? Stage { 19, 6, -1, 65.0f } : Stage { 18, 1, -1, 60.0f }; }
    Wave wave (int, int) const override { return { false, 0.5, 16000.0 }; } double loading (int) const override { return 4.5; } double loud() const override { return 0.18; }
    void build (LinearNet& n, const Stops&, int stage) const override
    {
        constexpr int gnd = LinearNet::gnd; constexpr double bus = 12.3e3, base = 89e3;
        if (stage < 6)
        {
            const int join = n.node(), b = n.node(); n.c (join, b, 22e-9); n.r (b, gnd, base); n.out (b);
            if (stage < 2)
            {
                static constexpr double c[2][3] { { 33e-9, 15e-9, 1e-9 }, { 12e-9, 2.2e-9, 1e-9 } }, r[2][3] { { 470e3, 220e3, 180e3 }, { 680e3, 220e3, 56e3 } };
                for (int k = 0; k < 3; ++k) { const int a = n.node(), d = n.node(); n.source (k, a, bus); n.c (a, d, c[stage][k]); n.r (d, join, r[stage][k]); if (stage == 1 && k == 1) n.c (d, gnd, 2.2e-9); } n.c (join, gnd, stage == 1 ? 5.6e-9 : 100e-12); return;
            }
            struct Branch { double c1, r1, r2, c2, r3; };
            static constexpr Branch all[4][3] { { { 12e-9, 10e3, 100e3, 39e-9, 100e3 }, { 2.2e-9, 10e3, 100e3, 6.8e-9, 100e3 }, { 1e-9, 12e3, 100e3, 2.2e-9, 82e3 } }, { { 10e-9, 10e3, 150e3, 15e-9, 150e3 }, { 2.7e-9, 10e3, 39e3, 39e-9, 39e3 }, { 1e-9, 10e3, 39e3, 5.6e-9, 47e3 } },
                { { 6.8e-9, 10e3, 120e3, 10e-9, 100e3 }, { 3.3e-9, 10e3, 100e3, 10e-9, 39e3 }, { 1e-9, 6.8e3, 100e3, 1.8e-9, 39e3 } }, { { 4.7e-9, 10e3, 220e3, 10e-9, 100e3 }, { 1e-9, 10e3, 56e3, 6.8e-9, 100e3 }, { 560e-12, 4.7e3, 39e3, 1e-9, 100e3 } } }; static constexpr double last[] { 10e-9, 4.7e-9, 2.2e-9, 1e-9 };
            for (int k = 0; k < 3; ++k) { const auto& q = all[stage - 2][k]; const int a = n.node(), d = n.node(), e = n.node(); n.source (k, a, bus); n.c (a, d, q.c1); n.r (d, gnd, q.r1); n.r (d, e, q.r2); n.c (e, gnd, q.c2); n.r (e, join, q.r3); } n.c (join, gnd, last[stage - 2]);
        }
        else if (stage == 6)
        {
            const int out = n.node(), x = n.node(), y = n.node(); n.c (out, gnd, 22e-9); n.r (out, gnd, 30e3); n.c (x, gnd, 56e-9); n.r (x, out, 3.3e3); n.r (x, y, 1.5e3); n.c (y, gnd, 0.12e-6); n.out (out); auto wiper = [&n] (int k) { const int a = n.node(); n.source (k, a, 5e3); return a; };
            { const int a = wiper (0), b = n.node(), c = n.node(), d = n.node(); n.c (a, b, 12e-9); n.c (b, gnd, 56e-9); n.r (b, c, 3.3e3); n.c (c, gnd, 0.12e-6); n.r (c, d, 3.3e3); n.c (d, gnd, 0.27e-6); n.r (d, x, 3.3e3); }
            struct Branch { double c1, c2, r; int to; }; const Branch all[] { { 12e-9, 0.12e-6, 2.7e3, y }, { 18e-9, 22e-9, 3.3e3, y }, { 18e-9, 39e-9, 1.8e3, y }, { 10e-9, 10e-9, 100e3, out }, { 4.7e-9, 4.7e-9, 100e3, out } };
            for (int k = 0; k < 5; ++k) { const auto& q = all[k]; const int a = wiper (k + 1), b = n.node(); n.c (a, b, q.c1); n.c (b, gnd, q.c2); n.r (b, q.to, q.r); }
        }
        else
        {
            const int a = n.node(), b = n.node(), c = n.node(), d = n.node(), e = n.node(), f = n.node(), h = n.node(); n.source (0, a, 33e3); n.c (a, b, 22e-9); n.r (b, gnd, 23.7e3); n.r (b, c, 6.7e3); n.r (c, gnd, 3.3e3); n.c (c, d, 0.1e-6); n.r (d, gnd, 470.0);
            n.c (d, e, 1.5e-9); n.l (e, gnd, 2.0, 400.0); n.r (e, f, 27e3); n.c (f, gnd, 1e-9); n.c (f, h, 82e-9); n.r (h, gnd, 60e3); n.c (h, gnd, 1.2e-9); n.out (h);
        }
    }
};

struct Gibson final : Machine
{
    enum { flute16, flute8, piccolo4, nazard, trombone, clarinet, string, trumpet, kinura, mixture, brilliance, count };
    const char* id() const override { return "ga"; } const char* name() const override { return "G4L10"; } int stopCount() const override { return count; }
    const Stop& stop (int i) const override
    {
        static constexpr Stop s[] { { "flute16", "FLUTE 16'", false, 0, 0 }, { "flute8", "FLUTE 8'", false, 1, 1 }, { "piccolo4", "PICCOLO 4'", false, 1, 0 }, { "nazard", "NAZARD", false, 1, 0 }, { "trombone", "TROMBONE", false, 2, 0 }, { "clarinet", "CLARINET", false, 2, 0 },
            { "string", "STRING 8'", false, 2, 1 }, { "trumpet", "TRUMPET 8'", false, 2, 0 }, { "kinura", "KINURA 8'", false, 2, 0 }, { "mixture", "MIXTURE", false, 2, 0 }, { "brilliance", "BRILLIANCE", false, 0, 0 } };
        return s[i];
    }
    int rankCount() const override { return 4; } Rank rank (int i) const override { static constexpr int semis[] { -12, 0, 12, 19 }; return { semis[i], 6 * i }; }
    int busOf (int r, int note, int) const override { return 6 * r + (r == 3 ? std::clamp ((note - 48) / 6, 0, 5) : std::clamp ((note - 49) / 6, 0, 5)); }      // C to F#, G to C ... and C to F, F# to B for the 2 2/3
    float level (int r, const Stops& s) const override
    {
        auto t = [&s] (int i) { return on (s[(size_t) i]); }; const bool any = r == 0 ? t (flute16) || t (trombone) || t (clarinet) : r == 1 ? t (flute8) || t (trombone) || t (string) || t (trumpet) || t (kinura) : r == 2 ? t (piccolo4) || t (string) || t (kinura) || t (mixture) : t (nazard) || t (mixture); return any ? 1.0f : 0.0f;
    }
    // 0..15 the eight filters, each by its flutes and by its reeds; 16, 17 the double coils, 18 the string; 19 mixture, 20 kinura, 21 the filter of 150, 22 the others, 23 coils and string
    int buses() const override { return 24; } int inputs() const override { return 21; } int stages() const override { return 10; } Stage stage (int k) const override { return k < 8 ? Stage { 2 * k, 2, k == 0 ? 21 : 22, 1.0f } : k == 8 ? Stage { 16, 3, 23, 1.0f } : Stage { 19, 5, -1, 1.0f }; }
    void gains (const Stops& s, Gains& g) const override
    {
        auto t = [&s] (int i) { return on (s[(size_t) i]) ? 1.0f : 0.0f; }; static constexpr int fourth[] { 6, 8, 10, 12, 16, 17 }, third[] { 8, 10, 12, 16, 17, 16 }, own4[] { 12, 14 }, own3[] { 14, 14, 14 };
        for (size_t k = 0; k < 6; ++k)
        {
            g[2 * k][k] += t (flute16); g[2 * k + 2][6 + k] += t (flute8); g[(size_t) fourth[k]][12 + k] += t (piccolo4); g[(size_t) third[k]][18 + k] += t (nazard); if (k > 3) g[(size_t) own4[k - 4]][12 + k] += t (piccolo4); if (k > 2) g[(size_t) own3[k - 3]][18 + k] += t (nazard); const float four = 0.51f * std::max (t (string), t (kinura));
            g[6][k] += 0.75f * t (trombone); g[8][k] += 0.75f * t (trombone); g[8][6 + k] += 0.65f * t (trombone); g[8][12 + k] += 0.6f * four * t (trombone);
            g[15][k] += 1.6f * t (clarinet); g[11][k] += 0.7f * t (clarinet); g[15][6 + k] += 0.6f * t (trumpet); g[13][6 + k] += 0.85f * t (trumpet); g[15][12 + k] += 0.6f * four * t (trumpet); g[13][12 + k] += 0.85f * four * t (trumpet);
            g[18][6 + k] += 1.6f * t (string); g[18][12 + k] += 1.6f * four * t (string); g[20][6 + k] += 1.8f * t (kinura); g[20][12 + k] += 1.8f * four * t (kinura); g[19][12 + k] += 1.9f * t (mixture); g[19][18 + k] += 1.9f * t (mixture);
        }
    }
    Wave wave (int, int) const override { return { false, 0.5, 18000.0 }; } double loud() const override { return 0.018; }
    unsigned wiring (const Stops& s, int k) const override { return k == 9 && on (s[brilliance]) ? 1u : 0u; }
    void build (LinearNet& n, const Stops& s, int stage) const override
    {
        constexpr int gnd = LinearNet::gnd;
        if (stage < 8)
        {
            struct Values { double c1, c3, in, r, base, tuned; };      // tuned: what puts it on its note, with the rest as drawn
            static constexpr Values all[] { { 4.7e-9, 10e-9, 30e-9, 56e3, 0.1e-6, 125e3 }, { 3.3e-9, 6.8e-9, 56e-9, 33e3, 0.1e-6, 105e3 }, { 2.2e-9, 4.7e-9, 39e-9, 33e3, 0.05e-6, 115e3 }, { 1.8e-9, 3.3e-9, 33e-9, 33e3, 0.05e-6, 78e3 }, { 1.5e-9, 2.2e-9, 22e-9, 33e3, 0.02e-6, 57e3 }, { 1e-9, 1.5e-9, 15e-9, 33e3, 0.02e-6, 61e3 }, { 750e-12, 1e-9, 10e-9, 33e3, 0.01e-6, 57e3 }, { 500e-12, 750e-12, 10e-9, 33e3, 0.01e-6, 59e3 } };
            const auto& v = all[stage]; const int in = n.node(), nine = n.node(), base = n.node(), coll = n.node(), top = n.node(), mid = n.node(), back = n.node(), foot = n.node(), out = n.node();
            n.source (0, in, 50e3); n.r (in, gnd, v.r); n.c (in, gnd, v.in); n.r (in, nine, 81.8e3); n.source (1, nine, 270e3); n.r (nine, back, 150e3); n.c (nine, base, v.base); n.r (base, gnd, 60e3); n.r (base, coll, 3.3e6); n.r (coll, gnd, 100e3); n.pull (coll, base, gnd, 1.0 / 530.0);
            n.c (coll, top, 0.02e-6); n.r (top, mid, 270e3); n.r (mid, back, 270e3); n.c (mid, gnd, v.c3); n.c (top, foot, v.c1); n.c (foot, back, v.c1); n.r (foot, gnd, v.tuned); n.r (top, out, 100e3); n.r (out, gnd, 100e3); n.c (out, gnd, v.c3); n.out (out);
        }
        else if (stage == 8)
        {
            const int base = n.node(), coll = n.node(); n.r (base, coll, 1e6); n.r (coll, gnd, 10e3); n.pull (coll, base, gnd, 1.0 / 4800.0); n.r (base, gnd, 700e3); n.out (coll);
            for (int k = 0; k < 2; ++k) { const double c = k == 0 ? 8.2e-9 : 3.9e-9, h = k == 0 ? 0.536 : 0.562; const int a = n.node(), b = n.node(), d = n.node(); n.source (k, a, 1e3); n.c (a, b, k == 0 ? 800e-12 : 500e-12); n.c (b, gnd, c); n.l (b, gnd, h, 200.0); n.r (b, gnd, 220e3); n.c (b, d, 0.06 * c); n.c (d, gnd, c); n.l (d, gnd, h, 200.0); n.r (d, gnd, 220e3); n.r (d, base, k == 0 ? 820e3 : 1.2e6); }
            const int a = n.node(), b = n.node(); n.source (2, a, 21e3); n.c (a, gnd, 1.5e-9); n.r (a, b, 1.5e6); n.r (b, gnd, 5.6e6); n.c (b, base, 1.5e-9);
        }
        else
        {
            const int sum = n.node(); n.r (sum, gnd, 100e3);
            { const int a = n.node(), b = n.node(); n.source (0, a, 21e3); n.c (a, gnd, 4.8e-9); n.r (a, b, 39e3); n.c (b, sum, 2.2e-9); } { const int a = n.node(); n.source (1, a, 13.5e3); n.c (a, gnd, 1.5e-9); n.c (a, sum, 1.5e-9); }
            { const int a = n.node(), b = n.node(); n.source (2, a, 100e3); n.r (a, gnd, 22e3); n.r (a, b, 15e3); n.c (b, sum, 0.2e-6); } { const int a = n.node(), b = n.node(); n.source (3, a, 100e3); n.r (a, gnd, 9.5e3); n.r (a, b, 4.7e3); n.c (b, sum, 0.2e-6); } { const int a = n.node(); n.source (4, a, 5e3); n.c (a, sum, 0.01e-6); }
            // both transistors, with what comes back to the emitter of the first: BRILLIANCE lets the highs go to ground there instead of coming back
            const bool full = on (s[brilliance]); const int e = n.node(), f = n.node(), out = n.node(); n.r (e, gnd, 2.2e3); n.r (e, f, LinearNet::sw (full, 560.0)); n.c (f, gnd, 47e-9); n.r (f, gnd, 1e6); n.r (out, e, 39e3); const int m = n.node(); n.r (out, m, LinearNet::sw (! full, 1.0)); n.c (m, e, 4.7e-9);
            n.r (out, gnd, 1e3); n.pull (out, sum, e, -1.0); n.out (out);
        }
    }
};

struct Ace final : Machine
{
    enum { bass16, flute16, flute8, clarinet8, sax8, trumpet8, string8, flute4, string4, count };
    const char* id() const override { return "ac"; } const char* name() const override { return "4CT1N10"; } int stopCount() const override { return count; }
    const Stop& stop (int i) const override
    {
        static constexpr Stop s[] { { "bass16", "BASS 16'", false, 0, 0 }, { "flute16", "FLUTE 16'", false, 0, 0 }, { "flute8", "FLUTE 8'", false, 1, 1 }, { "clarinet8", "CLARINET 8'", false, 1, 0 }, { "sax8", "SAX 8'", false, 1, 1 }, { "trumpet8", "TRUMPET 8'", false, 1, 0 }, { "string8", "STRING 8'", false, 1, 0 }, { "flute4", "FLUTE 4'", false, 2, 0 }, { "string4", "STRING 4'", false, 2, 0 } };
        return s[i];
    }
    int rankCount() const override { return 3; } Rank rank (int i) const override { static constexpr int semis[] { 12, 0, -12 }, bus[] { 0, 4, 8 }; return { semis[i], bus[i] }; }      // 4, 8, 16
    int busOf (int r, int note, int) const override { const int k = note < 53 ? 3 : note < 65 ? 2 : note < 77 ? 1 : 0; return 4 * r + (r == 2 ? std::min (k, 2) : k); }
    float level (int r, const Stops& s) const override
    {
        auto t = [&s] (int i) { return on (s[(size_t) i]); }; const bool eight = t (sax8) || t (trumpet8) || t (string8); return (r == 0 ? t (flute4) || t (string4) || eight : r == 1 ? t (flute8) || t (clarinet8) || t (string4) || t (bass16) || eight : t (flute16) || t (bass16) || eight) ? 1.0f : 0.0f;
    }
    // 0..3 the flute of 4, 4..7 flute and clarinet of 8, 8..10 the flute of 16; 11..13 the three lengths into the strings, 14 all the flutes
    int buses() const override { return 11; } int inputs() const override { return 14; } int stages() const override { return 4; }
    Stage stage (int k) const override { return k == 0 ? Stage { 0, 4, 14, 0.116f } : k == 1 ? Stage { 4, 4, 14, 1.0f } : k == 2 ? Stage { 8, 3, 14, 0.081f } : Stage { 11, 4, -1, 1.0f }; }
    void gains (const Stops& s, Gains& g) const override
    {
        auto t = [&s] (int i) { return on (s[(size_t) i]); }; const bool strings = t (bass16) || t (sax8) || t (trumpet8) || t (string8) || t (string4);
        for (size_t b = 0; b < 11; ++b) { g[b][b] = t (b < 4 ? flute4 : b < 8 ? (t (flute8) ? flute8 : clarinet8) : flute16) ? 1.0f : 0.0f; if (strings) g[11 + b / 4][b] = b == 0 ? 0.67f : 1.0f; }
    }
    Wave wave (int, int) const override { return { false, 0.5, 14000.0 }; } double loading (int) const override { return 2.0; } double loud() const override { return 7.0; }
    unsigned wiring (const Stops& s, int k) const override { auto t = [&s] (int i) { return on (s[(size_t) i]) ? 1u : 0u; }; return k == 1 ? t (flute8) | 2u * t (clarinet8) : k == 3 ? t (string4) | 2u * t (sax8) | 4u * t (trumpet8) | 8u * t (string8) | 16u * t (bass16) : 0u; }
    void build (LinearNet& n, const Stops& s, int stage) const override
    {
        constexpr int gnd = LinearNet::gnd; auto tab = [&s] (int i) { return on (s[(size_t) i]); }; constexpr double gen = 4.7e3;
        if (stage < 3)
        {
            static constexpr double c[3][4] { { 15e-9, 22e-9, 33e-9, 56e-9 }, { 22e-9, 33e-9, 56e-9, 100e-9 }, { 33e-9, 56e-9, 100e-9, 0 } }, end[] { 22e-9, 33e-9, 47e-9 }; const int sum = n.node(), reed = n.node();
            for (int k = 0; k < (stage == 2 ? 3 : 4); ++k) { const int a = n.node(), b = n.node(), d = n.node(); n.source (k, a, gen); n.r (a, b, 10e3); n.c (b, gnd, c[stage][k]); n.r (b, d, 10e3); n.c (d, gnd, c[stage][k]); n.r (d, sum, stage == 0 && k == 0 ? 22e3 : 10e3); if (stage == 1) n.r (b, reed, 22e3); }
            n.c (sum, gnd, end[stage]); n.r (sum, gnd, stage == 2 ? 10.5e3 : 6.7e3); n.r (reed, gnd, 6.7e3); if (stage != 1) { n.out (sum); return; }
            const int out = n.node(); n.r (out, gnd, 1.0); if (tab (flute8)) n.pull (out, sum, gnd, -0.116); if (tab (clarinet8)) n.pull (out, reed, gnd, -0.141); n.out (out); return;
        }
        // the three lengths, bleeding into each other
        int from[3], to[3], strong[3]; static constexpr double c1[] { 10e-9, 22e-9, 33e-9 }, c2[] { 47e-9, 0.1e-6, 0.2e-6 };
        for (int k = 0; k < 3; ++k) { from[k] = n.node(); to[k] = n.node(); n.source (k, from[k], 6.2e3); n.r (from[k], gnd, 10e3); n.r (from[k], to[k], 10e3); n.r (to[k], gnd, 10e3); n.c (to[k], gnd, c1[k]); }
        n.r (from[0], to[1], 33e3); n.r (from[1], to[2], 33e3); n.r (from[1], to[0], 100e3); n.r (from[2], to[1], 100e3); for (int k = 0; k < 3; ++k) { const int b = n.node(); n.c (to[k], b, c2[k]); n.r (b, gnd, 20e3); strong[k] = n.follow (b); }
        const int sum = n.node(); n.r (sum, gnd, 8e3); n.r (sum, gnd, 56e3); auto notch = [&n] (int a, int b, double ohms) { const int m = n.node(); n.c (a, b, 2.2e-9); n.r (a, m, ohms); n.r (m, b, ohms); n.c (m, gnd, 33e-9); };
        { const int a = n.node(), b = n.node(); n.r (strong[0], a, LinearNet::sw (tab (string4), 100.0)); n.r (a, gnd, LinearNet::sw (! tab (string4))); notch (a, b, 33e3); n.r (b, sum, 22e3); }
        { const int a = n.node(), b = n.node(); n.r (strong[1], a, 4.7e3); n.r (a, gnd, LinearNet::sw (! tab (string8))); notch (a, b, 27e3); n.r (b, sum, 4.7e3); }
        { const int a = n.node(), mid = n.node(), q = n.node(); n.r (strong[1], a, 4.7e3); n.r (a, mid, LinearNet::sw (! tab (sax8))); n.c (a, mid, 22e-9); n.r (a, q, 10e3); n.r (q, mid, 4.7e3); n.r (q, sum, 10e3); n.r (mid, gnd, LinearNet::sw (! tab (trumpet8))); n.c (mid, gnd, 33e-9); n.r (mid, gnd, 10e3); n.l (mid, gnd, 0.7, 150.0); }
        { const int a = n.node(), b = n.node(), d = n.node(); n.r (strong[2], a, LinearNet::sw (tab (bass16), 100.0)); n.r (a, gnd, LinearNet::sw (! tab (bass16))); n.r (a, b, 10e3); n.c (b, gnd, 56e-9); n.r (b, d, 10e3); n.c (d, gnd, 56e-9); n.r (d, sum, 22e3); }
        const int bright = n.follow (sum), a = n.node(), out = n.node(); n.r (bright, a, 22e3); n.c (bright, a, 0.01e-6); n.r (a, out, 5e3); n.source (3, out, 22e3); n.r (out, gnd, 36e3); n.out (out);
    }
};

struct Whitehall final : Machine
{
    enum { trumpet16, diapason16, clarinet16, flute8, oboe8, violin8, horn8, diff16, diff8, diff4, diff3, diff2, count };
    const char* id() const override { return "w"; } const char* name() const override { return "W0LFR4M10"; } int stopCount() const override { return count; }
    const Stop& stop (int i) const override
    {
        static constexpr Stop s[] { { "trumpet16", "TRUMPET 16'", false, 0, 0 }, { "diapason16", "DIAPASON 16'", false, 0, 0 }, { "clarinet16", "BASS CLARINET 16'", false, 0, 0 }, { "flute8", "FLUTE 8'", false, 1, 1 }, { "oboe8", "OBOE 8'", false, 1, 0 }, { "violin8", "VIOLIN 8'", false, 1, 0 }, { "horn8", "ENGLISH HORN 8'", false, 1, 1 },
            { "diff16", "DIFFERENTIAL 16'", false, 2, 0 }, { "diff8", "DIFFERENTIAL 8'", false, 2, 0 }, { "diff4", "DIFFERENTIAL 4'", false, 2, 0 }, { "diff3", "DIFFERENTIAL 2 2/3'", false, 2, 0 }, { "diff2", "DIFFERENTIAL 2'", false, 2, 0 } };
        return s[i];
    }
    int rankCount() const override { return 5; } Rank rank (int i) const override { static constexpr int semis[] { -12, 0, 12, 19, 24 }; return { semis[i], i }; } int buses() const override { return 5; } int inputs() const override { return 5; } void gains (const Stops&, Gains& g) const override { for (size_t i = 0; i < 5; ++i) g[i][i] = 1.0f; }
    float level (int r, const Stops& s) const override
    {
        auto t = [&s] (int i) { return on (s[(size_t) i]); }; return (r == 0 ? t (trumpet16) || t (diapason16) || t (clarinet16) || t (diff16) : r == 2 ? t (diff4) || t (oboe8) : r == 1 ? t (trumpet16) || t (diapason16) || t (flute8) || t (oboe8) || t (violin8) || t (horn8) || t (diff8) : t (r == 3 ? diff3 : diff2)) ? 1.0f : 0.0f;
    }
    Wave wave (int, int tone) const override
    {
        static constexpr double nf[3][7] { { 100, 68, 33, 15, 6.8, 3.3, 1.5 }, { 82, 47, 22, 10, 4.7, 2.2, 1.5 }, { 68, 33, 15, 6.8, 3.3, 1.5, 1.5 } }; const int oct = tone / 12 - 2; double c = nf[(tone % 12) / 4][std::clamp (oct, 0, 6)]; if (oct < 0) c *= 2.0; const double r = oct >= 6 ? 33e3 : 10e3; return { false, 0.5, 1.0 / (6.283185307 * (r * 100e3 / (r + 100e3)) * c * 1e-9) };      // from C2 up
    }
    double loading (int) const override { return 1.45; } double loud() const override { return 7.0; } unsigned wiring (const Stops& s, int) const override { unsigned w = 0; for (int i = 0; i < count; ++i) w |= on (s[(size_t) i]) ? 1u << i : 0u; return w; }
    void build (LinearNet& n, const Stops& s, int) const override
    {
        constexpr int gnd = LinearNet::gnd; auto tab = [&s] (int i, double ohms) { return LinearNet::sw (on (s[(size_t) i]), ohms); }; int bus[5], to[5]; static constexpr double c[] { 2.2e-9, 1.5e-9, 1e-9, 1e-9, 500e-12 }, plain[] { 470e3, 330e3, 220e3, 220e3, 220e3 };
        const int rail = n.node(), low = n.node(), diff = n.node(); n.r (rail, gnd, 38e3); n.r (low, rail, 100e3); n.r (diff, gnd, 38e3);
        for (int k = 0; k < 5; ++k) { bus[k] = n.node(); to[k] = n.node(); n.source (k, bus[k], 100e3); n.c (bus[k], gnd, c[k]); n.r (bus[k], to[k], 47e3); n.r (to[k], gnd, 22e3); n.r (to[k], diff, tab (diff16 + k, plain[k])); } n.r (bus[0], to[1], 470e3); n.r (bus[1], to[2], 470e3); n.r (bus[2], to[4], 470e3);
        const int s16 = to[0], s8 = to[1];
        { const int a = n.node(), b = n.node(), d = n.node(); n.c (s8, a, 47e-9); n.r (a, b, tab (flute8, 10e3)); n.c (b, gnd, 47e-9); n.l (b, d, 0.25, 10.1e3); n.c (d, gnd, 10e-9); n.r (d, rail, 100e3); }
        { const int a = n.node(), b = n.node(); n.r (s8, a, tab (oboe8, 0)); n.r (to[2], a, tab (oboe8, 100e3)); n.r (a, gnd, 100e3); n.c (a, b, 1e-9); n.r (b, gnd, 100e3); n.c (b, gnd, 6.8e-9); n.l (b, gnd, 4.0, 800.0); n.c (b, rail, 2.2e-9); if (on (s[oboe8])) n.pull (rail, b, gnd, -4.0e-5); }      // raised: as drawn it is some 20 dB under the rest
        { const int a = n.node(), b = n.node(), d = n.node(); n.r (s8, a, tab (violin8, 0)); n.c (a, d, 2.2e-9); n.r (a, b, 27e3); n.r (b, d, 27e3); n.c (b, gnd, 33e-9); n.r (d, rail, 100e3); n.c (d, rail, 1e-9); }
        { const int a = n.node(), b = n.node(); n.r (s8, a, tab (horn8, 0)); n.l (a, b, 4.0, 800.0); n.c (b, gnd, 1e-9); n.r (b, low, 150e3); n.c (b, low, 4.7e-9); }
        { const int a = n.node(), b = n.node(), d = n.node(), e = n.node(); n.r (s8, a, tab (trumpet16, 0)); n.r (a, d, 56e3); n.c (a, d, 2.2e-9); n.r (s16, b, tab (trumpet16, 0)); n.r (b, d, 27e3); n.c (b, d, 3.9e-9); n.l (d, e, 4.0, 800.0); n.c (e, gnd, 1e-9); n.r (e, low, 100e3); n.c (e, low, 2.2e-9); }
        { const int a = n.node(); n.r (s8, a, tab (diapason16, 47e3)); n.r (s16, a, tab (diapason16, 22e3)); n.c (a, gnd, 47e-9); n.r (a, low, 33e3); } { const int a = n.node(); n.r (s16, a, tab (clarinet16, 22e3)); n.c (a, gnd, 10e-9); n.r (a, low, 100e3); }
        const int out = n.node(); n.r (out, gnd, 1.0); n.pull (out, rail, gnd, -1.0); n.pull (out, diff, gnd, -0.4); n.out (out);
    }
};

inline const Machine& machine (int);
struct Mix final : Machine
{
    enum { oboe8, violin, horn8, kinura8, sax8, trombone16, clarinet16, flute16, bar16, bar3, count };
    const char* id() const override { return "mx"; } const char* name() const override { return "4L34C10N"; } int stopCount() const override { return count; }
    const Stop& stop (int i) const override
    {
        static constexpr Stop s[] { { "oboe8", "OBOE 8' Co", false, 1, 1 }, { "violin", "VIOLIN Se", false, 1, 1 }, { "horn8", "ENGLISH HORN 8' W", false, 1, 0 }, { "kinura8", "KINURA 8' Ga", false, 2, 0 }, { "sax8", "SAX 8' Ac", false, 2, 0 }, { "trombone16", "TROMBONE 16' Ga", false, 2, 0 }, { "clarinet16", "BASS CLARINET 16' W", false, 0, 0 }, { "flute16", "FLUTE 16' Fm", true, 0, 0 }, { "bar16", "16' V", true, 1, 8 }, { "bar3", "III V", true, 1, 5 } };
        return s[i];
    }
    // the waves: 0 square (Fm, Ga, Ac), 1 Co, 2 V, 3 W, 4 Se
    int kinds() const override { return 5; } Wave wave (int kind, int tone) const override { static constexpr int whose[] { gibson, compact, vox, whitehall, solina }; return machine (whose[kind]).wave (0, tone); }
    int rankCount() const override { return 12; }
    Rank rank (int i) const override
    {
        static constexpr int semis[] { 0, -12, -12, 19, 24, 36, -12, 0, 12, 0, 12, -12 }, bus[] { 0, 6, 9, 9, 9, 9, 10, 11, 12, 13, 14, 15 }, kind[] { 1, 0, 2, 2, 2, 2, 0, 0, 0, 3, 4, 3 }; Rank r { semis[i], bus[i], i == 0 }; r.folds = i < 3 || i > 5; r.kind = kind[i]; return r;
    }
    int busOf (int r, int note, int tone) const override { return r == 1 ? 6 + Vip::third (note) : Machine::busOf (r, note, tone); }
    float level (int r, const Stops& s) const override
    {
        auto t = [&s] (int i) { return on (s[(size_t) i]) ? 1.0f : 0.0f; };
        switch (r) { case 0: return t (oboe8); case 1: return s[flute16] > 0.0f ? 1.0f : 0.0f; case 2: return Vox::drawn (s[bar16]); case 6: return t (trombone16); case 7: return std::max ({ t (trombone16), t (kinura8), t (sax8) }); case 8: return std::max (t (kinura8), t (sax8)); case 9: return t (horn8); case 10: return t (violin); case 11: return t (clarinet16); default: return Vox::drawn (s[bar3]); }
    }
    double loading (int b) const override { return b < 6 ? 1.9 : b < 9 ? 4.5 : b == 13 || b == 15 ? 1.45 : 0.0; } double loud() const override { return 1.0; } int buses() const override { return 16; } int inputs() const override { return 42; }
    // whose network, which of its stages, and its places in the list
    struct Part { int whose, stage, first, inputs, to; float gain; }; static const Part& part (int k)
    {
        static constexpr Part p[] { { compact, 0, 0, 6, -1, 1.0f }, { vox, 0, 6, 3, -1, 1.0f }, { solina, 0, 9, 6, -1, 1.0f }, { vip, 0, 15, 3, 18, 1.0f }, { vip, 6, 18, 6, -1, 1.0f }, { gibson, 3, 24, 2, 31, 1.0f }, { gibson, 4, 26, 2, 31, 1.0f }, { gibson, 9, 28, 5, -1, 1.0f }, { ace, 3, 33, 4, -1, 1.0f }, { whitehall, 0, 37, 5, -1, 1.0f } };
        return p[k];
    }
    int stages() const override { return 10; } Stage stage (int k) const override { const auto& p = part (k); const auto& m = machine (p.whose); return { p.first, p.inputs, p.to, p.gain * m.stage (p.stage).gain * (p.to < 0 ? (float) m.loud() : 1.0f) }; }
    void gains (const Stops& s, Gains& g) const override
    {
        auto t = [&s] (int i) { return on (s[(size_t) i]) ? 1.0f : 0.0f; }; for (size_t b = 0; b < 6; ++b) g[b][b] = 1.6f; g[6][9] = 0.6f; g[7][9] = 0.7f; g[10][14] = 0.9f * t (violin); for (size_t b = 0; b < 3; ++b) g[15 + b][6 + b] = Vip::fluted (s[flute16]);
        g[24][10] = g[26][10] = 0.75f * t (trombone16); g[26][11] = 0.65f * t (trombone16); g[29][11] = 1.8f * t (kinura8); g[29][12] = 0.92f * t (kinura8); g[33][12] = g[34][11] = t (sax8); g[38][13] = t (horn8); g[37][15] = t (clarinet16);
    }
    void build (LinearNet& n, const Stops&, int k) const override
    {
        const auto& p = part (k); Stops one {}; if (p.whose == compact) one[Compact::oboe8] = 1.0f; else if (p.whose == ace) one[Ace::sax8] = 1.0f; else if (p.whose == whitehall) one[Whitehall::horn8] = one[Whitehall::clarinet16] = 1.0f; machine (p.whose).build (n, one, p.stage);
    }
};

inline const Machine& machine (int i) { static const Compact co; static const Vip fm; static const Vox v; static const Gibson ga; static const Ace ac; static const Whitehall w; static const Solina se; static const Mix mx; static const Machine* const all[kMachines] { &co, &fm, &v, &ga, &ac, &w, &se, &mx }; return *all[std::clamp (i, 0, kMachines - 1)]; }

}
}
