// MvalveAmp.h - MV4LV3: an American 100 W hybrid amp of the nineties (one 12AX7, op-amps, a pair of lateral MOSFETs),
// whole circuit, from a factory drawing of the "752 series" that somebody marked "OLD 7100" by hand.
//
//   INPUT          1k, 47n, 1M || 47p -> TL072 x3.1 (10k over 4k7 + 2u2)
//   TUBE channel   1k5 + 100n -> TL072 inverting, DRIVE 500k || 120p || two 6V8 zeners back to back -> 10k / 10k
//                  -> 12AX7, both halves with 47k plates, grounded cathodes and about 40 V: 47n, 10k / 10k between them
//                  -> HI 500k (330p), LO 100k (100n), MID 10k (47n), slope 22k -> MASTER 500k -> 220k -> sum
//   CLEAN channel  10k || (2k2 + 10n), 2u2 -> TL072 inverting, VOL 500k || 47p -> the same tone controls with 68k and a
//                  100k HI -> 220k -> sum
//   sum            TL072, 100k || 330p (see below). The channel switch grounds one side or the other with J112s; MIX lets both through
//   REVERB         47n / 10k -> TL072 x3.2 (from 160 Hz up) and its mirror image, a bridge -> spring tank (8CB1C1B: three
//                  short springs) -> TL072 x148 -> REVERB -> 22k ("change to 22K" by hand on the drawing) -> mixer
//   mixer          4k7 / 10k || 330p -> 1k / 1k -> EFFECTS SEND / RECEIVE -> buffer
//   power stage    TL072 with 100k || 120p round it, 3k3 in: drives a 2SK135 and a 2SJ50 whose sources sit on ground. The
//                  supply floats, and its middle is the speaker's live side. Feedback from there, 68k / 2k2 + 2u2.
//                  The MOSFETs give gain in this arrangement, so the loop only has about 18 dB and the output is not stiff
//
// The two triodes with their grid currents and the tone controls, the zeners, and the power stage with the speaker's
// impedance and its loop are solved per sample. The op-amps are ideal up to their limits.
//
// The drawing seems to say 10k round the sum's op-amp. With that the loudest either channel can get is a few watts, out of an
// amp sold as 100 W; with 100k both reach full power with the knobs half way, so 100k it is (kSum).
//
// Not on the drawing, chosen here: guitar source 10k; the high tension (+/-47 V, the figure printed on the RT-2100 of the same
// maker, also of 100 W) and that the valve hangs from it; the supply's source resistance; the MOSFETs' bias; the pot tapers (those
// of the RT-2100, whose drawing has them: HI, LO, MASTER and the gains logarithmic, MID linear);
// REVERB's value; the tank and its level (two springs stand in for three); the speaker's impedance curve.
#pragma once
#include "SportsmanAmp.h"
#include "MahaffayAmp.h"

namespace decade
{
class MvalveAmp
{
public:
    struct Params
    {
        double drive = 0.5, master = 0.5, hi1 = 0.5, mid1 = 0.5, lo1 = 0.5;       // Tube Driver, travel 0..1
        double vol = 0.5, hi2 = 0.5, mid2 = 0.5, lo2 = 0.5;                       // Clean
        double reverb = 0.0;
        bool tube = true, clean = false;                                          // which channels sound
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        tank.prepare (fs, 0.94, 0.8);
        s = State(); run[0] = run[1] = kRun;
        s.on[0] = s.on[1] = 1.0;
        // the coupling capacitors charge with long steps first
        for (double step = 0.02; ; step *= 0.4)
        {
            const double to = std::max (step, 1.0 / fs), k = h / to;      // at rest a capacitor's state goes with 1 / step
            for (auto& q : s.qt) q *= k;
            h = to; buildAll();
            for (int i = 0; i < 300; ++i) valve (0.0);
            if (to == 1.0 / fs) break;
        }
        for (int i = 0, n = (int) (0.3 * fs); i < n; ++i) valve (0.0);
        idle = s;
        reset();
    }

    void reset()
    {
        s = idle; s.on[0] = cur.tube ? 1.0 : 0.0; s.on[1] = cur.clean ? 1.0 : 0.0;
        tank.reset(); tail = 0; run[0] = run[1] = 0; eye = 0.0;
    }

    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (fs <= 0.0) return;
        if (p.hi1 != o.hi1 || p.mid1 != o.mid1 || p.lo1 != o.lo1 || p.master != o.master) buildTube();
        if (p.hi2 != o.hi2 || p.mid2 != o.mid2 || p.lo2 != o.lo2) buildClean();
        setGains();
    }

