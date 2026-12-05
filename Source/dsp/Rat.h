// Rat.h - RAT2-style distortion pedal at component level.
//
//   in -> 1k -> 22n -> (+) LM308, 1M bias      gain: 1 + (DISTORTION 100k A || 100p) / ((560 + 4.7u) || (47 + 2.2u))
//   LM308 with its 30p compensation: about 300 kHz GBW and 0.3 V/us slew. Modelled as a saturating
//   transconductance stage charging the compensation node (that is where the slew limit comes from)
//   and an output stage that swings between the 9 V rails.
//   -> 4.7u -> 1k -> diode pair to ground -> 1.5k + FILTER 100k -> 3.3n to ground -> JFET buffer -> VOLUME 100k A
//   Clipping: RAT2 = 1N914 silicon, TURBO = red LEDs (more level, more open), DIRTY = 1N34A germanium (softer)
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
    enum Mode { rat2 = 0, turbo, dirty };

    void prepare (double fs)
    {
        for (int m = 0; m < 3; ++m)
        {
            stages[m] = CircuitStage();
            build (stages[m], m);
            stages[m].finalise (fs);
        }
        built = true;
        for (int m = 0; m < 3; ++m)
        {
            mode = m; first = true;
            setParams (cur);
            stages[m].settle (fs);
            stages[m].process (0.0, nOut);
        }
        mode = wanted;
    }
    void reset() { for (auto& st : stages) st.reset(); }

    // switch the clipping diodes; the new circuit picks up the current settings
    void setMode (int m)
    {
        m = std::clamp (m, 0, 2);
        wanted = m;
        if (m == mode || ! built) { mode = built ? mode : m; return; }
        mode = m; first = true;
        setParams (cur);
    }

    void setParams (const Params& p)
    {
        const Params old = cur;
        cur = p;
        if (! built) return;
        auto& c = stages[mode];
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

    inline double process (double x) { return kOutGain * vol * stages[mode].process (x, nOut); }
    CircuitStage& stage() { return stages[mode]; }

private:
    void build (CircuitStage& k, int m)
    {
        // 1N914 / red LED / 1N34A germanium
        const double kDIs = m == turbo ? 5e-18 : (m == dirty ? 2e-7 : 2.52e-9);
        const double kDn  = m == turbo ? 2.0   : (m == dirty ? 1.3  : 1.75);
        k.setInput ("in", 1e3);
        k.addCapacitor ("in", "p", 22e-9);
        k.addResistor ("p", "0", 1e6);
        k.addCapacitor ("p", "0", 1e-9);
        // LM308: input stage + 30p compensation -> slew-limited internal node "a"
        k.addOpAmp ("p", "m", "a", 1.0e5, 15900.0, 1.0e3);
        k.addCapacitor ("a", "0", 53e-6);
        // the compensation node can't swing past the supply: clamp it a little beyond the output rails
        // (without this it winds up to hundreds of volts while clipping and smears every note)
        k.addDiodePair ("a", "0", 1e-12, 5.2);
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
    int rDist = 0, rFilt = 0, nOut = 0;   // same in all three builds (same netlist)
    CircuitStage stages[3];
    Params cur;
    double vol = 0.1;
    int mode = 0, wanted = 0;
    bool first = true, built = false;
};

} // namespace decade
