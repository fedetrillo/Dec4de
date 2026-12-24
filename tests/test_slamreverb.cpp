// The small valve reverb with saturation and a gate: its voltages at rest, the straight sound at every MIX, what goes into the springs, the two additions, cost.
// g++ -O2 -std=c++17 -o t tests/test_slamreverb.cpp && ./t
#include "../Source/dsp/SlamReverb.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace decade;
static double db (double v) { return 20 * std::log10 (v + 1e-12); }
static const double fs = 96000;
static SlamReverb::Params with (double dwell, double mix, double sat = 0) { SlamReverb::Params p; p.dwell = dwell; p.mix = mix; p.saturation = sat; return p; }
int main()
{
    static SlamReverb s; SlamReverb::Params p; s.set (p); s.prepare (fs); auto r0 = s.probe(); double top = 0; for (int i = 0; i < 96000; ++i) top = std::max (top, std::abs (s.process (0))); auto r = s.probe();
    std::printf ("at rest, first and a second later: second supply %.1f %.1f | V1a plate %.1f %.1f cathode %.2f %.2f | V2 plate %.1f %.1f screen %.1f %.1f cathode %.2f %.2f | V1b plate %.1f %.1f cathode %.2f %.2f\nsilence %.1f dBV\n",
                 r0.b2, r.b2, r0.p1, r.p1, r0.k1, r.k1, r0.vp, r.vp, r0.vs, r.vs, r0.k2, r.k2, r0.p3, r.p3, r0.k3, r.k3, db (top));
    for (double lv : { 0.02, 0.2, 1.0 }) for (double dw : { 0.5, 1.0 }) for (double f : { 100.0, 1000.0, 4000.0 })      // what goes into the springs; the pedal of ngspice's file is this
    {
        p = with (dw, 0.0); p.kill = true; s.set (p); s.prepare (fs); double hi = 0, lo = 0, y = 0; for (int i = 0; i < 96000; ++i) { const double o = s.process (lv * std::sin (2 * kPi * f * i / fs)); if (i > 72000) { hi = std::max (hi, s.probe().coil); lo = std::min (lo, s.probe().coil); y = std::max (y, std::abs (o)); } }
        std::printf ("%.2f V at %4.0f Hz, DWELL %2.0f: coil %+6.3f %+6.3f mA, straight %5.1f dB\n", lv, f, dw * 10, hi * 1e3, lo * 1e3, db (y / lv));
    }
    for (double m : { 0.0, 0.5, 1.0 }) { p = with (0, m); p.kill = true; s.set (p); s.prepare (fs); double y = 0; for (int i = 0; i < 48000; ++i) { const double o = s.process (0.2 * std::sin (2 * kPi * 1000 * i / fs)); if (i > 24000) y = std::max (y, std::abs (o)); } std::printf ("straight at MIX %2.0f: %.1f dB\n", m * 10, db (y / 0.2)); }
    std::vector<double> hit ((size_t) (fs * 4)); { unsigned d = 1; for (size_t i = 0; i < hit.size(); ++i) { d = d * 1664525u + 1013904223u; hit[i] = i < fs * 0.3 ? 0.15 * std::exp (-(double) i / (0.1 * fs)) * ((double) d / 2147483648.0 - 1.0) : 0; } }
    auto play = [&] (const char* what) { s.set (p); s.prepare (fs); double e[8] {}, pk = 0; for (size_t i = 0; i < hit.size(); ++i) { const double y = s.process (hit[i]); e[(size_t) (i / (fs / 2))] += y * y; pk = std::max (pk, std::abs (y)); } std::printf ("%-28s peak %5.1f, half seconds:", what, db (pk)); for (double v : e) std::printf (" %6.1f", 10 * std::log10 (v / (fs / 2) + 1e-14)); std::printf ("\n"); };
    for (double dw : { 0.3, 0.6, 1.0 }) for (double q : { 0.0, 0.02, 0.1, 0.3, 0.6, 1.0 }) { p = with (dw, 1, q); p.dry = 0; char t[60]; std::snprintf (t, 60, "DWELL %.0f SATURATION %.1f", dw * 10, q * 10); play (t); }
    for (double h : { 0.1, 0.5, 1.0 }) { p = with (0.6, 1, 0.6); p.dry = 0; p.gate = true; p.hold = h; char t[60]; std::snprintf (t, 60, "gate, HOLD %.1f s", h); play (t); }
    {   // hard use, and every control thrown about without a sound
        p = with (1, 1, 1); s.set (p); s.prepare (fs); double a = 0, tail = 0; bool ok = true; for (int i = 0; i < (int) (fs * 8); ++i) { const double y = s.process (i < fs * 2 ? 5.0 * std::sin (2 * kPi * 110 * i / fs) : 0); ok = ok && std::isfinite (y); a = std::max (a, std::abs (y)); if (i > fs * 7) tail = std::max (tail, std::abs (y)); }
        std::printf ("all up, 5 V in: %s, peak %.1f V, five seconds after %.1f dBV\n", ok ? "finite" : "BROKEN", a, db (tail));
        p = {}; s.set (p); s.prepare (fs); double jump = 0; for (int i = 0; i < 480000; ++i) { if (i % 24000 == 0) { const int k = i / 24000; p.kill = k & 1; p.mix = (k % 4) / 3.0; p.dwell = (k % 3) / 2.0; p.saturation = (k % 5) / 4.0; p.gate = (k / 3) & 1; p.dry = (k / 2) & 1; s.set (p); } jump = std::max (jump, std::abs (s.process (0))); }
        std::printf ("controls thrown about in silence: %.1f dBV\n", db (jump));
    }
    for (double q : { 0.0, 1.0 }) { p = with (0.6, 0.6, q); s.set (p); s.prepare (fs); const auto t0 = std::chrono::steady_clock::now(); double sum = 0; for (int i = 0; i < (int) fs * 4; ++i) sum += s.process (0.3 * std::sin (i * 0.02) * std::sin (i * 0.0001)); std::printf ("cost %.2f %% (%g)\n", 100 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / 4, sum); }
}
