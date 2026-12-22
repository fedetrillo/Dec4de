// SpeakerDrive on its own: identity when quiet, distortion and level against drive, stability.
//   g++ -O2 -std=c++17 tests/test_speakerdrive.cpp -o /tmp/spk && /tmp/spk
#include "../Source/dsp/SpeakerDrive.h"
#include <cstdio>
#include <random>
#include <vector>
using decade::SpeakerDrive;
static const double fs = 48000, tau = 6.283185307179586;
static double tone (const std::vector<double>& y, double f)
{ double a = 0, b = 0; for (size_t i = 0; i < y.size(); ++i) { a += y[i] * std::cos (tau * f * i / fs); b += y[i] * std::sin (tau * f * i / fs); } return 2 * std::sqrt (a * a + b * b) / y.size(); }
int main()
{
    int bad = 0;
    for (double f : { 82.0, 110.0, 220.0, 440.0, 1000.0 })
        for (double d : { 0.2, 0.5, 1.0 })
        {
            SpeakerDrive s; s.prepare (fs); s.setDriver ({}); s.setDrive (d);
            std::vector<double> y; double xm = 0;
            for (int i = 0; i < 48000 * 4; ++i) { const double o = s.process (0.5 * std::sin (tau * f * i / fs)); xm = std::max (xm, std::abs (s.excursion())); if (i >= 48000 * 3) y.push_back (o); }
            const double a = tone (y, f);
            std::printf ("%5.0f Hz drive %.1f: level %+5.1f dB  2nd %5.1f%%  3rd %5.1f%%  cone %.2f mm  coil +%.0f K\n", f, d, 20 * std::log10 (a / 0.5), 100 * tone (y, 2 * f) / a, 100 * tone (y, 3 * f) / a, 1000 * xm, s.temperature());
        }
    {   // quiet playing passes through; off is exact
        SpeakerDrive s; s.prepare (fs); s.setDriver ({}); s.setDrive (1.0); double e = 0;
        for (int i = 0; i < 48000; ++i) { const double in = 0.001 * std::sin (tau * 110 * i / fs); e = std::max (e, std::abs (s.process (in) - in)); }
        std::printf ("quiet: off by %.1f dB\n", 20 * std::log10 (e / 0.001)); bad += e > 1.0e-5;
        s.setDrive (0.0); bad += s.process (0.123) != 0.123;
    }
    for (double r : { 45.0, 85.0, 300.0 }) for (double rate : { 44100.0, 192000.0 })
    {   // clipped noise and full-scale steps, far beyond use
        SpeakerDrive s; s.prepare (rate); s.setDriver ({ r, 1.4 }); s.setDrive (1.0); std::mt19937 g (1); double m = 0;
        for (int i = 0; i < 200000; ++i) { const double in = (i / 700) % 2 ? 1.5 : -1.5 + 1.0e-4 * (g() % 1000); m = std::max (m, std::abs (s.process (in))); }
        std::printf ("%.0f Hz cone at %.0f: peak %.2f\n", r, rate, m); bad += ! (m < 12.0);
    }
    std::printf (bad ? "FAIL\n" : "PASS\n"); return bad;
}
