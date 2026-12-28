// CameranoAmp.h - C4MER4N0: an Italian all-transistor 2x12" combo of 1967 (germanium and early silicon), whole circuit,
// from the "TR-60-S, A2/256, 8-3-67" schematic.
//
//   Both inputs   jack 2: 22k straight in; jack 1: 82k into the 22k that the empty jack 2 grounds (about 12 dB less)
//   CHANNEL I     TR1 follower -> VOLUME 10k -> TR2 (15k / 150, a germanium SFT337)
//                 NORMAL: 82k -> second VOLUME 10k, on the same shaft -> 10k -> bus
//                 ORGAN:  the BASS / MEDIUM / TREBLE tabs instead of the 82k, any number of them, off = silence
//     reverb      from TR2, whatever the VOLUME's second half does: driver -> spring tank -> TR9 -> REVERB 25k on the bus
//   CHANNEL II    TR15 follower -> VOLUME 10k -> TR16 (15k / 330) -> TREBLE and BASS, passive -> bus. No reverb: as drawn
//   tremolo       each channel can go through it on its way to the bus: 15k -> TR3, whose bias rides on the oscillator
//                 (TR5, three 1 uF phase-shift sections, 3 to 8 Hz) through DEPTH (10k, unlabelled on the drawing)
//                 and the follower TR4 -> 100n, 100n -> 33k -> bus, which also thins the lows out
//   bus           TR10 with 120k from collector to base: the bus is its virtual earth
//   power         TR11 -> TR12 (2N3055, class A, 190 mA) -> driver transformer -> two more 2N3055, 1000 uF, 4 ohm.
//                 The speaker comes back to TR11's emitter: 3k9 (|| 2n2) over 22 ohm, about 40 dB from TR11's base
//
// All the small transistors are PNP. Their networks are solved upside down (every voltage with its sign turned), so
// that the same NPN equations serve; the output of each keeps that sign until TR10, whose collector feeds the power
// stage the right way up. TR11, TR12, the transformer and both output transistors are one network, solved at once.
// The low-voltage rails are held at the printed voltages; the 59 V one sags.
//
// Not on the drawing, chosen here: guitar source 10k; transistor gains and saturation currents (for the printed
// voltages); the driver transformer (5 : 1 + 1, 0.8 H: about the printed sensitivity); R723 / R724, "factory selected" (for about 40 mA at rest); the
// sensitivity of the tank (for the printed 9 mV); the supply's source resistance; speaker impedance curve. C107 is
// read as 10n (the print looks like "110n", which would not be a MEDIUM), C708 as 270p, R714 as 3k9,
// R709 as 22 ohm (what follows it looks like a revision mark, as on C708; its 500 uF fits that value).
#pragma once
#include "SportsmanAmp.h"

namespace decade
{
namespace camerano
{
    // Ebers-Moll transistor inside a sportsman::Net whose first three sources and outputs are its base, collector and emitter
    struct Bjt
    {
        double Is, beta, vbe, vbc = -5.0, ib = 0.0, ic = 0.0;
        static constexpr double Vt = 0.0259, betaR = 4.0;
        double crit;
        Bjt (double is, double b) : Is (is), beta (b), vbe (Vt * std::log (5e-4 / is)), crit (Vt * std::log (Vt / (1.41421 * is))) {}

        // junction voltages may only climb a few Vt per step once the diode conducts
        static inline double limit (double x, double old, double crit)
        {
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
            const double zeb = D[0][0] - D[0][2] - D[2][0] + D[2][2], zec = D[0][1] - D[0][2] - D[2][1] + D[2][2];
            const double zcb = D[0][0] - D[0][2] - D[1][0] + D[1][2], zcc = D[0][1] - D[0][2] - D[1][1] + D[1][2];
            double e = vbe, c = vbc;
            for (int it = 0; it < 30; ++it)
            {
                const double ee = std::exp (std::max (e, -1.0) * (1.0 / Vt)), ec = std::exp (std::max (c, -1.0) * (1.0 / Vt));
                const double xe = Is * (ee - 1.0), xc = Is * (ec - 1.0), ge = Is * ee / Vt, gc = Is * ec / Vt;
                ic = xe - xc * (1.0 + 1.0 / betaR); ib = xe / beta + xc / betaR;
                const double icc = -gc * (1.0 + 1.0 / betaR), ibe = ge / beta, ibc = gc / betaR;
                const double f1 = e - be0 + zeb * ib + zec * ic, f2 = c - bc0 + zcb * ib + zcc * ic;
                const double a11 = 1.0 + zeb * ibe + zec * ge, a12 = zeb * ibc + zec * icc, a21 = zcb * ibe + zcc * ge, a22 = 1.0 + zcb * ibc + zcc * icc;
                const double det = 1.0 / (a11 * a22 - a12 * a21), de = (f1 * a22 - f2 * a12) * det, dc = (a11 * f2 - a21 * f1) * det;
                const double e1 = limit (e - de, e, crit), c1 = limit (c - dc, c, crit), me = e1 - e, mc = c1 - c;
                e = e1; c = c1;
                if (std::abs (me) < 2.0e-5 && std::abs (mc) < 2.0e-4)      // the currents follow the last step linearly
                {
                    ic += ge * me + icc * mc; ib += ibe * me + ibc * mc;
                    break;
                }
            }
            vbe = e; vbc = c;
            n.j[0] = -ib; n.j[1] = -ic; n.j[2] = ib + ic;
        }
    };
    static constexpr double kSi = 1.0e-14, kGe = 1.5e-6;

