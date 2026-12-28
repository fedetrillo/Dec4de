// ThunderAmp.h - THUND3R: a 1965 two-knob, 35 W, 1x15" valve combo, whole circuit, from the redrawn
// S6420 schematic (two 6L6GC, cathode bias, no negative feedback, 5U4 rectifier).
//
//   INPUT  47k, 5n into 270k: already a ~100 Hz bass cut
//   V1     12AX7  100k plate (1n from the plate to ground), 3k9 || 35u cathode
//   50n -> VOLUME 500k A -> wiper: 3n to the top of TONE (100k to ground there),
//          150k to the bottom of TONE (10n to ground there); the TONE 500k A wiper feeds the next grid
//   V2a    12AX7  270k plate, 2k2 || 35u cathode; 50n -> 47k -> V3's grid, and 270k / 12k -> V2b
//   V2b    12AX7  270k plate, 3k9 cathode (unbypassed): the "paraphase" inverter; 50n, 470k -> 47k -> V4's grid
//   V3 V4  6L6GC push-pull on a shared, unbypassed 200 ohm cathode resistor, 5000:8 transformer
//   SUPPLY 375-0-375 V, 5U4 -> D (20u, plates) -> 1k -> C (30u, screens) -> 27k -> B (10u, V2) -> 100k -> A (4u, V1)
//
// V3 is driven straight from V2a and V4 from V2a + V2b, so the two halves neither clip nor recover alike.
// The valves (Koren models with grid current) are solved per sample together with the networks around
// them; overdriven 6L6 grids charge the coupling caps through 47k (the bias shifts, then recovers).
// The supply is the averaged one: it sags through the rectifier, but adds no mains hum.
//
// The voltage chart on the drawing (plates 247 / 172 / 210 V, 6L6 cathodes 31.5 V) is what this model
// is checked against; the drawing's own estimates for nodes A and B do not agree with that chart.
//
// The 1966 version comes from C. J. Poulos' tracing of his own amp (2004) and two redraws that agree with it:
//   silicon rectifier, 380 V at idle; V1 cathode 3k3; 110k at the top of TONE;
//   V2a 3k9 UNbypassed, V2b 2k2 || 35u - the other way round from 1965. V2b then has far more gain than
//   the 12k / 282k divider takes away, so V4 is driven well over twice as hard as V3 and clips long before it.
//
// Not on the drawing, chosen here: transformer inductance (12 H per half) and winding resistance,
// valve input capacitances, the rectifier's regulation (set for 425 V at idle), the guitar's
// source resistance (10k), how the LO jack is switched, and the speaker's impedance curve (with no feedback the amp follows it).
#pragma once
#include <algorithm>
#include <cmath>
#include "Filters.h"
#include "MahaffayAmp.h"   // korenD, gridD, aTaper, ECC83

namespace decade
{
namespace thunder
{
    using mahaffay::ECC83;
    using mahaffay::korenD;
    using mahaffay::gridD;

    // 6L6GC beam tetrode (Koren): plate and screen current, with the plate current's partials
    struct Pent { double ip = 0, is = 0, dg = 0, ds = 0, dp = 0; };
    inline Pent sixL6 (double vg, double vs, double vp)
    {
        static constexpr double mu = 8.7, ex = 1.35, kg1 = 1460.0, kg2 = 4500.0, kp = 48.0, kvb = 12.0;
        Pent r;
        if (vs < 1.0) return r;
        const double a = kp * (1.0 / mu + vg / vs);
        if (a < -30.0) return r;
        double L, sig;
        if (a > 30.0) { L = a; sig = 1.0; } else { const double e = std::exp (a); L = std::log1p (e); sig = e / (1.0 + e); }
        const double e1 = vs / kp * L;
        const double pw = std::pow (e1, ex - 1.0);
        const double sat = 2.0 * pw * e1 / kg1, dsat = 2.0 * ex * pw / kg1;
        static constexpr double knee = 3.0;                       // no plate current backwards, but keep a slope for Newton
        const double v = vp > 0.0 ? vp : 0.0;
        const double t = std::atan (v / kvb);
        r.ip = sat * t;
        r.dg = dsat * sig * t;
        r.ds = dsat * (L / kp - sig * vg / vs) * t;
        r.dp = vp > -knee ? sat * kvb / (kvb * kvb + v * v) : 0.0;
        const double es = vs / mu + vg;
        const double base = es > 0.0 ? es * std::sqrt (es) / kg2 : 0.0;
        r.is = base + 0.5 * sat * (1.5707963 - t);         // what a bottomed plate leaves goes to the screen
        return r;
    }

