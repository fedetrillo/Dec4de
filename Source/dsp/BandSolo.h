// BandSolo.h - one frequency of the EQ of ADVANCED heard by itself: two band-passes in a row where the band is, or what is
// under a low shelf, or over a high one. It comes in and goes in some 10 ms; while it is off nothing passes through it.
#pragma once
#include <algorithm>
#include <cmath>

namespace decade
{
class BandSolo
{
public:
    void prepare (double rate) { fs = rate; near = 1.0 - std::exp (-1.0 / (0.004 * fs)); mix = 0.0; on = false; clear(); }
    void set (bool nowOn, int newType, double freq, double q)      // type: 0 low shelf, 1 peak, 2 high shelf
    {
        gTo = std::tan (3.14159265358979 * std::clamp (freq, 20.0, 0.45 * fs) / fs); kTo = newType == 1 ? 1.0 / std::max (1.0, q) : 1.41421356; type = newType;
        if (! active()) { g = gTo; k = kTo; clear(); } on = nowOn;
    }
    void off() { on = false; }
    bool active() const { return on || mix > 0.0; }
    void process (float& l, float& r)
    {
        mix += near * ((on ? 1.0 : 0.0) - mix); if (! on && mix < 1.0e-4) mix = 0.0; g += near * (gTo - g); k += near * (kTo - k);
        const double h = 1.0 / (1.0 + g * (g + k)); float* const x[2] { &l, &r };
        for (int c = 0; c < 2; ++c) { double y = *x[c]; for (auto& s : state[c]) y = pass (s, y, h); *x[c] += (float) (mix * (y - *x[c])); }
    }
private:
    struct State { double a = 0.0, b = 0.0; };
    double pass (State& s, double x, double h) const
    {
        const double v1 = h * (s.a + g * (x - s.b)), v2 = s.b + g * v1; s.a = 2.0 * v1 - s.a; s.b = 2.0 * v2 - s.b; return type == 1 ? k * v1 : type == 0 ? v2 : x - k * v1 - v2;
    }
    void clear() { for (auto& c : state) for (auto& s : c) s = {}; }
    double fs = 48000.0, near = 0.005, mix = 0.0, g = 0.1, gTo = 0.1, k = 1.0, kTo = 1.0; int type = 1; bool on = false; State state[2][2];
};
}
