// AcousticBox.h - the pedal that makes an electric guitar pass for an acoustic one: filters and nothing else, seven op-amps on 9 V (Boss AC-2, 1997).
//
//   in       10k, 47n, a FET follower; a FET switch, 220 ohm // 4n7. Three ways from there:
//   treble   two 2nd-order high-passes, one with a gain of ten (2n2, 2n2 // 220p, 5k6, 180k) and one that peaks (820p, 820p, 12k, 68k // 100k): from 6 kHz up
//   pick     a divider and one band (4n7, 4n7, 82k): 2.6 kHz in PIEZO, 1 kHz and wide in JUMBO
//   body     a 3rd-order low-pass at 500 Hz, then three bands side by side: 520 Hz, about 200 Hz and about 100 Hz, their pitch and share by the MODE;
//            47n at the base of a follower darkens the sum
//   mix      one op-amp, 120k // 68p: body by BODY, 1u, 10k; pick by half of TOP, 3n3, 68k; treble by the other half, 1n5, 15k. Then LEVEL 50k, followers
//
// The MODE switch grounds four control lines, two for the 4052 (channels 3, 2, 1, 0 = STANDARD, JUMBO, ENHANCE, PIEZO) and all four for the 4066s.
// The two halves of TOP are wired against each other (pins 21 and 23 the other way round from 11 and 13): more treble is less pick.
// Each filter is its nodes solved exactly, trapezoidal, with an op-amp that is ideal until it runs out of supply. Not on the drawing: how far that is
// (3.6 V either way), the FET follower (0.96, 400 ohm). Left out: the hiss, the switches' hundred ohms, the E.G. OUT jack (the guitar as it came).
// The order of the modes on the switch is read from the front of the pedal and from what each one does to the sound; the drawing does not name them.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>

namespace decade
{
class AcousticBox
{
public:
    enum Mode { standard = 0, jumbo, enhance, piezo };
    struct Params { double level = 0.5, body = 0.5, top = 0.5; int mode = standard; };      // 0..1