    // Triode with its plate load, driving a coupling cap into: Rl to ground, and Rs into a 6L6 grid.
    struct Driver
    {
        double Rp = 270e3, Rk = 2.2e3, Rl = 282e3, Rs = 47e3, Cc = 50e-9, Ck = 35e-6;   // Ck = 0: unbypassed
        double ip = 0.5e-3, vk = 1.5, vc = 170.0, u = 0.0, t = 0.0, vp = 170.0;

        inline void process (double vg, double B, double vkNext, double h)
        {
            const double Gc = Cc / h, D = 1.0 / Rp + Gc;
            const bool byp = Ck > 0.0;
            double I = ip, U = u;
            for (int it = 0; it < 14; ++it)
            {
                double dig; const double ig = gridD (U - vkNext, dig);
                const double T = U + Rs * ig, dT = 1.0 + Rs * dig;
                const double i1 = T / Rl + ig, di1 = dT / Rl + dig;
                const double Vk = byp ? vk : I * Rk, dVk = byp ? 0.0 : Rk;
                const double Vp = (B / Rp + (T + vc) * Gc - I) / D;
                double gg, gp;
                const double ia = korenD (ECC83, vg - Vk, Vp - Vk, gg, gp);
                const double f1 = I - ia, f2 = (Vp - T - vc) * Gc - i1;
                const double pI = -1.0 / D, pU = dT * Gc / D;
                const double a11 = 1.0 + gg * dVk - gp * (pI - dVk), a12 = -gp * pU;
                const double a21 = pI * Gc, a22 = (pU - dT) * Gc - di1;
                const double det = a11 * a22 - a12 * a21;
                const double dI = (f1 * a22 - f2 * a12) / det;
                const double dU = std::clamp ((a11 * f2 - a21 * f1) / det, -40.0, 40.0);
                I = std::max (0.0, I - dI); U -= dU;
                if (std::abs (dI) < 1e-7 && std::abs (dU) < 1e-3) break;
            }
            double dig; const double ig = gridD (U - vkNext, dig);
            ip = I; u = U; t = U + Rs * ig;
            vp = (B / Rp + (t + vc) * Gc - I) / D;
            vc = vp - t;
            vk = byp ? vk + h / Ck * (I - vk / Rk) : I * Rk;
        }
    };
}

class ThunderAmp
{
public:
    struct Params
    {
        double volume = 0.5, tone = 0.5;   // knob travel 0..1
        bool lo = false;                   // LO jack: the other jack's 47k goes to ground (about -7 dB)
        bool y66 = false;                  // 1966 circuit instead of 1965 (settles again: call only when it changes)
        bool standby = false;              // high tension off: the amp dies away and swells back
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        buildNet();
        leak.setLowPass (fs, std::min (14000.0, 0.4 * fs), 0.6);   // transformer capacitance
        s = State();
        s.v2b.Rl = 470e3;
        auto& open = cur.y66 ? s.v2a : s.v2b;          // the half with 3k9 and no bypass capacitor
        open.Rk = 3.9e3; open.Ck = 0.0;
        rk1 = cur.y66 ? 3.3e3 : 3.9e3;
        s.v2b.ip = 0.5e-3; s.v2b.vc = s.v2b.vp = 210.0;
        settle();
        idle = s;
        leak.reset();
    }

    void reset() { s = idle; leak.reset(); }

    void setParams (const Params& p)
    {
        const bool net = p.volume != cur.volume || p.tone != cur.tone, version = p.y66 != cur.y66;
        cur = p;
        if (version && fs > 0.0) { prepare (fs); return; }
        if (net && fs > 0.0) buildNet();
    }

