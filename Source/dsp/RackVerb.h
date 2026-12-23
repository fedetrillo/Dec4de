// RackVerb.h - a one-unit digital reverb of the middle nineties: the analogue part from its service drawing (C4C main PCB, rev. D), the machine
// inside with its real limits, and thirty reverb programs of our own. Stereo volts in and out.
//
//   in       TL084 follower; 1k + 10u into an inverting stage with a 10k log pot as its feedback: INPUT, 0 to 10 times
//   converters  18 bits at 48 kHz (24 MHz crystal). Left and right are added for the effect; the straight sound never leaves the analogue part
//   machine  64 steps for each sample, 64k words of 16 bits (1.365 s) for every delay in the program, two slow oscillators
//   MIX      a linear 1k pot between the input stage and the converter (10u in series), its wiper loaded with 2k
//   OUTPUT   inverting stage, 10k log pot over 2k: 0 to 5 times, on a +-12 V supply
//
// Known (drawing, manual, program chart): all of the above, that EDIT A is the decay and EDIT B a high cut of 6 dB per octave from 59 Hz to
// 36.2 kHz or off, that programs 0-9 are halls, 10-19 rooms (14, 17 gated, 18 non-linear, 19 backwards), 20-29 plates, and what each is for.
// NOT known: the microcode. The rings of all-pass filters and delays below are ours, of the family that the designers of these chips have
// explained in public, kept within the 64 steps and the 64k words; test_rackverb counts both. Decays, brightness and sizes are set from the
// words of the chart. Also assumed: the volts at which the converters are full, and the taper of the pots.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "Filters.h"

namespace decade
{
class RackVerb
{
public:
    enum Kind { Hall, Room, Plate, Gated, NonLinear, Backwards };
    struct Program { const char* name; Kind kind; double size, preMs, decay, highCut, treble, bass, early, swirl, trim; };
    //  size: scale of every delay; decay: seconds at 1 kHz (length of the burst in the gated ones); treble, bass: decay at 6 kHz and at 100 Hz against that
    static constexpr int kPrograms = 30;
    static const Program& program (int n)
    {
        static const Program t[kPrograms] {
            { "GRAND HALL",    Hall,  1.00,  20, 2.60, 11000, 0.45, 1.15, 0.35, 1.0, 0.763 },
            { "WARM HALL",     Hall,  1.05,  24, 2.90,  5200, 0.32, 1.40, 0.30, 1.0, 0.958 },
            { "SNARE HALL",    Hall,  0.55,   8, 1.50, 16000, 0.62, 0.85, 0.45, 0.8, 0.654 },
            { "CASTLE",        Hall,  1.25,  40, 6.50,  2600, 0.24, 1.35, 0.25, 1.2, 1.040 },
            { "LIVE HALL",     Hall,  0.75,  14, 1.90, 12000, 0.52, 1.00, 0.55, 0.9, 0.723 },
            { "LATE HALL",     Hall,  0.95, 100, 2.40,  5800, 0.36, 1.30, 0.20, 1.0, 0.943 },
            { "WIDE SPACE",    Hall,  1.30,  30, 4.80, 18000, 0.60, 1.05, 0.25, 1.4, 0.627 },
            { "GARAGE",        Hall,  0.80,   6, 2.10,  3200, 0.20, 1.10, 0.70, 0.4, 1.197 },
            { "RECITAL",       Hall,  0.60,  12, 1.30,  8500, 0.45, 1.10, 0.55, 0.7, 0.832 },
            { "BRIGHT HALL",   Hall,  0.90,  22, 2.50, 20000, 0.72, 0.95, 0.30, 1.0, 0.643 },
            { "WOOD ROOM",     Room,  1.00,   4, 0.90,  9500, 0.55, 0.95, 0.60, 0.4, 0.847 },
            { "FIRST BOUNCE",  Room,  1.20,   0, 0.45, 12000, 0.55, 0.90, 1.60, 0.3, 0.594 },
            { "WARM ROOM",     Room,  1.05,   5, 1.00,  4800, 0.38, 1.30, 0.50, 0.4, 1.090 },
            { "TIGHT ROOM",    Room,  0.60,   0, 0.40, 10000, 0.50, 0.90, 0.70, 0.3, 0.846 },
            { "GATED ROOM",    Gated, 1.00,   0, 0.28, 11000, 1.00, 1.00, 0.00, 0.0, 1.559 },
            { "CUPBOARD",      Room,  0.35,   0, 0.22,  9000, 0.55, 0.80, 0.80, 0.2, 0.844 },
            { "DEAD STUDIO",   Room,  0.60,   0, 0.35,  3600, 0.28, 1.05, 0.60, 0.3, 1.324 },
            { "SHORT GATE",    Gated, 0.70,   0, 0.15,  9000, 1.00, 1.00, 0.00, 0.0, 1.685 },
            { "NON LINEAR",    NonLinear, 1.00, 0, 0.36, 14000, 1.00, 1.00, 0.00, 0.0, 1.445 },
            { "BACKWARDS",     Backwards, 1.00, 0, 0.45, 12000, 1.00, 1.00, 0.00, 0.0, 1.515 },
            { "GOLD FOIL",     Plate, 0.85,   0, 1.80, 20000, 0.75, 0.85, 0.00, 0.5, 0.580 },
            { "SMOOTH PLATE",  Plate, 0.90,   0, 1.40, 11000, 0.55, 1.00, 0.00, 1.0, 0.722 },
            { "THIN PLATE",    Plate, 0.80,   0, 1.60, 16000, 0.65, 0.50, 0.00, 0.7, 0.635 },
            { "VOCAL PLATE",   Plate, 1.10,  10, 2.00, 18000, 0.68, 0.85, 0.00, 0.8, 0.631 },
            { "WARM PLATE",    Plate, 1.25,   5, 2.60,  6000, 0.38, 1.25, 0.00, 0.9, 0.811 },
            { "SMALL PLATE",   Plate, 0.50,   0, 0.70, 14000, 0.60, 0.85, 0.00, 0.5, 0.711 },
            { "LONG PLATE",    Plate, 1.30,  20, 4.00, 12000, 0.50, 1.05, 0.00, 1.0, 0.601 },
            { "PIANO AIR",     Plate, 1.20,  12, 2.20,  9000, 0.50, 1.05, 0.00, 1.6, 0.744 },
            { "OLD PLATE",     Plate, 0.75,   0, 1.50,  5000, 0.40, 0.70, 0.00, 0.2, 0.878 },
            { "DAMPED PLATE",  Plate, 1.00,   0, 0.90,  3800, 0.25, 0.90, 0.00, 0.6, 1.259 } };
        return t[std::clamp (n, 0, kPrograms - 1)];
    }
    static bool isBurst (int n) { return program (n).kind >= Gated; }

