// MiniSpeaker.h - shared by HON3Y and P1GNO1SE.
#pragma once
#include "Filters.h"

// The little 2" speaker in its plastic box: no lows, a honky upper-mid, a fizzy peak, then nothing.
namespace decade
{
class MiniSpeaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 260.0, 0.9);
        f[1].setPeak (fs, 420.0, 2.2, 4.0);     // box resonance
        f[2].setPeak (fs, 1250.0, 1.2, 5.0);    // cone break-up
        f[3].setPeak (fs, 3300.0, 2.0, 3.0);
        f[4].setLowPass (fs, 5200.0, 0.9);
        for (auto& b : f) b.reset();
    }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return 0.55 * x; }
private:
    Biquad f[5];
};
}
