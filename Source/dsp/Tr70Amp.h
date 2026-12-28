// Tr70Amp.h - C4MER4N0 S3V3N7Y: an Italian two-channel solid-state combo of 1979 (2x 8 ohm, about 70 W), whole circuit, from
// the "TR 70 OS" drawings (SE-258, three sheets).
//
//   CHANNEL 1 (Organ)   HIGH straight in, LOW through 33k / 22k -> TBA231, x4.6 at most (12k / 3k3) -> tone controls
//                       -> 100k, TREBLE 47k + 4n7 + 22k -> the Sferasound board (Sferasound.h) -> 1.33k -> A
//   CHANNEL 2 (Guitar)  HIGH straight in, LOW through 33k / 33k -> TBA231, x23 at most (22k / 1k) -> tone controls
//                       -> 100k, TREBLE 22k + 4n7 + 4k7 -> Qa3's base (47k feedback) -> 4k7 -> A
//   VOLUME              10k with its wiper on ground, between the op-amp's feedback leg and its output: it turns the
//                       gain down and the signal down at once, so there is no way to overdrive the preamp quietly
//   tone controls       Qa2 / Qa4 with the whole network as feedback: BASS 100k + 56n, MEDIUM 100k against a twin-T at
//                       1.1 kHz (it only cuts)
//   REVERB              taken after VOLUME (1, 1+2 or 2) through 4k7 / 47k -> 22n, 15k -> TAA621 -> spring tank -> Qb1 /
//                       Qb2, whose VOLUME is wired like the others -> 47k -> Qa3's base. It never goes through the Sferasound
//   A -> power stage    x120, set by 33k over 680 || 470; Darlingtons on +/-29 V with a floating supply, 4 ohm
//
// The three transistors of the tone controls and the mixer (Ebers-Moll) are solved with the network around them. The
// op-amps and the reverb's little amplifiers are gains with limits. The power stage is a loop with one integrator round
// a stage with crossover, rails and a supply that sags; its own transistors are not solved one by one.
//
// Not on the drawing, chosen here: guitar source 10k, pot tapers, the tank and its level, the loop's bandwidth (35 kHz),
// the supply's source resistance (2.2 ohm: about 75 W before it clips hard). Qc4's current limiter is left out: a 4 ohm load never trips it.
#pragma once
#include "SportsmanAmp.h"
#include "MahaffayAmp.h"
#include "Sferasound.h"

namespace decade
{
namespace tr70
{
    // A transistor inside a sportsman::Net whose first three sources and outputs are its base, collector and emitter.
    struct Bjt
    {
        double beta = 330.0, vbe = 0.6, vbc = -7.0, ib = 0.0, ic = 0.0;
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
                const double icc = -gc * (1.0 + 1.0 / betaR), ibe = ge / beta, ibc = gc / betaR;
                const double f1 = e - be0 + zeb * ib + zec * ic, f2 = c - bc0 + zcb * ib + zcc * ic;
                const double a11 = 1.0 + zeb * ibe + zec * ge, a12 = zeb * ibc + zec * icc, a21 = zcb * ibe + zcc * ge, a22 = 1.0 + zcb * ibc + zcc * icc;
                const double det = 1.0 / (a11 * a22 - a12 * a21), de = (f1 * a22 - f2 * a12) * det, dc = (a11 * f2 - a21 * f1) * det;
                const double e1 = limit (e - de, e), c1 = limit (c - dc, c), me = e1 - e, mc = c1 - c;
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
    // soft limit at -lo / +hi, straight up to 80 % of the way
    inline double clip (double x, double lo, double hi)
    {
        const double m = x < 0.0 ? lo : hi, a = std::abs (x) / m;
        return a < 0.8 ? x : std::copysign (m * (0.8 + 0.2 * std::tanh ((a - 0.8) / 0.2)), x);
    }
}

class Tr70Amp
{
public:
    enum { from1 = 0, fromBoth, from2 };          // the REVERB selector
    struct Params
    {
        double vol[2] { 0.5, 0.5 }, bass[2] { 0.5, 0.5 }, medium[2] { 0.5, 0.5 }, treble[2] { 0.5, 0.5 };      // travel 0..1
        double reverb = 0.0, speed = 0.3;
        bool in[2] { false, true };               // which channels the guitar is plugged into
        bool low = false;                         // into their LOW jacks
        bool sfera = false, fast = false;         // the two pedals of the Sferasound
        int send = from2;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        tank.prepare (fs); sfera.prepare (fs);
        s = State(); run[0] = run[1] = kRun;
        // big capacitors take seconds to charge: long steps first, then shorter ones
        for (double step = 0.03; ; step *= 0.6)
        {
            const double to = std::max (step, 1.0 / fs), k = h / to;      // at rest a capacitor's state goes with 1 / step
            for (auto& r : s.qf) for (auto& q : r) q *= k;
            for (auto& q : s.qm) q *= k;
            h = to; buildFront (0); buildFront (1); buildMix();
            for (int i = 0; i < 400; ++i) { double w; front (0, 0.0, w); mix (front (1, 0.0, w), 0.0, 0.0); }
            if (to == 1.0 / fs) break;
        }
        setGains();
        idle = s;
        reset();
    }