    // EDIT A and EDIT B, 0..1, in the units of the display, and back
    static double decayOf (int n, double a)   { return isBurst (n) ? 0.06 * std::pow (10.0, std::clamp (a, 0.0, 1.0)) : 0.2 * std::pow (100.0, std::clamp (a, 0.0, 1.0)); }
    static double decayKnob (int n, double s) { return std::clamp (isBurst (n) ? std::log10 (s / 0.06) : 0.5 * std::log10 (s / 0.2), 0.0, 1.0); }
    static double cutOf (double b)            { return b >= 0.996 ? 0.0 : 59.0 * std::pow (36200.0 / 59.0, std::clamp (b, 0.0, 1.0)); }       // 0 = off
    static double cutKnob (double hz)         { return hz <= 0.0 ? 1.0 : std::clamp (std::log (hz / 59.0) / std::log (36200.0 / 59.0), 0.0, 1.0); }

    struct Params
    {
        double input = 0.5, mix = 0.5, output = 0.6, editA = 0.5, editB = 0.8;      // the knobs, 0..1
        int program = 0;
        double dry = 1.0;           // the straight sound alone: 0 leaves only the reverb
        double width = 1.0;         // 0 = the reverb in mono
        bool grain = true;          // the 16 bit words of its memory; off = as fine as the plugin can
    };