    // An output 2N3055 with its base circuit and its 0.51 ohm: emitter current against the open base drive, far from saturation
    struct OutputTable
    {
        static constexpr int kN = 2048; static constexpr double lo = -0.5, step = 0.005, Rb = 5.5, Re = 0.51;
        double g[kN + 1], b[kN + 1];
        static double beta (double i) { return 60.0 / (1.0 + i / 5.0); }
        OutputTable()
        {
            for (int k = 0; k <= kN; ++k)
            {
                const double w = lo + step * k; double a = -30.0, c = 3.0;      // ln of the current
                for (int it = 0; it < 60; ++it)
                {
                    const double m = 0.5 * (a + c), i = std::exp (m);
                    (0.0259 * (m - std::log (1.0e-11)) + i * Re + i / beta (i) * Rb > w ? c : a) = m;
                }
                g[k] = std::exp (0.5 * (a + c)); b[k] = g[k] / beta (g[k]);
            }
        }
        // room: volts from the rail to the output, which the current cannot use up
        inline void at (double w, double room, double& i, double& dw, double& dr, double& ib, double& dib) const
        {
            const double x = std::min (kN - 0.001, std::max (0.0, (w - lo) * (1.0 / step))); const int k = (int) x; const double f = x - k;
            const double i0 = g[k] + f * (g[k + 1] - g[k]), d0 = (g[k + 1] - g[k]) * (1.0 / step);
            const double b0 = b[k] + f * (b[k + 1] - b[k]), db = (b[k + 1] - b[k]) * (1.0 / step);
            static constexpr double Gs = 1.0 / (Re + 0.2);
            const double x0 = room - 0.15, sq = std::sqrt (x0 * x0 + 0.04), s = 0.5 * Gs * (x0 + sq) + 1e-6, q = i0 / s, q4 = q * q * q * q, r = 1.0 / std::sqrt (std::sqrt (1.0 + q4)), r5 = r / (1.0 + q4);
            i = i0 * r; dw = d0 * r5; dr = q4 * q * r5 * 0.5 * Gs * (1.0 + x0 / sq);
            ib = b0 + (i0 - i) * (Re / Rb); dib = db + (d0 - dw) * (Re / Rb);        // a saturated one draws more base current
        }
    };
    inline const OutputTable& outputs() { static const OutputTable t; return t; }
}

class CameranoAmp
{
public:
    struct Params
    {
        double vol1 = 0.5, vol2 = 0.5, treble = 0.5, bass = 0.5, reverb = 0.3, speed = 0.5, depth = 0.5;     // travel 0..1
        double syncHz = 0.0;                       // above 0: the DAW's tempo sets the tremolo rate, not SPEED
        bool in1 = true, in2 = false;              // which channels the guitar is plugged into
        bool low1 = false, low2 = false;           // jack 1 (82k) instead of jack 2 (22k)
        bool organ = false, tabBass = true, tabMedium = true, tabTreble = true;
        bool trem1 = false, trem2 = false;         // which channels go through the tremolo
        bool tremPedal = true, reverbPedal = true; // the footswitch, T and R
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        tank.prepare (fs); camerano::outputs();
        const Params keep = cur;
        snapSwitches(); s = State(); run[0] = run[1] = runT = kRun;
        // the large capacitors would take seconds: they get there with long steps first, then shorter ones
        for (double step = 0.03; ; step *= 0.4)
        {
            const double to = std::max (step, 1.0 / fs), k = h / to;      // at rest a capacitor's state goes with 1 / step
            for (auto* q : { s.qi[0], s.qi[1] }) for (int i = 0; i < 2; ++i) q[i] *= k;
            for (auto& q : s.q1) q *= k;
            for (auto& q : s.q2) q *= k;
            for (auto& q : s.qt) q *= k;
            for (auto& q : s.qb) q *= k;
            h = to; buildAll();
            for (int i = 0; i < 150; ++i) { double rv; const double bus = channels (0.0, rv); preamp (bus); }
            if (to == 1.0 / fs) break;
        }
        warm = 40.0; for (int i = 0, n = (int) (0.35 * fs); i < n; ++i) power (s.ic10); warm = 1.0;      // its slow ones run faster here
        for (int i = 0, n = (int) (0.1 * fs); i < n; ++i) process (0.0);
        cur = keep;
        idle = s; reset();
    }

    void reset() { const double ph = s.phase; s = idle; s.phase = ph; tank.reset(); tail = 0; run[0] = run[1] = runT = 0; eye = 0.0; }

    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (p.speed != o.speed || p.syncHz != o.syncHz) setSpeed();
        if (fs <= 0.0) return;
        bool a = slide (rNorm, p.organ ? kOff : 82e3), b = false, r = false;
        const bool t[3] { p.tabBass, p.tabMedium, p.tabTreble };
        for (int i = 0; i < 3; ++i) a = slide (rTab[i], p.organ && t[i] ? 50.0 : kOff) || a;
        for (int c = 0; c < 2; ++c) if (slide (rPad[c], (c ? p.low2 : p.low1) ? 1.0 : 0.0, 0.15)) buildInput (c);
        r = slide (route[0], p.trem1 ? 1.0 : 0.0, 0.12); r = slide (route[1], p.trem2 ? 1.0 : 0.0, 0.12) || r;
        a = a || r || p.vol1 != o.vol1; b = r || p.vol2 != o.vol2 || p.treble != o.treble || p.bass != o.bass;
        if (a) build1();
        if (b) build2();
        if (p.reverb != o.reverb || r) buildBus();
    }