    void reset()
    {
        s = idle; tank.reset(); sfera.setParams ({ cur.speed, 1.0, cur.sfera, cur.fast }); sfera.reset();
        tail = 0; run[0] = run[1] = 0; eye = 0.0;
    }

    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (fs <= 0.0) return;
        for (int c = 0; c < 2; ++c)
            if (p.vol[c] != o.vol[c] || p.bass[c] != o.bass[c] || p.medium[c] != o.medium[c] || p.treble[c] != o.treble[c]) buildFront (c);
        if (p.treble[1] != o.treble[1]) buildMix();
        sfera.setParams ({ p.speed, 1.0, p.sfera, p.fast });
        setGains();
    }

    // guitar volts in -> speaker volts out (4 ohm)
    inline double process (double vin)
    {
        double node[2] { 0.0, 0.0 }, y[2] { 0.0, 0.0 };
        for (int c = 0; c < 2; ++c)
        {
            // a channel with nothing plugged in rests, once it has settled
            if (cur.in[c]) run[c] = kRun; else if (run[c] > 0) --run[c];
            s.in[c] += slew * ((cur.in[c] ? pad[c] : 0.0) - s.in[c]);
            if (run[c] == 0) continue;
            const double x = vin * s.in[c], i = (x - s.leg[c]) / leg[c];
            s.leg[c] += h * 1.0e5 * i;                                                        // 10u
            y[c] = front (c, tr70::clip (x + (c ? 22e3 : 12e3) * i, 7.8, 6.3), node[c]);
        }

        // ---- REVERB
        double wet = 0.0;
        if (cur.reverb > 0.001) tail = (int) (5.0 * fs); else if (tail > 0) --tail;
        if (tail > 0)
        {
            const double x = node[0] * send[0] + node[1] * send[1];
            s.send += hpSend * (x - s.send);
            wet = back * tank.process (tr70::clip (kDrive * (x - s.send), 7.0, 7.0));
        }

        const double organ = run[0] > 0 ? sfera.process (y[0]) : 0.0;
        const double spk = power (mix (y[1], wet, organ));
        eye = std::max (std::abs (spk) * (1.0 / 24.0), eye * (1.0 - h / 0.06));
        if (! std::isfinite (spk) || ! std::isfinite (node[0] + node[1] + organ + wet)) { reset(); return 0.0; }
        return spk;
    }

    struct Report { double c2, e2, c3, e3, up, down; };
    Report report() const { return { s.c[1], s.e[1], s.c3, s.e3, s.up, s.down }; }
    double supply() const { return 0.5 * (s.up + s.down); }
    double level() const { return eye; }                       // 1 = clipping
    const Sferasound& rotor() const { return sfera; }

private:
    static constexpr double kB = 17.3, kGain = 1.0 + 33e3 / (680.0 * 470.0 / 1150.0);
    static constexpr double kRaw = 29.8, kRsrc = 2.2, kLoss = 2.6, kLoad = 4.0;     // loss: a Darlington and its 0.22 ohm
    static constexpr double kDrive = 20.0, kTank = 0.05;                            // TAA621; the tank and Qb1's level
    static constexpr int kRun = 60000;

    struct State
    {
        double qf[2][11] {}, qm[6] {}, leg[2] {}, in[2] {}, send = 0;
        tr70::Bjt q[2], q3;
        double c[2] {}, e[2] {}, c3 = 0, e3 = 0, dc = 0, v = 0, f = 0, up = kRaw, down = kRaw;
    } s, idle;

    // sources: base, collector, emitter, supply, input. Outputs: base, collector, emitter, out, the VOLUME node
    sportsman::Net<19, 11, 5, 5> frontNet[2];
    // sources: base, collector, emitter, supply, input, reverb, Sferasound. Outputs: base, collector, emitter, A
    sportsman::Net<10, 6, 7, 4> mixNet;

