// ChampDelay against what its parts say: the filters by hand, the times, the compander, the repeats, silence, moving knobs, cost
#include "../Source/dsp/ChampDelay.h"
#include <chrono>
#include <complex>
#include <cstdio>
#include <vector>
using namespace decade;
static const double fs = 96000;
static ChampDelay at (double t, double r, double l, bool dry = false) { ChampDelay a; a.set ({ t, r, l, dry }); a.prepare (fs); return a; }
static double dB (double x) { return 20 * std::log10 (std::max (1e-12, x)); }
static double tone (ChampDelay a, double f, double pk, double* thd = nullptr)
{
    const int cyc = std::max (8, (int) (f * 0.25)), N = (int) std::round (cyc * fs / f), pre = (int) (1.2 * fs); double c[6][2] {};
    for (int i = 0; i < pre + N; ++i)
    {
        const double y = a.process (pk * std::sin (2 * M_PI * cyc * i / N)); if (i < pre) continue;
        for (int h = 1; h < 6; ++h) { const double w = 2 * M_PI * cyc * h * (i - pre) / N; c[h][0] += y * std::sin (w) * 2 / N; c[h][1] += y * std::cos (w) * 2 / N; }
    }
    double d = 0; for (int h = 2; h < 6; ++h) d += c[h][0] * c[h][0] + c[h][1] * c[h][1]; const double m = std::hypot (c[1][0], c[1][1]); if (thd) *thd = 100 * std::sqrt (d) / m; return m;
}
using C = std::complex<double>;
// one third-order filter by nodes, by hand: a source r, a cap to ground (0: none), then 10k, 10k and two caps round a follower of gain k and output re into load
static C third (C s, double r, double c0, double up, double down, double re, double load, double k = 0.998)
{
    // unknowns i, x, b, o: Cramer by elimination
    C m[4][5] {}; const double g = 1e-4; m[0][0] = 1 / r + s * c0 + g; m[0][1] = -g; m[0][4] = 1 / r; m[1][0] = -g; m[1][1] = 2 * g + s * up; m[1][2] = -g; m[1][3] = -s * up; m[2][1] = -g; m[2][2] = g + s * down; m[3][1] = -s * up; m[3][2] = -k / re; m[3][3] = 1 / re + 1 / load + s * up;
    for (int i = 0; i < 4; ++i) for (int j = 0; j < 4; ++j) if (j != i) { const C q = m[j][i] / m[i][i]; for (int l = i; l < 5; ++l) m[j][l] -= q * m[i][l]; }
    return m[3][4] / m[3][3];
}
int main()
{
    printf ("time:"); for (double k : { 0., .1, .25, .5, .75, .9, 1. }) { auto a = at (k, 0, 1); printf ("  %.1f: %.0f ms (clock %.1f kHz)", 10 * k, 1000 * a.seconds(), 2.048 / a.seconds()); } printf ("\n");
    {   // and as heard: where a click comes back
        for (double k : { 0., .5, 1. }) { auto a = at (k, 0, 1, true); double best = 0; int when = 0; for (int i = 0; i < (int) (2 * fs); ++i) { const double y = std::abs (a.process (i >= (int) fs && i < (int) fs + 96 ? 0.2 : 0)); if (i >= (int) fs && y > best) { best = y; when = i - (int) fs; } } printf ("click at time %.0f: back after %.1f ms (%.3f V)\n", 10 * k, 1000 * when / fs, best); }
    }
    printf ("straight, LEVEL 0, dB:"); for (double f : { 40., 100., 400., 1000., 3000., 8000., 15000. }) printf ("  %.0f: %.2f", f, dB (tone (at (.5, 0, 0), f, .1) / .1)); printf ("\n");
    double worst = 0; printf ("echo alone at 20 ms, dB against 400 Hz (circuit / by hand):\n");
    auto hand = [] (double f)
    {
        const C s (0, 2 * M_PI * f); const double fc = 102400; const C pre = (1.0 + s * 57e3 * 6.8e-9) / ((1.0 + s * 10e3 * 6.8e-9) * (1.0 + s * 4.7e-6)), post = 1.0 / (1.0 + s * 4.7e-6 + s * 47e3 * 6.8e-9 / (1.0 + s * 10e3 * 6.8e-9));
        const double u = M_PI * f / fc, q = std::exp (-2 * M_PI * 0.4); const C chip = (1 - q) / (1.0 - q * std::exp (C (0, -2 * u))) * std::sin (u) / u;
        const double a = std::abs (pre * third (s, 10e3, 10e-9, 82e-9, 330e-12, 108, 9.1e3)), b = std::abs (chip * third (s, 15e3, 2.2e-9, 33e-9, 1e-9, 75, 1 / (1e-4 + 1e-4)));
        (void) b; return std::pair<double, C> { a, post };
    };
    // the second filter loads the first one's follower, so both together, seven nodes
    auto both = [] (double f)
    {
        const C s (0, 2 * M_PI * f); C m[7][8] {}; const double g = 1e-4; auto res = [&] (int a, int b, C y) { m[a][a] += y; if (b >= 0) { m[b][b] += y; m[a][b] -= y; m[b][a] -= y; } };
        m[0][0] += 1 / 15e3; m[0][7] = 1 / 15e3; res (0, -1, s * 2.2e-9); res (0, 1, g); res (1, 2, g); res (1, 3, s * 33e-9); res (2, -1, s * 1e-9); res (3, -1, g + 1 / 75.0); m[3][2] -= 0.998 / 75;
        res (3, 4, g); res (4, 5, g); res (4, 6, s * 39e-9); res (5, -1, s * 470e-12); res (6, -1, g + 1 / 90.0); m[6][5] -= 0.998 / 90;
        for (int i = 0; i < 7; ++i) for (int j = 0; j < 7; ++j) if (j != i) { const C q = m[j][i] / m[i][i]; for (int l = i; l < 8; ++l) m[j][l] -= q * m[i][l]; }
        return std::abs (m[6][7] / m[6][6]);
    };
    auto expected = [&] (double f)      // squeezed, then doubled in dB: what the first filter does counts twice, the second one too, the 15 dB up once
    {
        const C s (0, 2 * M_PI * f); const double pre = std::abs ((1.0 + s * 57e3 * 6.8e-9) / ((1.0 + s * 10e3 * 6.8e-9) * (1.0 + s * 4.7e-6))), post = std::abs (hand (f).second);
        const double u = M_PI * f / 102400, q = std::exp (-2 * M_PI * 0.4), chip = std::abs ((1 - q) / (1.0 - q * std::exp (C (0, -2 * u)))) * std::sin (u) / u, mid = hand (f).first / pre * chip * both (f);
        return dB (pre * post * mid * mid);
    };
    const double ref = dB (tone (at (0, 0, 1, true), 400, .05) / .05), refHand = expected (400);
    for (double f : { 200., 400., 800., 1200., 1800., 2400., 3000., 3600., 4500., 6000. }) { const double a = dB (tone (at (0, 0, 1, true), f, .05) / .05) - ref, b = expected (f) - refHand; if (f < 4000) worst = std::max (worst, std::abs (a - b)); printf ("  %.0f: %.1f/%.1f", f, a, b); }
    printf ("\nlargest difference up to 3.6 kHz %.2f dB; at 400 Hz the echo is %.2f dB (by hand %.2f)\n", worst, ref, refHand);
    printf ("echo alone at 300 ms, dB:"); for (double f : { 100., 400., 1000., 2000., 3000., 4000. }) printf ("  %.0f: %.1f", f, dB (tone (at (1, 0, 1, true), f, .05) / .05)); printf ("\n");
    printf ("the compander, 400 Hz, echo alone:"); for (double x : { 0.001, 0.01, 0.05, 0.2, 0.5, 1., 2. }) { double d; const double y = tone (at (.5, 0, 1, true), 400, x, &d); printf ("  %.3f V: %.1f dB %.1f %%", x, dB (y / x), d); } printf ("\n");
    for (double r : { .3, .5, .7, .9, .95, 1. })
    {   // a burst and what comes after it: dB from one repeat to the next, and what is left ten seconds on
        auto a = at (1, r, 1, true); std::vector<double> e; double sq = 0; const int len = (int) (0.3 * fs); for (int i = 0; i < 34 * len; ++i) { const double y = a.process (i < len / 3 ? 0.2 * std::sin (2 * M_PI * 500 * i / fs) : 0); sq += y * y / len; if (i % len == len - 1) { e.push_back (dB (std::sqrt (sq))); sq = 0; } }
        printf ("REPEAT %4.1f:", 10 * r); for (int i : { 1, 2, 3, 4, 6, 10, 20, 33 }) printf ("  %d: %.0f", i, e[(size_t) i]); printf (" dBV\n");
    }
    { auto a = at (1, .5, 1); double s = 0, t = 0; for (int i = 0; i < (int) (4 * fs); ++i) { const double y = a.process (0); if (i > 2 * fs) { s += y * y; t = std::max (t, std::abs (y)); } } printf ("silence, 300 ms, REPEAT 5, LEVEL 10: %.0f dBV rms, %.0f peak\n", dB (std::sqrt (s / (2 * fs))), dB (t)); }
    {
        auto a = at (.5, .5, .5); double last = 0, rest = 0, jump = 0; unsigned r = 1;
        for (int i = 0; i < 6 * (int) fs; ++i)
        {
            const bool m = i > 2 * fs; const double k = m ? .5 + .5 * std::sin (2 * M_PI * 1.5 * i / fs) : .5; if (i % 32 == 0) a.set ({ k, k * .9, k, m && (i / 24000) % 2 == 1 });
            const double y = a.process (0.1 * std::sin (2 * M_PI * 220 * i / fs)); (m ? jump : rest) = std::max (m ? jump : rest, std::abs (y - last)); last = y;
        }
        a.set ({ 1, 1, 1, false }); double top = 0; for (int i = 0; i < 20 * (int) fs; ++i) { r = r * 1664525u + 1013904223u; const double y = a.process (i < 2 * fs ? 2.0 * ((double) r / 2147483648.0 - 1.0) : 0); if (! std::isfinite (y) || std::abs (y) > 8) { printf ("BLOWS UP\n"); break; } if (i > 15 * fs) top = std::max (top, std::abs (y)); }
        printf ("biggest step %.4f V still, %.4f V with every knob moving; everything at 10 runs away and stays at %.2f V\n", rest, jump, top);
    }
    for (double rate : { 48000., 192000. }) { ChampDelay a; a.set ({ .5, .4, 1, true }); a.prepare (rate); double s = 0; for (int i = 0; i < (int) (3 * rate); ++i) { const double y = a.process (0.1 * std::sin (2 * M_PI * 400 * i / rate)); if (i > 2 * rate) s += y * y / rate; } printf ("at %.0f Hz: %.2f dB  ", rate, dB (std::sqrt (2 * s) / .1)); } printf ("(at 96000: %.2f)\n", dB (tone (at (.5, .4, 1, true), 400, .1) / .1));
    auto a = at (0, .5, 1); double acc = 0; const auto t0 = std::chrono::steady_clock::now(); for (int i = 0; i < 4 * (int) fs; ++i) acc += a.process (0.2 * std::sin (0.0144 * i));
    printf ("cost %.1f %% at 96 kHz (%g)\n", 25 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count(), acc);
}
