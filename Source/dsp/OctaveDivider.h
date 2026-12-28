// OctaveDivider.h - an octave below by turning the note itself on and off every other cycle (Korg OCT-1, its own schematic).
//
//   in       10k, 22n, 1M: a follower. From here the straight sound, the OTA and the detector
//   POLARITY 4558 x5.2 (470k over 91k + 22k) the right way up, or upside down (470k over 91k): which peaks are counted
//   filter   22k / 10n, Sallen-Key 330k + 330k, 2n2, 220p (690 Hz, Q 1.6), 3k3 / 3n3, 22n into 1M
//   peak     a TL062 and a diode fill 47n through 1k, 1M empties it. It hears the note through 220k and 1M + 1n5: at 82 % of it from
//            100 Hz up, so that every top stands clear of the last one
//   divider  a comparator: the note falling back below that voltage clocks half a 4013, which goes up on one peak and down on the next
//   gate     its output, through a diode over 47k / 10k, then 10k / 22n and 100k, is the current of a 13600: 2 uA or 62 uA
//   OTA      the note through 5k1 / 470 ohm; 47k // 3n3; darlington; 27k / 22n, EFFECT LEVEL 100k linear, 220k
//   mix      DIRECT LEVEL 100k linear, 100k; 220k around a 4558, and another one turns it back: straight up to 2.2 times
//
// The trimmer (null of the OTA) is taken as well set. Not on the drawing: TRACK, two more poles in front of the detector alone, from
// 10 kHz (nothing: the drawing) down to 50 Hz, as loud as before at 150. Bright strings have several peaks in every cycle, and it counts them all without it.
#pragma once
#include <algorithm>
#include <cmath>

namespace decade
{
class OctaveDivider
{
public:
    struct Params { double direct = 0.5, effect = 0.5, track = 0.0; bool inverted = false; };      // 0..1

