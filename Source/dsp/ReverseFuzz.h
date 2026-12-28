// ReverseFuzz.h - the first Fuzz War as FuzzDog draws it ("Raw Fuzz, The Early Years"), with its "stable" values.
//
//   every stage   an NPN upside down: the emitter up at its load, the collector to ground through 390R. It works on its reverse
//                 beta, so each gives little and all of them clip softly
//   Q1..Q5  820K into the base, 120K, 180K, 120K, 180K, 180K as load, 220n in between. FUZZ is 100K in series with Q1's 390R
//   then    two germanium diodes to ground -> TONE, 33K / 142n against 220n / 33K with a 100K pot between
//   Q6      910K, 180K and 27K with two more diodes from its output back to its base
//   Q7      910K, 180K -> 220n -> 1M audio VOLUME
//
// Solved in pieces: each circuit goes on for one transistor beyond its last, as the load that this one really sees, and the next
// circuit starts from that last one's input. 'whole' solves it all at once instead: tests/test_reversefuzz.cpp compares them.
//
// Chosen: the reverse beta, which nobody prints for the 2N5088 and which decides everything here (see tests/test_reversefuzz.cpp),
// a little of it different in each transistor, 8 pF from base to output, and the T1 trimmer that starves the supply left at none.
// Not in: the emitter junction giving way above 6 or 7 V.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"

namespace decade
{

class ReverseFuzz
{
public:
    struct Params { double fuzz = 0.5, tone = 0.5, volume = 0.5; };      // 0..1

