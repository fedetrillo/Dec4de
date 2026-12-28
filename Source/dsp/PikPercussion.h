// PikPercussion.h - volume, variable attack, pick percussion and repeat percussion in one treadle pedal (Tel-Ray PPA-1, factory drawing, 1980).
//
//   in        0.1u, 470k, 1k5, a follower
//   volume    a light cell and 10k straight to the output amplifier
//   VCA       1k5 over 47 ohms and across them 1u, 470 ohms, 1u, which lift the treble 11 dB; with ATTACK on they hang from ground instead and
//             only shave the top. A CA3080 driven through 56k, 0.22u, 15k
//   out       a 3403 with 100k // (15k, 1u and a light cell) and two 1N914 to a tap at 1k / 3k2: it rounds off near 2 V. The 2N5640 shorts the
//             cell, for one fixed gain, except with ATTACK on: there the slower the swell, the louder it ends
//   the pick  a metal pick on a cord: while it touches the string (ground) Q1 is on, and pulls the attack capacitor down and stops the percussion
//   attack    2.2u charged through a light cell // 2M2 from the moment the pick lets go
//   percussion  as it lets go Q3 opens for 20 ms (0.1u + 0.047u, 220k) and 4.7u fills up through 47 ohms: it empties through 1k + a light cell // 220k
//   repeat    Q3 and Q4 by themselves: 1u through 22k + a light cell // 4M7 from 3.7 V, 10k // 3k3
//   switches  they rule each other out as wired: VOLUME over ATTACK over PIK over REPEAT
//
// One lamp and one treadle for the five cells. Not on the drawing: what the shutter lets through. Here toe down is all the light: loud, fast, short.
// The cells go from 2k to 500k, and the one of the volume from 300 ohms to 10M. A capacitor between Q3 and Q4 is crossed out on the paper: left out.
// Added: the pick. A plugin has no cord, so SENSE listens for the start of each note, and the sound waits 5 ms in ATTACK and PIK so that the
// pick touches before the string sounds, as it does for real, and in ATTACK it shuts the VCA in 2 ms and not in 10, for it only has those 5; DECAY, the percussion's cell apart from the treadle (the middle is the drawing);
// and with every switch off the guitar goes straight through, where the original falls silent. The output is turned over to be in phase.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "Filters.h"

namespace decade
{
class PikPercussion
{
public:
    enum Mode { through, volume, attack, pik, repeat };
    struct Params { double pedal = 0.5, sense = 0.5, decay = 0.5; bool volume = false, attack = false, pik = false, repeat = false; };      // 0..1; pedal 1 = toe down

    void prepare (double rate)
    {
        fs = rate; dt = 1.0 / rate; line.assign ((size_t) std::lround (0.005 * rate) + 1, 0.0); in.setLowPass (fs, 1.0 / (2 * kPi * 480e3 * 0.1e-6)); edge.setLowPass (fs, 150.0); out.setLowPass (fs, 1.0 / (2 * kPi * 68e3 * 1e-6));
        up = 1.0 - std::exp (-dt / 0.0003); down = std::exp (-dt / 0.020); slowUp = 1.0 - std::exp (-dt / 0.080); cross = dt / 0.004; reset();
    }
    void reset()
    {
        in.reset(); edge.reset(); out.reset(); std::fill (line.begin(), line.end(), 0.0); at = 0; at1 = want.pedal; dec1 = want.decay; mode = wanted (want); gain = 1.0;
        quick = slow = 0; touch = 0; hold = 0; start(); tune();
    }
    void set (const Params& p)      // every 32 samples or so: the shutter glides
    {
        want = p; const auto glide = [] (double& a, double b) { a = std::abs (b - a) < 1e-4 ? b : a + 0.2 * (b - a); }; glide (at1, p.pedal); glide (dec1, p.decay); tune();
    }
    Mode running() const { return mode; }
    double control() const { return iabc; }      // for the test: the current that opens the VCA

