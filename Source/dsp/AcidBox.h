// AcidBox.h - CH1CL3's voice: the 1982 silver bass line box, from its service notes (part numbers are the schematic's).
//
//   VCO  a falling ramp, 12 V to 5.5 V; the square is that ramp through Q8, a PNP with a 1 uF on its emitter: its duty and
//        the slope of its tops move with the pitch
//   VCF  the diode ladder: C18 .018 at the bottom, C19 C24 C26 .033, then Q21 (it clips) and the way back to Q12 through
//        RESONANCE, with every coupling capacitor of the loop. Solved implicitly, all of it at once
//   ENV  C62 through DECAY; an accent shorts the pot. CUT OFF sets a current, ENV MOD and the accent work on its logarithm
//        around Q9's 3.27 V: that is why ENV MOD also pulls the filter down
//   ACC  the envelope through ACCENT into the VCA, and through D24, R46 and the second half of the RESONANCE pot into C13,
//        which does not empty between two accents in a row: they climb
//   VCA  C42 falling through 1.5 M, a transconductance amp fed by the filter and, more as RESONANCE goes up, by its wiper
//
// Everything the box never had (sub, push, scream, range, FM, attack, tracking...) is at rest at its default and then adds nothing.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include "Filters.h"
#include "QuickMath.h"

namespace decade
{

class AcidBox
{
public:
    struct Params
    {
        // the box: 0..1
        bool square = false;
        double tune = 0.0;                      // semitones
        double cutoff = 0.5, reso = 0.5, envMod = 0.5, decay = 0.5, accent = 0.5;
        // on steroids
        double sub = 0.0; int subOct = 1;       // an octave or two below, past the filter
        double push = 0.0;                      // how hard the ladder is driven
        double scream = 0.0;                    // more way back than the box had: it sings on its own
        double range = 0.0;                     // CUT OFF and ENV MOD reach further up
        double fm = 0.0;                        // the ramp moves the filter
        double attackMs = 0.0, track = 0.0;
        double accDecay = 0.0;                  // 0: the box's; up to 1 s
        double slideMs = 22.0;                  // R x C35 of the box
    };

    // one machine is not like the next: what its parts are off by. At rest, the one of the service notes
    struct Unit
    {
        double cut = 0.0, reso = 1.0, env = 1.0, decay = 1.0, accent = 1.0, c18 = 1.0, slide = 1.0, click = 1.0;      // cut: octaves; the rest, times
        double cents = 0.0, stretch = 0.0, square = 0.0, drift = 0.0;                                                 // stretch: of the volts per octave; square: volts on Q8's base
        static Unit number (int n)       // the same number, the same machine
        {
            Unit u; if (n <= 0) return u;
            std::uint32_t s = 2166136261u ^ (std::uint32_t) n; for (int i = 0; i < 8; ++i) s = s * 1664525u + 1013904223u;
            auto one = [&s] { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.0; }; auto off = [&one] { return (one() + one() - 1.0); };      // -1..1, mostly near 0
            u.cut = 0.38 * off(); u.reso = 1.0 + 0.09 * off(); u.env = 1.0 + 0.22 * off(); u.decay = std::exp2 (0.55 * off()); u.accent = 1.0 + 0.25 * off(); u.c18 = 1.0 + 0.20 * off(); u.slide = std::exp2 (0.7 * off()); u.click = std::exp2 (0.9 * off());
            u.cents = 9.0 * off(); u.stretch = 0.004 * off(); u.square = 0.35 * off(); u.drift = 0.4 + one(); return u;
        }
    };
    void setUnit (int n) { if (n == serial) return; serial = n; unit = Unit::number (n); attK = coef (0.0008 * unit.click); }
    void setLfo (double octaves) { lfo = octaves; }         // on the filter

