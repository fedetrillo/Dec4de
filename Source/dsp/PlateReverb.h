// PlateReverb.h - a steel plate of 2 x 1 m and 0.5 mm hung from its corners, after the EMT 140 (1957; TS, with transistors, 1971).
//
// From what was published: the size and the steel; a moving coil near the middle and a ceramic pickup on each side of it, not at the same
// distance; mono in, stereo out; 5 s at 500 Hz and 1.5 s at 10 kHz with the damper away, longer in the bass, and about 1 s at 500 Hz with
// the damper close; about 30 Hz to 12 kHz; a bass cut of three steps, a dip at 80 Hz of 4, 10 and 16 dB; a drive that is held before the coil overloads.
// Ours: the exact places of the coil and the pickups, how the damper's work spreads over the frequencies, the tilt of the amplifiers, the
// second coil, and the knock. The edges are taken as supported, which is not how it hangs: it matters for the lowest modes only.
//
// The plate is the sum of its own modes, some fifteen thousand up to 12 kHz, each ringing at its pitch and dying at its pace. They run
// in eight bands of 1500 Hz, each brought down to 0 Hz and to about 6 kHz of sample rate, so that a mode costs little.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace decade
{
class PlateReverb
{
public:
    struct Params { double time = 0.6; int bassCut = 0; double wait = 0.0; bool twoCoils = false; };       // time: knob 0..1; wait in seconds
    static double secondsAt (double knob) { return std::pow (5.0, std::clamp (knob, 0.0, 1.0)); }            // at 500 Hz: 1 .. 5 s
    // how fast it dies (nepers a second) with the damper away, and what a damper that is close adds, 1 at 500 Hz
    static double openLoss (double f) { return 1.0 + 0.0036 * std::pow (f, 0.75); }
    static double damperShape (double f) { return 1.183 * f / (f + 80.0) / (1.0 + f / 25000.0); }

    void prepare (double rate)
    {
        fs = rate; step = std::max (1, (int) std::lround (fs / 6000.0)); slow = fs / step; taps = 5 * step + 1;
        window.resize ((size_t) taps); double sum = 0; for (int i = 0; i < taps; ++i)
        {
            const double x = 2.0 * (i + 1) / (taps + 1) - 1.0, a = 2.0 * kCut / fs * (i - 0.5 * (taps - 1)); sum += window[(size_t) i] = (float) (bessel (kBeta * std::sqrt (1.0 - x * x)) * (std::abs (a) < 1e-9 ? 1.0 : std::sin (kPi * a) / (kPi * a)));
        }
        for (auto& w : window) w /= (float) sum;
        early.assign ((size_t) (0.21 * fs) + 8, {}); build(); reset();
    }
    void reset()
    {
        std::fill (early.begin(), early.end(), Pair {}); head = 0; waited = want.wait * fs; tick = 0; blow = 0.0; blowAt = 1.0; loud = 0.0; coil = want.twoCoils ? 1.0 : 0.0; fall = std::exp (-1.0 / (0.05 * fs));
        glide = 1.0 - std::exp (-1.0 / (0.03 * fs)); held = 0.0; cut = kDepth[(size_t) std::clamp (want.bassCut, 0, 3)]; aimCut(); for (auto& c : dip) c = {};
        for (auto& b : bands) { std::fill (b.re.begin(), b.re.end(), 0.0f); std::fill (b.im.begin(), b.im.end(), 0.0f); for (auto& v : b.out) v.fill (0.0f); b.phase = 0; b.pr = 1; b.pi = 0; }
        for (auto& v : line) v.assign ((size_t) taps, 0.0f);
        lineAt = 0; damper = -1.0; damp();
    }
    void set (const Params& p) { want = p; }
    void knock (double strength) { blow = strength; blowAt = 0.0; }

    // volts in, what the two pickups give out. The straight sound is not here
    void process (double& l, double& r)
    {
        early[(size_t) head] = { (float) l, (float) r }; waited += 0.2 * glide * (want.wait * fs - waited); if (std::abs (want.wait * fs - waited) < 0.01) waited = want.wait * fs;
        double at = (double) head - waited; if (at < 0) at += (double) early.size(); const size_t a = std::min ((size_t) at, early.size() - 1), b = (a + 1) % early.size(); const double f = at - (double) a;
        double x[2] { l, r }; if (waited >= 1.0) { x[0] = early[a].l + f * (early[b].l - early[a].l); x[1] = early[a].r + f * (early[b].r - early[a].r); } if (++head == (int) early.size()) head = 0;
        coil += glide * ((want.twoCoils ? 1.0 : 0.0) - coil); const double mid = 0.5 * (x[0] + x[1]); double hit = 0.0;
        if (blowAt < 1.0) { hit = 18.0 * blow * (0.5 - 0.5 * std::cos (2.0 * kPi * blowAt)); blowAt += 1.0 / (0.0009 * fs); }      // a knuckle: under a millisecond
        // one coil: it takes both sides. Two: one each
        const double drive[2] { mid + coil * (0.7071 * x[0] - mid), coil * 0.7071 * x[1] };
        held = std::max (std::max (std::abs (drive[0]), std::abs (drive[1])), held * fall); const double g = held > kFull ? std::sqrt (kFull / held) : 1.0;
        for (int k = 0; k < 2; ++k) { double v = g * drive[k]; v = v / std::sqrt (1.0 + v * v * 0.16); line[(size_t) k][(size_t) lineAt] = (float) (dip[(size_t) k].run (v, coef) + (k == 0 ? hit : 0.0)); }
        if (++lineAt == taps) lineAt = 0;
        if (++tick >= step) { tick = 0; turn(); }
        double y[2] {}; for (auto& band : bands)
        {
            const double c = band.cosine[(size_t) tick], s = band.sine[(size_t) tick], pr = band.pr * c - band.pi * s, pi = band.pr * s + band.pi * c;
            // up again: the last few slow samples through the same window
            for (int k = 0; k < 2; ++k) { double re = 0, im = 0; for (int j = 0, i = tick; i < taps; i += step, ++j) { const size_t q = (size_t) ((band.phase + kKeep - j) % kKeep); re += window[(size_t) i] * band.out[(size_t) (2 * k)][q]; im += window[(size_t) i] * band.out[(size_t) (2 * k + 1)][q]; } y[k] += re * pr - im * pi; }
        }
        l = step * y[0]; r = step * y[1]; loud = std::max (0.5 * (std::abs (l) + std::abs (r)), loud * fall);
    }
    double tail() const { return loud; }
    int modes() const { int n = 0; for (auto& b : bands) n += b.count; return n; }

private:
    struct Pair { float l = 0, r = 0; };
    struct Coef { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };
    struct Dip { double s1 = 0, s2 = 0; double run (double x, const Coef& c) { const double y = c.b0 * x + s1; s1 = c.b1 * x - c.a1 * y + s2; s2 = c.b2 * x - c.a2 * y; return y; } };
    static constexpr double kPi = 3.141592653589793, kWide = 1500.0, kCut = 2900.0, kBeta = 5.0, kFull = 1.0;
    static constexpr int kBands = 8, kLanes = 8, kKeep = 8;
    static constexpr std::array<double, 4> kDepth { 0.0, -4.0, -10.0, -16.0 };
    struct Band
    {
        double centre = 0, pr = 1, pi = 0, sr = 1, si = 0; std::vector<double> cosine, sine; std::vector<float> dr, di;       // the carrier, and the window turned by it
        int count = 0, phase = 0; std::array<std::array<float, kKeep>, 4> out {};
        std::vector<float> re, im, ur, ui, qr, qi, open, shape, ar, ai, br, bi, left, right;       // a, b: how each coil moves a mode
    };
    struct Mode { double f, tone, one, two, left, right; double worth() const { return tone * tone * (one * one + two * two) * (left * left + right * right) / openLoss (f); } };
    static double bessel (double x) { double s = 1, t = 1; for (int k = 1; k < 30; ++k) { t *= 0.25 * x * x / (k * k); s += t; } return s; }

    void build()
    {
        const double lx = 2.0, ly = 1.0, stiff = std::sqrt (2.0e11 * 0.0005 * 0.0005 / (12.0 * (1.0 - 0.09) * 7850.0)), pull = 25.0;       // pull: m^2/s^2, the clips at the corners
        for (int b = 0; b < kBands; ++b)
        {
            auto& e = bands[(size_t) b]; e = {}; e.centre = kWide * (b + 0.5); const double w = 2.0 * kPi * e.centre / fs;
            for (int i = 0; i < step; ++i) { e.cosine.push_back (std::cos (w * i)); e.sine.push_back (std::sin (w * i)); }
            for (int i = 0; i < taps; ++i) { e.dr.push_back ((float) (window[(size_t) i] * std::cos (w * i))); e.di.push_back ((float) (window[(size_t) i] * std::sin (w * i))); }
            e.sr = std::cos (w * step); e.si = std::sin (w * step);
        }
        std::vector<Mode> all; std::uint32_t seed = 140; auto chance = [&] { seed = seed * 1664525u + 1013904223u; return (double) (seed >> 8) / 16777216.0 * 2.0 - 1.0; };
        const double top = std::min (12000.0, 0.45 * fs);
        for (int m = 1; m < 400; ++m) for (int n = 1; n < 200; ++n)
        {
            const double kx = m * kPi / lx, ky = n * kPi / ly, k2 = kx * kx + ky * ky, ideal = std::sqrt (stiff * stiff * k2 * k2 + pull * k2) / (2.0 * kPi); if (ideal > 1.01 * top) break;
            const double f = ideal * (1.0 + 0.003 * chance()); if (f > top || f < 20.0) continue;               // no plate is quite even: twin modes come apart
            auto place = [&] (double x, double y) { return 2.0 * std::sin (m * kPi * x) * std::sin (n * kPi * y); };
            const double one = place (0.470, 0.437), two = place (0.561, 0.618), left = place (0.213, 0.318), right = place (0.836, 0.657);
            const double tone = std::pow (f / 1000.0, 0.25) / std::sqrt (1.0 + std::pow (45.0 / f, 4.0)) * std::min (1.0, (top - f) / 1500.0 + 0.05) * kLevel;
            all.push_back ({ f, tone, one, two, left, right });
        }
        // a coil or a pickup on a still line of a mode hardly knows it: those that add up to one part in two hundred of the sound are left out
        std::sort (all.begin(), all.end(), [] (const Mode& a, const Mode& b) { return a.worth() < b.worth(); }); double whole = 0, gone = 0; for (auto& m : all) whole += m.worth();
        size_t first = 0; while (first < all.size() && (gone += all[first].worth()) < 0.005 * whole) ++first;
        all.erase (all.begin(), all.begin() + (std::ptrdiff_t) first); std::sort (all.begin(), all.end(), [] (const Mode& a, const Mode& b) { return a.f < b.f; });
        for (auto& m : all)
        {
            auto& e = bands[(size_t) std::min (kBands - 1, (int) (m.f / kWide))]; const double w = 2.0 * kPi * (m.f - e.centre) / slow, loss = openLoss (m.f);
            const double late = (taps - 1) / fs, size = m.tone * std::exp (std::min (loss, 3.0) * late), turned = 2.0 * kPi * m.f * late - 0.5 * kPi, c = size * std::cos (turned), s = size * std::sin (turned);      // sin, and what the two windows make late, given back
            e.ur.push_back ((float) std::cos (w)); e.ui.push_back ((float) std::sin (w)); e.open.push_back ((float) (loss / slow)); e.shape.push_back ((float) (damperShape (m.f) / slow));
            e.ar.push_back ((float) (m.one * c)); e.ai.push_back ((float) (m.one * s)); e.br.push_back ((float) (m.two * c)); e.bi.push_back ((float) (m.two * s)); e.left.push_back ((float) m.left); e.right.push_back ((float) m.right); ++e.count;
        }
        for (auto& e : bands) { while (e.ur.size() % kLanes) for (auto* v : { &e.ur, &e.ui, &e.open, &e.shape, &e.ar, &e.ai, &e.br, &e.bi, &e.left, &e.right }) v->push_back (0.0f); for (auto* v : { &e.re, &e.im, &e.qr, &e.qi }) v->assign (e.ur.size(), 0.0f); }
    }
    // the damper comes near or goes away
    void damp()
    {
        const double need = std::max (0.0, 6.9078 / secondsAt (want.time) - openLoss (500.0)); if (damper >= 0.0 && std::abs (need - damper) < 1.0e-4) return;
        damper = damper < 0.0 ? need : damper + (need - damper) * 0.02; const float d = (float) damper;
        for (auto& e : bands) { const size_t n = e.ur.size(); const float *o = e.open.data(), *s = e.shape.data(), *ur = e.ur.data(), *ui = e.ui.data(); float *qr = e.qr.data(), *qi = e.qi.data();
            for (size_t i = 0; i < n; ++i) { const float x = o[i] + d * s[i], g = 1.0f - x + 0.5f * x * x; qr[i] = g * ur[i]; qi[i] = g * ui[i]; } }
    }
    void aimCut() { const double A = std::pow (10.0, cut / 40.0), w = 2.0 * kPi * 80.0 / fs, al = std::sin (w) / 1.4, a0 = 1.0 + al / A; coef = { (1.0 + al * A) / a0, -2.0 * std::cos (w) / a0, (1.0 - al * A) / a0, -2.0 * std::cos (w) / a0, (1.0 - al / A) / a0 }; }
    // once every `step` samples: down, the modes, and ready to go up
    void turn()
    {
        if (++chore >= 8) { chore = 0; damp(); const double to = kDepth[(size_t) std::clamp (want.bassCut, 0, 3)]; if (std::abs (to - cut) > 1.0e-3) { cut += 0.05 * (to - cut); aimCut(); } }
        // with one coil the second line is silence
        const bool both = coil > 1.0e-4; const int n1 = taps - lineAt;
        for (auto& e : bands)
        {
            // carrier at this sample
            const double pr = e.pr * e.sr - e.pi * e.si, pi = e.pr * e.si + e.pi * e.sr, len = 1.5 - 0.5 * (pr * pr + pi * pi); e.pr = pr * len; e.pi = pi * len;
            float in[4] {};
            for (int k = 0; k < (both ? 2 : 1); ++k)
            {
                float a[kLanes] {}, b[kLanes] {}; const float *x = line[(size_t) k].data(); float sr = 0, si = 0; down (x + lineAt, e, 0, n1, a, b); down (x, e, n1, lineAt, a, b);
                for (int j = 0; j < kLanes; ++j) { sr += a[j]; si += b[j]; }
                in[2 * k] = (float) (sr * e.pr + si * e.pi); in[2 * k + 1] = (float) (si * e.pr - sr * e.pi);
            }
            float sum[4][kLanes] {}; if (both) ringing<true> (e, in, sum); else ringing<false> (e, in, sum);
            e.phase = (e.phase + 1) % kKeep; for (int k = 0; k < 4; ++k) { float s = 0; for (float v : sum[k]) s += v; e.out[(size_t) k][(size_t) e.phase] = s; }
        }
    }
    template <bool both> static void ringing (Band& e, const float (&in)[4], float (&sum)[4][kLanes])
    {
        const int n = (int) e.ur.size(); float *__restrict re = e.re.data(), *__restrict im = e.im.data(); const float *__restrict qr = e.qr.data(), *__restrict qi = e.qi.data(), *__restrict ar = e.ar.data(), *__restrict ai = e.ai.data(), *__restrict br = e.br.data(), *__restrict bi = e.bi.data(), *__restrict l = e.left.data(), *__restrict r = e.right.data();
        float s0[kLanes] {}, s1[kLanes] {}, s2[kLanes] {}, s3[kLanes] {}; const float x0 = in[0], x1 = in[1], x2 = in[2], x3 = in[3];
        for (int i = 0; i < n; i += kLanes)
        {
            float zr[kLanes], zi[kLanes];       // eight at a time, spelled out so that every compiler sees it
            for (int j = 0; j < kLanes; ++j) { const int q = i + j; zr[j] = re[q] * qr[q] - im[q] * qi[q] + ar[q] * x0 - ai[q] * x1; zi[j] = re[q] * qi[q] + im[q] * qr[q] + ar[q] * x1 + ai[q] * x0; }
            if (both) for (int j = 0; j < kLanes; ++j) { const int q = i + j; zr[j] += br[q] * x2 - bi[q] * x3; zi[j] += br[q] * x3 + bi[q] * x2; }
            for (int j = 0; j < kLanes; ++j) { re[i + j] = zr[j]; im[i + j] = zi[j]; }
            for (int j = 0; j < kLanes; ++j) { s0[j] += zr[j] * l[i + j]; s1[j] += zi[j] * l[i + j]; s2[j] += zr[j] * r[i + j]; s3[j] += zi[j] * r[i + j]; }
        }
        for (int j = 0; j < kLanes; ++j) { sum[0][j] = s0[j]; sum[1][j] = s1[j]; sum[2][j] = s2[j]; sum[3][j] = s3[j]; }
    }
    // x is oldest first; the window's turn is by how long ago
    void down (const float* x, const Band& e, int from, int n, float* a, float* b) const
    {
        const float *dr = e.dr.data(), *di = e.di.data(); const int last = taps - 1 - from; int i = 0;
        for (; i + kLanes <= n; i += kLanes) for (int j = 0; j < kLanes; ++j) { a[j] += x[i + j] * dr[last - i - j]; b[j] += x[i + j] * di[last - i - j]; }
        for (; i < n; ++i) { a[0] += x[i] * dr[last - i]; b[0] += x[i] * di[last - i]; }
    }
    static constexpr double kLevel = 0.0018;       // at 2.5 s about as loud as what goes in
    Params want; double fs = 48000, slow = 6000, waited = 0, blow = 0, blowAt = 1, loud = 0, fall = 1, coil = 0, glide = 1, held = 0, cut = 0, damper = -1; int step = 8, taps = 41, head = 0, tick = 0, lineAt = 0, chore = 0;
    std::vector<float> window; std::vector<Pair> early; std::array<std::vector<float>, 2> line; std::array<Dip, 2> dip; Coef coef; std::array<Band, kBands> bands;
};
} // namespace decade
