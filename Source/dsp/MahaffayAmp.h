// MahaffayAmp.h - M4H4FF4Y: a quarter-watt "plexi" valve amp, whole circuit, from the maker's schematic
// ("Quarter Watt Plexi Tube Amp", rev 1.0) with the voltages printed on it.
//
//   V1a ECC83   input straight to the grid; 100k plate, 2k7 cathode (unbypassed)      Vp 89.7, Vk 0.863
//   2n2 ("222K") into 68k                                                          -> ~1 kHz bass cut: the bite
//   V1b ECC83   100k plate, 820 cathode (unbypassed)                                 Vp 72,   Vk 0.413
//   22n into GAIN 100k (taken as A taper); on the wiper 22k (BRITE) or 8k2 (HI) to ground through the
//               3-way toggle and the normally-open footswitch: two gain pads
//   V2a ECC82   100k plate, 2k7 cathode bypassed by 100n                             Vp 46.2, Vk 2.066
//   22n into VOLUME 50k A (drawn as a rheostat from the grid to ground) || 68k
//   V2b ECC82   single-ended power valve: 820 cathode (unbypassed), 100k from B+ to the plate in parallel
//               with the output transformer primary (fed from the first filter node)  Vp 130.2, Vk 4.168
//   LINE OUT    from the plate: 22n, TONE 10k rheostat + "?" capacitor to ground (taken as 22n)
//   SUPPLY      140 V-0-140 V, 1N4004 full wave, 22u, 8k2 1W -> 134.8 V (22u, output transformer),
//               8k2 1W -> 122.3 V (22u, preamp plates). The two 8k2 make it sag.
//
// Each valve is solved per sample (Koren model, grid current) together with what it drives: cathode
// bypass, coupling cap, pots and the next grid (2-unknown Newton), the power valve against the output
// transformer (magnetising inductance, winding resistance, reflected 8 ohm load) and the line-out
// network. The supply nodes move slowly with the current drawn (sag).
// Not on the drawing, chosen here: the transformer (P-TF22921, taken as 10k : 8 ohm, 8 H, 900 ohm DCR,
// consistent with the 4.6 V it drops at 5 mA), the GAIN taper, the "?" capacitor, the guitar's
// source resistance and the raw rectified voltage (set so the first filter node idles at 134.8 V).
#pragma once
#include <cmath>
#include <algorithm>
#include "CityAmp.h"
#include "Filters.h"

namespace decade
{
namespace mahaffay
{
    static constexpr city::TubeModel ECC83 = city::ECC83;
    static constexpr city::TubeModel ECC82 { 21.5, 1.3, 1180.0, 84.0, 300.0 };

    // Koren plate current with its partial derivatives (d/dVgk, d/dVpk)
    inline double korenD (const city::TubeModel& t, double vgk, double vpk, double& dg, double& dp)
    {
        dg = dp = 0.0;
        if (vpk <= 1.0e-6) return 0.0;
        const double s = std::sqrt (t.kvb + vpk * vpk);
        const double a = t.kp * (1.0 / t.mu + vgk / s);
        double L, sig;
        if (a > 30.0) { L = a; sig = 1.0; }
        else if (a < -30.0) return 0.0;
        else { const double ea = std::exp (a); L = std::log1p (ea); sig = ea / (1.0 + ea); }
        const double e1 = vpk / t.kp * L;
        if (e1 <= 0.0) return 0.0;
        const double pw = std::pow (e1, t.ex - 1.0);
        const double ip = 2.0 * pw * e1 / t.kg1;
        const double dIde = 2.0 * t.ex * pw / t.kg1;
        dg = dIde * (vpk * sig / s);
        dp = dIde * (L / t.kp - sig * vgk * vpk * vpk / (s * s * s));
        return ip;
    }

    // grid current (same law as the other valve models here) and its derivative
    inline double gridD (double vgk, double& d)
    {
        const double v = vgk + 0.25;
        if (v <= 0.0) { d = 0.0; return 0.0; }
        const double sq = std::sqrt (v);
        d = 6.0e-4 * sq;
        return 4.0e-4 * v * sq;
    }

    inline double aTaper (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }

    // A common-cathode triode driving a coupling cap into a divider (Rtop from the cap to the next grid,
    // Rbot from the next grid to ground); the next valve's grid current is part of the solve.
    struct Stage
    {
        city::TubeModel tube = ECC83;
        double Rp = 100e3, Rk = 1.5e3, Ck = 0.0;     // Ck = 0: unbypassed
        double Cc = 22e-9, Rtop = 0.0, Rbot = 68e3;
        // state
        double ip = 0.0, vk = 0.0, vc = 0.0, w = 0.0, vp = 0.0;
        double h = 1.0 / 96000.0;