    static double par (double a, double b) { return a * b / (a + b); }
    double shunt (int c) const { return std::max (20.0, 10e3 * mahaffay::aTaper (cur.vol[c])); }        // of VOLUME, on the output's side

    void setGains()
    {
        for (int c = 0; c < 2; ++c)
        {
            leg[c] = (c ? 1.0e3 : 3.3e3) + 10e3 - shunt (c);
            const double foot = c ? par (33e3, 100e3) : par (22e3, 100e3);
            pad[c] = cur.low ? foot / (foot + 33e3 + 10e3) : 100.0 / 110.0;
        }
        const double g1 = cur.send != from2 ? 1.0 / 4.7e3 : 0.0, g2 = cur.send != from1 ? 1.0 / 47e3 : 0.0, g = g1 + g2 + 1.0 / 15e3;
        send[0] = g1 / g; send[1] = g2 / g;
        hpSend = 1.0 - std::exp (-h / (22e-9 * 17e3)); slew = 1.0 - std::exp (-h / 0.004);
        // Qb1 / Qb2: gain and loss on one pot again
        const double r = std::clamp (cur.reverb, 0.0, 1.0), b = 10e3 * r;
        back = kTank * (1.0 + 5.6e3 / par (1.2e3, 1.2e3 + par (10e3, 10e3 - b + 1.0))) * b / (b + 6.8e3);
    }

    // VOLUME and the tone controls round Qa2 / Qa4, with the load of what follows
    void buildFront (int c)
    {
        const double b = std::clamp (cur.bass[c], 0.0, 1.0), m = std::clamp (cur.medium[c], 0.0, 1.0), t = std::clamp (cur.treble[c], 0.0, 1.0);
        auto& n = frontNet[c]; n.clear();
        // 0 VOLUME, 1 twin-T in, 2 / 3 its legs, 4 twin-T out, 5 MEDIUM's cut end, 6 / 7 / 8 BASS (in, wiper, out), 9 MEDIUM's flat end,
        // 10 output, 11 MEDIUM's wiper, 12 base, 13 emitter, 14 collector, 15 supply, 16 / 17 TREBLE, 18 after 100k
        n.res (0, -1, par (2.2e3, shunt (c)));
        n.res (0, 1, 4.7e3); n.res (1, 2, 12e3); n.res (2, 4, 12e3); n.res (3, -1, 6.8e3); n.res (4, 5, 4.7e3); n.res (5, 10, 4.7e3);
        n.res (0, 6, 4.7e3); n.res (6, 7, 100e3 * (1 - b)); n.res (7, 8, 100e3 * b); n.res (8, 10, 4.7e3); n.res (7, 11, 18e3);
        n.res (0, 9, 47e3); n.res (9, 10, 47e3); n.res (9, 11, 100e3 * (1 - m)); n.res (11, 5, 100e3 * m);
        n.res (15, -1, 820.0); n.res (15, 14, 3.9e3); n.res (15, 12, 180e3); n.res (12, -1, 33e3); n.res (13, -1, 1e3);
        n.res (10, 18, 100e3); n.res (10, 16, (c ? 22e3 : 47e3) * (1 - t)); n.res (17, 18, c ? 4.7e3 : 22e3); n.res (18, -1, c ? 900.0 : 9.4e3);
        const typename std::remove_reference_t<decltype (n)>::Cap k[11] { { 2, -1, 22e-9 }, { 1, 3, 12e-9 }, { 3, 4, 12e-9 }, { 6, 8, 56e-9 }, { 14, 10, 47e-6 }, { 11, 12, 10e-6 },
            { 14, 12, 820e-12 }, { 15, -1, 220e-6 }, { 13, -1, 47e-6 }, { 16, 17, 4.7e-9 }, { 18, -1, 820e-12 } };
        n.build (k, { 12, 14, 13, 15, 0 }, { -1, -1, -1, -1, -1 }, { 12, 14, 13, c ? 10 : 18, 0 }, h);
    }
    // op-amp volts -> channel 1: volts at the Sferasound board; channel 2: volts ahead of the mixer. node: for the reverb
    inline double front (int c, double v, double& node)
    {
        auto& n = frontNet[c]; auto& q = s.q[c];
        n.open (s.qf[c]); n.j[3] = kB / 820.0; n.j[4] = v / 2.2e3;
        q.solve (n);
        node = n.out (4); s.c[c] = n.out (1); s.e[c] = n.out (2);
        const double y = n.out (3);
        n.advance (s.qf[c]);
        return y;
    }

