// ZipFilter.h - a state-variable filter that opens with every note, New York, 1977: two 4558s, an LM324, three matched JFETs, 9 V.
//
//   input    47n, 43k, an amplifier with a bridged T in its feedback (4k7, 2 x 22n, 220R): 1 at the bottom, 21 dB more at 7 kHz
//   filter   a summing amplifier (4k7s) and two integrators, 2n2 and 4n7, each fed through 470R / 22R, a JFET with 160k across, and 5u.
//            The band goes back to the sum by 10k and the 100k pot Q, whose other end is only 1u to ground: there the resonance is
//            held by the rest of the circuit alone. 2k7 in series with the 2n2 pays for what the amplifiers are late
//   control  an amplifier with the third JFET in its feedback, between its input and a small voltage set by a trimmer (1M, 25k): whatever
//            current it is given, the JFET is that current over that voltage, and the other two are like it. The frequency goes with the current
//   RANGE    10k over 2k2 to an amplifier of 150 (1M5 over 10k) that only lets one side by, a diode, 33k and 4u7; two diodes, 27k (43k beside it)
//   ATTACK   1 is that; 2 puts 3n3 before the amplifier, so that only the pick is heard, and 100R with three diodes around the 33k
//   output   the band, or the low side, by 4u7 and 3k3 with 22n: 2.3 kHz, which takes off what the first amplifier put on
//
// Not on the drawing: the JFETs (1 mA/V2, 1.5 V, 5 pF at the gate, which with its 22M follows the middle of the channel from some 700 Hz up).
// Added, after the pedal with valves of 2001, whose drawing we do not have: a 12AX7 before the filter and one after it, each out of the way
// with its knob at 0; the envelope the other way round; and the trill, 6.3 Hz, as deep as the envelope.
#pragma once
#include <algorithm>
#include <cmath>
#include "FastTubes.h"

namespace decade
{
class ZipFilter
{
public:
    struct Params { double resonance = 0.5, frequency = 0.4, range = 0.5, master = 0.5, drive = 0.0, gain = 0.0; bool down = false, trill = false, quick = false, low = false; };      // 0..1

    void prepare (double sampleRate)
    {
        rate = sampleRate; every = std::max (1, (int) std::lround (rate / 12000.0));
        const auto pole = [this] (double rc) { return 1.0 - std::exp (-1.0 / (rc * rate)); };
        hpIn = pole (47e-9 * 53e3); hpDet = pole (2.2e-6 * 12e3); hpPick = pole (3.3e-9 * 12.5e3); hpOut = pole (4.7e-6 * 50e3); hpGate = pole (2.2e-4);
        lpOut = pole (22e-9 * 3.08e3); gT = 2.0 * 22e-9 * rate;
        k4 = 1.0 / (2.0 * 5e-6 * rate); k5 = 1.0 / (2.0 * 2.2e-9 * rate); k7 = 1.0 / (2.0 * 4.7e-9 * rate); k16 = 1.0 / (2.0 * 1e-6 * rate);
        first.prepare (rate); second.prepare (rate); reset();
    }
    void reset()
    {
        now = want; h1 = hd = hp = ho = lp = sa = sb = s4 = s5 = s6 = s7 = s16 = w1 = w2 = env = phase = 0.0; g1 = g2 = 5e-5; count = 0; side = want.low ? 1.0 : 0.0; way = want.down ? 1.0 : 0.0; shake = want.trill ? 1.0 : 0.0;
        first.reset(); second.reset(); pots(); open = want.down ? 0.8 : 0.05; control(); open = openTo; slope = 0.0;
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (every == 0) return;
        const auto glide = [] (double& a, double b) { a = std::abs (b - a) < 1e-4 ? b : a + 0.2 * (b - a); };
        glide (now.resonance, p.resonance); glide (now.frequency, p.frequency); glide (now.range, p.range); glide (now.master, p.master); glide (now.drive, p.drive); glide (now.gain, p.gain);
        now.down = p.down; now.trill = p.trill; now.quick = p.quick; now.low = p.low; pots();
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if (gainMix > 0.0) x += gainMix * (gainOut * first.process (gainIn * x) - x);
        h1 += hpIn * (x - h1); x -= h1;
        const double t = (2.0 * x + 4.7e3 * gT * (x + sa) + sa - sb) / (2.0 + 1.0 / (gT * 220.0) + 4.7e3 * gT), a = rail (x - 4.7e3 * gT * (t - x - sa));
        sa = 2.0 * (t - x) - sa; sb = 2.0 * (a - t) - sb;
        detect (a);
        if (--count <= 0) { count = every; control(); slope = (openTo - open) / every; }
        open += slope;
        double y = filter (a);
        ho += hpOut * (y - ho); y -= ho; lp += lpOut * (0.934 * y - lp); y = lp;
        if (driveMix > 0.0) y += driveMix * (driveOut * second.process (driveIn * y) - y);
        return level * y;
    }
    double frequency() const { const double g = 2.0 * kBeta * soft (open) * softSlope (open) + 1.0 / 160e3; return 0.044715 * g / (1.0 + g * kDivider) / (2.0 * kPi * std::sqrt (2.2e-9 * 4.7e-9)); }      // where the filter is now
    double opened() const { return std::clamp (std::log2 (frequency() / 60.0) / 6.3, 0.0, 1.0); }      // the same, 0..1 by octaves
    double envelope() const { return env; }

private:
    static constexpr double kPi = 3.14159265358979, kBeta = 1e-3, kDivider = 470.0 * 22.0 / 492.0, kFast = 0.03;
    // the bending part of an output near the supplies
    static double rail (double v) { const double m = std::abs (v); return m < 2.8 ? v : std::copysign (2.8 + 0.7 * std::tanh ((m - 2.8) / 0.7), v); }
    static double rail (double v, double& d) { const double m = std::abs (v); if (m < 2.8) { d = 1.0; return v; } const double t = std::tanh ((m - 2.8) / 0.7); d = 1.0 - t * t; return std::copysign (2.8 + 0.7 * t, v); }
    // how far a JFET is above its threshold, rounded off below it
    static double soft (double o) { return o > 0.6 ? o : kFast * std::log1p (std::exp (o / kFast)); }
    static double softSlope (double o) { return 1.0 / (1.0 + std::exp (-o / kFast)); }
    static double channel (double o, double v)      // its conductance with v across, the source at ground, and the 160k
    {
        const double a = soft (o), b = soft (o - v); return (std::abs (v) < 1e-6 ? 2.0 * kBeta * a * softSlope (o) : kBeta * (a * a - b * b) / v) + 1.0 / 160e3;
    }

