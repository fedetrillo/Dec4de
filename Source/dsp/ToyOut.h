// ToyOut.h - what comes after the voices of ToyTone.h: the way out of the box, its small speaker and its batteries.
// With SPEAKER at 0 it is the line output: a coupling capacitor (30 Hz) and a gentle low pass at 9 kHz. No measurement of the original's
// filter was to be found, so those two are a choice of ours. New batteries do nothing at all.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace decade
{
namespace toy
{
class Box
{
public:
    void prepare (double r) { rate = r; at = -1.0; for (auto& f : s) f[0] = f[1] = 0.0; }
    void set (double speaker)       // 0..1; per block
    {
        if (std::abs (speaker - at) < 1.0e-4) return; at = speaker; drive = speaker;
        const double hz = 30.0 * std::pow (330.0 / 30.0, speaker), top = 9000.0 * std::pow (4600.0 / 9000.0, speaker);
        pass (0, hz, 0.6 + 0.5 * speaker, true); pass (1, top, 0.6 + 0.35 * speaker, false);
        const double w = 6.283185307179586 * 1150.0 / rate, a = std::pow (10.0, 7.0 * speaker / 40.0), al = std::sin (w) / 2.4, n = 1.0 / (1.0 + al / a), c = -2.0 * std::cos (w) * n;      // the cone's own note
        k[2][0] = (1.0 + al * a) * n; k[2][1] = c; k[2][2] = (1.0 - al * a) * n; k[2][3] = c; k[2][4] = (1.0 - al / a) * n;
    }
    double next (double x)
    {
        x = run (0, x);
        if (drive > 0.0) { x = run (2, x); const double g = 1.0 + 2.2 * drive, y = x * g; x += drive * (y / std::sqrt (1.0 + y * y) / std::sqrt (g) * 1.1 - x); }      // it cannot move any further
        return run (1, x);
    }
private:
    void pass (int i, double hz, double q, bool high)
    {
        const double w = 6.283185307179586 * std::min (hz, 0.45 * rate) / rate, c = std::cos (w), al = std::sin (w) / (2.0 * q), n = 1.0 / (1.0 + al), b = (high ? 1.0 + c : 1.0 - c) * 0.5 * n;
        k[i][0] = b; k[i][1] = high ? -2.0 * b : 2.0 * b; k[i][2] = b; k[i][3] = -2.0 * c * n; k[i][4] = (1.0 - al) * n;
    }
    double run (int i, double x) { const double y = k[i][0] * x + s[i][0]; s[i][0] = k[i][1] * x - k[i][3] * y + s[i][1]; s[i][1] = k[i][2] * x - k[i][4] * y; return y; }
    double rate = 96000.0, at = -1.0, drive = 0.0, k[3][5] {}, s[3][2] {};
};

// four batteries on their way out: the pitch sinks with every note, the sound gives way, and at the end it cuts out by itself
class Battery
{
public:
    void prepare (double r) { rate = r; load = wander = goal = 0.0; gone = 1.0; toCut = 0.6; toBack = 0.0; }
    // per 16 samples or so: tired 0..1, level: what is going out. Gives the pitch, as a factor
    double tick (double tired, double level, int samples)
    {
        if (tired <= 0.0) { gone = give = 1.0; return 1.0; }
        const double dt = samples / rate; load += (std::min (1.0, level) - load) * std::min (1.0, dt / (level > load ? 0.09 : 0.35));
        if (std::abs (goal - wander) < 0.02) goal = 2.0 * dice() - 1.0; wander += (goal - wander) * std::min (1.0, dt / 0.7);
        const double low = std::max (0.0, tired - 0.6) / 0.4; toCut -= dt; toBack -= dt;
        if (low > 0.0 && toCut <= 0.0) { toBack = 0.02 + 0.16 * dice() * low; toCut = toBack + (0.15 + 2.6 * dice()) / low; floorNow = 0.5 * dice() * (1.0 - low); }
        const double to = low > 0.0 && toBack > 0.0 ? floorNow : 1.0; gone += (to - gone) * std::min (1.0, dt / 0.004); give = gone * (1.0 - 0.45 * tired * load);
        return std::exp2 (-(60.0 * tired * tired + 150.0 * tired * load + 22.0 * tired * wander + 300.0 * tired * (1.0 - gone)) / 1200.0);
    }
    double gain() const { return give; }
private:
    double dice() { seed = seed * 1664525u + 1013904223u; return (seed >> 8) / 16777216.0; }
    double rate = 96000.0, load = 0.0, wander = 0.0, goal = 0.0, gone = 1.0, give = 1.0, toCut = 1.0, toBack = 0.0, floorNow = 0.0; std::uint32_t seed = 7u;
};
} // namespace toy
} // namespace decade
