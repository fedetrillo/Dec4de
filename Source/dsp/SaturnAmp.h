// SaturnAmp.h - S4TURN 60: a British all-germanium 2x12" combo of the late sixties, whole circuit,
// from the "SATURN TRANSISTOR 60" drawing (2457/D90).
//
//   Both inputs   jack 1: 47k in series; jack 2: 100k (about 6 dB less)
//   CHANNEL 1/2   TR1 / TR11 (10k over 47 ohm) -> BASS and TREBLE, passive -> VOLUME 10k -> 10k -> TR2 / TR10.
//                 Same circuit, other values: channel 1 is the dark one, channel 2 the bright one, with 750p over its VOLUME
//     tremolo     TR7 (three phase-shift sections, 1.2 to 3.4 Hz) -> TR6 -> a 6 V lamp that shines on two photocells. Each
//                 cell loads the top of its channel's VOLUME through its DEPTH, a 25k in series: as drawn, 0 is not quite off
//     reverb      each channel's REVERB is a send, after its VOLUME: 25k -> 10k -> TR3 -> TR4 -> transformer -> springs -> TR5
//   sum           TR2, TR10 and TR5 pull on the same 6k8
//   power         TR8 -> TR9, a split load: the two halves of the driver transformer's primary sit in its emitter and its
//                 collector -> two germanium 2N457A -> 5000 uF -> 7.5 ohm. The speaker comes back through 10k || 2n2 to the
//                 100 ohm foot of TR8's bias: hardly 4 dB, which is why it gives way so gradually
//
// The amp has its plus on the chassis. Everything is solved upside down (every voltage with its sign turned), so TR9, the
// only silicon transistor and the only NPN, plays the PNP. TR8, TR9, the transformer and the output pair are one network.
//
// Not on the drawing, chosen here: guitar source 10k; gains and saturation currents of the transistors; the driver transformer
// (2 + 2 : 1 + 1, 0.5 H); 72 V at rest (what the printed voltages ask of the 600 ohm and the 1k5); the bias trimmers (about
// 40 mA); the lamp and the photocells; springs and their levels; pot tapers; the speakers' impedance.
#pragma once
#include "CameranoAmp.h"

namespace decade
{
namespace saturn
{
    using camerano::Bjt;
    static constexpr double kGe = 1.5e-6;

    // a 2N457A with its base circuit and its 0.5 ohm: emitter current against the open base drive, far from saturation
    struct OutputTable
    {
        static constexpr int kN = 3000; static constexpr double lo = -0.5, step = 0.005, Rb = 25.0, Re = 0.5;
        double g[kN + 1], b[kN + 1];
        static double beta (double i) { return 90.0 / (1.0 + i / 4.0); }
        OutputTable()
        {
            for (int k = 0; k <= kN; ++k)
            {
                const double w = lo + step * k; double a = -40.0, c = 3.0;      // ln of the current
                for (int it = 0; it < 60; ++it)
                {
                    const double m = 0.5 * (a + c), i = std::exp (m);
                    (0.0259 * (m - std::log (1.0e-5)) + i * Re + i / beta (i) * Rb > w ? c : a) = m;
                }
                g[k] = std::exp (0.5 * (a + c)); b[k] = g[k] / beta (g[k]);
            }
        }
        // room: volts from the rail to the output, which the current cannot use up
        // w: the drive as the collector follows it; wBase: as the base takes it, at once
        inline void at (double w, double wBase, double room, double& i, double& dw, double& dr, double& ib, double& dib, double& dsat) const
        {
            // in this order a value that is not a number ends at 0, not outside the table
            const double x = std::min (kN - 0.001, std::max (0.0, (w - lo) * (1.0 / step))); const int k = (int) x; const double f = x - k;
            const double i0 = g[k] + f * (g[k + 1] - g[k]), d0 = (g[k + 1] - g[k]) * (1.0 / step);
            const double xb = std::min (kN - 0.001, std::max (0.0, (wBase - lo) * (1.0 / step))); const int kB = (int) xb; const double fb = xb - kB;
            const double over = std::max (0.0, wBase - (lo + step * kN)) / Rb;      // the flyback of the primary can ask for more than the table holds
            const double b0 = over + b[kB] + fb * (b[kB + 1] - b[kB]); double db = (b[kB + 1] - b[kB]) * (1.0 / step);
            if (over > 0.0) db = 1.0 / Rb;
            static constexpr double Gs = 1.0 / (Re + 0.1);
            const double x0 = room - 0.15, sq = std::sqrt (x0 * x0 + 0.04), s = 0.5 * Gs * (x0 + sq) + 1e-6, q = i0 / s, q4 = q * q * q * q, r = 1.0 / std::sqrt (std::sqrt (1.0 + q4)), r5 = r / (1.0 + q4);
            i = i0 * r; dw = d0 * r5; dr = q4 * q * r5 * 0.5 * Gs * (1.0 + x0 / sq);
            ib = b0 + (i0 - i) * (Re / Rb); dib = db; dsat = (d0 - dw) * (Re / Rb);        // a saturated one draws more base current
        }
    };
    inline const OutputTable& outputs() { static const OutputTable t; return t; }