    // guitar volts in, volts at the output jack
    double process (double x)
    {
        if (const Mode m = wanted (want); m != mode || gain < 1.0)      // from one mode to another by way of silence
        {
            if (m != mode) { gain -= cross; if (gain <= 0.0) { gain = 0.0; mode = m; start(); } } else gain = std::min (1.0, gain + cross);
        }
        const double v = in.highPass (x); line[at] = v; at = at + 1 == line.size() ? 0 : at + 1; const double late = line[at];
        if (mode == through) return gain * x;
        const bool picked = mode == attack || mode == pik; if (picked) listen (v);
        double drive = 0.0; iabc = 0.0;
        if (mode == volume) drive = shut * v / (volumeCell + 10e3);
        else
        {
            envelope(); const double s = picked ? late : v, n = network (s);
            drive = iabc * std::tanh (n / 0.0517);      // the 3080
        }
        return gain * out.highPass (amplifier (drive));
    }

private:
    static Mode wanted (const Params& p) { return p.volume ? volume : p.attack ? attack : p.pik ? pik : p.repeat ? repeat : through; }
    // everything below in volts above the -15 V rail
    static constexpr double kTop = 15.0, kOn = 1.3, kFull = 13.0;       // ground; a base over its diode; the 4.7u full
    void start() { c8 = 0.7; c9 = 0.7; c10 = 0.0; cn = cf = tap = 0.0; base3 = kOn; c11 = mode == repeat ? kOn - 1.0 : kOn - kTop; base4 = mode == repeat ? 0.0 : -99.0; open3 = false; touch = 0; hold = 0; quick = slow = 0; }
    void tune()
    {
        const auto cell = [] (double lit) { return 2e3 * std::pow (250.0, 1.0 - std::clamp (lit, 0.0, 1.0)); };
        const auto with = [] (double a, double b) { return a * b / (a + b); }; const double c = cell (at1);
        volumeCell = 300.0 * std::pow (33000.0, 1.0 - at1); shut = std::min (1.0, at1 / 0.04);
        rAttack = 1e3 + with (c, 2.2e6); rRepeat = 24.5e3 + with (c, 4.7e6); rDecay = 1e3 + with (c * std::pow (8.0, 2.0 * dec1 - 1.0), 220e3); gCell = 1.0 / (15e3 + c);
    }
    // the pick lands on the string just before each note
    void listen (double v)
    {
        const double a = std::abs (edge.highPass (v)); quick = a > quick ? quick + up * (a - quick) : quick * down; const bool rises = quick > floorOf() + ratioOf() * slow;
        slow = quick > slow ? slow + slowUp * (quick - slow) : quick;      // the valley before the note: also when one is picked again over itself
        if (hold > 0) --hold; else if (rises) { touch = (int) ((mode == attack ? 0.011 : 0.0035) * fs); hold = (int) (0.070 * fs); }
    }
    double floorOf() const { return 0.040 * std::pow (0.02, want.sense); }
    double ratioOf() const { return 3.2 - 1.4 * want.sense; }

