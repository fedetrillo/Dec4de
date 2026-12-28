// CommanderAmp.h - C0MM4NDER: a German two-channel hybrid head of 1970 (silicon preamp, ECC81, four EL34),
// whole circuit, from the "Commander 2-0377, Ausgabe d, 27.1.70" schematic.
//
//   CHANNEL I    10k -> VOLUME 100k -> T100 (22k / 560 + 10k || 25u; BRIGHT puts 1u across the 560)
//                -> BASS 100k (47n / 470n) and TREBLE 100k (3n3 / 33n), passive -> T101 (33k / 1k2) -> 10k -> bus
//   CHANNEL II   the same up to T103 (33k / 270, bootstrapped bias), about five times louder. From there
//     vibrato    107k into a BF244B wired as a resistor to the 5V1 of a zener, half its drain signal on its gate
//                -> T112 (33k / 2k7) -> 10k -> bus. T110 (phase-shift oscillator, SPEED) moves the gate
//     reverb     180k / 4k7 -> the ECHO-HALL jack -> REVERB 100k -> 47k -> bus. The amp has no reverb of its own:
//                here a spring tank with the sensitivity and level of the data sheet (30 mV in, 1 V out) is plugged in
//   bus -> MASTER 100k -> T104 (22k, emitter bypassed through a trimmer) -> 6k8 -> BEAT (680p in series,
//                12k + 820p to ground) -> 100k, 33n -> V1
//   V1           ECC81 (220k), feedback from the speaker through 10k || 390p into its 820 ohm: about 15 dB
//   V2           ECC81 split-load inverter (18k / 18k)
//   4x EL34      two a side, 620 V on the plates, 355 V on the screens, -39 V fixed bias, 25 mA each
//   transformer  310 V rms per side and 120 W into 8 ohm at the same time: 20 : 1, 3k2 plate to plate, 4n7 + 4n7 across it
//
// The valve part, feedback loop included, is one network solved at once per sample; every transistor (Ebers-Moll)
// is solved with the network around it. The transistor rails are held at the printed voltages.
// The two channels reach the bus in opposite phase (two stages against three): Params::flip turns channel I over.
//
// Not on the drawing, chosen here: guitar source 10k; the trimmers (set for the printed signal levels); the
// supply's source resistance (300 ohm: what makes both of the data sheet's figures true, 120 W continuous and
// 200 W for a moment); primary inductance; speaker impedance curve; valve input capacitances; pot tapers.
#pragma once
#include "SportsmanAmp.h"
#include "SupremAmp.h"

namespace decade
{
namespace commander
{
    // A transistor inside a sportsman::Net whose first three sources and outputs are its base, collector and emitter.
    struct Bjt
    {
        double beta = 520.0, vbe = 0.6, vbc = -10.0, ib = 0.0, ic = 0.0;
        static constexpr double Is = 1.0e-14, Vt = 0.0259, betaR = 5.0;

        // junction voltages may only climb a few Vt per step once the diode conducts
        static inline double limit (double x, double old)
        {
            static constexpr double crit = 0.62;
            if (x > crit && std::abs (x - old) > 2.0 * Vt)
            {
                if (old > 0.0) { const double a = 1.0 + (x - old) / Vt; return a > 0.0 ? old + Vt * std::log (a) : crit; }
                return crit;
            }
            return x;
        }
        template <typename N> inline void solve (N& n)
        {
            n.j[0] = n.j[1] = n.j[2] = 0.0;
            const double b0 = n.out (0), be0 = b0 - n.out (2), bc0 = b0 - n.out (1);
            const auto& D = n.D;
            // vbe = be0 - zeb Ib - zec Ic, vbc = bc0 - zcb Ib - zcc Ic
            const double zeb = D[0][0] - D[0][2] - D[2][0] + D[2][2], zec = D[0][1] - D[0][2] - D[2][1] + D[2][2];
            const double zcb = D[0][0] - D[0][2] - D[1][0] + D[1][2], zcc = D[0][1] - D[0][2] - D[1][1] + D[1][2];
            double e = vbe, c = vbc;
            for (int it = 0; it < 30; ++it)
            {
                const double xe = e > -0.6 ? Is * std::exp (e * (1.0 / Vt)) : 0.0, xc = c > -0.6 ? Is * std::exp (c * (1.0 / Vt)) : 0.0;
                const double ge = xe / Vt, gc = xc / Vt;
                ic = xe - xc * (1.0 + 1.0 / betaR); ib = xe / beta + xc / betaR;
                const double ice = ge, icc = -gc * (1.0 + 1.0 / betaR), ibe = ge / beta, ibc = gc / betaR;
                const double f1 = e - be0 + zeb * ib + zec * ic, f2 = c - bc0 + zcb * ib + zcc * ic;
                const double a11 = 1.0 + zeb * ibe + zec * ice, a12 = zeb * ibc + zec * icc, a21 = zcb * ibe + zcc * ice, a22 = 1.0 + zcb * ibc + zcc * icc;
                const double det = 1.0 / (a11 * a22 - a12 * a21), de = (f1 * a22 - f2 * a12) * det, dc = (a11 * f2 - a21 * f1) * det;
                const double e1 = limit (e - de, e), c1 = limit (c - dc, c), me = e1 - e, mc = c1 - c;
                e = e1; c = c1;
                if (std::abs (me) < 2.0e-5 && std::abs (mc) < 2.0e-4)      // the currents follow the last step linearly
                {
                    ic += ice * me + icc * mc; ib += ibe * me + ibc * mc;
                    break;
                }
            }
            vbe = e; vbc = c;
            n.j[0] = -ib; n.j[1] = -ic; n.j[2] = ib + ic;
        }
    };