    // a resistor to ground that changes all the time, at the node of source L / output Lo, on a network already built
    template <typename N, int K, int S, int O> inline void shunt (N& n, const N& dry, double g, int L, int Lo)
    {
        const double k = g / (1.0 + g * dry.D[Lo][L]);
        for (int c = 0; c < K; ++c)
        {
            for (int d = 0; d < K; ++d) n.M[c][d] = dry.M[c][d] - k * dry.P[c][L] * dry.P[d][L];
            for (int s = 0; s < S; ++s) n.P[c][s] = dry.P[c][s] - k * dry.P[c][L] * dry.D[Lo][s];
        }
        for (int o = 0; o < O; ++o)
        {
            for (int d = 0; d < K; ++d) n.R[o][d] = dry.R[o][d] - k * dry.D[o][L] * dry.P[d][L];
            for (int s = 0; s < S; ++s) n.D[o][s] = dry.D[o][s] - k * dry.D[o][L] * dry.D[Lo][s];
        }
    }
}

class SaturnAmp
{
public:
    struct Channel { double volume = 0.5, treble = 0.5, bass = 0.5, reverb = 0.0, depth = 0.0; bool in = true, low = false; };    // travel 0..1
    struct Params
    {
        Channel ch[2];
        double speed = 0.5, syncHz = 0.0;          // syncHz above 0: the DAW's tempo sets the tremolo rate, not SPEED
        bool tremPedal = true, reverbPedal = true; // the footswitch
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        tank.prepare (fs); saturn::outputs();
        s = State(); for (int c = 0; c < 2; ++c) { low[c] = cur.ch[c].low ? 1.0 : 0.0; run[c] = kRun; }
        lampOn = cur.tremPedal ? 1.0 : 0.0; muteRv = cur.reverbPedal ? 1.0 : 0.0; setSpeed();
        // the large capacitors would take seconds: they get there with long steps first, then shorter ones; twice, since the
        // first time the supplies are not yet where the power stage leaves them
        for (int pass = 0; pass < 2; ++pass)
        {
            for (double step = 0.03; ; step *= 0.4)
            {
                const double to = std::max (step, 1.0 / fs), k = h / to;      // at rest a capacitor's state goes with 1 / step
                for (auto& q : s.q) for (auto& x : q) x *= k;
                for (auto& q : s.q2) for (auto& x : q) x *= k;
                h = to; build (0); build (1); buildSecond();
                longSteps = true; for (int i = 0; i < 150; ++i) channels (0.0); longSteps = false;
                if (to == 1.0 / fs) break;
            }
            buildPower();
            warm = 40.0; for (int i = 0, n = (int) (0.4 * fs); i < n; ++i) power (s.iSum); warm = 1.0;      // its slow ones run faster here
        }
        for (int i = 0, n = (int) (0.2 * fs); i < n; ++i) process (0.0);
        idle = s; reset();
    }
    void reset()
    {
        const double ph = s.phase, T = s.lampT; const double c0 = s.cell[0]; s = idle; s.phase = ph; s.lampT = T; s.cell[0] = s.cell[1] = c0;
        tank.reset(); tail = 0; run[0] = run[1] = kRun; eye = 0.0; count = 0;
    }

    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (p.speed != o.speed || p.syncHz != o.syncHz) setSpeed();
        if (fs <= 0.0) return;
        for (int c = 0; c < 2; ++c)
        {
            const auto &a = p.ch[c], &b = o.ch[c]; const double goal = a.low ? 1.0 : 0.0; const bool moved = low[c] != goal;
            low[c] = goal > low[c] ? std::min (goal, low[c] + 0.15) : std::max (goal, low[c] - 0.15);
            if (moved || a.volume != b.volume || a.treble != b.treble || a.bass != b.bass) build (c);
        }
    }