    // guitar volts in -> speaker volts out (8 ohm secondary)
    inline double process (double vin)
    {
        using namespace thunder;
        // ---- input network and V1's grid
        {
            static constexpr double pad = 47.0 / (57.0 + 47.0);
            if (cur.lo) vin *= pad;
            const double Gs = 1.0 / ((cur.lo ? 57e3 * pad : 57e3) + h / 5e-9), Gm = 110e-12 / h;
            double g = s.g1;
            for (int it = 0; it < 8; ++it)
            {
                double d; const double ig = gridD (g - s.vk1, d);
                const double f = (vin - s.vcIn - g) * Gs - g / 270e3 - ig - Gm * (g - s.g1);
                const double dg = f / (Gs + 1.0 / 270e3 + d + Gm);
                g += dg;
                if (std::abs (dg) < 1e-7) break;
            }
            s.vcIn += (vin - s.vcIn - g) * Gs * h / 5e-9;
            s.g1 = g;
        }
        // ---- V1, VOLUME, TONE and V2a's grid
        double J[kN];
        J[0] = s.A / 100e3; for (int i = 1; i < kN; ++i) J[i] = 0.0;
        for (int c = 0; c < kCaps; ++c) { const auto& k = caps[c]; J[k.a] += s.capJ[c]; if (k.b >= 0) J[k.b] -= s.capJ[c]; }
        double p0 = 0.0, g0 = 0.0;
        for (int i = 0; i < kN; ++i) { p0 += Z[0][i] * J[i]; g0 += Z[5][i] * J[i]; }
        double I = s.ip1, U = s.g2, ig = 0.0;
        for (int it = 0; it < 12; ++it)
        {
            double d; ig = gridD (U - s.v2a.vk, d);
            const double Vp = p0 - Z[0][0] * I - Z[0][5] * ig;
            double gg, gp;
            const double ia = korenD (ECC83, s.g1 - s.vk1, Vp - s.vk1, gg, gp);
            const double f1 = I - ia, f2 = U - g0 + Z[5][0] * I + Z[5][5] * ig;
            const double a11 = 1.0 + gp * Z[0][0], a12 = gp * Z[0][5] * d, a21 = Z[5][0], a22 = 1.0 + Z[5][5] * d;
            const double det = a11 * a22 - a12 * a21;
            const double dI = (f1 * a22 - f2 * a12) / det, dU = (a11 * f2 - a21 * f1) / det;
            I = std::max (0.0, I - dI); U -= dU;
            if (std::abs (dI) < 1e-8 && std::abs (dU) < 1e-5) break;
        }
        { double d; ig = gridD (U - s.v2a.vk, d); }
        J[0] -= I; J[5] -= ig;
        double v[kN];
        for (int i = 0; i < kN; ++i) { v[i] = 0.0; for (int j = 0; j < kN; ++j) v[i] += Z[i][j] * J[j]; }
        for (int c = 0; c < kCaps; ++c)
        {
            const auto& k = caps[c];
            const double vv = v[k.a] - (k.b >= 0 ? v[k.b] : 0.0);
            s.capJ[c] = k.trap ? 2.0 * k.G * vv - s.capJ[c] : k.G * vv;
        }
        s.ip1 = I; s.g2 = U; s.vp1 = v[0];
        s.vk1 += h / 35e-6 * (I - s.vk1 / rk1);

        // ---- V2a drives V3 and, through 270k / 12k, the inverter V2b, which drives V4
        s.v2a.process (U, s.B, s.vkP, h);
        double gb = s.v2a.t * (12.0 / 282.0);
        if (gb - s.v2b.vk > -0.3)
        {
            const double open = gb;
            for (int it = 0; it < 5; ++it) { double d; const double i = gridD (gb - s.v2b.vk, d); gb -= (gb + 11.5e3 * i - open) / (1.0 + 11.5e3 * d); }
        }
        s.v2b.process (gb, s.B, s.vkP, h);
        const double spk = power (s.v2a.u, s.v2b.u);

        // ---- supply
        {
            double iRect = 0.0;
            if (cur.y66) iRect = std::max (0.0, 401.0 - s.D) / 150.0;      // silicon: only the windings' resistance
            else
            {
                const double drop = std::max (0.0, kRaw - s.D);            // 5U4: k I^(2/3) + R I = drop
                double x = s.rx;
                for (int it = 0; it < 3; ++it) x = std::max (1e-3, x - (kRrect * x * x * x + kRectK * x * x - drop) / (3.0 * kRrect * x * x + 2.0 * kRectK * x + 1e-9));
                s.rx = x;
                iRect = drop > 0.0 ? x * x * x : 0.0;
            }
            if (cur.standby) iRect = 0.0;
            const double iDC = (s.D - s.C) / 1e3, iCB = (s.C - s.B) / 27e3, iBA = (s.B - s.A) / 100e3;
            s.D += h / 20e-6 * (iRect - s.i1 - s.i2 - iDC);
            s.C += h / 30e-6 * (iDC - s.is - iCB);
            s.B += h / 10e-6 * (iCB - iBA - (s.B - s.v2a.vp) / 270e3 - (s.B - s.v2b.vp) / 270e3);
            s.A += h / 4e-6 * (iBA - (s.A - s.vp1) / 100e3);
        }
        if (! std::isfinite (spk) || ! std::isfinite (s.D)) { reset(); return 0.0; }
        return leak.process (spk);
    }