    void envelope()
    {
        const bool down1 = touch > 0; const bool lets = touch == 1; if (touch > 0) --touch;      // Q1; the moment the pick lets go
        double source = 0.0;
        if (mode == attack) { c8 += dt / 2.2e-6 * (down1 ? (0.7 - c8) / 350.0 : (kTop - c8) / rAttack); source = c8; if (down1) c9 += dt / 0.0008 * (std::min (c9, 0.7) - c9); }
        else
        {
            if (mode == pik && lets) { base3 = kOn - 13.4; c11 = 0.0; open3 = true; }              // the trigger falls through 0.1u, straight through D14: both capacitors at once
            if (open3)
            {
                const double feed = (kTop - base3) / 220e3;
                if (mode == pik) base3 += dt * feed / 0.147e-6;
                else { const double side = (base3 - c11 - 1.0) / 100e3; base3 += dt * (feed - side) / 0.047e-6; c11 += dt * side / 0.1e-6; }
                if (base3 >= kOn) { base3 = kOn; open3 = false; if (mode == repeat) base4 = kOn - 13.4; }
            }
            else if (mode == repeat)
            {
                c11 += dt * (kOn - c11 - 1.0) / 100e3 / 0.1e-6; base4 += dt * (3.72 - base4) / (rRepeat * 1e-6);
                if (base4 >= kOn) { base3 = kOn - 13.4; open3 = true; }
            }
            if (open3) c10 += (kFull - c10) * std::min (1.0, dt / (120.0 * 4.7e-6)); else c10 -= dt / 4.7e-6 * (c10 / rDecay + std::max (0.0, c10 - 0.6 - c9) / 56e3);
            source = c10;
        }
        c9 += dt / 0.22e-6 * (std::max (0.0, source - 0.6 - c9) / 56e3 - std::max (0.0, c9 - 0.7) / 15e3); iabc = std::max (0.0, c9 - 0.7) / 15e3;
    }
    // what reaches the 3080, by the implicit trapezoid: 1k5 over 47 ohms and the two 1u
    double network (double v)
    {
        static constexpr double g3 = 1.0 / 1500.0, g8 = 1.0 / 47.0;
        if (mode == attack) { const double gc = 2.0 * 1e-6 * fs, n = (v * g3 + cn) / (g3 + g8 + gc); cn = 2.0 * gc * n - cn; return n; }      // the second 1u to ground
        const double z = 1.0 / (2.0 * 0.5e-6 * fs), gb = 1.0 / (470.0 + z), n = (v * (g3 + gb) - cn * gb) / (g3 + g8 + gb), i = (v - n - cn) * gb; cn += 2.0 * z * i; return n;      // both in series across the 1k5
    }
    // current into "-", volts out: 100k, the branch with the cell, and the diodes to the tap
    double amplifier (double i)
    {
        const double gb = mode == attack ? gCell : 1.0 / 15.1e3, z = 1.0 / (2.0 * 1e-6 * fs), gz = gb / (1.0 + gb * z), g = 1e-5 + gz; double o = 0;
        for (int k = 0; k < 12; ++k)
        {
            const double e = std::exp (std::clamp (tap / 0.0475, -40.0, 40.0)), id = 4e-9 * (e - 1.0 / e), gd = 4e-9 * (e + 1.0 / e) / 0.0475;
            o = 3.2 * tap + 2.2e3 * id; const double f = g * o - gz * cf + id - i, d = g * (3.2 + 2.2e3 * gd) + gd, s = std::clamp (f / d, -0.1, 0.1); tap -= s; if (std::abs (s) < 1e-7) break;
        }
        cf += 2.0 * z * (o - cf) * gz; return std::clamp (o, -13.0, 13.0);
    }
    struct Pole { double k = 0, z = 0; void reset() { z = 0; } void setLowPass (double rate, double f) { k = 1.0 - std::exp (-2 * kPi * f / rate); } double highPass (double x) { z += k * (x - z); return x - z; } };

    Pole in, edge, out; Params want; Mode mode = through; std::vector<double> line; size_t at = 0;
    double fs = 48000, dt = 1.0 / 48000, at1 = 0.5, dec1 = 0.5, gain = 1, cross = 0, up = 0, down = 0, slowUp = 0, quick = 0, slow = 0, iabc = 0;
    double volumeCell = 1e6, shut = 1, rAttack = 1e5, rRepeat = 1e5, rDecay = 1e5, gCell = 1e-5, c8 = 0, c9 = 0, c10 = 0, c11 = 0, cn = 0, cf = 0, tap = 0, base3 = 0, base4 = 0; int touch = 0, hold = 0; bool open3 = false;
};
} // namespace decade