    // pull the tremolo towards a position in its cycle (0 = the loudest point), a bit per call
    void steerTremolo (double cycle, double amount)
    {
        const double d = cycle + kLoudest - s.phase;
        s.phase += amount * (d - std::round (d)); s.phase -= std::floor (s.phase);
    }

    // guitar volts in -> speaker volts out
    inline double process (double vin)
    {
        const double sum = channels (-vin);
        const double spk = power (sum);
        eye = std::max (std::abs (spk) * (1.0 / 30.0), eye * (1.0 - h * 12.0));
        if (! std::isfinite (spk) || ! std::isfinite (s.B) || ! std::isfinite (sum)) { reset(); return 0.0; }
        return spk;
    }

    struct Report { double c1, e1, c2, e2, c8, e8, b9, x, mid, A, B, i9, idle, lamp, cell; };
    Report report() const
    {
        return { s.c1[0], s.e1[0], s.va + s.u[0], s.e2[0], s.u[1], s.e8, s.u[1] - s.vq, s.A - s.u[2], s.u[3], s.A, s.B, s.ic9, s.iTop, s.lampT, s.cell[0] };
    }
    double supply() const { return s.B; }
    double level() const { return eye; }                 // 1 = as far as the output stage goes
    double lamp() const { return s.light; }              // 0..1
    double tremoloRate() const { return rate; }
    double cycle() const { return s.phase; }
    int worst = 0;                                       // most Newton steps a sample has needed
    bool longSteps = false;
    double feedback = 1.0;                               // for the tests

private:
    static constexpr double kLoudest = 0.96, kBase2 = 2.7e3;      // what TR2 looks like from its 0.22 uF
    static constexpr double kTank = 0.030;                         // the springs, from TR4's primary volts to TR5's base
    static constexpr int kRun = 60000, kCtl = 16;
    enum { L = 6, Lo = 4 };
    using First = sportsman::Net<15, 10, 7, 5>;
    using Second = sportsman::Net<4, 2, 6, 3>;

    struct State
    {
        double q[2][10] {}, q2[2][2] {};
        saturn::Bjt t1[2] { { saturn::kGe, 120.0 }, { saturn::kGe, 120.0 } }, t2[2] { { saturn::kGe, 120.0 }, { saturn::kGe, 120.0 } };
        double c1[2] { 11, 11 }, e1[2] { 4, 4 }, e2[2] { 0.3, 0.3 }, V[2] {}, iSum = 1.5e-3;
        double r1 = 0, r2 = 0, r3 = 0, r4 = 0;           // reverb: capacitors
        double phase = 0.5, lampT = 300.0, light = 0.0, cell[2] { 1e-7, 1e-7 };
        // the power stage: TR8's base and collector, one half of the primary, the output's middle point
        double u[4] { 4.2, 17.0, 0.0, 36.0 };
        double va = 6.0, vq = -9.0, e8 = 4.0, v47 = 1.9, vcf = 0.0, vMil = -13.0, wt = 0.23, wb = 0.23, vo = 36.0, A = 29.0, B = 72.0, P1 = 21.0, P2 = 21.0, imag = 0.08;
        double be8 = 0.2, bc8 = -10.0, eb9 = 0.62, cb9 = -20.0, ic9 = 0.04, iTop = 0.04;
        double iLe = 0, vRes = 0, iLr = 0;
    } s, idle;
    First net[2], dry[2]; Second second[2];