    // EL34, Koren with the screen current. Fitted to this amp's printed point: -39 V, 355 V, 620 V, 25 mA.
    struct Pent { double ip, is, dg, dp; };
    inline Pent el34 (double vg, double vs, double vp)
    {
        static constexpr double mu = 9.8, ex = 1.35, kg1 = 760.0, kg2 = 4200.0, kp = 60.0, kvb = 24.0;
        Pent r { 0, 0, 0, 0 };
        if (vs < 1.0) return r;
        const double a = kp * (1.0 / mu + vg / vs);
        if (a < -30.0) return r;
        double sig; const double L = fast::tables.softplus (a, sig);
        const double e1 = vs * L * (1.0 / kp), pw = fast::tables.p35 (e1), sat = 2.0 / kg1 * pw * e1;
        const double v = std::clamp (vp, 0.0, 5000.0), t = fast::tables.plate.at (v / (v + kvb) * 512.0);
        const double es = vs / mu + vg;
        r.ip = sat * t; r.dg = 2.0 * ex / kg1 * pw * sig * t; r.dp = vp > -3.0 ? sat * kvb / (kvb * kvb + v * v) : 0.0;
        r.is = (es > 0.0 ? es * std::sqrt (es) / kg2 : 0.0) + 0.35 * sat * (1.5707963 - t);
        return r;
    }
    // suprem::Net with a Newton step that is shortened as a whole when any voltage would jump too far: with 15 dB
    // of feedback round four valves, clamping each voltage by itself can chase its own tail for ever
    template <int N, int A, int NC> struct Loop : suprem::Net<N, A, NC>
    {
        double reach[A] {};
        double tolerance = 2e-3;
        template <typename Dev> inline void solve (Dev&& dev)
        {
            auto& t = *this;
            for (int c = 0; c < t.nc; ++c) { const auto& k = t.caps[c]; t.J[k.a] += t.capJ[c]; if (k.b >= 0) t.J[k.b] -= t.capJ[c]; }
            double u0[A], i[A], open[N];
            for (int r = 0; r < N; ++r) { double v = 0.0; for (int j = 0; j < N; ++j) v += t.Z[r][j] * t.J[j]; open[r] = v; }
            for (int a = 0; a < A; ++a) u0[a] = open[t.active[a]];
            for (int it = 0; it < 60; ++it)
            {
                double d[A][A] {}, K[A][A + 1], x[A];
                for (auto& q : i) q = 0.0;
                dev (t.u, i, d);
                for (int a = 0; a < A; ++a)
                {
                    double f = t.u[a] - u0[a]; auto& row = K[a];
                    for (int b = 0; b < A; ++b) row[b] = 0.0;
                    for (int c = 0; c < A; ++c) f += t.Zaa[a][c] * i[c];
                    row[A] = f;
                }
                for (int c = 0; c < A; ++c) for (int b = 0; b < A; ++b)      // most of d is empty
                    if (const double g = d[c][b]; g != 0.0) for (int a = 0; a < A; ++a) K[a][b] += t.Zaa[a][c] * g;
                for (int a = 0; a < A; ++a) K[a][a] += 1.0;
                for (int a = 0; a < A; ++a)
                {
                    int piv = a; for (int r = a + 1; r < A; ++r) if (std::abs (K[r][a]) > std::abs (K[piv][a])) piv = r;
                    if (piv != a) for (int c = a; c <= A; ++c) std::swap (K[a][c], K[piv][c]);
                    const double p = 1.0 / K[a][a];
                    for (int r = a + 1; r < A; ++r) { const double f = K[r][a] * p; for (int c = a + 1; c <= A; ++c) K[r][c] -= f * K[a][c]; }
                }
                double big = 0.0, mx = 0.0;
                for (int a = A - 1; a >= 0; --a)
                {
                    double v = K[a][A]; for (int c = a + 1; c < A; ++c) v -= K[a][c] * x[c]; x[a] = v / K[a][a];
                    big = std::max (big, std::abs (x[a]) / reach[a]); mx = std::max (mx, std::abs (x[a]));
                }
                const double k = big > 1.0 ? 1.0 / big : 1.0;
                for (int a = 0; a < A; ++a) t.u[a] -= k * x[a];
                if (mx < tolerance) { for (int a = 0; a < A; ++a) for (int b = 0; b < A; ++b) i[a] -= d[a][b] * x[b]; break; }
            }
            for (int r = 0; r < N; ++r) { double v = open[r]; for (int a = 0; a < A; ++a) v -= t.Z[r][t.active[a]] * i[a]; t.v[r] = v; }
            for (int c = 0; c < t.nc; ++c)
            {
                const auto& k = t.caps[c];
                const double vv = t.v[k.a] - (k.b >= 0 ? t.v[k.b] : 0.0);
                t.capJ[c] = k.trap ? 2.0 * k.G * vv - t.capJ[c] : k.G * vv;
            }
        }
    };
    static constexpr city::TubeModel ECC81 { 60.0, 1.35, 460.0, 300.0, 300.0 };
}

class CommanderAmp
{
public:
    struct Params
    {
        double vol1 = 0.5, treble1 = 0.5, bass1 = 0.5, vol2 = 0.5, treble2 = 0.5, bass2 = 0.5;     // travel 0..1
        double vibrato = 0.0, speed = 0.5, reverb = 0.0, master = 0.5;
        double syncHz = 0.0;                      // above 0: the DAW's tempo sets the vibrato rate, not SPEED
        bool in1 = false, in2 = true;             // which channels the guitar is plugged into
        bool bright1 = false, bright2 = false, beat = false, standby = false;
        bool flip = false;                        // turn channel I over
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        leak.setLowPass (fs, std::min (24000.0, 0.42 * fs), 0.6);      // what is left of the transformer's own capacitance
        tank.prepare (fs);
        const Params keep = cur;
        cur.reverb = cur.vibrato = 0.0; cur.standby = false;
        snapSwitches(); buildAll();
        s = State(); amp.guess ({ 2.2, 1.5, 150, 78, 80, 77, 272, -39, -39, -39, -39, 0 });
        run[0] = run[1] = kRun;
        // the transistor stages' large capacitors would take seconds: they get there with long steps first, then shorter ones
        for (double step = 0.03; ; step *= 0.4)
        {
            const double to = std::max (step, 1.0 / fs), k = h / to;      // at rest a capacitor's state goes with 1 / step
            for (double* q : { s.qf[0], s.qf[1] }) for (int i = 0; i < 9; ++i) q[i] *= k;
            for (auto& q : s.q1) q *= k;
            for (auto& q : s.q2) q *= k;
            for (auto& q : s.qv) q *= k;
            for (auto& q : s.qm) q *= k;
            for (auto& q : amp.capJ) q *= k;
            h = to; buildFront (0); buildFront (1); buildBus(); buildMaster(); buildPower();
            for (int i = 0; i < 150; ++i) { double out2; const double bus = channels (0.0, out2), g = master (bus); if (h < 2.5e-3) power (g); }
            if (to == 1.0 / fs) break;
        }
        for (int i = 0, n = (int) (0.02 * fs); i < n; ++i) process (0.0);
        cur = keep; setSpeed(); snapSwitches(); buildAll();
        idle = s; idleAmp = amp.get();
        reset();
    }