        void setRate (double fs) { h = 1.0 / fs; }

        // quiescent point for a plate supply B (no signal: caps open, no grid current)
        void quiescent (double B)
        {
            double lo = 0.0, hi = B / (Rp + Rk);
            for (int it = 0; it < 80; ++it)
            {
                const double i = 0.5 * (lo + hi);
                double dg, dp;
                const double f = i - korenD (tube, -i * Rk, B - i * (Rp + Rk), dg, dp);
                (f > 0.0 ? hi : lo) = i;
            }
            ip = 0.5 * (lo + hi); vk = ip * Rk; vp = B - ip * Rp; vc = vp; w = 0.0;
        }

        // vg: this grid. B: plate supply now. vkNext: the next valve's cathode (last sample).
        // Returns the next grid's voltage.
        inline double process (double vg, double B, double vkNext)
        {
            const double Rc = h / Cc;
            const double kk = Ck > 0.0 ? (h / Ck) / (1.0 + h / (Rk * Ck)) : Rk;
            const double vk0 = Ck > 0.0 ? vk / (1.0 + h / (Rk * Ck)) : 0.0;
            const double D = 1.0 / Rp + 1.0 / Rc;
            double I = ip, W = w;
            for (int it = 0; it < 12; ++it)
            {
                double dig;
                const double ig = gridD (W - vkNext, dig);
                const double i1 = W / Rbot + ig, di1 = 1.0 / Rbot + dig;
                const double t = W + Rtop * i1, dt = 1.0 + Rtop * di1;
                const double Vk = vk0 + kk * I;
                const double Vp = (B / Rp + (t + vc) / Rc - I) / D;
                double gg, gp;
                const double ia = korenD (tube, vg - Vk, Vp - Vk, gg, gp);
                const double f1 = I - ia;
                const double f2 = (Vp - t - vc) / Rc - i1;
                const double dVpdI = -1.0 / D, dVpdW = dt / (Rc * D);
                const double a11 = 1.0 + gg * kk - gp * (dVpdI - kk);
                const double a12 = -gp * dVpdW;
                const double a21 = dVpdI / Rc;
                const double a22 = (dVpdW - dt) / Rc - di1;
                const double det = a11 * a22 - a12 * a21;
                if (std::abs (det) < 1e-30) break;
                double dI = (f1 * a22 - f2 * a12) / det;
                double dW = (a11 * f2 - a21 * f1) / det;
                dW = std::clamp (dW, -30.0, 30.0);
                I = std::max (0.0, I - dI);
                W -= dW;
                if (std::abs (dI) < 1e-10 && std::abs (dW) < 1e-6) break;
            }
            double dig;
            const double i1 = W / Rbot + gridD (W - vkNext, dig);
            const double t = W + Rtop * i1;
            ip = I; vk = vk0 + kk * I; w = W;
            vp = (B / Rp + (t + vc) / Rc - I) / D;
            vc = vp - t;
            if (! std::isfinite (vp)) { ip = 0.0; vk = 0.0; w = 0.0; vc = 0.0; vp = B; }
            return W;
        }

        double supplyCurrent (double B) const { return (B - vp) / Rp; }
    };
}

class MahaffayAmp
{
public:
    enum Pad { padBrite = 0, padNone = 1, padHi = 2 };
    struct Params
    {
        double gain = 0.6, volume = 0.5, tone = 0.5;   // knob travel 0..1
        int pad = padNone;                             // toggle + footswitch, already combined
    };

    // nominal voltages from the schematic
    static constexpr double kNodeA = 134.8, kNodeB = 122.3;

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        using namespace mahaffay;
        v1a.tube = ECC83; v1a.Rp = 100e3; v1a.Rk = 2.7e3; v1a.Ck = 0.0; v1a.Cc = 2.2e-9; v1a.Rtop = 0.0; v1a.Rbot = 68e3;
        v1b.tube = ECC83; v1b.Rp = 100e3; v1b.Rk = 820.0; v1b.Ck = 0.0; v1b.Cc = 22e-9;
        v2a.tube = ECC82; v2a.Rp = 100e3; v2a.Rk = 2.7e3; v2a.Ck = 100e-9; v2a.Cc = 22e-9; v2a.Rtop = 0.0;
        for (auto* s : { &v1a, &v1b, &v2a }) s->setRate (fs);
        first = true;
        setParams (cur);
        leak.setLowPass (fs, 9000.0, 0.6);
        calibrate();
        reset();
    }