    static double par (double a, double b) { return a * b / (a + b); }

    void build (int c)
    {
        // 0 jacks, 1 base, 2 emitter, 3 its foot, 4 collector, 5 after 10u, 6 / 7 / 8 BASS top, wiper, bottom, 9 / 10 / 11 TREBLE, 12 VOLUME wiper, 13 after 10k, 14 TR2
        const auto& p = cur.ch[c]; auto& n = dry[c]; n.clear();
        const double t = std::clamp (mahaffay::aTaper (p.treble), 1e-3, 1.0), b = std::clamp (mahaffay::aTaper (p.bass), 1e-3, 1.0), v = std::clamp (mahaffay::aTaper (p.volume), 1e-5, 1.0);
        gIn[c] = 1.0 / (10e3 + 47e3 + 53e3 * low[c]); n.G[0][0] += gIn[c];
        n.res (1, -1, 180e3); n.res (1, -1, 47e3); n.res (2, 3, 50.0); n.res (3, -1, 3.9e3); n.res (4, -1, 10e3);
        n.res (5, 6, 10e3); n.res (6, 7, 25e3 * (1 - b)); n.res (7, 8, 25e3 * b); n.res (8, -1, c ? 470.0 : 300.0); n.res (7, 10, c ? 22e3 : 1.5e3);
        const double T = c ? 22e3 : 25e3; n.res (9, 10, T * (1 - t)); n.res (10, 11, T * t);
        n.res (10, 12, 10e3 * (1 - v)); n.res (12, -1, 10e3 * v); n.res (12, -1, 25e3); n.res (12, 13, 10e3); n.res (14, -1, kBase2);
        const First::Cap k[10] { { 0, 1, 0.22e-6 }, { 3, -1, 100e-6 }, { 4, 5, 10e-6 }, { 6, 7, c ? 4.7e-9 : 47e-9 }, { 7, 8, c ? 0.22e-6 : 0.47e-6 }, { 5, 9, c ? 3.3e-9 : 10e-9 },
                                 { 11, -1, c ? 10e-9 : 47e-9 }, { 13, 14, 0.22e-6 }, { 10, 12, c ? 750e-12 : 1e-12 }, { 1, 4, 10e-12 } };
        n.build (k, { 1, 4, 2, 1, 4, 0, 10 }, { -1, -1, -1, -1, -1, -1, -1 }, { 1, 4, 2, 12, 10 }, h);
        net[c] = n; light (c);
    }
    void light (int c)
    {
        const double d = 1.0 - mahaffay::aTaper (std::clamp (1.0 - cur.ch[c].depth, 0.0, 1.0));
        saturn::shunt<First, 10, 7, 5> (net[c], dry[c], 1.0 / (25e3 * (1.0 - d) + 1.0 / s.cell[c]), L, Lo);
        for (int o = 0; o < 5; ++o) net[c].y[o] = dry[c].y[o];
    }
    void buildSecond()
    {
        for (auto& n : second)      // 0 after the 10k, 1 base, 2 emitter, 3 collector: it stands on the shared 6k8, solved with the power stage
        {
            n.clear(); n.res (0, -1, 10e3); n.res (1, -1, par (180e3, 3.9e3)); n.res (2, -1, 1e3); n.res (3, -1, 50.0);
            const Second::Cap k[2] { { 0, 1, 0.22e-6 }, { 2, -1, 8e-6 } };
            n.build (k, { 1, 3, 2, 1, 0, 3 }, { -1, -1, -1, -1, -1, -1 }, { 1, 3, 2 }, h);
        }
    }