    void prepare (double sampleRate)
    {
        rate = sampleRate; div = std::max (1, (int) std::lround (rate / 48000.0)); fs = rate / div;
        mem.assign (kWords, 0.0f);
        static const double q[4] { 0.5098, 0.6013, 0.9000, 2.5629 };
        for (int i = 0; i < 4; ++i) { fold[i].setLowPass (rate, 20500.0, q[i]); for (auto& s : smooth) s[i].setLowPass (rate, 20500.0, q[i]); }
        for (int c = 0; c < 2; ++c) { inHp[c].setLowPass (rate, 15.9); wetHp[c].setLowPass (rate, 15.9); }
        glide = 1.0 - std::exp (-1.0 / (0.010 * rate)); reset();
    }
    void reset()
    {
        std::fill (mem.begin(), mem.end(), 0.0f); at = 0; tick = count = 0; hold[0] = hold[1] = 0.0; lfo[0] = 0.0; lfo[1] = 1.7;
        for (int i = 0; i < 4; ++i) { fold[i].reset(); smooth[0][i].reset(); smooth[1][i].reset(); }
        for (int c = 0; c < 2; ++c) { inHp[c].reset(); wetHp[c].reset(); }
        cut.reset(); for (int i = 0; i < 4; ++i) low[i] = high[i] = 0.0; ring = 0.0;
        p = want; a = p.editA; b = p.editB; load(); fade = door = 1.0; target = 1.0; wait = 0; peak = 0.0; now = goal();
    }
    void set (const Params& np) { want = np; }      // every chunk; the pots glide by themselves

    void process (double& left, double& right)
    {
        if ((++tick & 31) == 0) controls();
        const Knobs g = goal(); now.in += glide * (g.in - now.in); now.out += glide * (g.out - now.out); now.toDry += glide * (g.toDry - now.toDry); now.toWet += glide * (g.toWet - now.toWet); now.width += glide * (g.width - now.width);
        double x[2] { left, right }, w[2];
        for (int c = 0; c < 2; ++c) x[c] = std::clamp (now.in * inHp[c].highPass (x[c]), -kRail, kRail);

        double m = 0.5 * (std::clamp (x[0] / kFullIn, -1.0, 1.0) + std::clamp (x[1] / kFullIn, -1.0, 1.0));
        peak = std::max (peak * 0.99995, std::max (std::abs (x[0]), std::abs (x[1])) / kFullIn);
        if (div > 1) for (auto& f : fold) m = f.process (m);
        if (++count >= div) { count = 0; machine (m, hold[0], hold[1]); w[0] = hold[0] * div; w[1] = hold[1] * div; } else w[0] = w[1] = 0.0;
        if (div > 1) for (int c = 0; c < 2; ++c) for (auto& f : smooth[c]) w[c] = f.process (w[c]);

        const double mid = 0.5 * (w[0] + w[1]), side = 0.5 * now.width * (w[0] - w[1]);
        w[0] = mid + side; w[1] = mid - side;
        for (int c = 0; c < 2; ++c) x[c] = std::clamp (now.out * (now.toDry * x[c] + now.toWet * kFullOut * wetHp[c].highPass (std::clamp (w[c], -1.0, 1.0))), -kRail, kRail);
        left = x[0]; right = x[1];
    }

    double level() const { return peak; }           // 1 = the converter is full: the red lights
    int words() const { return used; }              // of 65536
    int steps() const { return counted; }           // of 64

private:
    static constexpr int kWords = 65536, kTaps = 14;
    static constexpr double kRail = 10.4, kFullIn = 1.56, kFullOut = 2.8, kScale = 0.4;     // volts; what enters the ring, so that its sums fit
    struct Knobs { double in, out, toDry, toWet, width; };
    struct Shape { int in; double inMs[6], kIn; int turns; double a[4], b[4], d[4], k; };

    static const Shape& shape (Kind k)
    {
        // milliseconds. The hall is long and thin at first and fills up; the room starts dense; the plate is dense and has no first reflections
        static const Shape hall  { 4, { 3.1, 5.3, 8.9, 13.7 }, 0.60, 4, { 21.7, 27.1, 24.3, 30.7 }, { 39.1, 47.9, 43.3, 35.9 }, { 83.9, 101.3, 92.7, 113.1 }, 0.58 };
        static const Shape room  { 6, { 1.3, 2.3, 3.7, 5.9, 8.3, 11.9 }, 0.62, 3, { 11.3, 13.9, 9.7 }, { 19.1, 23.3, 16.7 }, { 23.9, 29.3, 34.7 }, 0.60 };
        static const Shape plate { 5, { 1.9, 3.1, 4.9, 7.7, 11.3 }, 0.70, 4, { 13.1, 17.9, 15.1, 19.7 }, { 22.3, 29.9, 26.3, 33.7 }, { 31.1, 37.3, 43.9, 26.9 }, 0.62 };
        static const Shape burst { 5, { 3.7, 6.1, 9.7, 14.9, 21.1 }, 0.64, 0, {}, {}, {}, 0.0 };
        return k == Hall ? hall : k == Room ? room : k == Plate ? plate : burst;
    }