    // guitar volts in -> speaker volts out (8 ohm)
    inline double process (double vin)
    {
        // ---- input stage
        const double g1 = 1.0 / 4.7e3, x0 = vin * (1e6 / 1.011e6);
        s.inHp += kIn * (x0 - s.inHp);
        const double x = x0 - s.inHp, i0 = (x - s.leg) * g1;
        s.leg += h / 2.2e-6 * i0;
        const double v1 = clip (x + 10e3 * i0, kRail);

        // ---- channels, as currents into the sum
        double isum = 0.0;
        for (int c = 0; c < 2; ++c)
        {
            const bool in = c == 0 ? cur.tube : cur.clean;
            s.on[c] += slew * ((in ? 1.0 : 0.0) - s.on[c]);
            if (in) run[c] = kRun; else if (run[c] > 0) --run[c];
        }
        if (run[0] > 0) isum += s.on[0] * valve (driver (v1));
        if (run[1] > 0) isum += s.on[1] * cleanStage (v1);
        const double want = isum + s.sumI + gSum * s.sum, v = -want / (gSum + 1.0 / kSum), sum0 = clip (v, kRail);
        s.sumI = sum0 == v ? -gSum * (sum0 + s.sum) - (s.sumI) : 0.0; s.sum = -sum0;
        // the 330p's across 10k in the input stage and in the mixer: two corners at 48 kHz, taken together
        s.lp += kLp * (sum0 - s.lp);
        const double sum = s.lp;

        // ---- REVERB
        double wet = 0.0;
        if (cur.reverb > 0.001) tail = (int) (4.0 * fs); else if (tail > 0) --tail;
        if (tail > 0)
        {
            s.rv1 += kRv1 * (sum - s.rv1);
            const double a = sum - s.rv1;
            s.rv2 += kRv2 * (a - s.rv2);
            const double d = clip (a + 2.2 * (a - s.rv2), kRail);           // each side of the bridge
            wet = clip (kTank * tank.process (2.0 * d), kRail) * back;
        }

        // ---- mixer, effects loop, buffer
        const double mix = -clip (sum * (10.0 / 4.7) + wet * (10.0 / 22.0), kRail) * 0.5;
        const double spk = power (mix);
        eye = std::max (std::abs (spk) * (1.0 / 40.0), eye * (1.0 - h / 0.06));
        if (! std::isfinite (spk) || ! std::isfinite (sum + wet)) { reset(); return 0.0; }
        return spk;
    }

    struct Report { double B, p1, p2, g1, g2, sum, up, down, ib; };
    Report report() const { return { s.B, s.vp1, s.vp2, s.vg1, s.w, s.lp, s.up, s.down, s.idle }; }
    double supply() const { return 0.5 * (s.up + s.down); }
    double level() const { return eye; }                                // 1 = 100 W
    double load = 0.0;                                                  // for the tests: above 0, a plain resistor instead of the speaker

private:
    static constexpr double kRail = 14.0;                               // a TL072 on +/-16 V zeners
    static constexpr double kRaw = 47.3, kRsrc = 1.3;
    static constexpr double kSum = 100e3;
    static constexpr double kTank = 1.1;                                // tank and recovery stage together
    static constexpr int kRun = 60000;

    struct State
    {
        double inHp = 0, leg = 0, on[2] {}, sum = 0, sumI = 0, lp = 0, rv1 = 0, rv2 = 0;
        double dC = 0, dF = 0, dI = 0;                                   // DRIVE: 100n, 120p
        double qt[5] {}, B = 39.0, vp1 = 25.0, vp2 = 25.0, vg1 = 0, w = 0, vc = 25.0;   // the valve
        double cC = 0, cL = 0, cF = 0, cI = 0, qc[4] {};                 // clean
        double pin = 0, pb = 0, pf = 0, pfI = 0, fb = 0, u = 0, up = kRaw, down = kRaw, idle = 0;    // power stage
        double iLe = 0, vRes = 0, iLr = 0;
    } s, idle;

    // tone controls. Ports: the plate (or op-amp), and for the valve its supply through 47k. Outputs: plate, wiper of HI
    sportsman::Net<6, 4, 2, 2> tubeNet;
    sportsman::Net<6, 4, 1, 1> cleanNet;

    static double par (double a, double b) { return a * b / (a + b); }
    static inline double clip (double x, double m)       // straight up to 90 %, then round
    {
        const double a = std::abs (x) / m;
        return a < 0.9 ? x : std::copysign (m * (0.9 + 0.1 * std::tanh ((a - 0.9) / 0.1)), x);
    }