    void reset() { const double ph = s.phase; s = idle; s.phase = ph; amp.set (idleAmp); leak.reset(); tank.reset(); tail = 0; run[0] = run[1] = 0; eye = 0.0; }

    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (p.speed != o.speed || p.syncHz != o.syncHz) setSpeed();
        if (fs <= 0.0) return;
        const bool b1 = slide (rBright[0], p.bright1 ? 50.0 : 33e3), b2 = slide (rBright[1], p.bright2 ? 50.0 : 33e3);
        const bool bt = slide (rBeat, p.beat ? 1e7 : 50.0);
        if (b1 || p.vol1 != o.vol1 || p.treble1 != o.treble1 || p.bass1 != o.bass1) buildFront (0);
        if (b2 || p.vol2 != o.vol2 || p.treble2 != o.treble2 || p.bass2 != o.bass2) buildFront (1);
        if (p.master != o.master || p.reverb != o.reverb) buildBus();
        if (p.master != o.master || bt) buildMaster();
        depthGoal = gateSwing (p.vibrato);
    }

    // pull the vibrato towards a position in its cycle (0 = the loudest point), a bit per call
    void steerVibrato (double cycle, double amount)
    {
        const double d = cycle - s.phase;
        s.phase += amount * (d - std::round (d)); s.phase -= std::floor (s.phase);
    }