    // pull the tremolo towards a position in its cycle (0 = the loudest point), a bit per call
    void steerTremolo (double cycle, double amount)
    {
        const double d = cycle + kLoudest - s.phase;
        s.phase += amount * (d - std::round (d)); s.phase -= std::floor (s.phase);
    }

    // guitar volts in -> speaker volts out (two 8 ohm in parallel)
    inline double process (double vin)
    {
        double rv; double bus = channels (-vin, rv);
        // ---- reverb: driver, springs, TR9 (5k6 / 2k2), 100n / 33k, 22n, 2k7 into the pot's wiper
        const bool wet = cur.reverb > 0.001 && cur.reverbPedal;
        if (wet) tail = (int) (5.0 * fs); else if (tail > 0) --tail;
        muteRv += ((cur.reverbPedal ? 1.0 : 0.0) - muteRv) * std::min (1.0, h * 200.0);
        if (tail > 0)
        {
            // TR6 stands at 25 mA and runs out at about 3.5 V on TR2's collector
            const double w = kTank * tank.process (3.5 * std::tanh (rv * (1.0 / 0.344 / 3.5))) * 2.2;
            s.rv1 += (w - s.rv1) * std::min (1.0, h / (0.1e-6 * 33e3)); const double x = w - s.rv1;
            const double y = (x - s.rv2) / (kRvR + h / 22e-9); s.rv2 += h / 22e-9 * y;
            bus += muteRv * y * kRvTo;
        }
        preamp (bus);
        const double spk = power (s.ic10);
        eye = std::max (std::abs (spk) * (1.0 / 22.0), eye * (1.0 - h * 12.0));
        if (! std::isfinite (spk) || ! std::isfinite (s.B) || ! std::isfinite (bus)) { reset(); return 0.0; }
        return spk;
    }

    struct Report { double e1, e2, c2, e16, c16, e3, x, e4, e10, c10, e11, c11, b12, e12, c12, mid, B, idle, i12, n1; };
    Report report() const
    {
        return { -s.eIn[0], -s.e2, -s.c2, -s.e16, -s.c16, -s.e3, s.X, s.ve4, -s.e10, -s.c10, s.u[1], s.u[2] - s.vq, s.u[2], s.ve12, s.u[3], s.u[4], s.B, s.i13, s.ic12, s.n1 };
    }
    double supply() const { return s.B; }
    double level() const { return eye; }                 // 1 = as far as the output stage goes
    double tremoloRate() const { return rate; }
    double cycle() const { return s.phase; }             // of the tremolo's oscillator
    int worst = 0;                                       // most Newton steps a sample has needed
    double feedback = 1.0;                               // for the tests

private:
    static constexpr double E = 23.0, E1 = 9.7, kOff = 1e8, kLoudest = 0.56;
    static constexpr double Z1 = 11e3, Z2 = 15e3, Zbus = 3.0e3, Ztrem = 15.8e3;   // what the channels see of each other and of TR10 / TR3
    static constexpr double kTank = 0.0122;
    static constexpr int kRun = 60000;

    struct State
    {
        double qi[2][2] {}, q1[9] {}, q2[8] {}, qt[4] {}, qb[4] {};
        camerano::Bjt tIn[2] { { camerano::kSi, 250.0 }, { camerano::kSi, 250.0 } }, t2 { camerano::kGe, 90.0 }, t16 { camerano::kGe, 90.0 },
                    t3 { camerano::kSi, 250.0 }, t10 { camerano::kSi, 250.0 };
        double eIn[2] {}, e2 = 0, c2 = 0, e16 = 0, c16 = 0, e3 = 0, e10 = 0, c10 = 0, ic10 = 0.44e-3, n1 = 0;
        double vb4 = 4.0, X = 4.0, ve4 = 4.0, phase = 0.5, lfoOn = 1.0, depth = 0.5, rv1 = 0, rv2 = 0;
        // the power stage: node voltages, slow capacitors
        double u[5] { 10.8, 11.0, 9.1, 30.0, 29.5 };     // TR11 base, its emitter, TR12 base, its collector, the output's middle point
        double va = -7.2, vq = 3.7, vf = 11.0, vfb = -18.0, vw = 30.0, ve12 = 8.5, vo = 29.5, B = 59.0, iLp = 0.19, i13 = 0.04, ic12 = 0.18;
        double be11 = 0.2, be12 = 0.6, bc11 = -5.0, bc12 = -20.0, vPre = 0, vMil = -21.0, vCf = 0;
        double iLe = 0, vRes = 0, iLr = 0;
    } s, idle;