    // 0 plate, 1 HI's top, 2 HI's wiper, 3 HI's foot = LO's top and wiper, 4 LO's foot = MID's top and wiper, 5 behind the slope resistor
    template <typename N> static void tone (N& n, double top, double slope, double hi, double mid, double lo)
    {
        hi = mahaffay::aTaper (hi);
        n.res (1, 2, top * (1.0 - hi)); n.res (2, 3, top * hi); n.res (2, 3, 220e3); n.res (0, 5, slope);
        n.res (3, 4, 100e3 * mahaffay::aTaper (lo)); n.res (4, -1, 10e3 * std::clamp (mid, 0.0, 1.0));
    }
    void buildTube()
    {
        auto& n = tubeNet; n.clear();
        const double m = mahaffay::aTaper (cur.master);
        tone (n, 500e3, 22e3, cur.hi1, cur.mid1, cur.lo1);
        n.res (0, -1, 47e3);
        const double foot = par (500e3 * m + 50.0, 220e3); n.res (2, -1, 500e3 * (1.0 - m) + foot);
        master = foot / (500e3 * (1.0 - m) + foot) / 220e3;
        const typename std::remove_reference_t<decltype (n)>::Cap k[4] { { 0, 1, 330e-12 }, { 5, 3, 0.1e-6 }, { 5, 4, 47e-9 }, { 0, -1, 30e-12 } };
        n.build (k, { 0, 0 }, { -1, -1 }, { 0, 2 }, h);
    }
    void buildClean()
    {
        auto& n = cleanNet; n.clear();
        tone (n, 100e3, 68e3, cur.hi2, cur.mid2, cur.lo2);
        n.G[0][0] += 1e2; n.res (2, -1, 220e3);
        const typename std::remove_reference_t<decltype (n)>::Cap k[4] { { 0, 1, 330e-12 }, { 5, 3, 0.1e-6 }, { 5, 4, 47e-9 }, { 0, -1, 1e-12 } };
        n.build (k, { 0 }, { -1 }, { 2 }, h);
    }
    void buildAll() { buildTube(); buildClean(); setGains(); }
    void setGains()
    {
        rDrive = 500e3 * mahaffay::aTaper (cur.drive) + 40.0;
        rVol = 500e3 * mahaffay::aTaper (cur.vol) + 40.0;
        back = std::clamp (cur.reverb, 0.0, 1.0);
        kIn = 1.0 - std::exp (-h / (47e-9 * 1.0e6)); kRv1 = 1.0 - std::exp (-h / (47e-9 * 10e3)); kRv2 = 1.0 - std::exp (-h / (0.1e-6 * 10e3));
        gSum = 2.0 * 330e-12 / h;
        kLp = 1.0 - std::exp (-6.283185307 * h * 34e3); slew = 1.0 - std::exp (-h / 0.004);
        // the speaker, as in C0MM4NDER: coil, lossy inductance, resonance
        z1 = 1.0 / (1.0 / kRle + h / kLe); z2 = 1.0 / (1.0 / kRr + kCr / h + h / kLr); Gl = 1.0 / (kRe + z1 + z2);
    }

    // DRIVE: 1k5 + 100n into a virtual ground, and round the op-amp the pot, 120p and the zeners
    static inline double zener (double v, double& g)
    {
        static constexpr double Vz = 7.4, nV = 0.11, I0 = 1.0e-3;                // 6V8 and one diode drop; soft over a tenth of a volt or so
        const double a = std::min (60.0, (std::abs (v) - Vz) / nV);
        if (a < -30.0) { g = 0.0; return 0.0; }
        const double e = I0 * std::exp (a); g = e / nV; return std::copysign (e, v);
    }
    inline double driver (double v1)
    {
        const double kc = 0.5 * h / 0.1e-6, i = (v1 - s.dC) / (1.5e3 + kc);        // trapezoidal
        s.dC += 2.0 * kc * i;
        const double gc = 2.0 * 120e-12 / h, gr = 1.0 / rDrive;
        const double rhs = i + gc * s.dF + s.dI;                                  // gc v - (gc v0 + i0) + v / R + zener = i
        double v = std::clamp (rhs / (gc + gr), -8.4, 8.4), g = 0.0;
        for (int it = 0; it < 40; ++it)
        {
            const double iz = zener (v, g), f = v * (gc + gr) + iz - rhs, d = f / (gc + gr + g);
            v -= std::clamp (d, -0.5, 0.5);
            if (std::abs (d) < 1e-6) break;
        }
        s.dI = gc * (v - s.dF) - s.dI; s.dF = v;
        return -v;
    }