    // guitar volts in -> speaker volts out (8 ohm)
    inline double process (double vin)
    {
        double out2, bus = channels (vin, out2);
        // ---- the ECHO-HALL jack
        if (cur.reverb > 0.001) tail = (int) (5.0 * fs); else if (tail > 0) --tail;
        if (tail > 0)
        {
            const double w = kTank * tank.process (out2 * (4.7 / 184.7));
            bus += kHall * 3.0 * std::tanh (w * (1.0 / 3.0));             // the box runs out of steam at about 3 V
        }

        const double g = master (bus);
        const double spk = power (g);
        eye = std::max (spk * (1.0 / 44.0), eye * eyeFall);
        if (! std::isfinite (spk) || ! std::isfinite (s.B) || ! std::isfinite (bus)) { reset(); return 0.0; }
        return leak.process (spk);
    }

    struct Report { double B, S, C, c100, e100, c101, c102, c103, c104, c112, v1p, v1k, v2p, v2k, g1, i1, i2, node; };
    Report report() const
    {
        return { s.B, s.S, s.C, s.c1[0], s.e1[0], s.c101, s.c1[1], s.c103, s.c104, s.c112, amp.v[2], amp.v[0], amp.v[6], amp.v[4], amp.v[9], s.i1, s.i2, s.node };
    }
    double supply() const { return s.B; }
    double level() const { return eye; }                                  // the magic band: 1 = 120 W
    double vibratoRate() const { return rate; }
    double feedback = 1.0;                                                // for the tests

private:
    static constexpr double kB = 33.0;                                    // rail of T101, T103, T104
    static constexpr double kRb = 180e3 * 47e3 / 227e3;
    static constexpr double kFet = 1.1e-3, kPinch = 0.112, kSoft = 0.012; // A/V^2; R182 trimmed for the printed 50 mV
    static constexpr double kTrim = 560.0;                                // R142, for the printed 4 V
    static constexpr double kTank = 45.0;                                 // 30 mV in -> about 1 V back
    static constexpr double kTurns = 10.0, kBias = -39.0;                 // half primary : secondary
    static constexpr double kRaw = 650.0, kRsrc = 300.0, kScreen = 372.8;
    static constexpr int kRun = 60000;

    struct State
    {
        double qf[2][9] {}, q1[3] {}, q2[4] {}, qv[4] {}, qm[7] {};
        commander::Bjt t100[2], t101, t103, t112, t104 { 290.0 };
        double c1[2] {}, e1[2] {}, c101 = 0, c103 = 0, c104 = 0, c112 = 0, node = 0, ig = 0, phase = 0, depth = 0;
        double B = 620, S = 365, C = 350, is = 0.01, i1 = 0.05, i2 = 0.05;
        double iLm = 0, iLe = 0, vRes = 0, iLr = 0;
    } s, idle;

    // sources: base, collector, emitter, collector supply, base supply, input. Outputs: base, collector, emitter, out.
    sportsman::Net<16, 9, 6, 4> frontNet[2];
    sportsman::Net<8, 3, 6, 4> two1;
    sportsman::Net<8, 4, 6, 4> two2;
    sportsman::Net<8, 4, 6, 4> vib;
    sportsman::Net<11, 7, 7, 4> mst;             // plus V1's grid current
    commander::Loop<12, 8, 8> amp;                   // V1's cathode ... the speaker
    decltype (amp.get()) idleAmp;

    // a switch: its resistance slides over about 10 calls instead of jumping
    static bool slide (double& r, double goal)
    {
        if (r == goal) return false;
        const double k = goal > r ? 2.2 : 1.0 / 2.2;
        r = goal > r ? std::min (goal, r * k) : std::max (goal, r * k);
        return true;
    }
    void snapSwitches()
    {
        rBright[0] = cur.bright1 ? 50.0 : 33e3; rBright[1] = cur.bright2 ? 50.0 : 33e3; rBeat = cur.beat ? 1e7 : 50.0;
        depthGoal = s.depth = gateSwing (cur.vibrato);
    }
    void buildAll() { buildFront (0); buildFront (1); buildBus(); buildMaster(); buildPower(); eyeFall = std::exp (-h / 0.06); }