    void prepare (double rate, double beta = 4.0, bool whole = false)
    {
        parts = whole ? 1 : kParts; slew = 32.0 / (0.03 * rate); for (int m = 0; m < parts; ++m) { c[m] = CircuitStage(); build (m, beta, whole); c[m].finalise (rate); }
        built = true; now = want;
        for (int k = 0; k < kRests; ++k) { now.fuzz = 1.0 - (std::pow (kSpan, 1.0 - k / (kRests - 1.0)) - 1.0) / (kSpan - 1.0); apply(); c[0].settle (rate); rests[k] = c[0].rest(); }
        mixed = rests[0];
        for (int m = 1; m < parts; ++m) { c[m].settle (rate); idle[m] = c[m].rest(); }
        reset();
    }
    void reset()
    {
        now = want; apply(); const double p = (1.0 - std::log (1.0 + (1.0 - std::clamp (now.fuzz, 0.0, 1.0)) * (kSpan - 1.0)) / std::log (kSpan)) * (kRests - 1); const int k = std::min ((int) p, kRests - 2);
        blend (k, p - k); c[0].toRest (mixed); for (int m = 1; m < parts; ++m) c[m].toRest (idle[m]);
        for (int m = 0; m < parts - 1; ++m) dc[m] = c[m].process (0.0, nOut[m]);          // what the next one's capacitor holds back
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (! built) return;
        bool moved = false; auto glide = [&] (double& a, double b) { if (a != b) { a = std::abs (b - a) <= slew ? b : a + (b > a ? slew : -slew); moved = true; } };
        glide (now.fuzz, p.fuzz); glide (now.tone, p.tone); glide (now.volume, p.volume);
        if (moved) apply();
    }
    // guitar volts in, volts at the output jack
    double process (double x) { for (int m = 0; m < parts - 1; ++m) x = c[m].process (x, nOut[m]) - dc[m]; return c[parts - 1].process (x, nOut[parts - 1]); }
    double volts (const std::string& node) { for (int m = parts; --m >= 0;) if (const double v = c[m].nodeVoltage (node); v != 0.0) return v; return 0.0; }

private:
    static constexpr int kRests = 33, kParts = 6; static constexpr double kSpan = 1.0 + 100e3 / 390.0;      // the rests go in even steps of log resistance
    // a cubic through four rests: a straight line misses by a millivolt, and there is a gain of thousands behind it
    void blend (int k, double t)
    {
        const CircuitStage::Rest* r[] { &rests[std::max (k - 1, 0)], &rests[k], &rests[k + 1], &rests[std::min (k + 2, kRests - 1)] };
        auto at = [t] (double a, double b, double e, double f) { return b + 0.5 * t * (e - a + t * (2 * a - 5 * b + 4 * e - f + t * (3 * (b - e) + f - a))); };
        for (size_t i = 0; i < mixed.J.size(); ++i) mixed.J[i] = at (r[0]->J[i], r[1]->J[i], r[2]->J[i], r[3]->J[i]);
        for (size_t i = 0; i < mixed.v.size(); ++i) mixed.v[i] = at (r[0]->v[i], r[1]->v[i], r[2]->v[i], r[3]->v[i]);
    }
    void apply()
    {
        const double t = std::clamp (now.tone, 0.0, 1.0), v = std::clamp (now.volume, 0.0, 1.0), at = (std::pow (81.0, v) - 1.0) / 80.0; auto& l = c[parts - 1];
        c[0].setResistance (rFuzz, 390.0 + 100e3 * (1.0 - std::clamp (now.fuzz, 0.0, 1.0))); if (parts > 1) c[0].rebuild();
        l.setResistance (rDark, std::max (1.0, 100e3 * t)); l.setResistance (rBright, std::max (1.0, 100e3 * (1.0 - t)));
        if (parts > 1) { auto& d = c[parts - 2]; d.setResistance (lDark, std::max (1.0, 100e3 * t)); d.setResistance (lBright, std::max (1.0, 100e3 * (1.0 - t))); d.rebuild(); }
        l.setResistance (rVolTop, std::max (1.0, 1e6 * (1.0 - at))); l.setResistance (rVolBot, std::max (1.0, 1e6 * at));
        l.rebuild();
    }
    void build (int part, double beta, bool whole)
    {
        static constexpr double kIs = 5.9e-15, kBf = 400.0, kDi = 200e-9, kDn = 1.6;
        static const double loads[] { 120e3, 180e3, 120e3, 180e3, 180e3, 180e3, 180e3 }, spread[] { 1.0, 0.94, 1.05, 0.98, 0.91, 1.0, 0.96 };
        auto& k = c[part]; k.setInput ("in", part == 0 ? 10.0e3 : 1.0); k.addRail ("v", 9.0); if (part == 0) k.addResistor ("in", "0", 1e6);
        auto stage = [&] (int n, const std::string& from)
        {
            const std::string b = "b" + std::to_string (n), o = "o" + std::to_string (n), g = "g" + std::to_string (n);
            k.addCapacitor (from, b, 220e-9); k.addResistor ("v", b, n > 5 ? 910e3 : 820e3); k.addResistor ("v", o, loads[n - 1]);
            k.addNPN (b, o, g, kIs, beta * spread[n - 1], kBf); k.addCapacitor (b, o, 8e-12);          // upside down: the betas change places
            const int r = k.addResistor (g, "0", 390.0); if (n == 1) rFuzz = r;
        };
        auto diodes = [&] { k.addCapacitor ("o5", "d", 220e-9); k.addDiodePair ("d", "0", kDi, kDn); };
        auto toneStack = [&] (int& dark, int& bright)
        {
            k.addResistor ("d", "t1", 33e3); k.addCapacitor ("t1", "0", 142e-9); k.addCapacitor ("d", "t3", 220e-9); k.addResistor ("t3", "0", 33e3);
            dark = k.addResistor ("t1", "tw", 50e3); bright = k.addResistor ("tw", "t3", 50e3);
        };
        // Q1 (Q2) | Q2 (Q3) | Q3 (Q4) | Q4 (Q5) | Q5 and the diodes (the tone control, straight) | tone control, Q6, Q7
        if (whole) { for (int n = 1; n <= 5; ++n) stage (n, n == 1 ? std::string ("in") : "o" + std::to_string (n - 1)); diodes(); }
        else if (part < 4)
        {
            stage (part + 1, "in"); const std::string o = "o" + std::to_string (part + 1), next = "o" + std::to_string (part + 2); stage (part + 2, o);
            k.addCapacitor (next, "load", 220e-9); k.addResistor ("load", "0", 5e3); nOut[part] = k.node (o); return;      // 5k: about what a base looks like
        }
        else if (part == 4) { stage (5, "in"); diodes(); toneStack (lDark, lBright); k.addCapacitor ("tw", "load", 220e-9); k.addResistor ("load", "0", 2e3); nOut[part] = k.node ("d"); return; }
        else k.addResistor ("in", "d", 1.0);
        toneStack (rDark, rBright);
        stage (6, "tw"); k.addResistor ("b6", "f", 27e3); k.addDiodePair ("f", "o6", kDi, kDn);
        stage (7, "o6"); k.addCapacitor ("o7", "vt", 220e-9);
        rVolTop = k.addResistor ("vt", "out", 500e3); rVolBot = k.addResistor ("out", "0", 500e3); k.addResistor ("out", "0", 1e6); nOut[part] = k.node ("out");
    }
    CircuitStage c[kParts]; CircuitStage::Rest rests[kRests], idle[kParts], mixed; Params now, want; double slew = 0.05; bool built = false;
    int parts = kParts, rFuzz = 0, rDark = 0, rBright = 0, lDark = 0, lBright = 0, rVolTop = 0, rVolBot = 0, nOut[kParts] {}; double dc[kParts] {};
};

} // namespace decade