    static double taper (double t) { return t < 0.5 ? 0.3 * t : 0.15 + 1.7 * (t - 0.5); }
    Knobs goal() const
    {
        Knobs g; g.in = 10.0 * taper (std::clamp (want.input, 0.0, 1.0)); g.out = 5.0 * taper (std::clamp (want.output, 0.0, 1.0)); g.width = want.width;
        const double m = std::clamp (want.mix, 0.0, 1.0), yd = 1.0 / (1000.0 * m + 1.0), yw = 1.0 / (1000.0 * (1.0 - m) + 1.0), all = yd + yw + 1.0 / 2000.0;
        g.toDry = want.dry * (m >= 1.0 ? 0.0 : yd / all); g.toWet = m <= 0.0 ? 0.0 : yw / all; return g;
    }

    int samples (double ms) const { return std::max (1, (int) std::lround (ms * 0.001 * fs)); }
    double keep (double v) const                    // one word of the memory: 16 bits, cut towards zero, so a tail always ends in silence
    {
        if (! p.grain) return std::abs (v) < 1e-9 ? 0.0 : std::clamp (v, -1.0, 1.0);
        return (double) (int) (std::clamp (v, -1.0, 0.99997) * 32768.0) / 32768.0;
    }
    double rd (int place) const { return mem[(size_t) ((at + place) & (kWords - 1))]; }
    void wr (int place, double v) { mem[(size_t) ((at + place) & (kWords - 1))] = (float) keep (v); }
    double rdBetween (int place, double extra) const { const int i = (int) std::floor (extra); const double f = extra - i; return rd (place + i) + f * (rd (place + i + 1) - rd (place + i)); }
    double pass (int place, int len, double k, double x) { const double d = rd (place + len), w = x + k * d; wr (place, w); return d - k * w; }
    double passMoving (int place, int len, double k, double x, double extra) { const double d = rdBetween (place + len, extra), w = x + k * d; wr (place, w); return d - k * w; }

