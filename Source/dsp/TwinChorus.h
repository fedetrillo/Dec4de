// TwinChorus.h - two choruses that take turns with one bucket-brigade chip, after the factory drawing of the Ibanez PC10 (MN3207, MN3102, 9 V).
//
//   in      a follower; x 1, and 5.7 above 2.3 kHz (47k // 10k + 6.8n over 47k // 100p). The output has the opposite, and hiss goes down with it
//   line    x 1 where the FLANGE pot comes back in (22n, 100k + the REPEAT trimmer); 4.7k and two diodes, so nothing over 0.6 V gets on;
//           a low-pass at 7.3 kHz; 1024 stages; 33n, 10k, 2.7n, 51k and a low-pass of the other kind at 8 kHz. No lows: 80 Hz and down stay straight
//   out     guitar and line through 47k each. The other output, guitar less line, is left out: the board is mono
//   clock   20p emptied by a transistor whose base is at 9.1k from a diode with the same current: an exponential of the control volts, with
//           1u that rounds the corners of the sweeps
//   A       a triangle, SPEED 0.6 to 6.4 Hz, WIDTH by 620k: a little to both sides of a short delay
//   B       a triangle, SPEED 0.03 to 1.3 Hz; WIDTH goes from the volts of D-TIME to all of the triangle, by 82k: with it all up D-TIME does nothing
//   A / B   1M and 0.47u at the FETs of each: one comes in while the other goes, and for a moment the clock hears both
//   silence a FET takes the line away when the guitar stops: x 1100, a rectifier, 33 ms
//
// The clock is counted, not turned into milliseconds: a sound comes out 512 periods after it went in, whatever the clock did meanwhile.
// tests/test_twinchorus.cpp has the filters whole beside these.
// Chosen: how much the 20p is with all that hangs from it (40p), the four trimmers (A at the long end of what it can do, B so that it goes from under
// one ms to fifteen, REPEAT just before it howls), the chip bends like its data sheet more or less, op-amps on 5 V that swing 1.6 V each way.
// Not as drawn: R97 goes to ground there, and A would not swing at all; here to the 2.5 V, as in B. D-TIME is longer to the right; as drawn, shorter.
// Left out: noise, and what folds over when the clock is slowest.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "CircuitStage.h"

namespace decade
{
class TwinChorus
{
public:
    enum Mode { onlyA, turns, onlyB };
    struct Params { double speedA = 0.4, widthA = 0.6, speedB = 0.4, widthB = 0.6, flange = 0.0, time = 0.6; Mode mode = onlyA; bool second = false; };      // second: whose turn it is

    void prepare (double sampleRate)
    {
        fs = sampleRate; const double k = 2.0 * fs;
        first (dcIn, 0, 510e3 * 47e-9, 1, 510e3 * 47e-9); first (shelf, 1, 6.8e-9 * 57e3, 1, 6.8e-9 * 10e3); first (top, 1, 0, 1, 47e3 * 100e-12); first (into, 0, 0.1, 1, 0.1); first (bias, 0, 3.3e-3, 1, 3.3e-3);
        {   // 47k // 100p // (10k + 6.8n), times 1 / 47k
            const double t = 10e3 * 6.8e-9, c = 47e3 * 100e-12, b1 = t * k, a1 = (t + c + 47e3 * 6.8e-9) * k, a2 = t * c * k * k, n = 1.0 / (1.0 + a1 + a2);
            after = {}; after.b0 = (1 + b1) * n; after.b1 = 2 * n; after.b2 = (1 - b1) * n; after.a1 = (2 - 2 * a2) * n; after.a2 = (1 - a1 + a2) * n;
        }
        g8 = k * 10e-9; g9 = k * 470e-12; const double G = 1e-4; al = 1.0 + g9 / G; two = 2.0 * G + g8; den = 1.0 / (al * two - G - g8);
        filter = CircuitStage(); build (filter); filter.finalise (fs); rec = filter.node ("w");
        size = (int) (0.14 * fs) + 8; line.assign ((size_t) size, 0.0); count.assign ((size_t) size, 0.0); reset();
    }
    // from the chip's output to the 47k of the mixer, B or A on; also for the test
    static void build (CircuitStage& c)
    {
        c.setInput ("chip", 300.0); c.addResistor ("chip", "0", 56e3); c.addCapacitor ("chip", "a", 33e-9); c.addResistor ("a", "b", 10e3); c.addCapacitor ("b", "0", 2.7e-9); c.addResistor ("b", "c", 51e3);
        c.addCapacitor ("c", "0", 1e-9); c.addResistor ("c", "m", 51e3); c.addCapacitor ("m", "o", 100e-12); c.addResistor ("c", "o", 75e3); c.addLinearAmp ("0", "m", "o", 1e5, 50.0);
        c.addCapacitor ("o", "d", 1e-6); c.addResistor ("d", "e", 4.7e3); c.addResistor ("e", "0", 100e3); c.addCapacitor ("e", "f", 1e-6); c.addResistor ("f", "0", 100e3); c.addResistor ("f", "g", kFet);
        c.addResistor ("g", "0", 100e3); c.addResistor ("g", "0", 100e3); c.addCapacitor ("g", "w", 1e-6); c.addResistor ("w", "0", 23.5e3);
    }
    void reset()
    {
        for (auto* f : { &dcIn, &shelf, &top, &into, &bias, &after }) f->s1 = f->s2 = 0.0;
        filter.reset(); j8 = j9 = vn = c6 = gate = 0.0; triA = triB = 0.0; upA = upB = true;
        capA = playsB() ? 0.0 : 5.0; capB = 5.0 - capA; x35 = 0.55; for (int i = 0; i < 400; ++i) control (1e-3, false);
        clock = goal = hertz(); std::fill (line.begin(), line.end(), 0.0);
        w = 0; r = 1; total = 0.0; for (int i = 0; i < size; ++i) count[(size_t) ((size - i) % size)] = -clock / fs * i;
        until = 0;
    }
    void set (const Params& n) { p = n; }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if (--until < 0) { until = kTick - 1; control (kTick / fs, true); goal = hertz(); step = (goal - clock) / kTick; }
        clock += step; total += clock / fs;
        const double d = -std::clamp (top.run (shelf.run (dcIn.run (x))), -3.8, 3.8);