    void reset()
    {
        A = kNodeA; B = Bq;
        v1a.quiescent (B); v1b.quiescent (B); v2a.quiescent (B);
        ip2 = ip2q; vk2 = ip2q * kRk2; vp2 = vp2q; iLm = iLmq; iPri = iLmq;
        c1 = vp2q; c2 = 0.0; line = 0.0; vgIn = 0.0;
        leak.reset();
    }

    void setParams (const Params& p)
    {
        cur = p;
        // GAIN 100k A: wiper fraction; the pad sits on the wiper
        const double g = mahaffay::aTaper (p.gain);
        const double rPad = p.pad == padBrite ? 22e3 : p.pad == padHi ? 8.2e3 : 1e12;
        const double rb = std::max (1.0, 100e3 * g);
        v1b.Rtop = std::max (1.0, 100e3 * (1.0 - g));
        v1b.Rbot = rb * rPad / (rb + rPad);
        // VOLUME 50k A as a rheostat from the grid to ground, in parallel with the 68k grid leak
        const double rv = std::max (1.0, 50e3 * mahaffay::aTaper (p.volume));
        v2a.Rbot = rv * 68e3 / (rv + 68e3);
        // TONE 10k rheostat (linear) in series with the "?" cap: knob up = brighter (more resistance)
        rTone = std::max (1.0, 10e3 * std::clamp (p.tone, 0.0, 1.0));
        first = false;
    }

    // guitar volts in -> speaker volts (8 ohm secondary); line() then holds the LINE OUT volts
    inline double process (double vin)
    {
        using namespace mahaffay;
        // input grid: the guitar's own resistance limits grid current
        double g = std::min (vin, vgIn + 1.0);
        if (vin - v1a.vk > -0.3)
            for (int it = 0; it < 4; ++it)
            {
                double d; const double ig = gridD (g - v1a.vk, d);
                g -= (g + kRsrc * ig - vin) / (1.0 + kRsrc * d);
            }
        else g = vin;
        vgIn = g;

        double x = v1a.process (g, B, v1b.vk);
        x = v1b.process (x, B, v2a.vk);
        x = v2a.process (x, B, vk2);
        const double spk = power (x);

        // supply: slow nodes, explicit (time constants of ~0.2 s)
        const double iPre = v1a.supplyCurrent (B) + v1b.supplyCurrent (B) + v2a.supplyCurrent (B) + (B - vp2) / kR2b;
        const double iAB = (A - B) / kRdrop;
        A += h / kCfilt * ((vRaw - A) / kRdrop - iPri - iAB);
        B += h / kCfilt * (iAB - iPre);
        return leak.process (spk);
    }

    double lineOut() const { return line; }
    double supplyA() const { return A; }
    double plateCurrent() const { return ip2; }

    // reflected impedance and turns ratio of the output transformer
    static constexpr double kZp = 10e3, kTurns = 35.355;   // sqrt(10k / 8)

    // diagnostics: quiescent voltages {V1a Vp, Vk, V1b Vp, Vk, V2a Vp, Vk, V2b Vp, Vk, B}
    void quiescentReport (double* o) const
    {
        mahaffay::Stage a = v1a, b = v1b, c = v2a;
        a.quiescent (Bq); b.quiescent (Bq); c.quiescent (Bq);
        o[0] = a.vp; o[1] = a.vk; o[2] = b.vp; o[3] = b.vk; o[4] = c.vp; o[5] = c.vk; o[6] = vp2q; o[7] = ip2q * kRk2; o[8] = Bq; o[9] = vRaw;
    }

private:
    static constexpr double kRk2 = 820.0, kR2b = 100e3, kRdcr = 900.0, kLp = 8.0;
    static constexpr double kRdrop = 8.2e3, kCfilt = 22e-6, kRsrc = 10e3;
    static constexpr double kCline = 22e-9, kCtone = 22e-9, kRline = 100e3;

