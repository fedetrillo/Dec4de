// RingMod.h - ring modulator of the early seventies: an oscillator and a four-quadrant multiplier (1495), with a squelch that shuts it between notes.
//
//   preamp      0.33u, VOLUME 50k, 10k and 200p; half a 1458 with 47k over 1k and 20u: gain 48, so past the middle a hot guitar clips it
//   oscillator  a Wien bridge round a 741: two capacitors of 15n (HIGH) or 15n and 0.15u together (LOW), PITCH two pots of 50k each behind 4k7.
//               Two 1N746 back to back at the middle of the series arm hold it at a few volts, softly: nearly a sine. 17 to 205 Hz, and 190 to 2250
//   multiplier  the guitar by 18k and 47k, the oscillator by half, 10k in both emitters, 4k7 for the current, 3k3 of load; 20u, 47k
//   squelch     a rectifier of both halves, times ten, plus what the trimmer adds; a diode, 1k, 20u and 10k to the gate of a 2N4360 which
//               shorts the multiplier's sound to ground until there is playing. Then the other half of a 1458, 48 again
//   mixer       guitar and multiplier by 47k + 47k each into 47k; MODULATION, 50k, grounds the middle of one or of the other
//
// Not on the drawing: the JFET (4 V and 10 mA; the type goes from 0.7 to 10 V), the knee of the zeners, where the multiplier's guitar input runs out
// of room (about 4 V up), what is left of the carrier once nulled (-40 dB) and the guitar (10k). PITCH moves evenly in octaves, which
// linear pots would not. SQUELCH is the trimmer inside, only the part of its way that does something. Added: TOUCH, the playing raises the pitch
// as a foot on the pitch pedal would. The MODULATE switch is on the box but not on the drawing: off, here, is MODULATION at 0.
#pragma once
#include <algorithm>
#include <cmath>

namespace decade
{
class RingMod
{
public:
    struct Params { double volume = 0.5, pitch = 0.5, modulation = 1.0, squelch = 0.5, touch = 0.0; bool high = true, on = true; };      // 0..1

    void prepare (double sampleRate)
    {
        fs = sampleRate; glide = 1.0 - std::exp (-1.0 / (0.008 * fs)); loop = 1.0 - std::exp (-2.0 * kPi * 1.0e6 / 48.0 / fs); slew = 0.5e6 / fs;
        rf = 1.0 - std::exp (-1.0 / (12.5e3 * 200e-12 * fs)); attack = 1.0 - std::exp (-1.0 / (0.004 * fs)); release = 1.0 - std::exp (-1.0 / (0.18 * fs)); reset();
    }
    void reset()
    {
        aim(); vol = volTo; dry = dryTo; wet = wetTo; octaves = octavesTo; env = rfed = vIn = vC3 = pre = post = vOut = vNode = 0.0;
        gate = std::max (0.0, trim - 0.6) * 10.0 / 11.0; v1 = i1 = i2 = mid = 0.0; v2 = 0.8; tune();
    }
    void set (const Params& p) { want = p; if (fs > 0.0) { aim(); tune(); } }          // every 32 samples or so

