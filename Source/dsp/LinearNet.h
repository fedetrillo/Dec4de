// LinearNet.h - a network of resistors, capacitors and coils solved whole, for filters whose parts load each other: the tone filters of the old organs.
// It is written as it is drawn (nodes and parts), at most 48 nodes and 40 capacitors and coils; finish() turns it into x' = M x + N u, y = P x + Q u
// (trapezoidal rule), which is all that runs at each sample. Nothing here allocates: it can be drawn again from the audio thread, about 0.1 ms.
// The memory of the parts stays from one drawing to the next as long as they come in the same order: a switch is a resistor of 1 ohm or of 1 G.
// pull() and follow() are its transistors, always inside their straight range.
//   begin (rate);  int a = node();  source (input, a, ohms);  r (a, b, ohms);  c (a, b, farads);  l (a, b, henries, its ohms);  out (a);  finish();
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace decade
{
class LinearNet
{
public:
    static constexpr int kNodes = 48, kParts = 40, kIns = 8, gnd = -1;
    static double sw (bool closed, double ohms = 0.0) { return closed ? ohms + 1.0 : 1.0e9; }

    void begin (double sampleRate) { rate = sampleRate; nodes = parts = 0; output = 0; for (auto& row : g) row.fill (0.0); for (auto& row : in) row.fill (0.0); }
    int node() { g[(size_t) nodes][(size_t) nodes] += 1.0e-10; return nodes++; }
    void r (int a, int b, double ohms) { conduct (a, b, 1.0 / ohms); }
    void c (int a, int b, double farads) { part (a, b, 2.0 * farads * rate, false); }
    void l (int a, int b, double henries, double ohms) { const int mid = node(); r (a, mid, ohms); part (mid, b, 0.5 / (henries * rate), true); }
    void source (int input, int a, double ohms) { r (a, gnd, ohms); in[(size_t) input][(size_t) a] += 1.0 / ohms; }
    void out (int a) { output = a; }
    void pull (int a, int plus, int minus, double siemens) { if (plus >= 0) g[(size_t) a][(size_t) plus] += siemens; if (minus >= 0) g[(size_t) a][(size_t) minus] -= siemens; }      // a transistor: takes from a what stands between plus and minus
    int follow (int a) { const int b = node(); r (b, gnd, 1.0); pull (b, a, gnd, -1.0); return b; }                                                                                  // an emitter follower: the same volts, loading nothing

    void finish()
    {
        // the inverse of the conductances, by elimination on the diagonal (it is always the largest here)
        const auto n = (size_t) nodes, s = (size_t) parts;
        for (size_t i = 0; i < n; ++i) for (size_t j = 0; j < n; ++j) inv[i][j] = i == j ? 1.0 : 0.0;
        for (size_t v = 0; v < n; ++v)
        {
            const double k = 1.0 / g[v][v];
            for (size_t j = 0; j < n; ++j) { g[v][j] *= k; inv[v][j] *= k; }
            for (size_t i = 0; i < n; ++i) if (i != v && g[i][v] != 0.0) { const double f = g[i][v]; for (size_t j = v; j < n; ++j) g[i][j] -= f * g[v][j]; for (size_t j = 0; j < n; ++j) inv[i][j] -= f * inv[v][j]; }
        }
        auto between = [this] (const Part& e, size_t row) { return (e.a >= 0 ? inv[(size_t) e.a][row] : 0.0) - (e.b >= 0 ? inv[(size_t) e.b][row] : 0.0); };
        auto across = [&] (const Part& e, const Part& w) { return (w.a >= 0 ? between (e, (size_t) w.a) : 0.0) - (w.b >= 0 ? between (e, (size_t) w.b) : 0.0); };
        // the memory of a part is kept in volts: a capacitor gives G x, a coil takes it
        for (size_t j = 0; j < (size_t) kParts; ++j) for (size_t i = 0; i < (size_t) kParts; ++i)
            m[j][i] = i < s && j < s ? (float) ((part_[i].coil ? 1.0 : -1.0) * (i == j ? 1.0 : 0.0) + 2.0 * across (part_[i], part_[j]) * part_[j].g * (part_[j].coil ? -1.0 : 1.0)) : 0.0f;
        for (size_t u = 0; u < (size_t) kIns; ++u)
        {
            for (size_t i = 0; i < (size_t) kParts; ++i) { double v = 0.0; if (i < s) for (size_t a = 0; a < n; ++a) v += between (part_[i], a) * in[u][a]; nIn[u][i] = (float) (2.0 * v); }
            double v = 0.0; for (size_t a = 0; a < n; ++a) v += inv[(size_t) output][a] * in[u][a]; q[u] = (float) v;
        }
        for (size_t j = 0; j < (size_t) kParts; ++j) p[j] = j < s ? (float) (across ({ output, gnd, 0.0, false }, part_[j]) * part_[j].g * (part_[j].coil ? -1.0 : 1.0)) : 0.0f;
        for (size_t j = s; j < x.size(); ++j) x[j] = 0.0f;
        lanes = std::min (kParts, (parts + 7) & ~7);
    }
    void reset() { x.fill (0.0f); }

    float process (const float* u, int inputs)
    {
        alignas (32) std::array<float, kParts> next {}; float y = 0.0f; const int w = lanes;
        for (int j = 0; j < parts; ++j) y += p[(size_t) j] * x[(size_t) j];
        for (int k = 0; k < inputs; ++k) y += q[(size_t) k] * u[k];
        for (int j = 0; j < parts; ++j) { const float v = x[(size_t) j]; const float* col = m[(size_t) j].data(); for (int i = 0; i < w; ++i) next[(size_t) i] += col[i] * v; }
        for (int k = 0; k < inputs; ++k) { const float v = u[k]; const float* col = nIn[(size_t) k].data(); for (int i = 0; i < w; ++i) next[(size_t) i] += col[i] * v; }
        x = next; return y;
    }
    float stored() const { float e = 0.0f; for (int j = 0; j < parts; ++j) e += std::abs (x[(size_t) j]); return e; }

private:
    struct Part { int a, b; double g; bool coil; };
    void conduct (int a, int b, double y)
    {
        if (a >= 0) g[(size_t) a][(size_t) a] += y; if (b >= 0) g[(size_t) b][(size_t) b] += y;
        if (a >= 0 && b >= 0) { g[(size_t) a][(size_t) b] -= y; g[(size_t) b][(size_t) a] -= y; }
    }
    void part (int a, int b, double y, bool coil) { conduct (a, b, y); part_[(size_t) parts++] = { a, b, y, coil }; }

    double rate = 96000.0; int nodes = 0, parts = 0, output = 0, lanes = kParts;
    std::array<std::array<double, kNodes>, kNodes> g {}, inv {}; std::array<std::array<double, kNodes>, kIns> in {}; std::array<Part, kParts> part_ {};
    alignas (32) std::array<std::array<float, kParts>, kParts> m {}; alignas (32) std::array<std::array<float, kParts>, kIns> nIn {}; std::array<float, kParts> p {}; std::array<float, kIns> q {}; alignas (32) std::array<float, kParts> x {};
};
}