    static double par (double a, double b) { return a * b / (a + b); }

    // VOLUME, T100 / T102, tone controls, up to the 220n in front of the next base (which is there again, with its bias, in the next network)
    void buildFront (int c)
    {
        const double v = mahaffay::aTaper (c ? cur.vol2 : cur.vol1);
        const double t = std::clamp (c ? cur.treble2 : cur.treble1, 0.0, 1.0), b = std::clamp (c ? cur.bass2 : cur.bass1, 0.0, 1.0);
        auto& n = frontNet[c]; n.clear();
        // 0 pot top, 1 wiper, 2 bias, 3 base, 4 emitter, 5 foot of the 560, 6 collector, 7 after 1u, 8 / 9 / 10 bass pot, 11 output, 12 / 13 treble pot, 14 after 220n, 15 BRIGHT
        n.res (0, -1, 20e3); n.res (0, 1, 100e3 * (1 - v)); n.res (1, -1, 100e3 * v);
        n.res (2, -1, kRb); n.res (2, 3, 470.0); n.res (4, 5, 560.0); n.res (5, -1, 10e3); n.res (15, 5, rBright[c]);
        n.res (6, -1, 22e3); n.res (7, 8, 10e3); n.res (8, 9, 100e3 * (1 - b)); n.res (9, 10, 100e3 * b); n.res (10, -1, 1e3); n.res (9, 11, 10e3);
        n.res (12, 11, 100e3 * (1 - t)); n.res (11, 13, 100e3 * t);
        n.res (14, -1, 22e3 + (c ? 130e3 : 84e3));
        const typename std::remove_reference_t<decltype (n)>::Cap k[9] { { 1, 2, 0.22e-6 }, { 4, 15, 1e-6 }, { 5, -1, 25e-6 }, { 6, 7, 1e-6 }, { 8, 9, 47e-9 }, { 9, 10, 0.47e-6 }, { 7, 12, 3.3e-9 }, { 13, -1, 33e-9 }, { 11, 14, 0.22e-6 } };
        n.build (k, { 3, 6, 4, 6, 2, 0 }, { -1, -1, -1, -1, -1, -1 }, { 3, 6, 4, 11 }, h);
    }
    inline double front (int c, double vin)
    {
        auto& n = frontNet[c]; auto& t = s.t100[c];
        n.open (s.qf[c]); n.j[3] = 25.0 / 22e3; n.j[4] = 25.0 / 180e3; n.j[5] = vin / 20e3;
        t.solve (n);
        const double y = n.out (3); s.c1[c] = n.out (1); s.e1[c] = n.out (2);
        n.advance (s.qf[c]);
        return y;
    }
    // both channels with the vibrato -> the bus. out2: T103's collector, for the reverb
    inline double channels (double vin, double& out2)
    {
        double bus = 0.0; out2 = 0.0;
        // a channel with nothing plugged in rests, once it has settled
        for (int c = 0; c < 2; ++c) if (c == 0 ? cur.in1 : cur.in2) run[c] = kRun; else if (run[c] > 0) --run[c];

        // ---- channel I
        if (run[0] > 0)
        {
            const double x = front (0, cur.in1 ? (cur.flip ? -vin : vin) : 0.0);
            two1.open (s.q1); two1.j[3] = kB / 33e3; two1.j[4] = kB / 270e3; two1.j[5] = x * 1e3;
            s.t101.solve (two1); bus += two1.out (3); s.c101 = two1.out (1); two1.advance (s.q1);
        }
        // ---- channel II
        s.phase += h * rate; if (s.phase >= 1.0) s.phase -= 1.0;
        s.depth += (depthGoal - s.depth) * std::min (1.0, h * 60.0);
        if (run[1] > 0)
        {
            const double x = front (1, cur.in2 ? vin : 0.0);
            two2.open (s.q2); two2.j[3] = kB / 33e3; two2.j[4] = kB / 270e3; two2.j[5] = x * 1e3;
            s.t103.solve (two2); out2 = two2.out (3); s.c103 = two2.out (1); two2.advance (s.q2);

            // the FET: a resistor to ground set by its gate, a current source beyond its knee
            const double p = 6.283185307 * s.phase;
            const double x0 = (kPinch - s.depth * (std::cos (p) + 0.06 * std::cos (2.0 * p) - 0.06)) * (1.0 / kSoft);
            const double ov = kSoft * (x0 > 30.0 ? x0 : std::log1p (std::exp (x0)));
            static constexpr double Gs = 1.0 / 107e3, G0 = Gs + 1.0 / 1e6 + 1.0 / 600e3;
            const double i = out2 * Gs; double v = i / (G0 + 2.0 * kFet * ov);
            if (std::abs (v) > 2.0 * ov)       // G0 v + K (ov + v / 2)^2 = i
            {
                const double a = 0.25 * kFet, b = G0 + kFet * ov, c = kFet * ov * ov - std::abs (i);
                v = std::copysign ((-b + std::sqrt (std::max (0.0, b * b - 4.0 * a * c))) / (2.0 * a), i);
            }
            s.node = v;
            vib.open (s.qv); vib.j[3] = 25.0 / 33e3; vib.j[4] = 25.0 / 220e3; vib.j[5] = v * 1e3;
            s.t112.solve (vib); bus += vib.out (3); s.c112 = vib.out (1); vib.advance (s.qv);
        }
        return bus;
    }
    inline double master (double bus)
    {
        // ---- MASTER, T104, BEAT, V1's grid
        mst.open (s.qm); mst.j[3] = kB / 22e3; mst.j[4] = kB / 270e3; mst.j[5] = bus * gTop; mst.j[6] = -s.ig;
        s.t104.solve (mst);
        const double vk = amp.v[0];
        s.ig = sportsman::gridCurrent (mst.seen (3, 6), mst.D[3][6], vk); mst.j[6] = -s.ig;
        const double g = mst.out (3); s.c104 = mst.out (1);
        mst.advance (s.qm);
        return g;
    }
    // everything that meets on the bus: each source is worked out with the others as plain resistances, and they add up
    void buildBus()
    {
        const double m = mahaffay::aTaper (cur.master), r = std::clamp (cur.reverb, 0.0, 1.0);
        const double rm = 100e3 * (1 - m) + par (100e3 * m + 50.0, 62e3), rh = 47e3 + 100e3 * r * (1 - r), ch = 43e3, foot = par (par (ch, rh), rm);
        kHall = r * par (0.5 * ch, rm) / (rh + par (0.5 * ch, rm));
        {   // T101:  0 base, 1 emitter, 2 foot, 3 collector, 4 after 1u, 5 bus, 6 tone controls (driven), 7 after 220n
            auto& n = two1; n.clear();
            n.G[6][6] += 1e3; n.res (7, 0, 22e3); n.res (0, -1, 270e3); n.res (0, -1, 150e3); n.res (1, 2, 1.2e3); n.res (2, -1, 33e3);
            n.res (3, -1, 33e3); n.res (4, 5, 10e3); n.res (5, -1, foot);
            const typename std::remove_reference_t<decltype (n)>::Cap k[3] { { 2, -1, 5e-6 }, { 3, 4, 1e-6 }, { 6, 7, 0.22e-6 } };
            n.build (k, { 0, 3, 1, 3, 0, 6 }, { -1, -1, -1, -1, -1, -1 }, { 0, 3, 1, 5 }, h);
        }
        {   // T103:  0 base, 1 emitter, 2 foot, 3 collector, 4 after 1u, 5 bias (bootstrapped), 6 / 7 as above
            auto& n = two2; n.clear();
            n.G[6][6] += 1e3; n.res (7, 0, 22e3); n.res (0, 5, 82e3); n.res (5, -1, 270e3); n.res (5, -1, 150e3); n.res (1, 2, 270.0); n.res (2, -1, 33e3);
            n.res (3, -1, 33e3); n.res (4, -1, par (111e3, 184.7e3));
            const typename std::remove_reference_t<decltype (n)>::Cap k[4] { { 2, -1, 25e-6 }, { 3, 4, 1e-6 }, { 5, 1, 50e-6 }, { 6, 7, 0.22e-6 } };
            n.build (k, { 0, 3, 1, 3, 5, 6 }, { -1, -1, -1, -1, -1, -1 }, { 0, 3, 1, 4 }, h);
        }
        {   // T112:  0 FET node (driven), 1 base, 2 emitter, 3 foot, 4 collector, 5 after 1u, 6 bus, 7 bias (bootstrapped)
            auto& n = vib; n.clear();
            n.G[0][0] += 1e3; n.res (1, 7, 1e6); n.res (7, -1, 220e3); n.res (7, -1, 120e3); n.res (2, 3, 2.7e3); n.res (3, -1, 33e3);
            n.res (4, -1, 33e3); n.res (5, 6, 10e3); n.res (6, -1, foot);
            const typename std::remove_reference_t<decltype (n)>::Cap k[4] { { 0, 1, 47e-9 }, { 4, 5, 1e-6 }, { 7, 2, 25e-6 }, { 3, -1, 10e-6 } };
            n.build (k, { 1, 4, 2, 4, 7, 0 }, { -1, -1, -1, -1, -1, -1 }, { 1, 4, 2, 6 }, h);
        }
    }
    void buildMaster()
    {
        const double m = mahaffay::aTaper (cur.master), top = std::max (50.0, 100e3 * (1 - m));
        gTop = 1.0 / top;
        // 0 wiper, 1 base, 2 emitter, 3 collector, 4 after 1u, 5 the trimmer, 6 after 6k8, 7 inside the BEAT shunt, 8 after BEAT, 9 after 100k, 10 V1's grid
        auto& n = mst; n.clear();
        n.res (0, -1, top); n.res (0, -1, 100e3 * m); n.res (1, -1, 270e3); n.res (1, -1, 150e3); n.res (2, -1, 22e3); n.res (5, -1, kTrim);
        n.res (3, -1, 22e3); n.res (4, 6, 6.8e3); n.res (6, 8, rBeat); n.res (6, 7, 12e3 + 50.0 * 1e7 / rBeat); n.res (8, 9, 100e3); n.res (10, -1, 680e3);
        const typename std::remove_reference_t<decltype (n)>::Cap k[7] { { 0, 1, 1e-6 }, { 3, 4, 1e-6 }, { 2, 5, 10e-6 }, { 6, 8, 680e-12 }, { 7, -1, 820e-12 }, { 9, 10, 33e-9 }, { 10, -1, 90e-12 } };
        n.build (k, { 1, 3, 2, 3, 1, 0, 10 }, { -1, -1, -1, -1, -1, -1, -1 }, { 1, 3, 2, 10 }, h);
    }

