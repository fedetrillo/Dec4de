// Sireko.h - the small transistor tape echo that Maestro sold beside the Echoplex (SE-1: four TIS98, two 2N3053), from its schematic.
//
//   record   INPUT 500k (the RECORD LEVEL screw) -> 1u -> Q3 (470k from its own collector, 47k; 22k from 22 V through 22k // 35u; 1k // 100u)
//            -> .1u: the original                      -> 100k // 2n: treble lift -> cap -> Q4 (two 470k, 47k; 10k; 2k2 // 3n) -> 1u, 22k -> head
//   playback head -> 1u -> Q1 (22k from 22 V through 12k // 35u; 1k // 100u) -> straight into Q2 (10k; 3k3 // 100u; 3n3 + 12k: the only
//            equalisation), whose emitter biases Q1 through 470k -> .1u
//            -> SUSTAIN 500k -> 22k, 10n -> the base of Q4        -> the footswitch (ECHO OFF) shorts it: no echo and no repeats
//   output   original and echo, 220k each, to the two ends of ECHO VOL 500k (its wiper is ground: turning one up shorts the other), 220k each -> jack
//
// Two things on the drawing do not add up. The 470k from the supply and the one from Q4's collector cross the wire to its base without a
// dot: with the dot the collector sits at the printed 11.8 V, without it Q4 is off. And that collector needs 1 mA, so 2.2 V on the emitter
// and 2.8 V on the base, not the printed 0.6 and 1.2. The other printed voltages come out close (tests/test_sireko.cpp).
//
// Not in the papers, chosen here: the coupling capacitor without a value (.1u), the heads (5 H into Q1's low input: that is what turns
// the rate of change back into the signal), their losses and level, 80 to 700 ms and 8 inches a second (the Echoplex, whose cartridge it
// takes; its manual gives no times), that the head that slides is the one that records, saturation, wow, hiss, WEAR.
#pragma once
#include "EchoSuper.h"

