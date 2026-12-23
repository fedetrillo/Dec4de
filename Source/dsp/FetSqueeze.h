// FetSqueeze.h - a compressor that holds every note at the same height: one FET, half a 4558 to amplify and the other half to listen (Electro-Harmonix
// Soul Preacher, drawing of 1995). 9 V battery; all volts here from its middle, 4.3 V.
//
//   in        a follower; 220k, and after it a FET to the middle through 100n: the louder, the less gets past it
//   4558 A    11 times to 111 with SUSTAIN (10k + 100k over 1k and 10u, 330p across: at the most, 4.4 kHz is where the treble starts to go)
//   detector  4558 B turns the output over; the lower of the two, by a germanium diode each, opens a PNP with 20k in its emitter, which fills 1u.
//             4M7 empties it, and the gate hangs from it by 1M. So the output stays near 0.65 V, whatever goes in
//   out       10u, S1 (straight, or by 10k // 150n: half the bass), VOL 10k
//
// The drawing has two slips. The output of 4558 B is joined to its own input, which would leave it with nothing to do: here each has its diode. And the detector
// hangs after the 10u, where the middle is 0 V: solved whole like that (tests/fetsqueeze.cir) it does not compress. Here it hangs before it.
// Not on the drawing: the FET (3 V to close, 5 mA: it needs some 2.5 V or the peaks would empty the 1u through the PNP), and ATTACK, which is on the lid of the
// pedal of today: MED is the drawing's 1u, FAST 220n, SLOW 2.2u. They change the way back too, as its manual says.
// Left out: noise, a flat battery, and what the FET leaks after hours of silence.
#pragma once
#include <algorithm>
#include <cmath>
#include "Filters.h"

namespace decade
{
class FetSqueeze
{
public:
    struct Params { double sustain = 0.5, level = 0.5; int attack = 1; bool tight = false; };      // 0..1; attack 0 fast, 1 the drawing's, 2 slow

    void prepare (double rate)
    {
        fs = rate; const double k = 2.0 * fs; gc = k * 100e-9; gs = 1.0 / (220e3 + 1.0 / gc); gl = 1.0 / (270e3 + 1.0 / gc);
        gg = 1.0 / (1e3 + 1.0 / (k * 10e-6)); gf = k * 330e-12; gt = k * 150e-9;
        in.setLowPass (fs, 12.8); out.setLowPass (fs, 1.0); middle.setLowPass (fs, 1.6); reset();
    }
    void reset() { in.reset(); out.reset(); middle.reset(); now = want; tune(); hold = kMiddle - kClose; c3 = c4 = cg = jf = jt = 0.0; }      // as if it had just been played: empty, the first note comes out whole
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (fs <= 0) return;
        const auto glide = [] (double& a, double b) { a = std::abs (b - a) < 1e-4 ? b : a + 0.12 * (b - a); };
        glide (now.sustain, p.sustain); glide (now.level, p.level); glide (series, p.tight ? 10e3 : 1.0); now.attack = p.attack; tune();
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        // ---- the 220k and the FET, bent as it is: beta/2 (over+^2 - (over - v)+^2)
        const double e = std::clamp (in.highPass (x), -3.5, 3.5), over = hold - kMiddle + kClose, g = gs + gl, j = gs * (e - c3) + gl * c4; double v;
        {
            const double a = over > 0 ? over * over : 0.0, k = 0.5 * kBeta * a + g * over - j;
            if (k <= 0.0) v = (j - 0.5 * kBeta * a) / g; else v = over - 2.0 * k / (g + std::sqrt (g * g + 2.0 * kBeta * k));
        }
        const double i3 = gs * (e - v - c3), i4 = gl * (v - c4), plus = 270e3 * i4; c3 += 2.0 * i3 / gc; c4 += 2.0 * i4 / gc;
        // ---- 4558 A: until it reaches the battery its minus side follows the plus
        const double back = 1.0 / rf + gf, ig = gg * (plus - cg), o = std::clamp (plus + (ig + jf) / back, kDown, kUp);
        const double minus = (o * back - jf + gg * cg) / (back + gg), c = o - minus; cg += 2.0 * gg * (minus - cg) / (2.0 * fs * 10e-6); jf = 2.0 * gf * c - jf;
        // ---- the detector
        const double low = std::min (o, std::clamp (2.0 * middle.lowPass (o) - o, kDown, kUp));
        if (low < -0.45)
        {
            const double drop = 0.031 * std::log1p (-low / 47e3 / 0.3e-6), base = -low - drop, i = emitter (base), top = kMiddle - 20e3 * i - 0.1;
            if (hold < top) hold = std::min (top, hold + i / (fs * size));
            hold = std::max (std::min (hold, kMiddle - base + 0.6), hold - 0.02 / (fs * size));      // full, it runs back through the PNP
        }
        hold -= hold / (4.7e6 * size * fs);
        // ---- out
        const double w = out.highPass (o), gr = 1.0 / series, y = (w * (gr + gt) - jt) / (gr + gt + 1e-4); jt = 2.0 * gt * (w - y) - jt;
        return y * now.level * now.level;
    }
    double squeeze() const { const double over = hold - kMiddle + kClose; return over > 0 ? 20.0 * std::log10 (1.0 + 121e3 * kBeta * over) : 0.0; }      // dB taken off
    double held() const { return hold; }

private:
    static constexpr double kMiddle = 4.3, kUp = 3.4, kDown = -3.3, kClose = 3.0, kBeta = 2.0 * 5e-3 / (kClose * kClose);
    // the PNP: 20k and a junction
    static double emitter (double v)
    {
        if (v < 0.4) return 0.0;
        double i = v > 0.62 ? (v - 0.6) / 20e3 : 1e-7;
        for (int k = 0; k < 8; ++k) { const double s = (0.0259 * std::log (i / 1e-14) + 20e3 * i - v) / (0.0259 / i + 20e3); i = std::max (i - s, i * 0.1); if (std::abs (s) < 1e-3 * i) break; }
        return i;
    }
    void tune() { static constexpr double sizes[] { 0.22e-6, 1e-6, 2.2e-6 }; rf = 10e3 + 100e3 * now.sustain; size = sizes[now.attack]; }
    Params want, now; double fs = 0, gc = 0, gs = 0, gl = 0, gg = 0, gf = 0, gt = 0, rf = 6e4, size = 1e-6, series = 1.0, hold = 0, c3 = 0, c4 = 0, cg = 0, jf = 0, jt = 0; OnePole in, out, middle;
};
} // namespace decade