        // what comes out of the chip went in 512 clocks ago
        const double at = total - 512.0; w = next (w); count[(size_t) w] = total; line[(size_t) w] = 0.0;
        while (next (next (next (r))) != w && count[(size_t) next (r)] <= at) r = next (r);
        const double c0 = count[(size_t) r], c1 = count[(size_t) next (r)], t = std::clamp ((at - c0) / std::max (c1 - c0, 1e-9), 0.0, 1.0);
        const double y0 = line[(size_t) (r == 0 ? size - 1 : r - 1)], y1 = line[(size_t) r], y2 = line[(size_t) next (r)], y3 = line[(size_t) next (next (r))];
        const double chip = y1 + 0.5 * t * (y2 - y0 + t * (2 * y0 - 5 * y1 + 4 * y2 - y3 + t * (3 * (y1 - y2) + y3 - y0)));

        // the FET that takes it away in silence
        const double e = std::min (std::abs (d) * 1100.0, 3.8) - 1.1; gate += (e > gate ? 1.0 / (1e-3 * fs) : 1.0 / (33e-3 * fs)) * (std::max (e, 0.0) - gate);
        const double wet = filter.process (chip, rec) * (0.11 + 0.89 * std::clamp ((gate - 0.4) / 0.5, 0.0, 1.0));