    // both halves of the 12AX7 -> amps into the sum's virtual ground
    inline double valve (double v)
    {
        // grid 1: 10k over 10k from the op-amp, which can push it well above the cathode
        double g = s.vg1, d = 0.0;
        for (int it = 0; it < 30; ++it) { const double f = (g - 0.5 * v) / 5e3 + mahaffay::gridD (g, d), x = f / (2e-4 + d); g -= std::clamp (x, -1.0, 1.0); if (std::abs (x) < 1e-7) break; }
        s.vg1 = g;
        const double B = s.B;
        // plate 1 (voltage P), 47n (charge as vc), 10k, grid 2 (voltage W), 10k
        const double Rc = 0.5 * h / 47e-9; double P = s.vp1, W = s.w, gg, gp, dg;
        for (int it = 0; it < 30; ++it)
        {
            const double ia = mahaffay::korenD (kTube, g, P, gg, gp), ig = mahaffay::gridD (W, dg);
            const double ic = (P - s.vc - W) / (10e3 + Rc);
            const double f1 = (P - B) / 47e3 + ia + ic, f2 = W / 10e3 + ig - ic, y = 1.0 / (10e3 + Rc);
            const double a = 1.0 / 47e3 + gp + y, b = -y, e = 1e-4 + dg + y, det = 1.0 / (a * e - b * b);
            const double dP = (f1 * e - f2 * b) * det, dW = (f2 * a - f1 * b) * det, m = std::max (std::abs (dP) * 0.1, std::abs (dW)), k = m > 1.0 ? 1.0 / m : 1.0;
            P -= k * dP; W -= k * dW;
            if (std::abs (dP) + std::abs (dW) < 1e-5) break;
        }
        s.vc += 2.0 * Rc * (P - s.vc - W) / (10e3 + Rc);
        const double i1 = (B - P) / 47e3; s.vp1 = P; s.w = W;
        // plate 2 with the tone controls hanging from it
        auto& n = tubeNet;
        n.open (s.qt); n.j[1] = B / 47e3; n.j[0] = 0.0;
        const double open = n.out (0), Zp = n.D[0][0]; double u = s.vp2;
        for (int it = 0; it < 30; ++it)
        {
            const double f = u - open + Zp * mahaffay::korenD (kTube, W, u, gg, gp), x = f / (1.0 + Zp * gp);
            u -= std::clamp (x, -15.0, 15.0); if (std::abs (x) < 1e-6) break;
        }
        const double ip = (open - u) / Zp; n.j[0] = -ip; s.vp2 = u;
        const double y = n.out (1); n.advance (s.qt);
        // 10k and 2u2 for both
        s.B += h / 2.2e-6 * (std::max (0.0, s.up - 0.7 - s.B) / 10e3 - i1 - (B - u) / 47e3);
        return y * master;
    }

    inline double cleanStage (double v1)
    {
        // 10k || (2k2 + 10n), then 2u2, into a virtual ground
        const double k2 = 0.5 * h / 10e-9, ya = 1e-4, yb = 1.0 / (2.2e3 + k2), kL = 0.5 * h / 2.2e-6;
        const double i = ((v1 - s.cL) * (ya + yb) - s.cC * yb) / (1.0 + kL * (ya + yb));
        const double u = v1 - s.cL - kL * i, ib = (u - s.cC) * yb;
        s.cC += 2.0 * k2 * ib; s.cL += 2.0 * kL * i;
        const double gc = 2.0 * 47e-12 / h, gr = 1.0 / rVol;
        double v = (i + gc * s.cF + s.cI) / (gc + gr);
        const double w = clip (v, kRail);
        s.cI = w == v ? gc * (v - s.cF) - s.cI : 0.0; s.cF = w;
        auto& n = cleanNet;
        n.open (s.qc); n.j[0] = -w * 1e2;
        const double y = n.out (0); n.advance (s.qc);
        return y / 220e3;
    }