    struct Report { double A, B, C, D, v1p, v1k, v2ap, v2ak, v2bp, v2bk, vkP, i1, i2, is, g3, g4; };
    Report report() const
    {
        return { s.A, s.B, s.C, s.D, s.vp1, s.vk1, s.v2a.vp, s.v2a.vk, s.v2b.vp, s.v2b.vk, s.vkP, s.i1, s.i2, s.is, s.v2a.u, s.v2b.u };
    }
    double supply() const { return s.D; }
    double idleSupply() const { return idle.D; }

private:
    static constexpr int kN = 6, kCaps = 5;   // nodes: 0 V1 plate, 1 VOLUME top, 2 wiper, 3 TONE top, 4 TONE bottom, 5 V2a grid
    static constexpr double kRaw = 530.0, kRectK = 170.0, kRrect = 280.0;       // 375 V rms -> peak; 5U4 plus windings
    static constexpr double kZ = 1250.0, kTurns = 12.5, kLh = 12.0, kRdc = 70.0; // half primary: 5000 / 4 : 8 ohm
    struct Cap { int a, b; double C; bool trap; double G; };
    Cap caps[kCaps] { { 0, -1, 1e-9, true, 0 }, { 0, 1, 50e-9, true, 0 }, { 2, 3, 3e-9, true, 0 }, { 4, -1, 10e-9, true, 0 }, { 5, -1, 120e-12, true, 0 } };

    struct State
    {
        double g1 = 0, vcIn = 0, vk1 = 2.2, ip1 = 0.56e-3, vp1 = 245, g2 = 0;
        double capJ[kCaps] {};
        thunder::Driver v2a, v2b;
        double vkP = 31.5, e = 0, iLm = 0, i1 = 0.07, i2 = 0.07, is = 0.015;
        double vLe = 0, iLe = 0, vRes = 0, iLr = 0;       // speaker (reflected)
        double A = 303, B = 360, C = 412, D = 425, rx = 0.55;
    };

    void buildNet()
    {
        double G[kN][2 * kN] {};
        auto add = [&] (int a, int b, double g) { G[a][a] += g; if (b >= 0) { G[b][b] += g; G[a][b] -= g; G[b][a] -= g; } };
        auto res = [&] (int a, int b, double r) { add (a, b, 1.0 / std::max (r, 50.0)); };
        const double vol = mahaffay::aTaper (cur.volume), ton = mahaffay::aTaper (cur.tone);
        res (0, -1, 100e3);
        res (1, 2, 500e3 * (1.0 - vol)); res (2, -1, 500e3 * vol);
        res (2, 4, 150e3); res (3, -1, cur.y66 ? 110e3 : 100e3);
        res (3, 5, 500e3 * (1.0 - ton)); res (5, 4, 500e3 * ton);
        for (auto& c : caps) { c.G = (c.trap ? 2.0 : 1.0) * c.C / h; add (c.a, c.b, c.G); }
        for (int i = 0; i < kN; ++i) G[i][kN + i] = 1.0;
        for (int i = 0; i < kN; ++i)      // symmetric positive definite: no pivoting needed
        {
            const double p = 1.0 / G[i][i];
            for (int j = 0; j < 2 * kN; ++j) G[i][j] *= p;
            for (int r = 0; r < kN; ++r) if (r != i) { const double f = G[r][i]; for (int j = 0; j < 2 * kN; ++j) G[r][j] -= f * G[i][j]; }
        }
        for (int i = 0; i < kN; ++i) for (int j = 0; j < kN; ++j) Z[i][j] = G[i][kN + j];
    }