namespace decade
{
class Sireko
{
public:
    struct Params
    {
        double level = 0.7, sustain = 0.4, volume = 0.5, timeMs = 350.0;
        bool motor = true, pedal = true;                          // pedal: false = the footswitch, no echo
        double wow = 0.3, wear = 0.2, hiss = 0.2, dry = 1.0; bool magnetic = false;      // which tape: tape::Oxide
        bool stereo = false;                                      // two machines side by side
    };
    static constexpr double kSpeed = 20.3, kMinMs = 80.0, kMaxMs = 700.0, kMaxSeconds = 4.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs; deck.prepare (fs); deck.loop = 2400.0;      // two minutes of tape, loose in its box
        first = true; wearNow = -1.0; set (par);
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c]; s.tape.prepare (kMaxSeconds, fs); s.oxide.prepare (fs); s.noise.s = c ? 0x5E11u : 0x5E17u;
            s.loss.setLowPass (fs, std::min (4500.0, 0.4 * fs), 0.70); s.gap.setLowPass (fs, std::min (8500.0, 0.4 * fs), 0.75); s.bump.setLowPass (fs, 25.0);
        }
        settle (ch[0]); ch[1].rec0 = ch[0].rec0; ch[1].play0 = ch[0].play0; reset();
    }
    void reset()
    {
        deck.reset (kSpeed, par.motor, 1.0); meter = 0.0; gPedal = par.pedal ? 1.0 : 0.0; gDry = par.dry; away = wantedCm(); lastPut = -1e9;
        for (auto& s : ch)
        {
            s.rec.set (s.rec0); s.play.set (s.play0); s.tape.reset(); s.oxide.reset(); s.p = 0; s.x1 = s.coil = s.v2 = 0.0;
            s.loss.reset(); s.gap.reset(); s.wearLp.reset(); s.bump.reset();
        }
    }

    // call every 32 samples or so
    void set (const Params& p)
    {
        // Q3 works as an inverting amplifier: what counts is the resistance the level pot leaves ahead of it. A taper that makes it even
        par = p; const double l = 1.0 - 0.9 * (1.0 - p.level) * (1.0 - p.level), k = std::clamp (p.sustain, 0.0, 1.0), v = std::clamp (p.volume, 0.0, 1.0);
        if (first || std::abs (l - levelNow) > 1e-5 || std::abs (k - sustainNow) > 1e-4)
        {
            levelNow = l; sustainNow = k; rIn = 10e3 + 500e3 * l * (1.0 - l); rSus = 22e3 + 500e3 * k * (1.0 - k);
            for (auto& s : ch) recordNet (s, h);
        }
        if (first) for (auto& s : ch) playNet (s, h);
        // the passive mixer: one end of ECHO VOL is the original, the other the echo; 1M is what listens
        const double gd = 1.0 / (500e3 * (1.0 - v) + 20.0), ge = 1.0 / (500e3 * v + 20.0), g = 1.0 / 220e3, D = 2.0 * g + gd, E = 2.0 * g + ge, o = 1e-6 + 2.0 * g - g * g / D - g * g / E;
        gOrig = g * g / (D * o); gEcho = g * g / (E * o); first = false;
        if (std::abs (p.wear - wearNow) > 1e-3) { wearNow = p.wear; for (auto& s : ch) s.wearLp.setLowPass (fs, std::min (0.4 * fs, 20000.0 * std::pow (0.14, p.wear)), 0.6); }
    }

    // volts at the input -> volts at the output jack
    inline void process (const double (&in)[2], double (&out)[2])
    {
        if (deck.step (kSpeed, par.motor, 1.0, par.wow, par.wear)) { for (auto& s : ch) { s.tape.reset(); s.p = 0; } lastPut = -1e9; }
        const double g = 200.0 / fs; gPedal += ((par.pedal ? 1.0 : 0.0) - gPedal) * g; gDry += (par.dry - gDry) * g; mixD += (gOrig - mixD) * g; mixE += (gEcho - mixE) * g;
        // the record head on its slide. Towards the other head never faster than the tape: it would find it already written
        const double most = (deck.speed > 0.0 ? 0.85 * deck.speed : 40.0) * h; away += std::clamp ((wantedCm() - away) * 7.0 * h, -most, 400.0 * h);
        const double put = deck.S + away; writes = deck.speed > 0.0 && put > lastPut; if (writes) lastPut = put;
        const double dp = deck.dropout (par.wear); const int n = par.stereo ? 2 : 1;
        for (int c = 0; c < n; ++c) out[c] = side (ch[c], in[c], put, dp);
        if (n == 1) out[1] = out[0];
    }
    double recordLevel() const { return meter / kOxide; }         // 1 = the tape is full
    double tapeSpeed() const { return deck.speed; }

    struct Idle { double c1, b1, e1, c2, e2, c3, b3, e3, c4, b4, e4; };
    Idle idle() const { const auto& r = ch[0].rec0.v; const auto& p = ch[0].play0.v; return { p[2], p[1], p[3], p[5], p[6], r[2], r[1], r[3], r[7], r[6], r[8] }; }
    double vDry = 0, vHead = 0, vPlay = 0;                       // for the tests