    void prepare (double rate)
    {
        h = 1.0 / rate; slew = 32.0 / (0.03 * rate); now = want; buildFilter();
        kIn = lp (10e3 + 1e6, 22e-9); kTop = lp (3.3e3, 3.3e-9); kNode = lp (1e6 * 22e6 / 23e6, 22e-9);
        kFill = 1.0 - std::exp (-h / (1e3 * 47e-9)); kEmpty = std::exp (-h / (1.001e6 * 47e-9)); kLag = lp (1.22e6, 1.5e-9);
        kOn = 1.0 - std::exp (-h / ((10e3 + 0.4e3) * 22e-9)); kOff = 1.0 - std::exp (-h / ((10e3 + 8.25e3) * 22e-9)); kOta = lp (47e3, 3.3e-9); kOut = lp (147e3, 1e-6); kC3 = lp (127e3, 1e-6);
        reset();
    }
    void reset()
    {
        now = want; pots(); in = dull1 = dull2 = top = node = lag = ota = c3 = dark = out = {}; for (auto& v : sk) v = 0; hold = kRest; above = true; up = false; gate = kLow; last = before = 0;
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (slew <= 0) return;
        const auto glide = [this] (double& a, double b) { if (a == b) return false; a = std::abs (b - a) <= slew ? b : a + (b > a ? slew : -slew); return true; };
        const bool a = glide (now.direct, p.direct), b = glide (now.effect, p.effect), c = glide (now.track, p.track); now.inverted = p.inverted; if (a || b || c) pots();
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        const double v = in.high (x, kIn) * (1.0 / 1.01);
        // ---- the detector
        const double n = kRest + node.high (top.low (filter (lift * dull2.low (dull1.low (rail ((now.inverted ? -470.0 / 91.0 : 1.0 + 470.0 / 113.0) * v), kDull), kDull)), kTop), kNode);
        const double heard = n - lag.high (n, kLag) * (0.22 / 1.22);      // 1M and 1n5 at the foot of 220k
        hold = kEmpty * hold; if (heard > hold) hold += kFill * (heard - hold);
        const double over = n - hold; const bool is = over > 0; double part = 1.0;      // how much of this sample the divider has been as it is now
        const bool was = up; if (above && ! is) { up = ! up; part = std::clamp (over / (over - last), 0.0, 1.0); }
        above = is; last = over;
        if (part < 1.0) charge (was, 1.0 - part);
        charge (up, part);
        // ---- the note through the OTA
        const double amps = std::max (0.0, gate - 1.3) / 100e3, i = amps * std::tanh (v * (470.0 / 5570.0) / (2.0 * 0.02585));
        const double low = dark.low (c3.high (ota.low (47e3 * i, kOta), kC3) * divide, kDark);
        return out.high (rail (rail (straight * v + octave * low)), kOut) * (47.0 / 47.47);
    }
    bool high() const { return up; }                    // the divider
    double held() const { return hold; }

private:
    static constexpr double kRest = 4.5 / 23.0, kLow = 9.0 * 10.0 / 57.0, kHigh = 8.2;      // 22M from the battery; what the gate's capacitor goes to
    struct Pole
    {
        double s = 0;
        double low (double x, double k) { const double v = (x - s) * k, y = v + s; s = y + v; return y; }
        double high (double x, double k) { return x - low (x, k); }
    };
    double lp (double r, double c) const { const double g = std::tan (std::min (1.5, 0.5 * h / (r * c))); return g / (1.0 + g); }
    static double rail (double x) { const double a = std::abs (x); return a < 2.6 ? x : std::copysign (2.6 + 0.6 * std::tanh ((a - 2.6) / 0.6), x); }      // a 4558 on 9 V
    void charge (bool on, double t)
    {
        const double k = on ? kOn : kOff, target = on ? kHigh : kLow; gate += (t >= 1.0 ? k : 1.0 - std::pow (1.0 - k, t)) * (target - gate);
    }
    // 22k / 10n loaded by the Sallen-Key: three capacitors, trapezoidal. States: 10n, 2n2 (across both 330k's end and the output), 220p
    void buildFilter()
    {
        static constexpr double R = 330e3, a = 1.0 / (22e3 * 10e-9), b = 1.0 / (R * 10e-9), c = 1.0 / (R * 2.2e-9), d = 1.0 / (R * 220e-12);
        const double A[3][3] { { -a - b, b, b }, { c, -2.0 * c, -c }, { 0, d, 0 } }, g = 0.5 * h; double m[3][3], q[3][3], inv[3][3];
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { m[i][j] = (i == j) - g * A[i][j]; q[i][j] = (i == j) + g * A[i][j]; }
        const double det = m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0]) + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]);
        for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { const int r = (j + 1) % 3, s = (j + 2) % 3, t = (i + 1) % 3, u = (i + 2) % 3; inv[i][j] = (m[r][t] * m[s][u] - m[r][u] * m[s][t]) / det; }
        for (int i = 0; i < 3; ++i) { drive[i] = inv[i][0] * g * a; for (int j = 0; j < 3; ++j) { step[i][j] = 0; for (int k = 0; k < 3; ++k) step[i][j] += inv[i][k] * q[k][j]; } }
    }
    double filter (double x)
    {
        const double u = x + before, s0 = sk[0], s1 = sk[1], s2 = sk[2]; before = x;
        for (int i = 0; i < 3; ++i) sk[i] = step[i][0] * s0 + step[i][1] * s1 + step[i][2] * s2 + drive[i] * u;
        return sk[2];
    }
    void pots()
    {
        const auto side = [] (double a, double b) { return a * b / std::max (1.0, a + b); };
        const double k = std::clamp (now.direct, 0.0, 1.0), e = std::clamp (now.effect, 0.0, 1.0);
        const double d = side (k * 100e3, 100e3), o = side (e * 100e3, 220e3), load = (1.0 - e) * 100e3 + o;
        straight = 2.2 * d / ((1.0 - k) * 100e3 + d); octave = o / load; divide = load / (load + 27e3);
        kDark = lp (side (27e3, load), 22e-9);
        const double corner = 10e3 * std::pow (0.005, std::sqrt (std::clamp (now.track, 0.0, 1.0))), full = 150.0 / corner; kDull = lp (1.0, 1.0 / (2.0 * 3.14159265 * corner)); lift = 1.0 + full * full;
    }
    Params now, want; double h = 1.0 / 96000.0, slew = 0;
    double kIn = 0, kTop = 0, kNode = 0, kFill = 0, kEmpty = 0, kLag = 0, kOn = 0, kOff = 0, kOta = 0, kOut = 0, kC3 = 0, kDark = 0, kDull = 0, straight = 0, octave = 0, divide = 1, lift = 1;
    double step[3][3] {}, drive[3] {}, sk[3] {}, hold = kRest, gate = kLow, last = 0, before = 0; bool above = true, up = false;
    Pole in, dull1, dull2, top, node, lag, ota, c3, dark, out;
};
} // namespace decade