    // sources: base, collector, emitter, base supply, emitter supply, input. Outputs: base, collector, emitter, ...
    sportsman::Net<5, 2, 6, 4> inNet[2];
    sportsman::Net<19, 9, 6, 5> net1;
    sportsman::Net<14, 8, 6, 4> net2;
    sportsman::Net<6, 4, 7, 4> tNet;
    sportsman::Net<6, 4, 6, 3> bNet;

    // a switch: its resistance slides over about 10 calls instead of jumping
    static bool slide (double& r, double goal)
    {
        if (r == goal) return false;
        const double k = goal > r ? 4.0 : 0.25;
        r = goal > r ? std::min (goal, r * k) : std::max (goal, r * k);
        return true;
    }
    static bool slide (double& r, double goal, double step)
    {
        if (r == goal) return false;
        r = goal > r ? std::min (goal, r + step) : std::max (goal, r - step);
        return true;
    }
    void snapSwitches()
    {
        rNorm = cur.organ ? kOff : 82e3;
        rTab[0] = cur.organ && cur.tabBass ? 50.0 : kOff; rTab[1] = cur.organ && cur.tabMedium ? 50.0 : kOff; rTab[2] = cur.organ && cur.tabTreble ? 50.0 : kOff;
        rPad[0] = cur.low1 ? 1.0 : 0.0; rPad[1] = cur.low2 ? 1.0 : 0.0; route[0] = cur.trem1 ? 1.0 : 0.0; route[1] = cur.trem2 ? 1.0 : 0.0;
        s.depth = cur.depth; muteRv = cur.reverbPedal ? 1.0 : 0.0; setSpeed();
    }
    void buildAll() { buildInput (0); buildInput (1); build1(); build2(); buildBus(); buildTrem(); buildPower(); }
    static double par (double a, double b) { return a * b / (a + b); }