    // the oscillator, its lamp and the two photocells, every kCtl samples
    void tremolo (double dt)
    {
        s.phase += dt * rate; s.phase -= std::floor (s.phase);
        lampOn += ((cur.tremPedal ? 1.0 : 0.0) - lampOn) * std::min (1.0, dt * 200.0);
        // TR6 follows it from 4 V up; below nothing the lamp is simply dark
        const double w = 6.283185307179586 * s.phase, v = std::max (0.0, 2.8 + 4.2 * std::sin (w)) * lampOn;
        const double t = s.lampT * (1.0 / 2300.0), R = 100.0 * std::pow (t, 1.2), t2 = t * t;
        s.lampT = std::clamp (s.lampT + dt * (v * v / (R + 15.0) - 0.36 * (t2 * t2 - 2.9e-4)) / 3.1e-5, 300.0, 2600.0);
        const double t4 = t2 * t2; s.light = t4 * t4;
        const double goal = 1.0 / 450.0 * std::pow (s.light + 1e-7, 0.75);      // the cells: quick to see light, slow to forget it
        for (auto& c : s.cell) c += (goal - c) * std::min (1.0, dt / (goal > c ? 0.012 : 0.045));
        for (int c = 0; c < 2; ++c) if (run[c] > 0) light (c);
    }

    // both channels and the reverb -> the current into the shared 6k8 (upside down)
    inline double channels (double vin)
    {
        if (--count < 0) { count = kCtl - 1; tremolo (kCtl * h); }
        double sum = 0.0, send = 0.0, gs = 1.0 / 2.4e3;
        for (int c = 0; c < 2; ++c)
        {
            // a channel with nothing plugged in rests, once it has settled
            const auto& p = cur.ch[c]; double V = 0.0;
            if (p.in) run[c] = kRun; else if (run[c] > 0) --run[c];
            if (run[c] > 0)
            {
                auto& n = net[c];
                n.open (s.q[c]); n.j[3] = s.P1 / 180e3; n.j[4] = s.P1 / 10e3; n.j[5] = p.in ? vin * gIn[c] : 0.0; n.j[L] = 0.0;
                s.t1[c].solve (n); s.c1[c] = n.out (1); s.e1[c] = n.out (2); V = n.out (3); n.advance (s.q[c]); s.V[c] = V;
            }
            else V = s.V[c];
            auto& m = second[c];
            m.open (s.q2[c]); m.j[3] = s.P1 / 180e3; m.j[4] = V / 10e3; m.j[5] = 10.0 / 50.0;
            s.t2[c].solve (m); s.e2[c] = m.out (2); m.advance (s.q2[c]); sum += s.t2[c].ic;
            const double r = std::clamp (p.reverb, 0.0, 1.0), g = 1.0 / (10e3 + 25e3 * r * (1.0 - r)); send += V * r * g; gs += g;
        }
        // ---- TR3 and TR4: 0.22 uF, 1 uF; TR4 stands at 20 mA and cannot give more than twice that
        const bool wet = cur.reverbPedal && (cur.ch[0].reverb > 0.001 || cur.ch[1].reverb > 0.001);
        // the reverb stays out of the long steps of prepare(): its simple filters run away with them
        if (longSteps) tail = 0; else if (wet) tail = (int) (5.0 * fs); else if (tail > 0) --tail;
        double i5 = 1.0e-3;
        muteRv += ((cur.reverbPedal ? 1.0 : 0.0) - muteRv) * std::min (1.0, h * 200.0);
        if (tail > 0)
        {
            const double x = send / gs, y = x - s.r1; s.r1 += h * 260.0 * y;
            const double i3 = 0.0385 * 0.026 * std::tanh (y / 0.026), z = i3 - s.r2; s.r2 += h * 1100.0 * z;
            const double i4 = std::tanh (z * 86.0 / 0.020);
            const double w = muteRv * kTank * tank.process (i4);
            // TR5: 1k || 0.47 uF in its emitter lifts the highs from 340 Hz
            const double a = w - s.r3; s.r3 += h * 60.0 * a;
            const double k = h / 0.47e-6, ie = (a - s.r4) / (30.0 + k); s.r4 += k * (ie - s.r4 / 1e3);
            i5 += 0.95e-3 * std::tanh (ie / 0.95e-3);
        }
        return s.iSum = sum + i5;
    }

