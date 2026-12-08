// ParaEq.h - three-band parametric EQ after the Ibanez PQ pedals (PQ9 / PQ-L):
//   LOW  shelf at 75 Hz, +-15 dB
//   MID  peak, +-15 dB, FREQ 75 Hz - 5.6 kHz, Q 0.4 - 4 (the PQ9's fixed half octave is Q 2.9)
//   HIGH shelf at 5.6 kHz, +-15 dB
//   LEVEL +-12 dB
// Ranges follow the published specs. The PQ-L schematic text names its parts (four 4558 duals,
// 2SK118 input, dual-gang 50k FREQ and Q pots: a state-variable mid band) but not the wiring, so
// the bands are done with matched digital filters rather than a component-level model.
#pragma once
#include <cmath>
#include "Filters.h"

namespace decade
{
class ParaEq
{
public:
    struct Params { double low = 0, mid = 0, freq = 800, q = 2.9, high = 0, level = 0; };

    void prepare (double sampleRate) { fs = sampleRate; first = true; set (cur); reset(); }
    void reset() { lo.reset(); md.reset(); hi.reset(); }

    void set (const Params& p)
    {
        if (! first && p.low == cur.low && p.mid == cur.mid && p.freq == cur.freq && p.q == cur.q && p.high == cur.high && p.level == cur.level) return;
        cur = p; first = false;
        lo.setLowShelf (fs, 75.0, p.low, 0.8);
        md.setPeak (fs, p.freq, p.q, p.mid);
        hi.setHighShelf (fs, 5600.0, p.high, 0.8);
        gain = std::pow (10.0, p.level / 20.0);
    }

    inline double process (double x) { return gain * hi.process (md.process (lo.process (x))); }

private:
    double fs = 48000.0, gain = 1.0;
    bool first = true;
    Params cur;
    Biquad lo, md, hi;
};
} // namespace decade