    // where everything lies in the 64k words, for the program in use
    void load()
    {
        const Program& pr = program (p.program); const Shape& s = shape (pr.kind); int place = 0;
        auto take = [&] (int len) { const int start = place; place += len + 1; return start; };
        counted = 4;                                                                        // read the converter, high cut, the two outputs
        pre = samples (pr.preMs); preAt = take (pre); counted += 2;
        for (int i = 0; i < s.in; ++i) { inLen[i] = samples (s.inMs[i] * std::sqrt (pr.size)); inAt[i] = take (inLen[i]); counted += 2; }
        turns = s.turns; swing = pr.swirl * 0.00022 * fs; round = 0.0;
        if (turns > 0)
        {
            for (int i = 0; i < turns; ++i)
            {
                aLen[i] = samples (s.a[i] * pr.size); aAt[i] = take (aLen[i] + (int) (2.0 * swing) + 3); bLen[i] = samples (s.b[i] * pr.size); bAt[i] = take (bLen[i]);
                dLen[i] = samples (s.d[i] * pr.size); dAt[i] = take (dLen[i]); round += aLen[i] + bLen[i] + dLen[i]; counted += 2 + 2 + 2 + 3;
            }
            static const double spot[2][4] { { 0.137, 0.613, 0.291, 0.853 }, { 0.379, 0.171, 0.797, 0.467 } };
            for (int c = 0; c < 2; ++c) for (int i = 0; i < turns; ++i) tap[c][i] = dAt[i] + 1 + (int) (spot[c][i] * (dLen[i] - 1));
            counted += 2 * turns;
            early = pr.early; if (early > 0.0)
            {   // first reflections, thinner the later
                static const double hit[2][3] { { 11.3, 29.7, 47.9 }, { 17.1, 23.9, 58.3 } }; const double much = pr.kind == Room ? 0.55 : 1.0;
                const int len = samples (59.0 * pr.size * much); erAt = take (len); counted += pr.kind == Hall ? 6 : 7;      // the hall has no step left for a sixth
                lastHit = pr.kind == Hall ? 0.0 : 0.5;
                for (int c = 0; c < 2; ++c) for (int i = 0; i < 3; ++i) erTap[c][i] = erAt + std::min (len, samples (hit[c][i] * pr.size * much));
            }
        }
        else { early = 0.0; burstAt = take (samples (600.0)); for (int c = 0; c < 2; ++c) { outLen[c] = samples (c ? 4.3 : 5.1); outAt[c] = take (outLen[c]); } counted += 1 + 2 * kTaps + 4; }
        used = place; times();
    }
    // the decay: how much each turn of the ring keeps, in the middle, below and above; or where the burst ends
    void times()
    {
        const Program& pr = program (p.program); const double secs = decayOf (p.program, a), hz = cutOf (b);
        cutOn = hz > 0.0 && hz < 0.45 * fs; if (cutOn) cut.setLowPass (fs, hz);
        if (turns > 0)
        {
            const double turn = round / turns / fs; auto left = [&] (double t) { return std::pow (10.0, -3.0 * turn / t); };
            // one pole a: at 6 kHz it must lose, against 1 kHz, what the shorter decay up there asks for; the gain makes up for its loss at 1 kHz
            const double want6 = std::min (0.9999, left (secs * pr.treble) / left (secs)), c1 = std::cos (2.0 * kPi * 1000.0 / fs), c6 = std::cos (2.0 * kPi * 6000.0 / fs); double lo = 0.0, hi = 0.98;
            auto loss = [] (double q, double c) { return (1.0 - q) / std::sqrt (1.0 - 2.0 * q * c + q * q); };
            for (int i = 0; i < 24; ++i) { const double q = 0.5 * (lo + hi); (loss (q, c6) / loss (q, c1) > want6 ? lo : hi) = q; }
            highA = 1.0 - lo; mid = std::min (0.9985, left (secs) / loss (lo, c1)); bottom = std::min (0.9985, left (secs * pr.bass)) - mid; lowA = 1.0 - std::exp (-2.0 * kPi * 220.0 / fs);
            volume = pr.trim * std::sqrt (std::sqrt (pr.decay / secs));                      // a longer tail is louder, but not all of it
        }
        else
        {
            double power = 0.0; const double shift[2] { 0.0, 0.47 };
            for (int c = 0; c < 2; ++c) for (int i = 0; i < kTaps; ++i)
            {
                const double t = (i + shift[c] + 0.23 * std::sin (7.3 * i + 2.1 * c)) / kTaps, u = std::clamp (t, 0.0, 1.0);
                tap[c][i] = burstAt + 1 + (int) (u * secs * fs * 0.98);
                const double e = pr.kind == Gated ? std::pow (10.0, -0.30 * u) : pr.kind == NonLinear ? 0.55 + 0.45 * std::sin (kPi * std::min (1.0, 0.25 + 0.75 * u)) : std::pow (10.0, -1.5 * (1.0 - u));
                burst[c][i] = ((i * 5 + c * 3) % 7 < 3 ? -e : e); power += 0.5 * e * e;
            }
            volume = pr.trim / std::sqrt (power);
        }
    }
    void controls()
    {
        const bool other = want.program != p.program, moved = std::abs (want.editA - a) > 1e-5; p.grain = want.grain; wait = std::max (0, wait - 32);
        // a new program, or a burst of another length, changes where the sound is read: go quiet for a moment, at most ten times a second
        target = other || (turns == 0 && moved && wait == 0) || (target == 0.0 && fade > 0.0) ? 0.0 : 1.0;
        if (target == 0.0)
        {
            if (fade > 0.0) return;
            if (other) { p.program = want.program; std::fill (mem.begin(), mem.end(), 0.0f); for (int i = 0; i < 4; ++i) low[i] = high[i] = 0.0; ring = door = 0.0; }
            a = want.editA; b = want.editB; load(); target = 1.0; wait = (int) (0.1 * rate); return;
        }
        const double k = std::min (1.0, 32.0 / (0.02 * rate)), da = turns > 0 ? want.editA - a : 0.0, dif = want.editB - b;
        if (da == 0.0 && dif == 0.0) return;
        a = std::abs (da) < 1e-4 ? a + da : a + k * da; b = std::abs (dif) < 1e-4 ? want.editB : b + k * dif; times();
    }