    static constexpr double nT = 2.0, kLp = 0.5, kb = 21.0 / 3321.0;       // driver transformer; the bias strings, 3k3 over a trimmed 21 ohm
    static constexpr double kRe = 6.0, kLe = 0.6e-3, kRle = 22.0, kRr = 30.0, kCr = 175e-6, kLr = 17.0e-3;   // two 15 ohm 12" in parallel, open back, ~92 Hz
    void buildPower() { z1 = 1.0 / (1.0 / kRle + h / kLe); z2 = 1.0 / (1.0 / kRr + kCr / h + h / kLr); Gl = 1.0 / (kRe + z1 + z2); lag = h / (h + 1.0 / (6.2832 * 15e3)); }

    inline double power (double ic)
    {
        static constexpr double Vt = 0.0259, Ge = 4.0e-6, Si = 1.0e-12, b8 = 100.0, b9 = 120.0, r4 = 0.25, critG = 0.21, critS = 0.60;
        const double h1 = -s.iLe * z1, h2 = (kCr / h * s.vRes - s.iLr) * z2, Vh = h1 + h2;
        const double A = s.A, B = s.B, X0 = A - s.v47;
        static constexpr double Cm = 15e-12; const double Gm = Cm / h;
        // the 100 ohm foot, worked out beforehand: vF = (v0 / 10k + from the speaker) / gF
        const double Gr = feedback / 10e3, Gc = feedback * 2.2e-9 / h, gF = 0.01 + 1e-4 + Gr + Gc, kF = 1e-4 / gF, kO = (Gr + Gc) / gF, vF0 = -(Gr * s.vo + Gc * (s.vo + s.vcf)) / gF;
        const double ea = std::max (ic, 0.0);
        auto& u = s.u; double v[4] { u[0], u[1], u[2], u[3] };
        double be = s.be8, bc = s.bc8, eb = s.eb9, cb = s.cb9, ic9 = 0, it = 0, ib = 0, bt = 0, bb = 0, wt = 0, wb = 0, ic8 = 0, ie9 = 0, load = 0, last[4] {}, reach[4] { 3.0, 15.0, 15.0, 25.0 };
        const double GL = h / kLp + 1.0 / 5000.0;
        for (int n = 0; n < 60; ++n)
        {
            worst = std::max (worst, n + 1);
            using camerano::Bjt;
            const double w1 = v[0] - s.e8, w2 = v[0] - v[1], w3 = X0 - v[2] - (v[1] - s.vq), w4 = v[2] + 0.4 - (v[1] - s.vq);
            const double e1 = std::min (critG + 0.12, Bjt::limit (w1, be, critG)), c1 = std::min (critG + 0.12, Bjt::limit (w2, bc, critG));
            const double e2 = std::min (critS + 0.12, Bjt::limit (w3, eb, critS)), c2 = std::min (critS + 0.12, Bjt::limit (w4, cb, critS));
            const double held = std::abs (e1 - w1) + std::abs (c1 - w2) + std::abs (e2 - w3) + std::abs (c2 - w4);
            be = e1; bc = c1; eb = e2; cb = c2;
            auto ex = [] (double x) { return x > -0.8 ? std::exp (x * (1.0 / Vt)) : 0.0; };
            const double x1 = ex (e1), y1 = ex (c1), x2 = ex (e2), y2 = ex (c2);
            const double g1 = Ge * x1 / Vt, k1 = Ge * y1 / Vt, g2 = Si * x2 / Vt, k2 = Si * y2 / Vt;
            const double F1 = Ge * (x1 - 1) + g1 * (w1 - e1), R1 = Ge * (y1 - 1) + k1 * (w2 - c1), F2 = Si * (x2 - 1) + g2 * (w3 - e2), R2 = Si * (y2 - 1) + k2 * (w4 - c2);
            const double iC = F1 - R1 * (1 + r4), iB = F1 / b8 + R1 * r4, jC = F2 - R2 * (1 + r4), jB = F2 / b9 + R2 * r4;
            ic8 = iC; ic9 = jC; ie9 = jC + jB;
            // TR2, TR10 and TR5 run out of volts together
            const double room = v[0] + s.va - 0.35, sx = room > 0.0 ? std::exp (-room / 0.10) : 1.0; load = ea * (1.0 - sx); const double dload = room > 0.0 ? ea * sx / 0.10 : 0.0;
            // output pair, whose slow germanium lags the drive
            const double d = -v[2] / nT; double dt, rt, dbt, dst, dl, rl, dbl, dsl;
            const double nt = d + (B - v[3]) * kb, nb = v[3] * kb - d;
            wt = s.wt + lag * (nt - s.wt); wb = s.wb + lag * (nb - s.wb);
            saturn::outputs().at (wt, nt, B - v[3], it, dt, rt, bt, dbt, dst);
            saturn::outputs().at (wb, nb, v[3], ib, dl, rl, bb, dbl, dsl);
            const double lk = lag * kb, ln = lag / nT, db = dbt + dbl + lag * (dst + dsl); static constexpr double kr = saturn::OutputTable::Re / saturn::OutputTable::Rb;
            const double vF = vF0 + kF * v[0] + kO * v[3];

            double M[4][5] {};
            // TR8's base
            M[0][0] = 1.0 / 6.8e3 + dload + 1.0 / 56e3 + (1.0 - kF) * 1e-4 + g1 / b8 + k1 * r4 + Gm; M[0][1] = -k1 * r4 - Gm; M[0][3] = -kO * 1e-4;
            M[0][4] = (v[0] + s.va - s.P1) / 6.8e3 + load + (v[0] - A) / 56e3 + (v[0] - vF) * 1e-4 + iB + Gm * (v[0] - v[1] - s.vMil);
            // its collector and TR9's base
            M[1][1] = 1.0 / 1.5e3 + 1.0 / 1.5e3 + 1.0 / 15e3 + k1 * (1 + r4) + Gm + g2 / b9 + k2 * r4; M[1][0] = g1 - k1 * (1 + r4) - Gm; M[1][2] = 1.0 / 1.5e3 + g2 / b9 - k2 * r4;
            M[1][4] = (v[1] - A) / 1.5e3 + (v[1] - s.vq - (A - v[2])) / 1.5e3 + (v[1] - s.vq) / 15e3 + iC - Gm * (v[0] - v[1] - s.vMil) - jB;
            // the primary: emitter half and collector half push the same way
            M[2][2] = 2.0 * GL + 1.0 / 1.5e3 + g2 * (2 + 1.0 / b9) + k2 * (2 + r4) + db / (nT * nT);
            M[2][1] = 1.0 / 1.5e3 + g2 * (2 + 1.0 / b9) - k2 * (2 + r4); M[2][3] = (kb * db - kr * (rt + rl)) / nT;
            M[2][4] = 2.0 * GL * v[2] + s.imag - (2 * jC + jB) - (A - v[2] - (v[1] - s.vq)) / 1.5e3 - (bt - bb) / nT;
            // the middle point
            M[3][3] = Gl + (1.0 - kO) * (Gr + Gc) + 2.0 / 3321.0 + dt * lk + rt + dl * lk + rl; M[3][0] = -kF * (Gr + Gc); M[3][2] = (dt + dl) * ln;
            M[3][4] = Gl * (v[3] - s.vo - Vh) + Gr * (v[3] - s.vo - vF) + Gc * (v[3] - s.vo - vF - s.vcf) + (2.0 * v[3] - B) / 3321.0 - it + ib;
            // past either rail the pair conducts backwards: the voice coil's kick goes no further
            const double kick = v[3] < -0.5 ? v[3] + 0.5 : v[3] > B + 0.5 ? v[3] - B - 0.5 : 0.0;
            if (kick != 0.0) { M[3][3] += 2.0; M[3][4] += 2.0 * kick; }

            for (int a = 0; a < 4; ++a)
            {
                int piv = a; for (int r = a + 1; r < 4; ++r) if (std::abs (M[r][a]) > std::abs (M[piv][a])) piv = r;
                if (piv != a) for (int c = a; c < 5; ++c) std::swap (M[a][c], M[piv][c]);
                const double q = 1.0 / M[a][a];
                for (int r = a + 1; r < 4; ++r) { const double f = M[r][a] * q; if (f != 0.0) for (int c = a + 1; c < 5; ++c) M[r][c] -= f * M[a][c]; }
            }
            double x[4], big = 0.0;
            for (int a = 3; a >= 0; --a) { double q = M[a][4]; for (int c = a + 1; c < 4; ++c) q -= M[a][c] * x[c]; x[a] = q / M[a][a]; }
            for (int a = 0; a < 4; ++a) big = std::max (big, std::abs (x[a]) * (a < 1 ? 5.0 : 0.3));
            // where a transistor meets a rail a full step jumps from one side of the corner to the other: after a turn, half the way
            double k = 1.0;
            for (int a = 0; a < 4; ++a)
            {
                if (x[a] * last[a] < 0.0) reach[a] = std::max (0.01, 0.4 * std::abs (last[a])); else reach[a] *= 2.0;
                if (std::abs (x[a]) * k > reach[a]) k = reach[a] / std::abs (x[a]);
            }
            for (int a = 0; a < 4; ++a) { last[a] = k * x[a]; v[a] -= last[a]; }
            if (big < 1.0e-3 && held < 1.0e-4) break;
        }
        s.be8 = be; s.bc8 = bc; s.eb9 = eb; s.cb9 = cb; for (int a = 0; a < 4; ++a) u[a] = v[a];
        s.ic9 = ic9; s.iTop = it; s.wt = wt; s.wb = wb;
        // capacitors and coils
        const double H = h * warm, il = (v[3] - s.vo - Vh) * Gl, spk = v[3] - s.vo, vF = vF0 + kF * v[0] + kO * v[3];
        s.vMil = v[0] - v[1]; s.vcf = spk - vF; s.imag += 2.0 * h / kLp * v[2];
        s.va += H / 50e-6 * ((s.P1 - v[0] - s.va) / 6.8e3 - load);
        const double b9v = v[1] - s.vq; s.vq += H / 50e-6 * (b9v / 15e3 + (b9v - (A - v[2])) / 1.5e3 - (ie9 - ic9));
        s.e8 += H / 100e-6 * (ic8 * (1.0 + 1.0 / b8) - s.e8 / 470.0);
        s.v47 += H / 100e-6 * (ie9 - s.v47 / 47.0);
        s.vo += H / 5000e-6 * il;
        s.iLe += h / kLe * (il * z1 + h1); s.vRes = il * z2 + h2; s.iLr += h / kLr * s.vRes;
        // 300 ohm: 24 mA, mostly the reverb driver
        const double i300 = (A - s.P1) / 300.0; s.P1 += H / 100e-6 * (i300 - 24e-3 * s.P1 / 21.0);
        s.A += H / 500e-6 * ((B - A) / 600.0 - i300 - (A - v[1]) / 1.5e3 - ie9 - (A - v[2] - b9v) / 1.5e3 - 1.3e-3);
        s.B += H / 5000e-6 * (std::max (0.0, 72.6 - B) / 3.5 - it - (B - A) / 600.0 - 0.043);      // 43 mA: the lamp and its oscillator
        return il * kRe + il * z1 + h1 + s.vRes;
    }

    // SPEED: 100k in series with 10k in the phase shifter, and the rate at which its three sections turn half a cycle
    void setSpeed()
    {
        if (cur.syncHz > 0.0) { rate = cur.syncHz; return; }
        const double R = 100e3 * mahaffay::aTaper (1.0 - cur.speed);
        static constexpr double r[7] { 0, 2e3, 5e3, 10e3, 25e3, 50e3, 100e3 }, f[7] { 3.36, 3.16, 2.91, 2.61, 2.06, 1.62, 1.22 };
        int i = 0; while (i < 5 && R > r[i + 1]) ++i;
        rate = f[i] + (f[i + 1] - f[i]) * (R - r[i]) / (r[i + 1] - r[i]);
    }

    double fs = 0.0, h = 1.0 / 96000.0, rate = 3.0, eye = 0.0, warm = 1.0, muteRv = 1.0, lampOn = 1.0, z1 = 0, z2 = 0, Gl = 0, lag = 1.0;
    double low[2] {}, gIn[2] {};
    int tail = 0, run[2] { kRun, kRun }, count = 0;
    Params cur;
    SpringTank tank;
};
} // namespace decade