    // One lateral MOSFET: current for the gate's volts beyond its source, limited by what is left across it.
    static inline double fet (double vg, double vd, double& gg, double& gd)
    {
        static constexpr double Vt = 0.35, a = 0.22, gm = 1.1, Ron = 1.0;
        // the diode inside it catches the speaker when it kicks past the rail
        if (vd <= 0.0) { gg = 0.0; gd = vd < -0.7 ? 5.0 : 0.0; return std::min (0.0, (vd + 0.7) * 5.0); }
        const double x = (vg - Vt) / a; double sp, si;
        if (x > 30.0) { sp = x; si = 1.0; } else if (x < -30.0) { gg = gd = 0.0; return 0.0; } else { const double e = std::exp (x); sp = std::log1p (e); si = e / (1.0 + e); }
        const double ov = a * sp, k = ov / (ov + 0.7), sat = gm * ov * k, dsat = gm * si * k * (1.0 + 0.7 / (ov + 0.7));        // square at first, then straight
        const double lim = vd / Ron, r = sat / (lim + 1e-12), r2 = r * r, q = 1.0 + r2 * r2, t = 1.0 / std::sqrt (std::sqrt (q));
        const double id = sat * t; gg = dsat * t / q; gd = id * r2 * r2 / q / vd;
        return id;
    }
    static constexpr double kRe = 6.8, kLe = 0.6e-3, kRle = 24.0, kRr = 26.0, kCr = 230e-6, kLr = 20e-3;

    inline double power (double vb)
    {
        // 100n into 1M ahead of the buffer
        s.pin += h / 0.1 * (vb - s.pin); const double x = vb - s.pin;
        // the op-amp: v+ = al u + be;  its input leg 3k3 + 2u2, round it 100k || 120p
        const double kf = 0.5 * h / 2.2e-6, Rb = 2.2e3 + kf, al = Rb / (68e3 + Rb), be = s.fb * 68e3 / (68e3 + Rb);
        const double Ri = 3.3e3 + kf, gc = 2.0 * 120e-12 / h, gt = 1.0 / (gc + 1e-5), hist = gc * s.pf + s.pfI;
        double u = load > 0.0 ? s.u : std::clamp (s.u, -s.down - 5.0, s.up + 5.0), o = 0.0, vp = 0.0, iN = 0, iP = 0;
        const double h1 = -s.iLe * z1, h2 = (kCr / h * s.vRes - s.iLr) * z2, Vh = load > 0.0 ? 0.0 : h1 + h2, G = load > 0.0 ? 1.0 / load : Gl;
        double lo = -s.up - 60.0, hi = s.down + 60.0;
        for (int it = 0; it < 40; ++it)
        {
            vp = al * u + be; double dvp = al;
            if (std::abs (vp) > 4.0) { vp = std::copysign (4.0, vp); dvp = 0.0; }          // the 3V3 zeners: only thumps ever get here
            const double vf = ((vp - x + s.pb) / Ri + hist) * gt; double dO = dvp * (1.0 + gt / Ri);
            o = vp + vf;
            const double oc = clip (o, kRail); if (oc != o) { const double t = oc / o; dO *= std::abs (o) > 1.2 * kRail ? 0.0 : t * t; o = oc; }
            double g1, d1, g2, d2;
            iN = fet (o + kBias, u + s.up, g1, d1); iP = fet (kBias - o, s.down - u, g2, d2);
            const double f = (u - Vh) * G + iN - iP;
            (f > 0.0 ? hi : lo) = u;
            double n = u - f / (G + g1 * dO + d1 + g2 * dO + d2);
            if (n <= lo || n >= hi) n = 0.5 * (lo + hi);
            const double m = std::abs (n - u); u = n;
            if (m < 1e-6) break;
        }
        s.u = u;
        // states
        const double ii = (vp - x + s.pb) / Ri; s.pb -= 2.0 * kf * ii;
        const double vf = o - vp; s.pfI = gc * (vf - s.pf) - s.pfI; s.pf = vf;
        if (std::abs (o) > 0.9 * kRail) s.pfI = 0.0;
        s.fb += 2.0 * kf * (vp - s.fb) / Rb;
        const double il = (u - Vh) * G;
        s.iLe += h / kLe * (il * z1 + h1); s.vRes = il * z2 + h2; s.iLr += h / kLr * s.vRes;
        // each half of the floating supply: 4700 uF
        s.up += h / 4700e-6 * (std::max (0.0, kRaw - s.up) / kRsrc - iN - 0.02);
        s.down += h / 4700e-6 * (std::max (0.0, kRaw - s.down) / kRsrc - iP - 0.02);
        s.idle = std::min (iN, iP);
        return u;
    }

    static constexpr city::TubeModel kTube = city::ECC83;
    static constexpr double kBias = 0.62;                               // a 1N916 to each gate
    double fs = 0.0, h = 1.0 / 96000.0, eye = 0.0, slew = 1.0, back = 0.0, master = 0.0, rDrive = 1e5, rVol = 1e5;
    double gSum = 0, kIn = 0, kRv1 = 0, kRv2 = 0, kLp = 1.0, z1 = 0, z2 = 0, Gl = 0;
    int tail = 0, run[2] {};
    Params cur;
    SpringTank tank;
};
} // namespace decade