    // one sample of the machine
    void machine (double x, double& l, double& r)
    {
        fade += (target - fade) * (1.0 - std::exp (-1.0 / (0.002 * fs))); if (target == 0.0 && fade < 1e-3) fade = 0.0;
        door += (1.0 - door) / (0.004 * fs);
        if (p.grain) x = std::floor (x * 131072.0 + 0.5) / 131072.0;
        x *= kScale * door; if (cutOn) x = cut.lowPass (x);
        wr (preAt, x); x = rd (preAt + pre);
        const Shape& s = shape (program (p.program).kind); double first = 0.0;
        for (int i = 0; i < s.in; ++i) { x = pass (inAt[i], inLen[i], s.kIn, x); if (i == 1) first = x; }
        l = r = 0.0;
        if (turns > 0)
        {
            for (int i = 0; i < 2; ++i) { lfo[i] += 2.0 * kPi * (i ? 0.83 : 0.53) / fs; if (lfo[i] > 2.0 * kPi) lfo[i] -= 2.0 * kPi; }
            const double move[4] { std::sin (lfo[0]), std::sin (lfo[1]), std::cos (lfo[0]), std::cos (lfo[1]) };
            double y = ring;
            for (int i = 0; i < turns; ++i)
            {
                y = passMoving (aAt[i], aLen[i], s.k, y + x, swing * (1.0 + move[i])); y = pass (bAt[i], bLen[i], s.k * 0.9, y);
                wr (dAt[i], y); y = rd (dAt[i] + dLen[i]);
                high[i] += highA * (y - high[i]); low[i] += lowA * (high[i] - low[i]); y = mid * high[i] + bottom * low[i];
            }
            ring = y;
            for (int i = 0; i < turns; ++i) { const double sign = i & 1 ? -1.0 : 1.0; l += sign * rd (tap[0][i]); r += (i & 2 ? -1.0 : 1.0) * rd (tap[1][i]); }
            if (early > 0.0) { wr (erAt, first); l += early * (0.9 * rd (erTap[0][0]) - 0.7 * rd (erTap[0][1]) + 0.5 * rd (erTap[0][2])); r += early * (0.9 * rd (erTap[1][0]) - 0.7 * rd (erTap[1][1]) + lastHit * rd (erTap[1][2])); }
        }
        else
        {
            wr (burstAt, x); for (int i = 0; i < kTaps; ++i) { l += burst[0][i] * rd (tap[0][i]); r += burst[1][i] * rd (tap[1][i]); }
            l = pass (outAt[0], outLen[0], 0.5, l * 0.5) * 2.0; r = pass (outAt[1], outLen[1], 0.5, r * 0.5) * 2.0;
        }
        l *= volume * fade; r *= volume * fade; at = (at - 1) & (kWords - 1);
    }

    double rate = 48000, fs = 48000, glide = 0.01, fade = 1, door = 1, lastHit = 0, target = 1, peak = 0, ring = 0, a = 0.5, b = 0.8, lfo[2] {}, hold[2] {};
    double swing = 0, round = 0, early = 0, volume = 1, mid = 0, bottom = 0, lowA = 0, highA = 1, low[4] {}, high[4] {}, burst[2][kTaps] {};
    int wait = 0, div = 1, count = 0, at = 0, turns = 4, used = 0, counted = 0; unsigned tick = 0;
    int pre = 1, preAt = 0, inLen[6] {}, inAt[6] {}, aLen[4] {}, aAt[4] {}, bLen[4] {}, bAt[4] {}, dLen[4] {}, dAt[4] {}, erAt = 0, erTap[2][3] {}, burstAt = 0, outLen[2] {}, outAt[2] {}, tap[2][kTaps] {};
    bool cutOn = false; Knobs now {}; Params p, want;
    std::vector<float> mem; OnePole cut, inHp[2], wetHp[2]; Biquad fold[4], smooth[2][4];
};
}