    // 0 V1 cathode, 1 its bypassed foot, 2 V1 plate, 3 V2 grid, 4 V2 cathode, 5 under its 680, 6 V2 plate, 7 / 8 behind the coupling
    // capacitors (two and two in parallel), 9 / 10 EL34 grids, 11 speaker
    void buildPower()
    {
        auto& n = amp; int i = 0; for (int x : { 0, 2, 3, 4, 6, 9, 10, 11 }) n.active[i++] = x;
        i = 0; for (double x : { 5.0, 60.0, 40.0, 60.0, 60.0, 20.0, 20.0, 8.0 }) n.reach[i++] = x;
        n.nc = 0; n.begin (h);
        n.res (0, 1, 820.0); n.res (1, -1, 2.2e3); n.res (0, 11, 10e3 / std::max (feedback, 1e-6)); n.res (2, -1, 220e3); n.res (3, 5, 220e3);
        n.res (4, 5, 680.0); n.res (5, -1, 18e3); n.res (6, -1, 18e3); n.res (7, -1, 110e3); n.res (8, -1, 110e3); n.res (7, 9, 7.5e3); n.res (8, 10, 7.5e3);
        // the speaker: coil, lossy inductance, resonance (as history sources, see power())
        z1 = 1.0 / (1.0 / kRle + h / kLe); z2 = 1.0 / (1.0 / kRr + kCr / h + h / kLr); Gl = 1.0 / (kRe + z1 + z2);
        n.M[11][11] += Gl + h / kLm;
        n.cap (0, 11, 390e-12 * feedback); n.cap (1, -1, 100e-6); n.cap (2, 3, 0.1e-6); n.cap (6, 7, 0.2e-6); n.cap (5, 8, 0.2e-6);
        n.cap (9, -1, 60e-12); n.cap (10, -1, 60e-12); n.cap (11, -1, 2.35e-9 * 4.0 * kTurns * kTurns);
        n.build();
    }
    static constexpr double kRe = 6.8, kLe = 0.6e-3, kRle = 24.0, kRr = 26.0, kCr = 230e-6, kLr = 20e-3, kLm = 60e-3;

