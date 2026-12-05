// Rat.h - RAT2-style distortion pedal at component level.
//
//   in -> 1k -> 22n -> (+) LM308, 1M bias      gain: 1 + (DISTORTION 100k A || 100p) / ((560 + 4.7u) || (47 + 2.2u))
//   LM308 with its 30p compensation: about 300 kHz GBW and 0.3 V/us slew. Modelled as a saturating
//   transconductance stage charging the compensation node (that is where the slew limit comes from)
//   and an output stage that swings between the 9 V rails.
//   -> 4.7u -> 1k -> 1N914 pair to ground -> 1.5k + FILTER 100k -> 3.3n to ground -> JFET buffer -> VOLUME 100k A
#pragma once
#include "CircuitStage.h"
#include <algorithm>
#include <cmath>

namespace decade
{

class Rat
{
public:
    struct Params { double distortion = 0.5, filter = 0.4, volume = 0.5; };

    void prepare (double fs)
    {
        c = CircuitStage();
        build();
        built = true;
        c.finalise (fs);
        first = true;
        setParams (cur);
        c.settle (fs);
        c.process (0.0, nOut);
    }
    void reset() { c.reset(); }

    void setParams (const Params& p)
    {
        const Params old = cur;
        cur = p;
        if (! built) return;
        bool r = first;
        if (first || p.distortion != old.distortion)
        {
            const double d = std::clamp (p.distortion, 0.0, 1.0);
            c.setResistance (rDist, 50.0 + 100e3 * (std::pow (10.0, 2.0 * d) - 1.0) / 99.0);   // A100k
            r = true;
        }
        if (first || p.filter != old.filter)
        {
            c.setResistance (rFilt, 1.5e3 + 100e3 * std::clamp (p.filter, 0.0, 1.0));       // linear, more = darker
            r = true;
        }
        if (r) c.rebuild();
        vol = (std::pow (10.0, 2.0 * std::clamp (p.volume, 0.0, 1.0)) - 1.0) / 99.0;
        first = false;
    }

    inline double process (double x) { return kOutGain * vol * c.process (x, nOut); }
    CircuitStage& stage() { return c; }

private:
    void build()
    {
        constexpr double kDIs = 2.52e-9, kDn = 1.75;     // 1N914
        auto& k = c;
        k.setInput ("in", 1e3);
        k.addCapacitor ("in", "p", 22e-9);
        k.addResistor ("p", "0", 1e6);
        k.addCapacitor ("p", "0", 1e-9);
        // LM308: input stage + 30p compensation -> slew-limited internal node "a"
        k.addOpAmp ("p", "m", "a", 1.0e5, 15900.0, 1.0e3);
        k.addCapacitor ("a", "0", 53e-6);
        // output stage: unity follower that clips at the 9 V rails (bias 4.5 V)
        k.addAmpAsym ("a", "o", "o", 2.0e4, -3.7, 3.4, 20.0);
        rDist = k.addResistor ("o", "m", 50e3);
        k.addCapacitor ("o", "m", 100e-12);
        k.addResistor ("m", "g1", 560.0);
        k.addCapacitor ("g1", "0", 4.7e-6);
        k.addResistor ("m", "g2", 47.0);
        k.addCapacitor ("g2", "0", 2.2e-6);
        // clipping and filter
        k.addCapacitor ("o", "o2", 4.7e-6);
        k.addResistor ("o2", "d", 1e3);
        k.addDiodePair ("d", "0", kDIs, kDn);
        rFilt = k.addResistor ("d", "f", 40e3);
        k.addCapacitor ("f", "0", 3.3e-9);
        k.addResistor ("f", "0", 1e6);            // JFET buffer gate bias
        nOut = k.node ("f");
    }

    static constexpr double kOutGain = 5.0;      // JFET buffer + VOLUME: about unity at noon with the diodes clipping, a big boost flat out
    CircuitStage c;
    Params cur;
    double vol = 0.1;
    bool first = true, built = false;
    int rDist = 0, rFilt = 0, nOut = 0;
};

} // namespace decade