    // the jacks and the follower. 0 behind the jack, 1 base, 2 emitter, 3 after 5u, 4 collector (ground)
    void buildInput (int c)
    {
        auto& n = inNet[c]; n.clear();
        const double g2 = 1.0 / 32e3, g1 = 1.0 / 92e3, k = rPad[c];
        n.G[0][0] += (1.0 - k) * g2 + k * (g1 + 1.0 / 22e3); gJack[c] = (1.0 - k) * g2 + k * g1;
        n.res (1, -1, par (1e6, 470e3)); n.res (2, -1, 10e3); n.res (3, -1, 10e3); n.res (4, -1, 50.0);
        const typename std::remove_reference_t<decltype (n)>::Cap k2[2] { { 0, 1, 0.1e-6 }, { 2, 3, 5e-6 } };
        n.build (k2, { 1, 4, 2, 1, 2, 0 }, { -1, -1, -1, -1, -1, -1 }, { 1, 4, 2, 3 }, h);
    }
    // what a channel works into: the bus, or the tremolo's 15k, next to the other channel
    double load (int c) const
    {
        const double other = c ? Z1 : Z2, r = route[c], o = route[1 - c];
        return (1.0 - r) * (1.0 / Zbus + (1.0 - o) / other) + r * (1.0 / Ztrem + o / other);
    }
    void build1()
    {
        // 0 VOLUME top, 1 wiper, 2 base, 3 emitter, 4 foot, 5 collector, 6 after 5u, 7 after 12k, 8 reverb driver's base, 9 / 10 second VOLUME, 11 load,
        // 12 bass and medium tabs, 13 bass, 14 / 15 medium, 16 treble, 17 its input, 18 its output
        const double v = std::max (1e-4, mahaffay::aTaper (cur.vol1)), R = 10e3;
        auto& n = net1; n.clear();
        n.G[0][0] += 1.0 / 120.0; n.res (0, 1, R * (1 - v)); n.res (1, -1, R * v);
        n.res (2, -1, 33e3); n.res (2, -1, 270e3); n.res (3, 4, 150.0); n.res (4, -1, 3.3e3); n.res (5, -1, 15e3);
        n.res (6, -1, 68e3); n.res (6, 7, 12e3); n.res (8, -1, par (6.8e3, 82e3));
        n.res (6, 9, rNorm); n.res (9, 10, R * (1 - v)); n.res (10, -1, R * v); n.res (10, 11, 10e3); n.G[11][11] += load (0);
        n.res (6, 12, 22e3); n.res (12, 13, 15e3 + rTab[0]); n.res (13, -1, 100e3); n.res (13, 9, 100e3 + rTab[0]);
        n.res (12, 14, rTab[1]); n.res (15, -1, 22e3); n.res (15, 9, 39e3 + rTab[1]);
        n.res (6, 17, rTab[2]); n.res (16, -1, 12e3); n.res (18, 9, rTab[2]);
        const typename std::remove_reference_t<decltype (n)>::Cap k[9] { { 1, 2, 5e-6 }, { 4, -1, 50e-6 }, { 5, 6, 5e-6 }, { 7, 8, 100e-9 }, { 13, -1, 33e-9 },
                                                                          { 14, 15, 10e-9 }, { 17, 16, 4.7e-9 }, { 16, 18, 4.7e-9 }, { 5, -1, 47e-12 } };
        n.build (k, { 2, 5, 3, 2, 4, 0 }, { -1, -1, -1, -1, -1, -1 }, { 2, 5, 3, 11, 8 }, h);
    }
    void build2()
    {
        // 0 VOLUME top, 1 wiper, 2 base, 3 emitter, 4 foot, 5 collector, 6 TREBLE wiper, 7 its top, 8 after 1n8, 9 its bottom, 10 BASS wiper, 11 top, 12 bottom, 13 load
        const double v = std::max (1e-4, std::clamp (cur.vol2, 0.0, 1.0)), t = mahaffay::aTaper (cur.treble), b = mahaffay::aTaper (cur.bass);      // log pots: flat is one tenth up
        auto& n = net2; n.clear();
        n.G[0][0] += 1.0 / 120.0; n.res (0, 1, 10e3 * (1 - v)); n.res (1, -1, 10e3 * v);
        n.res (2, -1, 33e3); n.res (2, -1, 270e3); n.res (3, 4, 330.0); n.res (4, -1, 3.3e3); n.res (5, -1, 15e3);
        n.res (7, 6, 50e3 * (1 - t)); n.res (6, 9, 50e3 * t); n.res (8, 13, 22e3);
        n.res (6, 10, 22e3); n.res (11, 10, 50e3 * (1 - b)); n.res (10, 12, 50e3 * b); n.res (12, -1, 18e3); n.res (11, 13, 22e3); n.G[13][13] += load (1);
        const typename std::remove_reference_t<decltype (n)>::Cap k[8] { { 1, 2, 5e-6 }, { 4, -1, 50e-6 }, { 5, 6, 5e-6 }, { 7, 8, 1.8e-9 }, { 9, -1, 33e-9 }, { 11, 10, 15e-9 }, { 10, 12, 47e-9 }, { 5, -1, 47e-12 } };
        n.build (k, { 2, 5, 3, 2, 4, 0 }, { -1, -1, -1, -1, -1, -1 }, { 2, 5, 3, 13 }, h);
    }
    void buildTrem()
    {
        // 0 after the 15k, 1 base, 2 emitter, 3 collector, 4 between the two 100n, 5 the 33k's end
        auto& n = tNet; n.clear();
        n.res (0, -1, 47e3); n.res (0, -1, 21e3); n.res (1, -1, 10e3); n.res (1, 3, par (82e3, 220e3)); n.res (2, -1, 4.7e3); n.res (3, -1, 6.8e3);
        n.res (4, -1, 6.8e3); n.res (5, -1, 33e3 + 2.5e3);
        const typename std::remove_reference_t<decltype (n)>::Cap k[4] { { 0, 1, 0.82e-6 }, { 2, -1, 100e-6 }, { 3, 4, 0.1e-6 }, { 4, 5, 0.1e-6 } };
        n.build (k, { 1, 3, 2, 1, 2, 3, 0 }, { -1, -1, -1, -1, -1, -1, -1 }, { 1, 3, 2, 5 }, h);
    }
    // TR10. Everything on the bus comes in as a current
    void buildBus()
    {
        const double r = std::clamp (cur.reverb, 0.0, 1.0), a = 25e3 * (1.0 - r) + Zbus, b = 25e3 * r + 1.0;
        kRvR = 5.6e3 + 2.7e3 + par (a, b); kRvTo = b / (a + b);
        // 0 bus, 1 base, 2 emitter, 3 foot, 4 collector, 5 TR11's base circuit
        auto& n = bNet; n.clear();
        n.res (0, -1, 25e3); n.G[0][0] += (1.0 - route[0]) / Z1 + (1.0 - route[1]) / Z2 + 1.0 / 35e3;
        n.res (1, -1, 270e3); n.res (1, 4, 120e3); n.res (2, 3, 68.0); n.res (3, -1, 27e3); n.res (4, -1, 8.2e3); n.res (5, -1, par (22e3, 18e3));
        const typename std::remove_reference_t<decltype (n)>::Cap k[4] { { 0, 1, 5e-6 }, { 3, -1, 50e-6 }, { 1, 4, 270e-12 }, { 4, 5, 10e-6 } };
        n.build (k, { 1, 4, 2, 1, 3, 0 }, { -1, -1, -1, -1, -1, -1 }, { 1, 4, 2 }, h);
    }

