// The plate on its own. g++ -O3 -march=native -ISource tests/test_platereverb.cpp -o plate && ./plate          measures it
// ./plate in.f32 out.f32 rate time bassCut wait twoCoils knockSeconds hold: raw stereo float in, only the plate out
#include "dsp/PlateReverb.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
using decade::PlateReverb;
int main (int argc, char** argv)
{
    if (argc > 5)
    {
        const double fs = atof (argv[3]); PlateReverb p; PlateReverb::Params q; q.time = atof (argv[4]); q.bassCut = atoi (argv[5]); q.wait = argc > 6 ? atof (argv[6]) : 0; q.twoCoils = argc > 7 && atoi (argv[7]); const double knock = argc > 8 ? atof (argv[8]) : -1; if (argc > 9) q.hold = atoi (argv[9]) != 0; p.set (q); p.prepare (fs);
        FILE *i = fopen (argv[1], "rb"), *o = fopen (argv[2], "wb"); float x[2]; long n = 0; if (! i || ! o) return 1;
        while (fread (x, 4, 2, i) == 2) { if (knock >= 0 && n == (long) (knock * fs)) p.knock (0.6); ++n; double l = x[0], r = x[1]; p.process (l, r); x[0] = (float) l; x[1] = (float) r; fwrite (x, 4, 2, o); }
        return 0;
    }
    int bad = 0;
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 }) for (double t : { 0.0, 0.477, 1.0 })
    {
        PlateReverb p; PlateReverb::Params q; q.time = t; p.set (q); p.prepare (fs); const int n = (int) (6 * fs); std::vector<double> l ((size_t) n), r ((size_t) n);
        const auto a = std::chrono::steady_clock::now();
        for (int i = 0; i < n; ++i) { double x = i == 0 ? 0.01 : 0.0, y = x; p.process (x, y); l[(size_t) i] = 100 * x; r[(size_t) i] = 100 * y; }
        const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - a).count();
        double c = 0, ll = 0, rr = 0, e0 = 0; for (int i = 0; i < n; ++i) { c += l[(size_t) i] * r[(size_t) i]; ll += l[(size_t) i] * l[(size_t) i]; rr += r[(size_t) i] * r[(size_t) i]; if (i < 0.0003 * fs) e0 += l[(size_t) i] * l[(size_t) i]; }
        printf ("%6.0f Hz, %d modes, %.1f %% of a core, sides %+.3f, energy %.4f %.4f, first 0.3 ms %.1f dB\n", fs, p.modes(), 100 * took / 6, c / std::sqrt (ll * rr), ll, rr, 10 * std::log10 (e0 / ll + 1e-12));
        for (double f : { 63., 125., 250., 500., 1000., 2000., 4000., 8000., 10000. })
        {
            // band-pass, then backwards sum, -5 to -25 dB
            std::vector<double> y = l; for (int k = 0; k < 2; ++k) { const double w = 6.283185307 * f / fs, al = std::sin (w) / 6, a0 = 1 + al; double x1 = 0, x2 = 0, y1 = 0, y2 = 0; for (auto& v : y) { const double z = (al * (v - x2) + 2 * std::cos (w) * y1 - (1 - al) * y2) / a0; x2 = x1; x1 = v; y2 = y1; y1 = z; v = z; } }
            double s = 0; for (int i = n; i-- > 0;) { s += y[(size_t) i] * y[(size_t) i]; y[(size_t) i] = s; } int i5 = 0, i25 = 0; while (y[(size_t) i5] > s * std::pow (10., -.5)) ++i5; while (y[(size_t) i25] > s * std::pow (10., -2.5)) ++i25;
            const double got = 3.0 * (i25 - i5) / fs, meant = 6.9078 / PlateReverb::loss (f, PlateReverb::whereFor (PlateReverb::secondsAt (t))); printf ("   %5.0f Hz %5.2f s (meant %5.2f)\n", f, got, meant);
            if (f >= 250 && std::abs (got / meant - 1) > 0.15) { ++bad; printf ("      OFF\n"); }
        }
    }
    printf (bad ? "%d BAD\n" : "all right\n", bad); return bad != 0;
}