    void prepare (double rate)
    {
        fs = rate; T = 1.0 / fs;
        cAmp.set (fs, 69.0); cOut.set (fs, 4.0); cPot.set (fs, 2.0); cBack.set (fs, 13.0); cIn.set (fs, 0.72);
        cVcaA.set (fs, 72.0); cVcaB.set (fs, 156.0); cVol.set (fs, 3.2);
        subLp.setLowPass (fs, 300.0, 0.707);
        attK = coef (0.0008 * unit.click); relK = coef (0.0035);
        reset();
    }
    void reset()
    {
        ph = 0.0; subCount = 0; note = target = 36.0; gate = accented = false;
        vC10 = 0.0; vEm = 8.0; for (int i = 0; i < 4; ++i) x[i] = x1[i] = x2[i] = z[i] = 0.0;
        cAmp.s = cOut.s = cPot.s = cBack.s = cIn.s = cVcaA.s = cVcaB.s = cVol.s = 0.0;
        env = kEnvRest; vC13 = kRef; vC42 = 12.0; vC36 = 0.0; ctl = 0.0; att = 1.0; bend = 0.0; subLp.reset();
    }
    void set (const Params& q) { p = q; slideK = coef (0.001 * std::max (0.5, p.slideMs * unit.slide)); attackK = p.attackMs > 0.05 ? coef (0.001 * p.attackMs / 2.2) : 1.0; }

    // slide: the pitch glides here and nothing is triggered again
    void noteOn (double n, bool acc, bool slide)
    {
        target = n; accented = acc;
        if (slide && gate) { sliding = true; return; }
        note = n; sliding = false; gate = true; env = kEnvTop; vC42 = 0.2; if (p.attackMs > 0.05) att = 0.0;
    }
    void noteOff() { gate = false; }
    void setBend (double semis) { bend = semis; }
    bool isOn() const { return gate; }
    double envelope() const { return std::clamp ((env - kEnvRest) / (kEnvTop - kEnvRest), 0.0, 1.0); }
    double cutoffHz() const { return lastHz; }

