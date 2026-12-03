// PowerAmp.h - solid-state power amp: transparent (unity) below its rails, then a fast,
// rounded clip like a push-pull transistor output stage hitting the supply.
// vClip is the input level (same units as v) at which the output reaches its rails.
#pragma once
#include <cmath>

namespace decade
{
inline double solidStatePowerAmp (double v, double vClip)
{
    const double x = v / vClip, a = std::abs (x);
    const double a2 = a * a;
    return vClip * x / std::pow (1.0 + a2 * a2 * a2, 1.0 / 6.0);
}
} // namespace decade