    // a 12AX7: 100k at the plate from 250 V, 1k5 and 22u at the cathode; the grid, by 68k, takes current above it
    struct Valve
    {
        double hp = 0, k = 0, rate = 48000, vp = 160.0, vk = 1.2, rest = 160.0, restK = 1.2;
        void prepare (double fs)
        {
            rate = fs; hp = 1.0 - std::exp (-1.0 / (22e-9 * 470e3 * fs)); k = 1.0 / (22e-6 * fs); vk = 1.2; vp = 160.0;
            for (int i = 0; i < 400; ++i) { plate (0.0); vk += 0.2 * (1.5e3 * (250.0 - vp) / 100e3 - vk); } rest = vp; restK = vk;
        }
        void reset() { vp = rest; vk = restK; h = 0.0; }
        void plate (double vg)
        {
            for (int i = 0; i < 12; ++i)
            {
                double dg, dp; const double ip = fast::triode (vg - vk, vp, dg, dp), d = (vp - 250.0 + 100e3 * ip) / (1.0 + 100e3 * dp); vp = std::clamp (vp - std::clamp (d, -60.0, 60.0), 0.5, 250.0); if (std::abs (d) < 1e-4) break;
            }
        }
        double process (double x)       // near 1 for a small signal
        {
            const double over = x - vk + 0.35, vg = over > 0.0 ? x - over * over / (over + 0.25) * 0.94 : x;
            plate (vg); vk += k * ((250.0 - vp) / 100e3 - vk / 1.5e3);
            const double y = (rest - vp) / 58.0; h += hp * (y - h); return y - h;
        }
        double h = 0;
    };