    inline double process()
    {
        // two seconds with nothing to hear: time stops here until the next note, which finds everything as it was
        if (gate || ctl > 1.0e-12) idle = 0.0; else if (idle > 2.0) return 0.0; else idle += T;
        // ---------------------------------------------------------------- pitch and VCO
        if (sliding) { note += slideK * (target - note); if (std::abs (target - note) < 1.0e-5) { note = target; sliding = false; } }
        double off = 0.0, wander = 0.0;
        if (serial > 0)
        {
            slow += T; if (slow > 10000.0) slow = 0.0;
            wander = unit.drift * (std::sin (0.41 * slow + serial) + 0.6 * std::sin (1.13 * slow)); off = 0.01 * (unit.cents + 1.8 * wander) + unit.stretch * (note - 36.0);
        }
        const double f = std::min (440.0 * quick::exp2 ((note + p.tune + bend + off - 69.0) / 12.0), 0.2 * fs), dt = f * T;
        ph += dt; if (ph >= 1.0) { ph -= 1.0; ++subCount; }
        const double fall = 1.0 - 2.0 * ph + blep (ph, dt);                 // +1 falling to -1
        const double ramp = 8.75 + 3.25 * fall;                             // 12 V .. 5.5 V, at Q28
        const double osc = p.square ? shaper (ramp + unit.square) - 6.6 : ramp - 8.75;

        // ---------------------------------------------------------------- envelopes
        const double tau = accented ? (p.accDecay > 0.001 ? 0.03 * std::pow (33.0, p.accDecay) : 0.068) : 0.068 + unit.decay * audio (p.decay);
        env += (kEnvRest - env) * T / tau;
        att += attackK * (1.0 - att);
        const double e = kEnvRest + (env - kEnvRest) * att - 0.6;            // after Q41, Q40
        const double accV = accented ? e * p.accent * unit.accent : 0.0;                   // VR7's wiper: off, the switch leaves it at ground

        // C13 behind D24, R46 and the RESONANCE pot's other half; the wiper feeds R72
        const double rTop = 50.0 * (1.0 - p.reso) + 0.05, rBot = 50.0 * p.reso + 0.05;       // wiper to C13, wiper to D24's side (k)
        double wiper;
        {
            const double g13 = 1.0 / rTop, g72 = 1.0 / 102.0;
            wiper = (vC13 * g13 + kRef * g72) / (g13 + g72);                                   // D24 blocked
            const double drive = accV - 0.55;
            if (drive > wiper) { const double g46 = 1.0 / (47.0 + rBot); wiper = (vC13 * g13 + kRef * g72 + drive * g46) / (g13 + g72 + g46); }
            vC13 += (wiper - vC13) * g13 * 1.0e-3 / 1.0e-6 * T;                                // k and 1 uF
        }

        // ---------------------------------------------------------------- the ladder's current
        const double envW = (e - kRef) * (10.0 + 50.0 * audio (p.envMod)) / 60.0 * (1.0 + 0.6 * p.range) * unit.env;
        const double vb = 0.00969 * envW + 0.02132 * (wiper - kRef);
        const double knob = 0.90 + 7.28 * audio (p.cutoff);                  // volts across R73 + TM3
        double hz = kHzPerVolt * std::max (0.05, knob - vb) * quick::exp (vb / kVt);
        if (p.range > 0.0) hz *= quick::exp2 (2.2 * p.range * p.cutoff);
        if (p.track > 0.0) hz *= quick::exp2 (p.track * (note + p.tune - 36.0) / 12.0);
        if (p.fm > 0.0) hz *= quick::exp2 (2.5 * p.fm * p.fm * fall);
        if (serial > 0) hz *= quick::exp2 (unit.cut + 0.012 * wander);
        if (lfo != 0.0) hz *= quick::exp2 (lfo);
        hz = std::clamp (hz, 20.0, std::min (18000.0, 0.22 * fs)); lastHz = hz;

        // ---------------------------------------------------------------- VCF
        const double vin = cIn.process (osc) * (2.2 / 222.2) * (1.0 + 9.0 * p.push * p.push) / (2.0 * kVt);
        const double y = ladder (vin, 2.0 * kPi * hz / kKappa);             // Q19's emitter, volts

        // ---------------------------------------------------------------- VCA
        if (gate) vC42 += (12.0 - vC42) * T / 1.5;
        const double want = gate ? std::max (0.0, 10.8 - vC42) / 222.0e3 : 0.0;
        vC36 += (accV - vC36) * T / (0.033e-6 * 1.0 / (1.0 / 47.0e3 + 1.0 / 22.0e3));
        const double extra = gate ? std::max (0.0, vC36 - 1.2) / 69.0e3 : 0.0;
        const double now = (want + extra) * att;
        ctl += (now > ctl ? attK : relK) * (now - ctl);
        const double v3 = 2.2 / 222.2 * cVcaA.process (y) + 2.2 / 102.2 * cVcaB.process (y * p.reso);
        double out = v3;
        if (p.sub > 0.0)
        {
            const int n = p.subOct >= 2 ? 4 : 2; const double at = ((subCount & (n - 1)) + ph) / n, d = dt / n;
            double s = at < 0.5 ? 1.0 : -1.0; double h = at + 0.5; if (h >= 1.0) h -= 1.0; s += blep (at, d) - blep (h, d);
            out += p.sub * 0.012 * subLp.process (s);
        }
        out = quick::tanh (out / (2.0 * kVt)) * ctl * 52.0e3;                 // BA662 into R127, R128, R129
        return cVol.process (out);
    }

private:
    static constexpr double kVt = 0.02585, kRef = 3.27, kEnvTop = 10.7, kEnvRest = 1.1;
    static constexpr double kKappa = 1.383;                                  // where a ladder with that C18 turns 180 degrees, over I / 4 C Vt
    static constexpr double kHzPerVolt = 252.0;                              // TM3: 500 Hz with CUT OFF in the middle and ENV MOD down (service notes, page 7)
    static constexpr double kAmp = 5.7, kBack = 2.2 / 12.2 * 0.875;          // Q21's half of the tail over 22 k; R97, R98 and what the loop loses on its way