    inline double power (double vg)
    {
        using namespace commander;
        auto& n = amp;
        const double h1 = -s.iLe * z1, h2 = (kCr / h * s.vRes - s.iLr) * z2, Vh = h1 + h2;
        n.start(); n.J[2] += s.C / 220e3; n.J[6] += s.C / 18e3; n.J[7] += kBias / 110e3; n.J[8] += kBias / 110e3; n.J[11] += Vh * Gl - s.iLm;
        const double B = s.B, Vs = s.S - 820.0 * s.is;
        double i1 = 0, i2 = 0, is = 0;
        n.solve ([&] (const double* u, double* i, double (&d)[8][8])
        {
            // active: 0 k1, 1 p1, 2 g2, 3 k2, 4 p2, 5 G1, 6 G2, 7 speaker
            double gg, gp, dg;
            const double a = mahaffay::korenD (ECC81, vg - kShift - u[0], u[1] - u[0], gg, gp);
            i[1] += a; d[1][1] += gp; d[1][0] -= gg + gp;
            i[0] -= a; d[0][1] -= gp; d[0][0] += gg + gp;
            const double b = mahaffay::korenD (ECC81, u[2] - u[3], u[4] - u[3], gg, gp), g = mahaffay::gridD (u[2] - u[3], dg);
            i[4] += b; d[4][4] += gp; d[4][2] += gg; d[4][3] -= gg + gp;
            i[2] += g; d[2][2] += dg; d[2][3] -= dg;
            i[3] -= b + g; d[3][4] -= gp; d[3][2] -= gg + dg; d[3][3] += gg + gp + dg;
            i[5] += 2.0 * mahaffay::gridD (u[5], dg); d[5][5] += 2.0 * dg;
            i[6] += 2.0 * mahaffay::gridD (u[6], dg); d[6][6] += 2.0 * dg;
            const Pent p = el34 (u[5], Vs, B - kTurns * u[7]), q = el34 (u[6], Vs, B + kTurns * u[7]);
            i1 = 2.0 * p.ip; i2 = 2.0 * q.ip; is = p.is + q.is;
            i[7] -= kTurns * (i1 - i2); d[7][5] -= 2.0 * kTurns * p.dg; d[7][6] += 2.0 * kTurns * q.dg; d[7][7] += 2.0 * kTurns * kTurns * (p.dp + q.dp);
        });
        const double spk = n.v[11];
        s.i1 = i1; s.i2 = i2; s.is += 0.5 * (is - s.is);
        const double il = (spk - Vh) * Gl;
        s.iLe += h / kLe * (il * z1 + h1); s.vRes = il * z2 + h2; s.iLr += h / kLr * s.vRes; s.iLm += h / kLm * spk;

        // supply: a stacked bridge. The screens hang from its lower half, which sags half as much as the plates do
        const double on = cur.standby ? 0.0 : 1.0;
        s.B += h / 60e-6 * (on * std::max (0.0, (kRaw - s.B) / kRsrc) - i1 - i2 - 0.3e-3);
        const double iS = on * std::max (0.0, (kScreen - 0.5 * std::max (0.0, 620.0 - s.B) * on - s.S) / 250.0), iC = (s.S - s.C) / 1e3;
        s.S += h / 100e-6 * (iS - 2.0 * s.is - iC - s.S * 1e-5);
        s.C += h / 50e-6 * (iC - (s.C - n.v[2]) / 220e3 - (s.C - n.v[6]) / 18e3 - 9.7e-3);     // 9.7 mA: the magic eye and the rest
        return spk;
    }