    // power valve against: 100k to B, transformer primary from A, line-out branch
    inline double power (double vg)
    {
        using namespace mahaffay;
        const double RL = kZp;
        const double Gw = 1.0 / RL + h / kLp;
        const double kU = 1.0 / (1.0 + kRdcr * Gw);
        // line branch: plate -> 22n -> L; L -> 100k || (TONE + 22n) to ground
        const double Rc1 = h / kCline, Rt = rTone + h / kCtone;
        const double aL = 1.0 / (1.0 / kRline + 1.0 / Rt), bL = aL * c2 / Rt;
        const double gB = 1.0 / (Rc1 + aL), cB = -(c1 + bL) * gB;
        const double Dp = 1.0 / kR2b + Gw * kU + gB;
        const double Np = B / kR2b + Gw * kU * A + iLm * (1.0 - Gw * kU * kRdcr) - cB;
        double I = ip2;
        for (int it = 0; it < 12; ++it)
        {
            const double Vk = I * kRk2, Vp = (Np - I) / Dp;
            double gg, gp;
            const double ia = korenD (ECC82, vg - Vk, Vp - Vk, gg, gp);
            const double f = I - ia;
            const double df = 1.0 + gg * kRk2 + gp * (1.0 / Dp + kRk2);
            const double dI = f / df;
            I = std::max (0.0, I - dI);
            if (std::abs (dI) < 1e-10) break;
        }
        ip2 = I; vk2 = I * kRk2;
        vp2 = (Np - I) / Dp;
        const double u = (A - vp2 - kRdcr * iLm) * kU;     // winding voltage
        iPri = Gw * u + iLm;
        iLm += h * u / kLp;
        const double iB = gB * vp2 + cB;
        line = aL * iB + bL;
        c1 = vp2 - line;
        c2 += h / kCtone * (line - c2) / Rt;
        if (! std::isfinite (vp2)) { reset(); return 0.0; }
        return u / kTurns;
    }

    // DC solve: first filter node pinned at 134.8 V, find B and the raw supply that give it
    void calibrate()
    {
        using namespace mahaffay;
        double b = kNodeB;
        double ipow = 5e-3;
        for (int it = 0; it < 200; ++it)
        {
            mahaffay::Stage a = v1a, c = v1b, d = v2a;
            a.quiescent (b); c.quiescent (b); d.quiescent (b);
            // power valve at DC: primary is a short apart from its resistance; 100k from B
            double lo = 0.0, hi = 0.03;
            for (int k = 0; k < 80; ++k)
            {
                const double i = 0.5 * (lo + hi);
                // Vp from: (b - Vp)/100k + (A - Vp)/Rdcr = i
                const double vp = (b / kR2b + kNodeA / kRdcr - i) / (1.0 / kR2b + 1.0 / kRdcr);
                double gg, gp;
                const double f = i - korenD (ECC82, -i * kRk2, vp - i * kRk2, gg, gp);
                (f > 0.0 ? hi : lo) = i;
            }
            ipow = 0.5 * (lo + hi);
            const double vp = (b / kR2b + kNodeA / kRdcr - ipow) / (1.0 / kR2b + 1.0 / kRdcr);
            const double iPre = a.supplyCurrent (b) + c.supplyCurrent (b) + d.supplyCurrent (b) + (b - vp) / kR2b;
            const double nb = kNodeA - kRdrop * iPre;
            b = 0.5 * b + 0.5 * nb;
            vp2q = vp;
            iLmq = (kNodeA - vp) / kRdcr;
            vRaw = kNodeA + kRdrop * (iLmq + iPre);
        }
        Bq = b; ip2q = ipow;
    }

    mahaffay::Stage v1a, v1b, v2a;
    Biquad leak;
    Params cur;
    double fs = 96000.0, h = 1.0 / 96000.0;
    double A = kNodeA, B = kNodeB, Bq = kNodeB, vRaw = 190.0;
    double ip2 = 5e-3, vk2 = 4.0, vp2 = 130.0, iLm = 5e-3, iPri = 5e-3, c1 = 130.0, c2 = 0.0, line = 0.0, vgIn = 0.0;
    double ip2q = 5e-3, vp2q = 130.0, iLmq = 5e-3;
    double rTone = 5e3;
    bool first = true;
};

} // namespace decade

namespace decade
{
// The original box: a 6.5" full-range cone in a small solid-pine cabinet, close-miked.
class MahaffaySpeaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 92.0, 0.95);        // 6.5" in a small box
        f[1].setPeak (fs, 165.0, 1.3, 3.5);       // cone resonance in the box
        f[2].setPeak (fs, 480.0, 1.0, 1.5);       // pine body
        f[3].setPeak (fs, 2500.0, 1.4, 4.0);      // cone break-up
        f[4].setPeak (fs, 4200.0, 2.5, -3.0);
        f[5].setLowPass (fs, 6300.0, 0.8);
        reset();
    }
    void reset() { for (auto& b : f) b.reset(); }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[6];
};
}