    struct Hp   // a coupling capacitor, trapezoidal: y = g (x - s)
    {
        double k = 0, g = 1, s = 0;
        void set (double rate, double f) { k = std::tan (kPi * f / rate); g = 1.0 / (1.0 + k); }
        double process (double in) { const double y = g * (in - s); s += 2.0 * k * y; return y; }
        double peek (double in) const { return g * (in - s); }
    };
    double coef (double seconds) const { return 1.0 - std::exp (-1.0 / (seconds * fs)); }
    static double audio (double t) { return t < 0.5 ? 0.3 * t : 0.15 + 1.7 * (t - 0.5); }     // an A pot: 15 % half way

    static double blep (double t, double d)
    {
        if (t < d) { t /= d; return t + t - t * t - 1.0; }
        if (t > 1.0 - d) { t = (t - 1.0) / d; return t * t + t + t + 1.0; }
        return 0.0;
    }

    // Q8: base from the ramp through R35 100 k beside C10 10 n + R34 10 k; emitter on C11 1 uF fed by R45 22 k; R36 10 k to 5.33 V
    double shaper (double v)
    {
        const double g1 = 1.0 / 100.0e3, g2 = 1.0 / 10.0e3;
        const double g = g1 + g2, open = (g1 * v + g2 * (v - vC10)) / g;     // the base with nothing drawn from it
        // 0.6 V: 1 uA. With u = ib / (g Vt): u + ln u = c, solved from either side of c = 1
        static const double lift = std::log (1.0e-6 / ((g1 + g2) * kVt)) - 23.0;
        const double c = (vEm - open) / kVt + lift;
        double u;
        if (c < 1.0) { const double e = quick::exp (c); u = e / (1.0 + e * (1.0 - 0.37 * e)); } else u = c - std::log (c);
        for (int i = 0; i < 2; ++i) u *= std::max (0.1, 1.0 + (c - u - std::log (std::max (u, 1.0e-300))) / (1.0 + u));
        const double ib = u * g * kVt, b = open + u * kVt;
        vC10 += (v - vC10 - b) * g2 / 10.0e-9 * T;
        const double full = std::max (0.0, vEm - 0.08 - 5.33) / 10.0e3, want = 200.0 * ib, ic = want * full / (want + full + 1.0e-12);
        vEm += ((12.0 - vEm) / 22.0e3 - ic - std::min (ib, 1.0e-3)) / 1.0e-6 * T;
        return 5.33 + 10.0e3 * ic;
    }