    // guitar volts in, volts at the output jack
    double process (double x)
    {
        const double a = std::abs (x); env += (a > env ? attack : release) * (a - env);
        vol += glide * (volTo - vol); dry += glide * (dryTo - dry); wet += glide * (wetTo - wet);
        // in: the guitar and 0.33u into 50k
        const double in = (x - vIn) / 60e3; vIn += in / (0.33e-6 * fs); rfed += rf * (vol * 50e3 * in - rfed);
        amp (pre, 48.0 * rfed - 47.0 * vC3); vC3 += (pre - vC3) / (48e3 * 20e-6 * fs);
        // squelch
        const double v = std::min (kRail, pre * (pre > 0.0 ? 9.61 : -10.0) + trim) - 0.6;
        gate += ((v > gate ? (v - gate) / 1e3 : 0.0) - gate / 10e3) / (20e-6 * fs);
        // the multiplier, and the JFET across what comes out of it
        double y = 0.723 * pre + kLeak; if (y > kRoom) y = kRoom + 0.8 * std::tanh ((y - kRoom) / 0.8);
        const double m = 0.0287 * y * 0.5 * carrier(); vOut += (m - vOut) / (0.7 * fs);
        const double g = 5e-3 * std::max (0.0, 1.0 - (gate - 0.5 * vNode) / 4.0); vNode = (m - vOut) / (1.0 + 47e3 * (g + 1.0 / 2.7e6));
        amp (post, 48.0 * vNode);
        return dry * pre + wet * post;
    }
    double carrier()          // the oscillator, a step of it: volts at its output
    {
        const double a = 2.0 * fs * cap, s = cond / (a + 2.0 * cond), r = (a * v2 + i2) * s / cond; double z = 0, n = 0;
        for (int k = 0; k < 8; ++k)
        {
            zener (mid, z, n); n = std::max (n, 0.0); const double w = r + s * mid, f = a * (kGain * w - mid - v1) - i1 - z - (mid - w) * cond, d = f / (a * (kGain * s - 1.0) - n - (1.0 - s) * cond);
            mid -= std::clamp (d, -1.0, 1.0); if (std::abs (d) < 1e-6) break;
        }
        zener (mid, z, n); v2 = r + s * mid; const double out = kGain * v2; v1 = out - mid; i1 = z + (mid - v2) * cond; i2 = (mid - 2.0 * v2) * cond; return out;
    }
    double hertz() const { return cond / (2.0 * kPi * cap); }
    double gateVolts() const { return gate; }

private:
    static constexpr double kPi = 3.14159265358979324, kRail = 13.5, kGain = 3.12, kRoom = 3.4, kLeak = 0.03;
    static void zener (double v, double& i, double& g)      // 3.3 V at 20 mA, and very round below that
    {
        const double e = (std::abs (v) - 0.65) / 3.3; if (e <= 0.0) { i = g = 0.0; return; }
        const double e2 = e * e, e6 = e2 * e2 * e2; i = std::copysign (0.02 * e6 * e, v); g = 0.02 * 7.0 * e6 / 3.3;
    }
    void amp (double& y, double to) const { y = std::clamp (y + std::clamp (loop * (to - y), -slew, slew), -kRail, kRail); }      // half a 1458 at a gain of 48
    void aim()
    {
        volTo = std::clamp (want.volume, 0.0, 1.0); trim = 6.0 * (1.0 - want.squelch); octavesTo = std::clamp (want.pitch, 0.0, 1.0);
        const double m = want.on ? std::clamp (want.modulation, 0.0, 1.0) : 0.0, a = leg (1.0 - m), b = leg (m); dryTo = a / (3.0 - a - b); wetTo = b / (3.0 - a - b);
    }
    static double leg (double t) { return t <= 0.0 ? 0.0 : 1.0 / (2.0 + 47.0 / (50.0 * t)); }
    void tune()
    {
        octaves += 0.3 * (std::min (1.0, octavesTo + want.touch * std::min (1.0, 2.5 * env)) - octaves);
        cap = want.high ? 15e-9 : 165e-9; cond = std::pow (54.7 / 4.7, octaves) / 54.7e3;
    }
    Params want; double fs = 0, glide = 0, loop = 0, slew = 0, rf = 0, attack = 0, release = 0, volTo = 0, dryTo = 0, wetTo = 0, octavesTo = 0, trim = 0;
    double vol = 0, dry = 0, wet = 0, octaves = 0, env = 0, rfed = 0, vIn = 0, vC3 = 0, pre = 0, post = 0, vOut = 0, vNode = 0, gate = 0;
    double cap = 15e-9, cond = 1e-4, v1 = 0, v2 = 0, i1 = 0, i2 = 0, mid = 0;
};
} // namespace decade
