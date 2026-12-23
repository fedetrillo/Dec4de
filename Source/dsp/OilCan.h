// OilCan.h - an echo of the sixties that keeps the sound as charge on a wet disc: one 7199 and a can of oil (Tel-Ray Ad-N-Echo,
// model 1001, as drawn by J. Ray, 2006).
//
//   valve     both 47k into 10n, 680k: pentode, 470k plate, 680R cathode, the screen's trimmer set for half the supply at the plate
//   direct    10n -> 2M2 -> DIRECT 500k -> 22k -> out
//   to the can  the same 10n -> 100k, two zeners to ground -> keys LONG and SHORT -> a trimmer (2M, 5M) for each of the two writing wipers
//   pick-up   250p, 4M7 -> the triode as a follower, 10k -> 47n -> ECHO 6k -> 47k -> out: no bass at all
//   REVERB    follower -> 4u -> 7k5 -> 100n -> the pentode's cathode: what is thrown back in is thinner still. At nought the
//             100n lies across the 680R and lifts the treble of everything
//
// The can: a disc turns in oil under two writing wipers and a reading one. Nothing wipes the charge off: a new one only covers part of
// the old, so every note leaves a haze that comes round again. A wiper that is not in use still drains a little.
// Not on the drawing, chosen here: the supply (160 V), the zeners (30 V), how far apart the wipers are (120 and 70 ms, 200 ms a turn:
// the units are said to reach 80 to 120), how much charge is covered, the losses. TIME is an addition (the motor has one speed), and OIL
// goes from cold and thick (steady, dull) to hot and thin (it sways, clearer). REVERB has the slow taper of a volume pot, so that it
// runs away from 7 or 8 up and not from the middle.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "Filters.h"

namespace decade
{
class OilCan
{
public:
    struct Params { double echo = 0.5, reverb = 0.4, direct = 0.6, time = 0.5, oil = 0.4; bool heads[2] { true, false }; };      // the writers: LONG, SHORT
    // all 0..1; time 0.5 = as built
    // for the echo suite; left alone, the can is the pedal's, sample for sample
    struct Extra { double ms = 0.0, sway = 1.0, wear = 0.0, hiss = 0.0, dry = 1.0; bool motor = true, send = true; };      // ms: the time of LONG, instead of TIME
    static constexpr double kLongMs = 120.0, kShortMs = 70.0;
    static double timeMs (double time) { return kLongMs * std::pow (2.0, (time - 0.5) * 4.0); }

    void prepare (double rate, double longest = kLongest)
    {
        fs = rate; for (auto& s : seg) s.prepare ((int) (rate * 0.090 * longest * 1.06) + 8); most = rate * longest * 1.06;
        slew = 1.0 - std::exp (-1.0 / (0.010 * rate)); belt = 1.0 - std::exp (-1.0 / (0.12 * rate));
        pick.setLowPass (rate, 1.0 / (2 * kPi * 4.7e6 * 250e-12)); out.setLowPass (rate, 1.0 / (2 * kPi * 6e3 * 47e-9)); back.setLowPass (rate, 1.0 / (2 * kPi * 7.5e3 * 4e-6));
        sway[0].setLowPass (rate, 0.7); sway[1].setLowPass (rate, 3.0);
        // the screen's trimmer: half the supply at the plate, nothing playing
        double lo = -1.0, hi = 3.0;
        for (int k = 0; k < 50; ++k) { screen = 0.5 * (lo + hi); rest(); (vp > 0.5 * kSupply ? lo : hi) = screen; }
        reset();
    }
    void reset()
    {
        for (auto& s : seg) s.clear(); for (auto* f : { &pick, &out, &back, &sway[0], &sway[1], &write[0], &write[1], &read[0], &read[1] }) f->reset();
        rest(); p = want; speed = wanted(); tilt = colour(); angle = 0; follower = 0; run = ex.motor ? 1.0 : 0.0; sent = ex.send ? 1.0 : 0.0; dry = ex.dry; swing = ex.sway; tune();
    }
    void set (const Params& np) { want = np; p.heads[0] = np.heads[0]; p.heads[1] = np.heads[1]; }
    void set (const Params& np, const Extra& e) { set (np); ex = e; extra = true; }      // every chunk; the pots glide by themselves