    void prepare (double sampleRate)
    {
        rate = sampleRate; cross = 1.0 / (0.015 * rate); ready = true; reset();
    }
    void reset()
    {
        now = want; live = 0; mix = 1.0; bleed = 1.0 - std::exp (-2.0 * M_PI * 3.4 / rate); slow = 1.0 - std::exp (-2.0 * M_PI * 3.2 / rate);
        low = lowOut = 0.0; core[0].build (rate, now.mode); core[0].pots (rate, now.body, now.top); gain = loss (now.level);
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (! ready) return;
        if (p.mode != now.mode && mix >= 1.0) { now.mode = p.mode; live ^= 1; mix = 0.0; core[live].build (rate, p.mode); core[live].pots (rate, now.body, now.top); }
        const auto glide = [] (double& a, double b) { if (a == b) return false; a = std::abs (b - a) < 1e-4 ? b : a + 0.25 * (b - a); return true; };
        const bool b = glide (now.body, p.body), t = glide (now.top, p.top); if (b || t) { core[live].pots (rate, now.body, now.top); if (mix < 1.0) core[live ^ 1].pots (rate, now.body, now.top); }
        glide (now.level, p.level);
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        low += bleed * (x - low); const double v = 0.96 * (x - low); double y = core[live].process (v);
        if (mix < 1.0) { y = mix * y + (1.0 - mix) * core[live ^ 1].process (v); mix = std::min (1.0, mix + cross); }
        gain += 0.005 * (loss (now.level) - gain); lowOut += slow * (y - lowOut); return gain * (y - lowOut);
    }

private:
    static constexpr double kSwing = 3.6;
    static double loss (double l) { return l / (1.0 + 0.5 * l * (1.0 - l)); }      // 50k linear into 100k
    // A few nodes, up to four inputs, at most one op-amp. Node numbers: 0 ground, 1..3 the inputs, 4 the op-amp's output, 5.. the rest
    enum { gnd = 0, inA = 1, inB, inC, out, n0 };
    struct Net
    {
        static constexpr int kCaps = 8, kNodes = 12;
        struct Part { int a, b; double v; }; std::vector<Part> res, cap; int plus = gnd, minus = gnd, tap = out, nodes = 0, nc = 0;
        double J[kCaps] {}, g[kCaps] {}, vj[kCaps][kCaps] {}, vk[kCaps][5] {}, ej[kCaps] {}, ek[5] {}, tj[kCaps] {}, tk[5] {};
        void clear() { res.clear(); cap.clear(); plus = minus = gnd; tap = out; std::fill (J, J + kCaps, 0.0); }
        int r (int a, int b, double ohms) { res.push_back ({ a, b, ohms }); return (int) res.size() - 1; }
        void c (int a, int b, double farads) { cap.push_back ({ a, b, farads }); }
        void amp (int p, int m) { plus = p; minus = m; }
        void solve (double fs)
        {
            nodes = 0; nc = (int) cap.size(); for (auto* l : { &res, &cap }) for (auto& p : *l) nodes = std::max ({ nodes, p.a - n0 + 1, p.b - n0 + 1 });
            double A[kNodes][kNodes] {}, K[kNodes][5] {}, I[kNodes][kNodes] {}; const int n = nodes;
            const auto stamp = [&] (int a, int b, double y) { for (int s = 0; s < 2; ++s, std::swap (a, b)) if (a >= n0) { A[a - n0][a - n0] += y; if (b >= n0) A[a - n0][b - n0] -= y; else K[a - n0][b] += y; } };
            for (auto& p : res) stamp (p.a, p.b, 1.0 / p.v);
            for (int k = 0; k < nc; ++k) { g[k] = 2.0 * cap[(size_t) k].v * fs; stamp (cap[(size_t) k].a, cap[(size_t) k].b, g[k]); }
            for (int i = 0; i < n; ++i) I[i][i] = 1.0;      // the conductances of a passive net: no pivoting needed
            for (int i = 0; i < n; ++i)
            {
                const double d = 1.0 / A[i][i]; for (int j = 0; j < n; ++j) { A[i][j] *= d; I[i][j] *= d; }
                for (int m = 0; m < n; ++m) if (m != i) { const double f = A[m][i]; if (f != 0.0) for (int j = 0; j < n; ++j) { A[m][j] -= f * A[i][j]; I[m][j] -= f * I[i][j]; } }
            }
            // every voltage as a sum over the capacitors' memories (j) and the known nodes (k)
            const auto row = [&] (int a, int b, double* dj, double* dk)
            {
                std::fill (dj, dj + kCaps, 0.0); std::fill (dk, dk + 5, 0.0); double w[kNodes] {};
                for (int s = 0; s < 2; ++s) { const int q = s == 0 ? a : b; const double sg = s == 0 ? 1.0 : -1.0; if (q >= n0) { for (int j = 0; j < n; ++j) w[j] += sg * I[q - n0][j]; } else dk[q] += sg; }
                for (int k = 0; k < nc; ++k) { const auto& p = cap[(size_t) k]; dj[k] = (p.a >= n0 ? w[p.a - n0] : 0.0) - (p.b >= n0 ? w[p.b - n0] : 0.0); }
                for (int k = 1; k < 5; ++k) for (int j = 0; j < n; ++j) dk[k] += w[j] * K[j][k];
            };
            for (int k = 0; k < nc; ++k) row (cap[(size_t) k].a, cap[(size_t) k].b, vj[k], vk[k]);
            row (plus, minus, ej, ek); row (tap, gnd, tj, tk);
        }
        double process (double a, double b = 0.0, double c3 = 0.0)
        {
            double o = 0.0;
            if (plus != minus)      // where the op-amp has to be for its inputs to meet, or as far as it gets
            {
                double e = ek[1] * a + ek[2] * b + ek[3] * c3; for (int k = 0; k < nc; ++k) e += ej[k] * J[k];
                o = std::clamp (-e / ek[4], -kSwing, kSwing);
            }
            double y = tk[1] * a + tk[2] * b + tk[3] * c3 + tk[4] * o; if (tap != out) for (int k = 0; k < nc; ++k) y += tj[k] * J[k];
            double v[kCaps]; for (int k = 0; k < nc; ++k) { v[k] = vk[k][1] * a + vk[k][2] * b + vk[k][3] * c3 + vk[k][4] * o; for (int m = 0; m < nc; ++m) v[k] += vj[k][m] * J[m]; }
            for (int k = 0; k < nc; ++k) J[k] = 2.0 * g[k] * v[k] - J[k];
            return y;
        }
    };
    struct Core
    {
        Net in, high1, high2, pick, lows, band[3], sum, mixer; int pot[5] {};
        void build (double fs, int mode)
        {
            const int ch = 3 - mode; const bool a = ch & 1, l23 = ch != 1, l20 = ch != 2;      // the 4052's channel, its A line, and the other two lines
            const auto par = [] (double x, double y) { return x * y / (x + y); };
            // what hangs behind: the 2n2 of the treble, whose far end stands almost still, and the dividers
            in.clear(); in.r (inA, n0, 620.0); in.c (n0, gnd, 6.9e-9); in.r (n0, gnd, 14e3); in.tap = n0;
            high1.clear(); high1.c (inA, n0, 2.2e-9); high1.r (n0, gnd, 5.6e3); high1.c (n0, out, 220e-12); high1.c (n0, n0 + 1, 2.2e-9); high1.r (n0 + 1, out, 180e3); high1.amp (gnd, n0 + 1);
            high2.clear(); high2.c (inA, n0, 10e-9); high2.r (n0, gnd, 5.6e3); high2.c (n0, n0 + 1, 820e-12); high2.r (n0 + 1, out, 12e3); high2.c (n0 + 1, n0 + 2, 820e-12);
            high2.r (n0 + 2, gnd, l23 ? par (68e3, 100e3) : 68e3); high2.amp (n0 + 2, out);
            static constexpr double up[] { 68e3, 39e3, 39e3, 47e3 }, down[] { 2.2e3, 3.9e3, 22e3, 8.2e3 };
            pick.clear(); pick.r (inA, n0, up[ch]); pick.r (n0, gnd, par (down[ch], 1e6)); bandPass (pick, 4.7e-9, 82e3);
            lows.clear(); lows.r (inA, n0, 47e3); lows.c (n0, gnd, 3.9e-9); lows.r (n0, n0 + 1, 47e3); lows.c (n0 + 1, out, 15e-9); lows.r (n0 + 1, n0 + 2, 47e3); lows.c (n0 + 2, gnd, 2.2e-9); lows.amp (n0 + 2, out);
            const double foot[3] { 2.7e3, 1.0 / (1.0 / 330e3 + (l23 ? 1.0 / 6.8e3 : 0.0) + (a ? 1.0 / 3.9e3 : 0.0)), l20 ? 5e3 : 10e3 };
            static constexpr double head[] { 27e3, 22e3, 39e3 }, c[] { 18e-9, 47e-9, 56e-9 }, back[] { 120e3, 82e3, 150e3 };
            static constexpr double share[3][4] { { 22e3, 8.2e3, 6.8e3, 6.8e3 }, { 15e3, 5.6e3, 6.8e3, 6.8e3 }, { 47e3, 3.3e3, 3.3e3, 3.3e3 } };
            sum.clear();
            for (int b = 0; b < 3; ++b) { auto& k = band[b]; k.clear(); k.r (inA, n0, head[b]); k.r (n0, gnd, foot[b]); bandPass (k, c[b], back[b]); sum.r (inA + b, n0, share[b][ch]); }
            sum.r (n0, gnd, 50e3); sum.c (n0, gnd, 47e-9); sum.tap = n0;
            auto& k = mixer; k.clear();      // inputs: body, pick, treble; the pots with the resistor at their foot
            k.c (inA, n0, 10e-6); pot[0] = k.r (n0, n0 + 1, 5e3); pot[1] = k.r (n0 + 1, gnd, 5e3); k.r (n0 + 1, gnd, 10e3); k.c (n0 + 1, n0 + 2, 1e-6); k.r (n0 + 2, n0 + 9, 10e3);
            k.c (inB, n0 + 3, 1e-6); pot[2] = k.r (n0 + 3, n0 + 4, 5e3); pot[3] = k.r (n0 + 4, gnd, 5e3); k.c (n0 + 4, n0 + 5, 3.3e-9); k.r (n0 + 5, n0 + 9, 68e3);
            k.c (inC, n0 + 6, 1e-6); pot[4] = k.r (n0 + 6, n0 + 7, 5e3); k.r (n0 + 7, gnd, 5e3); k.r (n0 + 7, gnd, 10e3); k.c (n0 + 7, n0 + 8, 1.5e-9); k.r (n0 + 8, n0 + 9, 15e3);
            k.r (n0 + 9, out, 120e3); k.c (n0 + 9, out, 68e-12); k.amp (gnd, n0 + 9);
            for (auto* n : { &in, &high1, &high2, &pick, &lows, &band[0], &band[1], &band[2], &sum }) n->solve (fs);
        }
        static void bandPass (Net& k, double c, double back) { k.c (n0, out, c); k.c (n0, n0 + 1, c); k.r (n0 + 1, out, back); k.amp (gnd, n0 + 1); }
        void pots (double fs, double body, double top)
        {
            const auto half = [this] (int i, double ohms) { mixer.res[(size_t) i].v = 5.0 + ohms; };
            half (pot[0], 10e3 * (1.0 - body)); half (pot[1], 10e3 * body + 680.0); half (pot[2], 10e3 * top); half (pot[3], 10e3 * (1.0 - top) + 2.2e3); half (pot[4], 10e3 * (1.0 - top)); half (pot[4] + 1, 10e3 * top + 1.5e3); mixer.solve (fs);
        }
        double process (double x)
        {
            const double v = in.process (x), l = lows.process (v);
            return mixer.process (sum.process (band[0].process (l), band[1].process (l), band[2].process (l)), pick.process (v), high2.process (high1.process (v)));
        }
    };
    Core core[2]; Params want, now; double rate = 48000, cross = 0.001, mix = 1.0, gain = 0.4, low = 0.0, lowOut = 0.0, bleed = 0.001, slow = 0.001; int live = 0; bool ready = false;
};
} // namespace decade