    // the two 6L6 against their shared cathode resistor, the transformer and the speaker's impedance
    inline double power (double vg1, double vg2)
    {
        using namespace thunder;
        // speaker as a Thevenin branch: Re + (Le || Rle) + (Lr || Cr || Rr), all times 1250 / 8
        static constexpr double k = kZ / 8.0;
        static constexpr double Re = 6.2 * k, Le = 0.8e-3 * k, Rle = 22.0 * k, Rr = 28.0 * k, Cr = 210e-6 / k, Lr = 24e-3 * k;
        const double z1 = 1.0 / (1.0 / Rle + h / Le), h1 = -s.iLe * z1;
        const double z2 = 1.0 / (1.0 / Rr + Cr / h + h / Lr), h2 = (Cr / h * s.vRes - s.iLr) * z2;
        const double Gl = 1.0 / (Re + z1 + z2), Vh = h1 + h2;
        const double Gt = Gl + h / kLh, I0 = s.iLm - Vh * Gl;       // i1 - i2 = Gt e + I0
        double vk = s.vkP, e = s.e;
        Pent a, b;
        for (int it = 0; it < 16; ++it)
        {
            a = sixL6 (vg1 - vk, s.C - vk, s.D - kRdc * s.i1 - e - vk);
            b = sixL6 (vg2 - vk, s.C - vk, s.D - kRdc * s.i2 + e - vk);
            const double f1 = vk / 200.0 - (a.ip + b.ip + a.is + b.is);
            const double f2 = a.ip - b.ip - Gt * e - I0;
            const double dak = -(a.dg + a.ds + a.dp), dbk = -(b.dg + b.ds + b.dp);
            const double a11 = 1.0 / 200.0 - 1.15 * (dak + dbk), a12 = a.dp - b.dp;
            const double a21 = dak - dbk, a22 = -(a.dp + b.dp) - Gt;
            const double det = a11 * a22 - a12 * a21;
            const double dk = std::clamp ((f1 * a22 - f2 * a12) / det, -20.0, 20.0);
            const double de = std::clamp ((a11 * f2 - a21 * f1) / det, -120.0, 120.0);
            vk -= dk; e -= de;
            if (std::abs (dk) < 3e-3 && std::abs (de) < 2e-2) break;
        }
        s.vkP = vk; s.e = e; s.i1 = a.ip; s.i2 = b.ip; s.is = a.is + b.is;
        const double il = (e - Vh) * Gl;
        const double vLe = il * z1 + h1; s.iLe += h / Le * vLe;
        s.vRes = il * z2 + h2; s.iLr += h / Lr * s.vRes;
        s.iLm += h * e / kLh;
        return e / kTurns;
    }

    // run to the idle point with the slow capacitors sped up, then let it rest
    void settle()
    {
        for (int i = 0; i < (int) (0.6 * fs); ++i)
        {
            process (0.0);
            const double iBA = (s.A - s.vp1) / 100e3, iV2 = (s.B - s.v2a.vp) / 270e3 + (s.B - s.v2b.vp) / 270e3;
            const double q = 20.0 * h;
            s.A += q * (s.B - 100e3 * iBA - s.A);
            s.B += q * (s.C - 27e3 * (iBA + iV2) - s.B);
            s.vk1 += q * (s.ip1 * rk1 - s.vk1);
            for (auto* t : { &s.v2a, &s.v2b }) if (t->Ck > 0.0) t->vk += q * (t->ip * t->Rk - t->vk);
        }
    }

    double fs = 0.0, h = 1.0 / 96000.0;
    double Z[kN][kN] {};
    Params cur;
    double rk1 = 3.9e3;
    State s, idle;
    Biquad leak;
};

// The original cabinet: one 15" ceramic-magnet cone in an open-backed ply combo, close-miked.
// Its bass resonance and rising top are partly in the amp already (the load curve above).
class ThunderSpeaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 62.0, 0.75);        // open back
        f[1].setPeak (fs, 120.0, 1.0, 0.5);       // big cone, small box
        f[2].setPeak (fs, 480.0, 0.8, 2.0);        // body
        f[3].setPeak (fs, 1500.0, 1.1, 3.0);      // the 15" breaks up early
        f[4].setPeak (fs, 2700.0, 2.2, 2.0);
        f[5].setLowPass (fs, 4100.0, 0.85);
        reset();
    }
    void reset() { for (auto& b : f) b.reset(); }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[6];
};

} // namespace decade