    void pots()
    {
        const auto mix = [] (double v) { return std::clamp (v / 0.08, 0.0, 1.0); };      // a valve comes in over the first turn of its knob
        gainMix = mix (now.gain); gainIn = 0.8 * std::pow (16.0, now.gain); gainOut = 1.25 * std::pow (16.0, -0.55 * now.gain);
        driveMix = mix (now.drive); driveIn = 0.5 * std::pow (24.0, now.drive); driveOut = 2.0 * std::pow (24.0, -0.72 * now.drive); level = 3.0 * now.master * now.master;
        // what reaches the input of the sum from the guitar, from the band and from the 1u: two nodes, the wiper and the sum
        const double q = std::clamp (now.resonance, 0.0, 1.0), ga = 1.0 / (100e3 * q + 50.0), gb = 1.0 / (100e3 * (1.0 - q) + 50.0 + k16), gs = 1.0 / 10e3, gi = 1.0 / 4.7e3;
        const double wn = ga + gb + gs, den = 2.0 * gi + gs - gs * gs / wn; fromIn = gi / den; fromBand = gs * ga / wn / den; fromCap = gs * gb / wn / den;
        wIn = gs / wn; wBand = ga / wn; wCap = gb / wn; gCap = gb;
        small = 4.5 / (1e6 / (25e3 * std::pow (0.1, now.frequency)) + 1.0);      // the trimmer, by equal steps to the ear: 110 mV to 11
    }
    void detect (double a)
    {
        double v = a * (2.2 + 10.0 * now.range) / 12.2; hd += hpDet * (v - hd); v -= hd; hp += hpPick * (v - hp); if (now.quick) v -= hp;
        const double out = std::max (-125.0 * v - 0.6, -3.9), pull = env - 0.55 + (-out);      // env is under 0, as in the circuit
        double i = 0.0; if (pull > 0.0) i = pull / 33e3; if (now.quick && pull > 1.65) i += std::min ((pull - 1.65) / 100.0, 10e-3);
        env += (-i + load() * (1.0 / 27e3 + 1.0 / 43e3)) / (4.7e-6 * rate); if (env > 0.0) env = 0.0;
    }
    double load() const { const double v = -env - 1.0; return v > 0.5 ? v : 0.05 * std::log1p (std::exp (v / 0.05)); }      // past the two diodes
    void control()
    {
        const double step = every / rate, to = 1.0 - std::exp (-step / 0.004);
        way += to * ((now.down ? 1.0 : 0.0) - way); shake += to * ((now.trill ? 1.0 : 0.0) - shake); side += to * ((now.low ? 1.0 : 0.0) - side);
        phase += 6.3 * step; if (phase >= 1.0) phase -= 1.0;
        double i = load() / 27e3; i *= 1.0 - 0.45 * shake * (1.0 - std::cos (2.0 * kPi * phase));
        i = (1.0 - way) * i + way * std::max (0.0, 70e-6 - i) + 1.117 / 1.5025e6;
        double o = openTo;      // the JFET that makes this current at that voltage
        for (int n = 0; n < 30; ++n)
        {
            const double a = soft (o), b = soft (o - small), f = kBeta * (a * a - b * b) + small / 160e3 - i, d = 2.0 * kBeta * (a * softSlope (o) - b * softSlope (o - small));
            const double m = std::clamp (f / std::max (d, 1e-9), -0.15, 0.15); o = std::clamp (o - m, -0.3, 2.0); if (std::abs (m) < 1e-6) break;
        }
        openTo = o;
    }
    double filter (double in)
    {
        const double r1 = kDivider + 1.0 / g1 + k4, r2 = kDivider + 1.0 / g2 + k4;
        // the first integrator: 4M7 beside 2n2 and its resistor, less what the amplifiers' own lateness (3 MHz) takes from it
        const double gs = 1.0 / (1545.0 + k5), z1 = 1.0 / (1.0 / 4.7e6 + gs), z2 = 1.0 / (1.0 / 4.7e6 + 1.0 / k7), d = 22.0 / 492.0;
        const double a1 = -z1 * d / r1, b1 = z1 * s4 / r1 - z1 * gs * s5, a2 = -z2 * d / r2, b2 = z2 * s6 / r2 - z2 / k7 * s7, base = 2.0 * (fromIn * in + fromCap * s16);
        double u = last, y1 = 0, y2 = 0;
        for (int i = 0; i < 12; ++i)      // the slope is never under 1
        {
            double d1, d2, d0; y1 = rail (a1 * u + b1, d1); y2 = rail (a2 * y1 + b2, d2); const double r = rail (base + 2.0 * fromBand * y1 - y2, d0);
            const double e = (u - r) / (1.0 - d0 * d1 * a1 * (2.0 * fromBand - d2 * a2)); u -= e; if (std::abs (e) < 1e-7) break;
        }
        y1 = rail (a1 * u + b1); y2 = rail (a2 * y1 + b2); last = u;
        const double i1 = (d * u - s4) / r1, i2 = (d * y1 - s6) / r2;
        s4 += 2.0 * k4 * i1; s6 += 2.0 * k4 * i2; s5 += 2.0 * k5 * gs * (-y1 - s5); s7 = 2.0 * -y2 - s7;
        const double sum = 0.5 * (base + 2.0 * fromBand * y1), wiper = wIn * sum + wBand * y1 + wCap * s16; s16 += 2.0 * k16 * gCap * (wiper - s16);
        // the channels for the next sample: how far they are open depends a little on what is across them
        const double v1 = i1 / g1, v2 = i2 / g2; w1 += hpGate * (0.5 * v1 - w1); w2 += hpGate * (0.5 * v2 - w2);
        g1 = channel (open + 0.5 * v1 - w1, v1); g2 = channel (open + 0.5 * v2 - w2, v2);
        return y1 + side * (y2 - y1);
    }

    Params want, now; Valve first, second; int every = 0, count = 0;
    double rate = 48000, hpIn = 0, hpDet = 0, hpPick = 0, hpOut = 0, hpGate = 0, lpOut = 0, gT = 1, k4 = 0, k5 = 0, k7 = 0, k16 = 0;
    double h1 = 0, hd = 0, hp = 0, ho = 0, lp = 0, sa = 0, sb = 0, s4 = 0, s5 = 0, s6 = 0, s7 = 0, s16 = 0, w1 = 0, w2 = 0, g1 = 5e-5, g2 = 5e-5, last = 0;
    double env = 0, phase = 0, side = 0, way = 0, shake = 0, open = 0, openTo = 0, slope = 0, small = 0.04;
    double gainMix = 0, gainIn = 1, gainOut = 1, driveMix = 0, driveIn = 1, driveOut = 1, level = 1, fromIn = 0, fromBand = 0, fromCap = 0, wIn = 0, wBand = 0, wCap = 0, gCap = 0;
};
} // namespace decade