    // four junction rows between capacitors, Q21 and the way back, trapezoidal, all solved together (x in units of 2 Vt)
    double ladder (double vin, double w)
    {
        const double h = std::tan (std::min (0.5 * w * T, 1.2)), r = 33.0 / 18.0 * unit.c18;
        const double k = kBack * p.reso * unit.reso * (1.0 + 1.1 * p.scream) / (2.0 * kVt), amp = kAmp;
        const double chain = cOut.g * cPot.g * cBack.g;
        // what the way back gives for an output y of Q19: base = k (chain y - rest)
        const double rest = chain * cOut.s + cPot.g * cBack.g * cPot.s + cBack.g * cBack.s;
        // from where a parabola through the last three goes, if they do not bend much
        double v[4]; for (int i = 0; i < 4; ++i) { const double bend = x[i] - 2.0 * x1[i] + x2[i]; v[i] = std::abs (bend) < 0.05 ? 2.0 * x[i] - x1[i] + bend : x[i]; x2[i] = x1[i]; x1[i] = x[i]; }
        double y = 0, base = 0;
        for (int it = 0; it < 6; ++it)
        {
            const double a = cAmp.g * (v[3] - cAmp.s); double in[6] { a, v[0] - v[1], v[1] - v[2], v[2] - v[3], v[3], 0.0 }, th[6]; for (int i = 0; i < 6; ++i) th[i] = quick::tanh (in[i]);
            const double ta = th[0]; y = amp * ta;
            base = k * (chain * y - rest);
            const double td = quick::tanh (vin - base), dBase = k * chain * amp * (1.0 - ta * ta) * cAmp.g;
            const double t1 = th[1], t2 = th[2], t3 = th[3], t4 = th[4];
            const double d1 = 1 - t1 * t1, d2 = 1 - t2 * t2, d3 = 1 - t3 * t3, d4 = 1 - t4 * t4, dd = 1 - td * td;
            const double f0 = v[0] - z[0] - h * r * (td - t1), f1 = v[1] - z[1] - h * (t1 - t2), f2 = v[2] - z[2] - h * (t2 - t3), f3 = v[3] - z[3] - h * (t3 - t4);
            // rows: [a0 b0 0 c] [l1 a1 b1 0] [0 l2 a2 b2] [0 0 l3 a3]; from the last up, each unknown in terms of the one before it
            const double a0 = 1 + h * r * d1, b0 = -h * r * d1, c0 = h * r * dd * dBase;
            const double l1 = -h * d1, a1 = 1 + h * (d1 + d2), b1 = -h * d2, l2 = -h * d2, a2 = 1 + h * (d2 + d3), b2 = -h * d3, l3 = -h * d3, a3 = 1 + h * (d3 + d4);
            const double q3 = -f3 / a3, m3 = -l3 / a3;                       // e3 = q3 + m3 e2
            const double n2 = a2 + b2 * m3, q2 = (-f2 - b2 * q3) / n2, m2 = -l2 / n2;
            const double n1 = a1 + b1 * m2, q1 = (-f1 - b1 * q2) / n1, m1 = -l1 / n1;
            const double e30 = m3 * m2 * m1, e3q = q3 + m3 * (q2 + m2 * q1);
            const double e0 = (-f0 - b0 * q1 - c0 * e3q) / (a0 + b0 * m1 + c0 * e30), e1 = q1 + m1 * e0, e2 = q2 + m2 * e1, e3 = q3 + m3 * e2;
            const double big = std::max (std::max (std::abs (e0), std::abs (e1)), std::max (std::abs (e2), std::abs (e3))), s = big > 2.0 ? 2.0 / big : 1.0;
            v[0] += s * e0; v[1] += s * e1; v[2] += s * e2; v[3] += s * e3;
            if (big < 3.0e-4) break;            // each step squares what is left: under 1e-7 of 50 mV
        }
        for (int i = 0; i < 4; ++i) { z[i] = 2.0 * v[i] - z[i]; x[i] = v[i]; }                 // trapezoidal: what the capacitor carries on with
        y = amp * quick::tanh (cAmp.process (v[3])); cBack.process (cPot.process (cOut.process (y)));
        return y;
    }

    Params p; Unit unit; int serial = 0; double slow = 0.0, lfo = 0.0;
    double fs = 192000.0, T = 1.0 / 192000.0, idle = 0.0;
    double ph = 0, note = 36, target = 36, bend = 0; int subCount = 0; bool gate = false, accented = false, sliding = false;
    double vC10 = 0, vEm = 8, x[4] {}, x1[4] {}, x2[4] {}, z[4] {}, env = kEnvRest, vC13 = kRef, vC42 = 12, vC36 = 0, ctl = 0, att = 1, lastHz = 500;
    double attK = 1, relK = 1, slideK = 1, attackK = 1;
    Hp cAmp, cOut, cPot, cBack, cIn, cVcaA, cVcaB, cVol; Biquad subLp;
};

} // namespace decade