    // both channels and the tremolo -> the current into the bus (upside down). rv: the reverb driver's base
    inline double channels (double vin, double& rv)
    {
        double bus = 0.0, trem = 0.0; rv = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            // a channel with nothing plugged in rests, once it has settled
            const bool in = c == 0 ? cur.in1 : cur.in2;
            if (in) run[c] = kRun; else if (run[c] > 0) --run[c]; else continue;
            auto& n = inNet[c];
            n.open (s.qi[c]); n.j[3] = -E1 / 1e6; n.j[4] = -E1 / 10e3; n.j[5] = in ? vin * gJack[c] : 0.0;
            s.tIn[c].solve (n); s.eIn[c] = n.out (2); const double x = n.out (3); n.advance (s.qi[c]);
            double y;
            if (c == 0)
            {
                net1.open (s.q1); net1.j[3] = -E / 33e3; net1.j[4] = -E / 3.3e3; net1.j[5] = x / 120.0;
                s.t2.solve (net1); s.c2 = net1.out (1); s.e2 = net1.out (2); y = net1.out (3); rv = net1.out (4); net1.advance (s.q1);
            }
            else
            {
                net2.open (s.q2); net2.j[3] = -E / 33e3; net2.j[4] = -E / 3.3e3; net2.j[5] = x / 120.0;
                s.t16.solve (net2); s.c16 = net2.out (1); s.e16 = net2.out (2); y = net2.out (3); net2.advance (s.q2);
            }
            // Thevenin -> Norton: the bus network carries the channel's own impedance again
            bus += (1.0 - route[c]) * y * (1.0 / Zbus + 1.0 / (c ? Z2 : Z1)); trem += route[c] * y / Ztrem;
        }
        // ---- tremolo
        s.phase += h * rate; if (s.phase >= 1.0) s.phase -= 1.0;
        const bool on = cur.trem1 || cur.trem2;
        if (on) runT = kRun; else if (runT > 0) --runT;
        if (runT > 0)
        {
            // the footswitch puts 1k across TR5's collector: it stops, and its 8 V drop to 0.7
            s.lfoOn += ((cur.tremPedal ? 1.0 : 0.0) - s.lfoOn) * std::min (1.0, h * 40.0);
            s.depth += (cur.depth - s.depth) * std::min (1.0, h * 60.0);
            const double p = 6.283185307179586 * s.phase, c = std::cos (p), w = std::sin (p);
            const double wave = 8.5 + 9.3 * c + 1.4 * (0.77 * (c * c - w * w) + 0.64 * 2.0 * c * w);
            const double osc = std::max (0.35, 0.7 + (wave - 0.7) * s.lfoOn) * std::clamp (s.depth, 0.0, 1.0);
            // TR4: 220k / 270k, 100n on its base; its emitter behind 2k2 is what TR3's collector resistor stands on
            const double ve = s.vb4 + 0.2, ie = std::max (0.0, (E - ve) / 4.7e3 + (s.X - ve) / 2.2e3);
            s.ve4 = ve;
            s.vb4 += std::min (h / 0.1e-6, 5e4) * ((osc * (270.0 / 490.0) - s.vb4) / 121e3 + ie / 141.0);
            s.X += std::min (h / 5e-6, 400.0) * ((ve - s.X) / 2.2e3 + s.t3.ic);
            tNet.open (s.qt); tNet.j[3] = -E / 10e3; tNet.j[4] = -E / 4.7e3; tNet.j[5] = -s.X / 6.8e3; tNet.j[6] = trem;
            s.t3.solve (tNet); s.e3 = tNet.out (2);
            bus += tNet.out (3) / 35.5e3 * std::max (route[0], route[1]); tNet.advance (s.qt);
        }
        return bus;
    }
    inline void preamp (double bus)
    {
        bNet.open (s.qb); bNet.j[3] = -E / 270e3; bNet.j[4] = -E / 27e3; bNet.j[5] = bus;
        s.t10.solve (bNet); s.c10 = bNet.out (1); s.e10 = bNet.out (2); bNet.advance (s.qb);
        s.ic10 = s.t10.ic;
    }

    static constexpr double n4 = 5.0, kLp = 0.8, kBias = 0.60 * 220.0 / 29.5;         // driver transformer; volts at rest on the output bases
    static constexpr double kRe = 3.3, kLe = 0.35e-3, kRle = 12.0, kRr = 16.0, kCr = 330e-6, kLr = 9.0e-3;   // two 8 ohm 12", open back, ~92 Hz
    void buildPower()
    {
        z1 = 1.0 / (1.0 / kRle + h / kLe); z2 = 1.0 / (1.0 / kRr + kCr / h + h / kLr); Gl = 1.0 / (kRe + z1 + z2);
    }

    // TR11 (germanium PNP, right way up here), TR12, transformer, output pair, speaker, feedback: nodal equations, Newton
    inline double power (double ic)
    {
        static constexpr double Vt = 0.0259, Ge = 4.0e-6, Si = 1.0e-11, b11 = 110.0, b12 = 65.0;
        static constexpr double critG = 0.21, critS = 0.545;
        const double h1 = -s.iLe * z1, h2 = (kCr / h * s.vRes - s.iLr) * z2, Vh = h1 + h2;
        const double B = s.B, Gfb = feedback / 3.9e3, Gcf = feedback * 2.2e-9 / h, GL = h / kLp + 1.0 / 2750.0;
        static constexpr double Cpi = 1.0e-6, Cm = 250e-12; const double Gpi = Cpi / h, Gm = Cm / h;
        auto& u = s.u; double v[5] { u[0], u[1], u[2], u[3], u[4] };
        double be1 = s.be11, bc1 = s.bc11, be2 = s.be12, bc2 = s.bc12, i12 = 0, it13 = 0, it14 = 0, bt = 0, bb = 0, last[5] {}, reach[5] { 1e9, 1e9, 1e9, 1e9, 1e9 };
        const double Ga = 1.0 / 8.2e3, G0 = Ga + 1.0 / 22e3 + 1.0 / 18e3, J0 = ic - s.va * Ga + E / 22e3;
        static constexpr double Gf = 1.0 / 22.0;
        const double J1 = E / 1.5e3 + s.vf * Gf + s.vfb * Gfb + s.vCf * Gcf, G1 = 1.0 / 1.5e3 + 1.0 / 3.3e3 + Gf + Gfb + Gcf;
        const double J2 = s.vq * 1e-3 + E / 820.0 + s.vPre * Gpi + s.vMil * Gm, G2 = 1e-3 + 1.0 / 820.0 + 1.0 / 560.0 + Gpi + Gm;
        for (int it = 0; it < 40; ++it)
        {
            worst = std::max (worst, it + 1);
            // junctions, each held near its last value and carried on along its tangent
            const double e1 = std::min (critG + 0.12, camerano::Bjt::limit (v[1] - v[0], be1, critG)), c1 = std::min (critG + 0.12, camerano::Bjt::limit (v[2] - s.vq - v[0], bc1, critG));
            const double e2 = std::min (critS + 0.12, camerano::Bjt::limit (v[2] - s.ve12, be2, critS)), c2 = std::min (critS + 0.12, camerano::Bjt::limit (v[2] - v[3], bc2, critS));
            const double held = std::abs (e1 - (v[1] - v[0])) + std::abs (c1 - (v[2] - s.vq - v[0])) + std::abs (e2 - (v[2] - s.ve12)) + std::abs (c2 - (v[2] - v[3]));
            be1 = e1; bc1 = c1; be2 = e2; bc2 = c2;
            auto ex = [] (double x) { return x > -0.8 ? std::exp (x * (1.0 / Vt)) : 0.0; };
            const double x1 = ex (e1), y1 = ex (c1), x2 = ex (e2), y2 = ex (c2);
            const double ge1 = Ge * x1 / Vt, gc1 = Ge * y1 / Vt, ge2 = Si * x2 / Vt, gc2 = Si * y2 / Vt;
            const double If1 = Ge * (x1 - 1.0) + ge1 * (v[1] - v[0] - e1), Ir1 = Ge * (y1 - 1.0) + gc1 * (v[2] - s.vq - v[0] - c1);
            const double If2 = Si * (x2 - 1.0) + ge2 * (v[2] - s.ve12 - e2), Ir2 = Si * (y2 - 1.0) + gc2 * (v[2] - v[3] - c2);
            static constexpr double r4 = 0.25;
            const double iC1 = If1 - Ir1 * (1.0 + r4), iB1 = If1 / b11 + Ir1 * r4;      // out of the collector, out of the base
            const double iC2 = If2 - Ir2 * (1.0 + r4), iB2 = If2 / b12 + Ir2 * r4;
            i12 = std::clamp (iC2, -0.5, 2.0);
            // output pair
            const double d = (v[3] - s.vw) * (1.0 / n4); double dt, rt, dbt, dl, rl, dbl;
            const double wt = d + (B - v[4]) * (kBias / 220.0), wb = v[4] * (kBias / 220.0) - d;
            camerano::outputs().at (wt, B - v[4], it13, dt, rt, bt, dbt);
            camerano::outputs().at (wb, v[4], it14, dl, rl, bb, dbl);
            static constexpr double kb = kBias / 220.0, in4 = 1.0 / n4;
            const double dio = v[3] - B - 0.7, iD = dio > 0.0 ? 0.5 * dio : 0.0, gD = dio > 0.0 ? 0.5 : 0.0;

            double A[5][6] {};
            // TR11's base
            A[0][0] = G0 + ge1 / b11 + gc1 * r4; A[0][1] = -ge1 / b11; A[0][2] = -gc1 * r4; A[0][5] = G0 * v[0] - J0 - iB1;
            // its emitter
            A[1][1] = G1 + ge1 * (1.0 + 1.0 / b11); A[1][0] = -ge1 * (1.0 + 1.0 / b11) + gc1; A[1][2] = -gc1; A[1][4] = -Gfb - Gcf;
            A[1][5] = G1 * v[1] - J1 - (Gfb + Gcf) * v[4] + iC1 + iB1;
            // its collector and TR12's base
            A[2][2] = G2 + gc1 * (1.0 + r4) + ge2 / b12 + gc2 * r4; A[2][0] = ge1 - gc1 * (1.0 + r4); A[2][1] = -ge1; A[2][3] = -Gm - gc2 * r4;
            A[2][5] = G2 * v[2] - J2 - Gm * v[3] - iC1 + iB2;
            // TR12's collector and the primary
            A[3][3] = GL + Gm + gD + gc2 * (1.0 + r4) + (dbt + dbl) * in4 * in4; A[3][2] = -Gm + ge2 - gc2 * (1.0 + r4); A[3][4] = ((rt + rl) * (camerano::OutputTable::Re / camerano::OutputTable::Rb) - (dbt + dbl) * kb) * in4;
            A[3][5] = GL * (v[3] - s.vw) - s.iLp + Gm * (v[3] - v[2] + s.vMil) + iD + iC2 + (bt - bb) * in4;
            // the middle point
            A[4][4] = Gl + Gfb + Gcf + 2.0 / 220.0 + dt * kb + rt + dl * kb + rl; A[4][1] = -Gfb - Gcf; A[4][3] = -(dt + dl) * in4;
            A[4][5] = Gl * (v[4] - s.vo - Vh) + Gfb * (v[4] - v[1] + s.vfb) + Gcf * (v[4] - v[1] + s.vCf) + (2.0 * v[4] - B) / 220.0 - it13 + it14;

            // past either rail the pair conducts backwards: the voice coil's kick goes no further
            const double kick = v[4] < -0.7 ? v[4] + 0.7 : v[4] > B + 0.7 ? v[4] - B - 0.7 : 0.0;
            if (kick != 0.0) { A[4][4] += 2.0; A[4][5] += 2.0 * kick; }

            for (int a = 0; a < 5; ++a)
            {
                int piv = a; for (int r = a + 1; r < 5; ++r) if (std::abs (A[r][a]) > std::abs (A[piv][a])) piv = r;
                if (piv != a) for (int c = a; c < 6; ++c) std::swap (A[a][c], A[piv][c]);
                const double q = 1.0 / A[a][a];
                for (int r = a + 1; r < 5; ++r) { const double f = A[r][a] * q; if (f != 0.0) for (int c = a + 1; c < 6; ++c) A[r][c] -= f * A[a][c]; }
            }
            double x[5], big = 0.0;
            for (int a = 4; a >= 0; --a) { double q = A[a][5]; for (int c = a + 1; c < 5; ++c) q -= A[a][c] * x[c]; x[a] = q / A[a][a]; }
            for (int a = 0; a < 5; ++a) big = std::max (big, std::abs (x[a]) * (a < 3 ? 5.0 : 0.2));
            // where the output pair meets a rail a full step jumps from one side of the corner to the other: after a turn, half the way
            double k = it > 12 && big > 1.0 ? 1.0 / big : 1.0;
            for (int a = 3; a < 5; ++a)
            {
                if (x[a] * last[a] < 0.0) reach[a] = std::max (0.02, 0.4 * std::abs (last[a])); else reach[a] *= 1.5;
                if (std::abs (x[a]) * k > reach[a]) k = reach[a] / std::abs (x[a]);
            }
            for (int a = 0; a < 5; ++a) { last[a] = k * x[a]; v[a] -= last[a]; }
            if (big < 1.0e-3 && held < 1.0e-4) break;
        }
        s.be11 = be1; s.bc11 = bc1; s.be12 = be2; s.bc12 = bc2;
        for (int a = 0; a < 5; ++a) u[a] = v[a];
        s.i13 = it13; s.ic12 = i12;
        // capacitors and coils
        const double H = h * warm, il = (v[4] - s.vo - Vh) * Gl, iPrim = s.iLp + (s.vw - v[3]) * GL - (bt - bb) / n4;
        s.vPre = v[2]; s.vMil = v[2] - v[3]; s.vCf = v[1] - v[4];
        s.va += H / 10e-6 * (ic - (v[0] + s.va) * Ga); s.vq += H / 10e-6 * ((v[2] - s.vq) * 1e-3 - iCollector (v, be1, bc1));
        s.vf += H / 500e-6 * (v[1] - s.vf) * Gf; s.vfb += H / 50e-6 * (v[1] - v[4] - s.vfb) * Gfb;
        s.ve12 += H / 2000e-6 * (i12 * (1.0 + 1.0 / b12) - s.ve12 / 47.0);
        s.vw += H / 1000e-6 * ((B - s.vw) / 150.0 - iPrim); s.iLp += h / kLp * (s.vw - v[3]);
        s.vo += H / 1000e-6 * il;
        s.iLe += h / kLe * (il * z1 + h1); s.vRes = il * z2 + h2; s.iLr += h / kLr * s.vRes;
        s.B += H / 4000e-6 * (std::max (0.0, 61.0 - B) / 4.2 - it13 - (B - s.vw) / 150.0 - B / 220.0 / 2.0 - 0.10);      // 100 mA: the preamps and the reverb driver
        return il * kRe + il * z1 + h1 + s.vRes;
    }
    static double iCollector (const double* v, double be, double bc)
    {
        static constexpr double Vt = 0.0259, Ge = 4.0e-6; (void) v;
        return Ge * ((be > -0.8 ? std::exp (be / Vt) : 0.0) - 1.0) - 1.25 * Ge * ((bc > -0.8 ? std::exp (bc / Vt) : 0.0) - 1.0);
    }

    // SPEED: the resistance at the bottom of the phase shifter, 50k .. 2k1, and the rate the oscillator settles at with it
    void setSpeed()
    {
        if (cur.syncHz > 0.0) { rate = cur.syncHz; return; }
        const double a = 50e3 * mahaffay::aTaper (1.0 - cur.speed), R = a + par (std::max (1.0, 50e3 - a), 2.2e3), x = std::log (R);
        static constexpr double lr[4] { 7.6530, 8.8674, 10.2044, 10.8198 }, lf[4] { 2.1029, 1.6487, 1.2585, 1.1378 };
        int i = 0; while (i < 2 && x > lr[i + 1]) ++i;
        rate = std::exp (lf[i] + (lf[i + 1] - lf[i]) * (x - lr[i]) / (lr[i + 1] - lr[i]));
    }

    double fs = 0.0, h = 1.0 / 96000.0, rate = 5.0, eye = 0.0, warm = 1.0, muteRv = 1.0, kRvR = 1e4, kRvTo = 0.0, z1 = 0, z2 = 0, Gl = 0;
    double rNorm = 82e3, rTab[3] { kOff, kOff, kOff }, rPad[2] {}, route[2] {}, gJack[2] {};
    int tail = 0, run[2] {}, runT = 0;
    Params cur;
    SpringTank tank;
};
} // namespace decade