private:
    static constexpr double kB = 22.0, kCoil = 5.0;              // volts; henry
    static constexpr double kOxide = 5.0;                        // volts ahead of the record head's 22k
    static constexpr double kLevel = 0.00017;                     // volts of the playback head per volt recorded, at 1 kHz

    using Rec = suprem::Net<12, 6, 9>; using Play = suprem::Net<9, 5, 6>;
    struct Side
    {
        Rec rec; Rec::State rec0 {}; Play play; Play::State play0 {};
        echosuper::Tape tape; int64_t p = 0; tape::Oxide oxide; tape::Noise noise; Biquad loss, gap, wearLp; OnePole bump;
        double x1 = 0.0, coil = 0.0, v2 = 0.0;                   // coil: amps in the playback head; v2: what the echo's pots get
    };
    double wantedCm() const { return std::clamp (par.timeMs, 20.0, 3500.0) * 0.001 * kSpeed; }

    // NPN, base, collector and emitter at active nodes: Ebers-Moll; the exponentials go on straight past 20 mA
    template <int A> static inline void npn (const double* u, double* i, double (&d)[A][A], int b, int c, int e)
    {
        static constexpr double Is = 2e-14, Vt = 0.02585, bf = 220.0, br = 4.0, top = 27.6;
        auto ex = [] (double v, double& g) { const double x = v / Vt; if (x < -40.0) { g = 0.0; return -Is; } if (x > top) { const double m = Is * std::exp (top); g = m / Vt; return m * (1.0 + x - top) - Is; } const double m = Is * std::exp (x); g = m / Vt; return m - Is; };
        double gf, gr; const double f = ex (u[b] - u[e], gf), r = ex (u[b] - u[c], gr);
        const double ic = f - r * (1.0 + 1.0 / br), ib = f / bf + r / br;
        i[c] += ic; i[b] += ib; i[e] -= ic + ib;
        const double cb = gf - gr * (1.0 + 1.0 / br), cc = gr * (1.0 + 1.0 / br), bb = gf / bf + gr / br, bc = -gr / br, ce = -gf, be = -gf / bf;
        d[c][b] += cb; d[c][c] += cc; d[c][e] += ce; d[b][b] += bb; d[b][c] += bc; d[b][e] += be; d[e][b] -= cb + bb; d[e][c] -= cc + bc; d[e][e] -= ce + be;
    }

    void recordNet (Side& s, double step)
    {   // 0 the screw's wiper, 1 2 3 Q3's base, collector, emitter, 4 its supply, 5 behind the 100k, 6 7 8 Q4's, 9 the original, 10 ahead of the 10n, 11 the head's 22k
        auto& n = s.rec; n.begin (step); n.nc = 0; const int a[6] { 1, 2, 3, 6, 7, 8 }; std::copy (a, a + 6, n.active);
        n.res (0, -1, rIn); n.res (1, 2, 470e3); n.res (1, -1, 47e3); n.res (2, 4, 22e3); n.res (4, -1, 22e3); n.res (3, -1, 1e3); n.res (2, 5, 100e3);
        n.res (6, -1, 470e3); n.res (6, 7, 470e3); n.res (6, -1, 47e3); n.res (7, -1, 10e3); n.res (8, -1, 2200.0); n.res (9, -1, 370e3); n.res (10, -1, rSus); n.res (11, -1, 22e3);
        n.cap (0, 1, 1e-6); n.cap (3, -1, 100e-6); n.cap (4, -1, 35e-6); n.cap (2, 5, 2e-9); n.cap (5, 6, 100e-9); n.cap (8, -1, 3e-9); n.cap (2, 9, 100e-9); n.cap (10, 6, 10e-9); n.cap (7, 11, 1e-6); n.build();
    }
    void playNet (Side& s, double step)
    {   // 0 the head, 1 2 3 Q1's base, collector (and Q2's base), emitter, 4 its supply, 5 6 Q2's collector, emitter, 7 above the 12k, 8 the pots
        auto& n = s.play; n.begin (step); n.nc = 0; const int a[5] { 1, 2, 3, 5, 6 }; std::copy (a, a + 5, n.active);
        n.res (0, -1, kCoil / step); n.res (1, 6, 470e3); n.res (2, 4, 22e3); n.res (4, -1, 12e3); n.res (3, -1, 1e3); n.res (5, -1, 10e3); n.res (6, -1, 3300.0); n.res (7, -1, 12e3); n.res (8, -1, 500e3); n.res (8, -1, 370e3);
        n.cap (0, 1, 1e-6); n.cap (3, -1, 100e-6); n.cap (4, -1, 35e-6); n.cap (5, 7, 3.3e-9); n.cap (6, -1, 100e-6); n.cap (5, 8, 100e-9); n.build();
    }
    inline void recordStep (Side& s, double x, double repeats)
    {
        auto& n = s.rec; n.start(); n.J[0] = x / rIn; n.J[4] = kB / 22e3; n.J[6] = kB / 470e3; n.J[7] = kB / 10e3; n.J[10] = repeats / rSus;
        n.solve ([] (const double* u, double* i, double (&d)[6][6]) { npn<6> (u, i, d, 0, 1, 2); npn<6> (u, i, d, 3, 4, 5); });
    }
    inline void playStep (Side& s, double e, double step)
    {
        auto& n = s.play; n.start(); n.J[0] = e * step / kCoil + s.coil; n.J[4] = kB / 12e3; n.J[5] = kB / 10e3;
        n.solve ([] (const double* u, double* i, double (&d)[5][5]) { npn<5> (u, i, d, 0, 1, 2); npn<5> (u, i, d, 1, 3, 4); });
        s.coil += (e - n.v[0]) * step / kCoil;
    }
    // the big capacitors take seconds to charge: long steps first, then the same voltages at the real one
    template <class N> static void land (N& n, const double (&v)[sizeof (N::v) / sizeof (double)])
    {
        std::copy (std::begin (v), std::end (v), n.v); for (size_t a = 0; a < sizeof (n.active) / sizeof (int); ++a) n.u[a] = v[n.active[a]];
        for (int c = 0; c < n.nc; ++c) { const auto& k = n.caps[c]; n.capJ[c] = k.G * (v[k.a] - (k.b >= 0 ? v[k.b] : 0.0)); }
    }
    void settle (Side& s)
    {
        const double step = 2e-3; recordNet (s, step); playNet (s, step); s.coil = 0.0;
        s.rec.guess ({ 0, 0.9, 10, 0.25, 16, 10, 2.8, 11.8, 2.2, 0, 0, 0 }); s.play.guess ({ 0, 1.2, 3, 0.6, 15, 13, 2.4, 0, 0 });
        for (int i = 0; i < 8000; ++i) { recordStep (s, 0.0, 0.0); playStep (s, 0.0, step); }
        double r[12], p[9]; std::copy (s.rec.v, s.rec.v + 12, r); std::copy (s.play.v, s.play.v + 9, p); s.coil = 0.0;
        recordNet (s, h); playNet (s, h); land (s.rec, r); land (s.play, p);
        for (int i = 0; i < 2000; ++i) { recordStep (s, 0.0, 0.0); playStep (s, 0.0, h); }
        s.rec0 = s.rec.get(); s.play0 = s.play.get();
    }

    inline double side (Side& s, double x, double put, double dp)
    {
        recordStep (s, x * levelNow, s.v2 * sustainNow * gPedal); const double head = s.rec.v[11], orig = s.rec.v[9];
        meter = std::max (meter * (1.0 - 5.0 / fs), std::abs (head)); double v = 0.0;
        if (deck.speed > 0.0)
        {
            const double lim = kOxide / (1.0 + 0.8 * par.wear); const double m = s.oxide.process (head / lim, par.magnetic) * lim; if (writes) s.tape.record (m, put);
            v = s.tape.play (deck.S, s.p) * dp * std::min (1.0, deck.speed / kSpeed);
        }
        v = s.gap.process (s.loss.process (v)); if (par.wear > 1e-3) v = s.wearLp.process (v);
        double e = (v - s.x1) * fs / (2.0 * kPi * 1000.0); s.x1 = v;                     // the head gives the rate of change
        e += s.noise.next() * par.hiss * par.hiss * 0.5 * (deck.speed > 0.0 ? 1.0 : 0.4);
        playStep (s, e * kLevel, h); s.v2 = s.play.v[8]; vDry = orig; vHead = head; vPlay = s.v2;
        return orig * gDry * mixD + s.v2 * gPedal * mixE;
    }

    Params par; bool first = true, writes = false;
    double fs = 96000.0, h = 1.0 / 96000.0, wearNow = -1.0, levelNow = 0.1, sustainNow = 0.0, rIn = 1e5, rSus = 22e3, meter = 0.0, gOrig = 0.1, gEcho = 0.1, mixD = 0.1, mixE = 0.1, gPedal = 1.0, gDry = 1.0, away = 7.0, lastPut = -1e9;
    echosuper::Deck deck; Side ch[2];
};
} // namespace decade