        // round again by the FLANGE pot
        const double v = p.flange * wet * onB, rr = 100e3 + kRepeat + 100e3 * p.flange * (1.0 - p.flange), i = (v - c6) / (rr + 0.5 / (fs * 22e-9)); c6 += i / (fs * 22e-9);
        push (std::clamp (-into.run (d) - 100e3 * i, -3.8, 3.8));
        return -after.run (d + wet * (onA + onB));
    }
    double clockHz() const { return clock; }
    double milliseconds() const { return 512e3 / clock; }      // while the clock stands still
    double sweep() const { return std::clamp (0.5 + 0.5 * (playsB() ? triB : triA) / kTop, 0.0, 1.0); }
    bool playsB() const { return p.mode == onlyB || (p.mode == turns && p.second); }
    static constexpr double kRepeat = 80e3;

private:
    static constexpr int kTick = 16;
    static constexpr double kFet = 600.0, kSwing = 1.6, kTop = kSwing * 33.0 / 47.0, kClockA = 3.25, kClockB = 2.2;      // volts at the trimmers' wipers
    struct Two { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1 = 0, s2 = 0; double run (double x) { const double y = b0 * x + s1; s1 = b1 * x - a1 * y + s2; s2 = b2 * x - a2 * y; return y; } };
    void first (Two& f, double n0, double n1, double d0, double d1) const { const double k = 2.0 * fs, a = 1.0 / (d0 + d1 * k); f = {}; f.b0 = (n0 + n1 * k) * a; f.b1 = (n0 - n1 * k) * a; f.a1 = (d0 - d1 * k) * a; }
    int next (int i) const { return i + 1 == size ? 0 : i + 1; }
    static void turn (double& t, bool& up, double d) { t += up ? d : -d; if (t > kTop) { t = 2 * kTop - t; up = false; } else if (t < -kTop) { t = -2 * kTop - t; up = true; } }
    // the sweeps, the switches and the volts of the clock, over dt seconds
    void control (double dt, bool sweeps)
    {
        if (sweeps)
        {
            turn (triA, upA, dt * kSwing * (0.1 + p.speedA) / 1.1 / ((1e6 + 110e3 * (0.1 + p.speedA) / 1.1 * (1.0 - p.speedA) / 1.1) * 56e-9));
            turn (triB, upB, dt * kSwing / ((12e3 + 500e3 * (std::exp (4.0 * (1.0 - p.speedB)) - 1.0) / (std::exp (4.0) - 1.0)) * 23.5e-6));
        }
        const double k = 1.0 - std::exp (-dt / 0.47); capA += k * ((playsB() ? 0.0 : 5.0) - capA); capB += k * ((playsB() ? 5.0 : 0.0) - capB);
        const double a = std::clamp (capA - 1.5, 0.0, 1.0), b = std::clamp (capB - 1.5, 0.0, 1.0);
        onA = a / (a + (1 - a) * 0.025); onB = b / (b + (1 - b) * 0.025);      // 600 ohms and more against the 23.5k; the 82k and the 620k do not notice

        const double pot = p.time * (1.0 - p.time) * 50e3 + 110e3, base = (5.0 * p.time / pot + 5.0 / 100e3) / (1 / pot + 1 / 100e3 + 1 / 270e3), low = base - 0.6 - 2.5;
        const double iA = -p.widthA * triA / (620e3 + 1e5 * p.widthA * (1 - p.widthA)) + (2.5 - kClockA) / 272e3;
        const double iB = -(p.widthB * triB + (1 - p.widthB) * low) / (82e3 + 1e5 * p.widthB * (1 - p.widthB)) + (2.5 - kClockB) / 272e3;
        const double v = std::clamp (2.5 + 1e5 * (onA * iA + onB * iB), 0.1, 8.0);
        for (int n = 0; n < 4; ++n) { const double f = (5.0 - vd) / 2.2e6 + (x35 - vd) / 9.1e3 - kIs * std::exp (vd / kVt), g = 1 / 2.2e6 + 1 / 9.1e3 + kIs / kVt * std::exp (vd / kVt); vd += std::clamp (f / g, -0.05, 0.05); }
        const double g = 1 / 330e3 + 1 / 9.1e3, rest = (v / 330e3 + vd / 9.1e3) / g; x35 = rest + (x35 - rest) * std::exp (-dt * g / 1e-6);
    }
    double hertz() const { const double i = kIs * std::exp (x35 / kVt), j = i / (1.0 + i / 0.36e-3); return 0.5 / (kPico * 3.1 / j + 0.15e-6); }      // the chip halves its oscillator; the 10k limits the current
    // the diodes and the low-pass before the chip
    void push (double u)
    {
        const double G = 1e-4, be = j9 / G, k0 = (be * two + j8) * den, k1 = G * den;      // the follower's output is k0 + k1 vn
        for (int n = 0; n < 30; ++n)
        {
            const double q = std::exp (vn / kDio), up = kDiode * q, dn = kDiode / q, f = (u - vn) / 4.7e3 - (up - dn) - (vn - al * (k0 + k1 * vn) + be) * G, g = 1 / 4.7e3 + (up + dn) / kDio + (1 - al * k1) * G, s = std::clamp (f / g, -0.1, 0.1);
            vn += s; if (std::abs (s) < 1e-7) break;
        }
        const double o = k0 + k1 * vn, a = al * o - be; j8 = 2 * g8 * (a - o) - j8; j9 = 2 * g9 * o - j9;
        const double y = std::clamp (bias.run (o), -1.29, 1.29); line[(size_t) w] = y - 0.2 * y * y * y;
    }
    static constexpr double kIs = 9e-16, kVt = 0.02585, kPico = 40e-12, kDiode = 2.5e-9, kDio = 1.752 * 0.02585;
    Params p; double fs = 0; Two dcIn, shelf, top, into, bias, after; CircuitStage filter; int rec = 0;
    double g8 = 0, g9 = 0, al = 0, two = 0, den = 0, j8 = 0, j9 = 0, vn = 0, c6 = 0, gate = 0, triA = 0, triB = 0, capA = 5, capB = 0, onA = 1, onB = 0, vd = 0.55, x35 = 0.55;
    bool upA = true, upB = true; std::vector<double> line, count; int size = 0, w = 0, r = 0, until = 0; double total = 0, clock = 1e5, goal = 1e5, step = 0;
};
} // namespace decade