    // SPEED: where the three-section network of T110 turns the phase over (220k, 22k + 250k, the base's 35k; 3x 0.1u)
    void setSpeed()
    {
        if (cur.syncHz > 0.0) { rate = cur.syncHz; return; }
        const double R1 = 220e3, R2 = 22e3 + 250e3 * (1.0 - std::clamp (cur.speed, 0.0, 1.0)), R3 = 35e3, C = 0.1e-6;
        const double a = 1.0 / R1, b = 1.0 / R2, c = 1.0 / R3;
        rate = std::sqrt (a * b * c / (a + 2.0 * b + 3.0 * c)) / (6.283185307 * C);      // 3.5 ... 9 Hz
    }

    // VIBRATO: what the pot leaves on the FET's gate. 8.5 V peak through 780k, the wiper loaded with 10k
    static double gateSwing (double k)
    {
        const double a = 100e3 * mahaffay::aTaper (k), w = a > 0.0 ? par (a, 10e3) : 0.0;
        return 8.5 * w / (780e3 + 100e3 - a + w);
    }

    static constexpr double kShift = 0.5;           // contact potential of V1, for the printed 150 V on its plate
    double fs = 0.0, h = 1.0 / 96000.0, rate = 5.0, depthGoal = 0.0, eye = 0.0, eyeFall = 0.999, kHall = 0.0, gTop = 1e-3;
    double rBright[2] { 33e3, 33e3 }, rBeat = 50.0, z1 = 0, z2 = 0, Gl = 0;
    int tail = 0, run[2] {};
    Params cur;
    Biquad leak;
    SpringTank tank;
};
} // namespace decade