    // Qa3, channel 2's TREBLE, and the node A where both channels meet
    void buildMix()
    {
        auto& n = mixNet; n.clear();
        // 0 channel 2 (driven), 1 / 2 TREBLE, 3 bus, 4 base, 5 collector, 6 emitter, 7 supply, 8 after 10u, 9 A
        n.G[0][0] += 1e3; n.res (0, 3, 100e3); n.res (0, 1, 22e3 * (1 - std::clamp (cur.treble[1], 0.0, 1.0))); n.res (2, 3, 4.7e3); n.res (3, -1, 47e3 + 3e3);
        n.res (4, 5, 47e3); n.res (4, -1, 4.7e3); n.res (5, 7, 2.2e3); n.res (7, -1, 1.5e3); n.res (6, -1, 1e3);
        n.res (8, 9, 4.7e3); n.res (9, -1, par (12e3, 1.5e3)); n.res (9, -1, par (47e3, par (150e3, 27e3)));
        const typename std::remove_reference_t<decltype (n)>::Cap k[6] { { 1, 2, 4.7e-9 }, { 3, 4, 1e-6 }, { 5, 4, 330e-12 }, { 7, -1, 220e-6 }, { 6, -1, 47e-6 }, { 5, 8, 10e-6 } };
        n.build (k, { 4, 5, 6, 7, 0, 3, 9 }, { -1, -1, -1, -1, -1, -1, -1 }, { 4, 5, 6, 9 }, h);
    }
    inline double mix (double guitar, double wet, double organ)
    {
        auto& n = mixNet;
        n.open (s.qm); n.j[3] = kB / 1.5e3; n.j[4] = guitar * 1e3; n.j[5] = wet / 50e3; n.j[6] = organ / par (12e3, 1.5e3);
        s.q3.solve (n);
        const double a = n.out (3); s.c3 = n.out (1); s.e3 = n.out (2);
        n.advance (s.qm);
        return a;
    }

    // what the output transistors make of the drive v: a flatter stretch where one hands over to the other, then the rails
    static inline double stage (double v, double lo, double hi, double& g)
    {
        static constexpr double d = 0.3, w = 0.6;
        const double th = std::tanh (v / w), u = v - d * th, gu = 1.0 - d / w * (1.0 - th * th), m = u < 0.0 ? lo : hi, a = std::abs (u) / m;
        if (a < 0.96) { g = gu; return u; }
        const double q = std::tanh ((a - 0.96) / 0.04); g = gu * (1.0 - q * q);
        return std::copysign (m * (0.96 + 0.04 * q), u);
    }
    inline double power (double a)
    {
        s.dc += h * 6.283185307 * 1.5 * (a - s.dc);                       // 4u7 into 23k
        const double x = kGain * (a - s.dc), k = 0.5 * h * 6.283185307 * 35e3, hi = std::max (1.0, s.up - kLoss), lo = std::max (1.0, s.down - kLoss);
        // dv/dt = w (x - f (v)), trapezoidal
        const double rhs = s.v + k * (s.f + x); double v = s.v, g = 1.0, f = 0.0, bot = -lo - 3.0, top = hi + 3.0;      // the driver runs out just past the rails
        v = std::clamp (v, bot, top);
        for (int it = 0; it < 20; ++it)
        {
            f = stage (v, lo, hi, g);
            const double r = v + k * f - rhs; (r > 0.0 ? top : bot) = v;
            double nv = v - r / (1.0 + k * g); if (nv <= bot || nv >= top) nv = 0.5 * (bot + top);
            const double m = std::abs (nv - v); v = nv;
            if (m < 1e-6) break;
        }
        f = stage (v, lo, hi, g);
        s.v = v; s.f = x - f;
        // each half of the supply: 4700 uF, charged through what the transformer and the bridge lose
        const double i = f / kLoad;
        s.up += h / 4700e-6 * (std::max (0.0, kRaw - s.up) / kRsrc - std::max (0.0, i) - 0.03);
        s.down += h / 4700e-6 * (std::max (0.0, kRaw - s.down) / kRsrc - std::max (0.0, -i) - 0.03);
        return f;
    }

    double fs = 0.0, h = 1.0 / 96000.0, eye = 0.0, hpSend = 0.0, slew = 1.0, back = 0.0;
    double leg[2] { 1e4, 1e4 }, pad[2] { 0.9, 0.9 }, send[2] {};
    int tail = 0, run[2] {};
    Params cur;
    SpringTank tank;
    Sferasound sfera;
};
} // namespace decade