    double process (double x)
    {
        if ((++tick & 31) == 0) tune();
        // ---- the grid, through its capacitor
        {
            const double open = x - cg; double v = open;                              // 47k and 47k in parallel, 680k below
            for (int i = 0; i < 6; ++i) { double g; const double f = (v - open) / 23.5e3 + v / 680e3 + grid (v - vk, g), d = 1 / 23.5e3 + 1 / 680e3 + g; const double s = f / d; v -= s; if (std::abs (s) < 1e-7) break; }
            vg = v; cg += (open - v) / 23.5e3 / (10e-9 * fs);
        }
        // ---- the cathode: 680R, and the echo that comes back through 100n
        const double r = taper (p.reverb), vw = r * back.highPass (follower), rw = 7.5e3 * r * (1 - r) + 0.5 / (100e-9 * fs) + 1.0; double ik = 0;
        for (int i = 0; i < 8; ++i)
        {
            double g; ik = kCathode * current (vg - vk + screen, g); g *= kCathode; const double f = vk / 680.0 + (vk - vw + ck) / rw - ik, d = 1 / 680.0 + 1 / rw + g, s = std::clamp (f / d, -0.2, 0.2);
            vk -= s; if (std::abs (s) < 1e-8) break;
        }
        ck += (vw - vk - ck) / rw / (100e-9 * fs);
        // ---- the plate, what hangs from it, and the zeners behind their 100k
        const double ia = ik / kCathode, load = 1.0 / ((p.heads[0] ? 1 / 2e6 : 0) + (p.heads[1] ? 1 / 5e6 : 0) + (p.heads[0] && p.heads[1] ? 1 / 1e6 : 1e-9));
        for (int i = 0; i < 12; ++i)
        {
            const double plate = std::max (0.0, vn + cp), sh = plate / kKnee, a = kTwoOverPi * std::atan (sh), da = plate > 0 ? kTwoOverPi / kKnee / (1 + sh * sh) : kTwoOverPi / kKnee;
            double gz; const double iz = zeners (vz, gz), f1 = (vn + cp - kSupply) / 470e3 + ia * a + vn / 2.7e6 + (vn - vz) / 100e3, f2 = (vz - vn) / 100e3 + vz / load + iz;
            const double a11 = 1 / 470e3 + ia * da + 1 / 2.7e6 + 1e-5, a22 = 1e-5 + 1 / load + gz, det = a11 * a22 - 1e-10, s1 = (f1 * a22 + f2 * 1e-5) / det, s2 = (f2 * a11 + f1 * 1e-5) / det;
            vn -= s1; vz -= std::clamp (s2, -8.0, 8.0); if (std::abs (s1) + std::abs (s2) < 1e-5) break;
        }
        vp = vn + cp; cp += (vn / 2.7e6 + (vn - vz) / 100e3) / (10e-9 * fs);

        // ---- the can. All in volts at the wipers; the writers see about the same with their trimmers set
        speed += belt * (wanted() - speed);
        const double n1 = sway[0].lowPass (noise()), n2 = sway[1].lowPass (noise()); angle += speed / (kTurn * fs); if (angle >= 1.0) angle -= 1.0;
        const double drift = 1.0 + depth * (std::sin (2 * kPi * angle) + 0.35 * std::sin (4 * kPi * angle + 1.0) + kDrift * (n1 / 0.7 + n2 / 3.0) * drifting);
        double len = fs * drift / speed, gone = 1.0;
        if (extra)
        {
            run = std::clamp (run + (ex.motor ? 1.0 / 0.25 : -1.0 / 0.8) / fs, 0.0, 1.0); sent += slew * ((ex.send ? 1.0 : 0.0) - sent);      // motor off: the disc runs down and what is on it fades
            len = std::min (most, len / (0.4 + 0.6 * run)); gone = std::min (1.0, 2.0 * run) * worn();
        }
        const double v = kWrite * vz * sent; double q = kKeep * seg[2].read (0.080 * len);                 // from the reader round to the first writer
        q += cover[0] * ((p.heads[0] ? v : 0.0) - q); seg[0].write ((float) write[0].lowPass (q)); q = seg[0].read (0.050 * len);
        q += cover[1] * ((p.heads[1] ? v : 0.0) - q); seg[1].write ((float) write[1].lowPass (q)); q = seg[1].read (0.070 * len);
        seg[2].write ((float) q);
        const double got = read[1].lowPass (read[0].lowPass (q)) * gone + (extra ? 0.9 * ex.hiss * ex.hiss * noise() : 0.0);
        // the follower: a little curved, and it runs out of current downwards
        const double u = pick.highPass (got) * kRead; follower = u > -6.0 ? u - 0.004 * u * u : -6.144 + 0.2 * (u + 6.0);

        // ---- out: two pots into one jack
        const double e = taper (p.echo), d = taper (p.direct), ve = e * out.highPass (follower), ge = 1.0 / (47e3 + 6e3 * e * (1 - e)), top = 500e3 * (1 - d) + 2.2e6, low = 500e3 * d, gd = 1.0 / (22e3 + top * low / (top + low));
        return (ve * ge + vn * dry * low / (top + low) * gd) / (ge + gd + 1e-6);
    }
    double phase() const { return angle; }          // of the disc, 0..1
    double plate() const { return vp; }
    double cathode() const { return vk; }
    double head() const { return vz; }
    double echo() const { return follower; }

private:
    static constexpr double kSupply = 160.0, kZener = 30.0, kKnee = 8.0, kTwoOverPi = 0.63661977, kCathode = 1.25, kLongest = 4.0, kTurn = 0.200;
    static constexpr double kWrite = 1.0, kKeep = 0.90, kRead = 0.075, kDrift = 1.0;
    struct Segment      // of the disc, from one wiper to the next
    {
        std::vector<float> d; int mask = 0, at = 0;
        void prepare (int n) { int s = 1; while (s < n) s <<= 1; d.assign ((size_t) s, 0.0f); mask = s - 1; at = 0; }
        void clear() { std::fill (d.begin(), d.end(), 0.0f); }
        void write (float x) { at = (at + 1) & mask; d[(size_t) at] = x; }
        double read (double back) const { const int i = (int) back; const double f = back - i; const float a = d[(size_t) ((at - i) & mask)], b = d[(size_t) ((at - i - 1) & mask)]; return a + f * (b - a); }
    };
    static double taper (double k) { return (std::pow (24.0, k) - 1.0) / 23.0; }
    // 7199 pentode section: 12.5 mA and 7 mA/V at 130 V on the screen, with the slow start every valve has at a few tenths of a mA
    static double current (double v, double& g)
    {
        constexpr double w = 0.10; const double z = v / w, s = z > 30 ? z : std::log1p (std::exp (z)), e = w * s, r = std::sqrt (e);
        g = 2.85e-3 * 1.5 * r * (z > 30 ? 1.0 : 1.0 / (1.0 + std::exp (-z))); return 2.85e-3 * e * r;
    }
    static double grid (double v, double& g) { if (v <= -0.4) { g = 0; return 0; } const double u = v + 0.4; g = 4.2e-4 * u; return 2.1e-4 * u * u; }
    static double zeners (double v, double& g) { const double a = std::abs (v) - kZener; if (a <= 0) { g = 0; return 0; } g = a < 2.0 ? a * 5e-4 : 1e-3; const double i = a < 2.0 ? 2.5e-4 * a * a : 1e-3 * (a - 1.0); return v > 0 ? i : -i; }
    // tired oil: three thin places on the disc, where the charge does not hold
    double worn() const { double g = 1.0; for (double at : { 0.13, 0.46, 0.71 }) { const double d = std::abs (angle - at) / 0.045; if (d < 1.0) g -= 0.85 * ex.wear * (1.0 - d * d) * (1.0 - d * d); } return g; }
    double wanted() const { return ex.ms > 0.0 ? kLongMs / ex.ms : std::pow (2.0, (0.5 - want.time) * 4.0); }      // a quarter of the time to four times
    double colour() const { return want.oil; }
    double noise() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (double) seed * (2.0 / 4294967296.0) - 1.0; }
    void tune()
    {
        const double g = 1.0 - std::pow (1.0 - slew, 32.0); auto go = [g] (double& a, double b) { a += g * (b - a); };
        go (p.echo, want.echo); go (p.reverb, want.reverb); go (p.direct, want.direct); go (tilt, colour());
        for (int h = 0; h < 2; ++h) go (cover[h], p.heads[h] ? 0.70 : 0.12);
        if (extra) { go (dry, ex.dry); go (swing, ex.sway); }
        depth = 0.0006 * std::pow (16.0, tilt) * swing; drifting = 1.6 * std::sqrt (fs / 96000.0);
        const double fc = 2600.0 * std::pow (2.2, tilt) * std::pow (std::clamp (speed, 0.25, 4.0), 0.4);
        for (auto& f : write) f.setLowPass (fs, std::min (fc * 1.8, 0.4 * fs)); for (auto& f : read) f.setLowPass (fs, std::min (fc, 0.4 * fs));
    }
    void rest()      // where the valve stands with nothing coming in
    {
        vg = 0; vk = 0.2; double ik = 0;
        for (int i = 0; i < 80; ++i)       // the grid sits a little below ground, on what it leaks
        {
            double g; ik = kCathode * current (vg - vk + screen, g); vk -= std::clamp ((vk / 680.0 - ik) / (1 / 680.0 + kCathode * g), -0.1, 0.1);
            const double f = vg / 680e3 + grid (vg - vk, g); vg -= std::clamp (f / (1 / 680e3 + g), -0.1, 0.1);
        }
        vp = 80.0; const double ia = ik / kCathode;
        for (int i = 0; i < 80; ++i) { const double s = vp / kKnee, f = (vp - kSupply) / 470e3 + ia * kTwoOverPi * std::atan (s), d = 1 / 470e3 + ia * kTwoOverPi / kKnee / (1 + s * s); vp = std::clamp (vp - std::clamp (f / d, -20.0, 20.0), 0.0, kSupply); }
        vn = vz = 0; cp = vp; cg = -vg; ck = -vk;
    }
    Extra ex; bool extra = false; double run = 1.0, sent = 1.0, dry = 1.0, swing = 1.0, most = 0.0;
    Params p, want; double fs = 96000, slew = 0, belt = 0, screen = 0.3, vg = 0, vk = 0, vp = 0, vn = 0, vz = 0, cg = 0, ck = 0, cp = 0, follower = 0;
    double speed = 1, tilt = 0.4, depth = 0, drifting = 1, angle = 0, cover[2] { 0.7, 0.12 }; Segment seg[3]; OnePole pick, out, back, sway[2], write[2], read[2]; std::uint32_t seed = 0x9e3779b9u; unsigned tick = 0;
};
} // namespace decade
