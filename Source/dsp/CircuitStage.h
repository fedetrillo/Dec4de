// CircuitStage.h
// Small real-time circuit solver (nodal analysis + "K-method" reduction).
//
// Linear part (R, C, Norton input, op-amp output resistance) is solved exactly
// with a precomputed inverse; nonlinear parts (diode pairs, op-amp open-loop
// tanh) are reduced to a handful of "ports" and solved per sample with Newton.
// Capacitors use trapezoidal companion models.
//
// Rebuild() is O(N^3) and must be called when a variable resistor changes;
// it's cheap for the ~20-node stages used here, but it allocates nothing at
// process time (all storage is reserved in finalise()).

#pragma once
#include <vector>
#include <cmath>
#include <string>
#include <map>
#include <algorithm>
#include <cassert>

namespace decade
{

class CircuitStage
{
public:
    static constexpr int GND = -1;

    // ---- building (not real-time) -------------------------------------------------
    int node (const std::string& name)
    {
        if (name == "0" || name == "gnd") return GND;
        auto it = names.find (name);
        if (it != names.end()) return it->second;
        int id = (int) names.size();
        names[name] = id;
        return id;
    }

    int addResistor (const std::string& a, const std::string& b, double ohms)
    {
        res.push_back ({ node (a), node (b), ohms });
        return (int) res.size() - 1;
    }

    void addCapacitor (const std::string& a, const std::string& b, double farads)
    {
        caps.push_back ({ node (a), node (b), farads, 0.0, 0.0 });
    }

    // Voltage source in series with Rs, driving node a (Norton equivalent).
    void setInput (const std::string& a, double seriesOhms)
    {
        inNode = node (a);
        inG = 1.0 / seriesOhms;
    }

    // Antiparallel pair of identical diodes between a and b (Shockley model).
    void addDiodePair (const std::string& a, const std::string& b, double Is, double n, double Vt = 0.02585)
    {
        Port p;
        p.type = Port::DiodePair;
        p.a = node (a); p.b = node (b);
        p.Is = Is; p.nVt = n * Vt;
        ports.push_back (p);
    }

    // Op-amp: vout_internal = vsat * u / sqrt(1 + u^2), u = A (v+ - v-) / vsat, through Rout to out.
    // If plusNode is empty, v+ is provided externally each sample (ideal buffer).
    void addOpAmp (const std::string& plusNode, const std::string& minusNode, const std::string& out,
                   double openLoopGain, double vsat, double rout)
    {
        Port p;
        p.type = Port::OpAmp;
        p.extPlus = plusNode.empty();
        p.a = p.extPlus ? GND : node (plusNode);
        p.b = node (minusNode);
        p.out = node (out);
        p.A = openLoopGain; p.vsat = vsat; p.rout = rout;
        ports.push_back (p);
    }

    void finalise (double sampleRate)
    {
        N = (int) names.size();
        M = (int) ports.size();
        T = 1.0 / sampleRate;
        for (auto& c : caps) { c.G = 2.0 * c.C / T; c.J = 0.0; }
        G.assign ((size_t) N * N, 0.0);
        Ginv.assign ((size_t) N * N, 0.0);
        GinvK.assign ((size_t) N * M, 0.0);
        F.assign ((size_t) M * M, 0.0);
        NvGinv.assign ((size_t) M * N, 0.0);
        b.assign ((size_t) N, 0.0);
        x.assign ((size_t) N, 0.0);
        xlin.assign ((size_t) N, 0.0);
        v.assign ((size_t) M, 0.0);
        p.assign ((size_t) M, 0.0);
        cur.assign ((size_t) M, 0.0);
        rebuild();
    }

    void reset()
    {
        for (auto& c : caps) c.J = 0.0;
        std::fill (x.begin(), x.end(), 0.0);
        std::fill (v.begin(), v.end(), 0.0);
    }

    void setResistance (int index, double ohms) { res[(size_t) index].R = std::max (ohms, 1e-3); }

    // Recompute the linear solution operators. Call after setResistance().
    void rebuild()
    {
        std::fill (G.begin(), G.end(), 0.0);
        auto stamp = [this] (int a, int bb, double g)
        {
            if (a >= 0) G[(size_t) a * N + a] += g;
            if (bb >= 0) G[(size_t) bb * N + bb] += g;
            if (a >= 0 && bb >= 0) { G[(size_t) a * N + bb] -= g; G[(size_t) bb * N + a] -= g; }
        };
        for (auto& r : res) stamp (r.a, r.b, 1.0 / r.R);
        for (auto& c : caps) stamp (c.a, c.b, c.G);
        if (inNode >= 0) G[(size_t) inNode * N + inNode] += inG;
        for (auto& pt : ports)
            if (pt.type == Port::OpAmp) G[(size_t) pt.out * N + pt.out] += 1.0 / pt.rout;
        // tiny leak to ground keeps the matrix regular even with floating nodes
        for (int i = 0; i < N; ++i) G[(size_t) i * N + i] += 1e-12;

        invert();

        // K: injection vectors of port currents; Nv: port voltage selectors
        for (int m = 0; m < M; ++m)
        {
            const auto& pt = ports[(size_t) m];
            for (int i = 0; i < N; ++i)
            {
                double k = 0.0;
                if (pt.type == Port::DiodePair)
                {   // current flows a -> b through the diodes
                    if (pt.a >= 0) k -= Ginv[(size_t) i * N + pt.a];
                    if (pt.b >= 0) k += Ginv[(size_t) i * N + pt.b];
                }
                else
                {   // current injected into out node
                    k = Ginv[(size_t) i * N + pt.out];
                }
                GinvK[(size_t) i * M + m] = k;
            }
            for (int j = 0; j < N; ++j)
            {
                double s = 0.0;
                if (pt.a >= 0) s += Ginv[(size_t) pt.a * N + j];
                if (pt.b >= 0) s -= Ginv[(size_t) pt.b * N + j];
                NvGinv[(size_t) m * N + j] = s;
            }
        }
        for (int m = 0; m < M; ++m)
            for (int k = 0; k < M; ++k)
            {
                const auto& pt = ports[(size_t) m];
                double s = 0.0;
                if (pt.a >= 0) s += GinvK[(size_t) pt.a * M + k];
                if (pt.b >= 0) s -= GinvK[(size_t) pt.b * M + k];
                F[(size_t) m * M + k] = s;
            }
    }

    // One sample. vin drives the Norton input (if any); extPlus is v+ for an op-amp with an external input.
    double process (double vin, int outNode, double extPlus = 0.0)
    {
        // linear right-hand side
        std::fill (b.begin(), b.end(), 0.0);
        if (inNode >= 0) b[(size_t) inNode] += vin * inG;
        for (auto& c : caps)
        {
            if (c.a >= 0) b[(size_t) c.a] += c.J;
            if (c.b >= 0) b[(size_t) c.b] -= c.J;
        }
        for (int i = 0; i < N; ++i)
        {
            double s = 0.0;
            const double* row = &Ginv[(size_t) i * N];
            for (int j = 0; j < N; ++j) s += row[j] * b[(size_t) j];
            xlin[(size_t) i] = s;
        }
        for (int m = 0; m < M; ++m)
        {
            const auto& pt = ports[(size_t) m];
            double s = 0.0;
            if (pt.a >= 0) s += xlin[(size_t) pt.a];
            if (pt.b >= 0) s -= xlin[(size_t) pt.b];
            if (pt.type == Port::OpAmp && pt.extPlus) s += extPlus;
            p[(size_t) m] = s;
        }

        solvePorts();

        for (int i = 0; i < N; ++i)
        {
            double s = xlin[(size_t) i];
            for (int m = 0; m < M; ++m) s += GinvK[(size_t) i * M + m] * cur[(size_t) m];
            x[(size_t) i] = s;
        }
        // trapezoidal state update: J_new = 2 G v_n - J_old
        for (auto& c : caps)
        {
            double vc = (c.a >= 0 ? x[(size_t) c.a] : 0.0) - (c.b >= 0 ? x[(size_t) c.b] : 0.0);
            c.J = 2.0 * c.G * vc - c.J;
            if (! std::isfinite (c.J)) c.J = 0.0;
        }
        double y = outNode >= 0 ? x[(size_t) outNode] : 0.0;
        if (! std::isfinite (y)) { reset(); return 0.0; }
        return y;
    }

    double nodeVoltage (int n) const { return n >= 0 ? x[(size_t) n] : 0.0; }
    int numNodes() const { return N; }
    int lastIterations() const { return iters; }
    double lastError() const { return lastErr; }

private:
    struct Res { int a, b; double R; };
    struct Cap { int a, b; double C, G, J; };
    struct Port
    {
        enum Type { DiodePair, OpAmp } type = DiodePair;
        int a = GND, b = GND, out = GND;
        bool extPlus = false;
        double Is = 0, nVt = 1, A = 1, vsat = 1, rout = 1;
    };

    // Each port has an unknown z. For a diode pair z is the port voltage; for an
    // op-amp z is the internal (pre-Rout) output voltage w, |w| < vsat, so the
    // stiff open-loop gain appears only through the tiny inverse term
    // vd = (vsat/A) * atanh(w/vsat). Residual: vfun(z) - p - F * ifun(z) = 0.
    static inline void portEval (const Port& pt, double z, double& vf, double& dvf, double& i, double& di)
    {
        if (pt.type == Port::DiodePair)
        {
            double u = std::clamp (z / pt.nVt, -60.0, 60.0);
            double e = std::exp (u), ei = 1.0 / e;
            vf = z; dvf = 1.0;
            i = pt.Is * (e - ei);                    // 2 Is sinh(u)
            di = pt.Is * (e + ei) / pt.nVt;
        }
        else
        {
            // algebraic saturation w = vsat*u/sqrt(1+u^2), u = A*vd/vsat; inverse below.
            // (tanh would put hard saturation beyond double precision.)
            double r = z / pt.vsat;
            double q = 1.0 - r * r;
            double sq = std::sqrt (q);
            vf = (pt.vsat / pt.A) * r / sq;
            dvf = (1.0 / pt.A) / (q * sq);
            i = z / pt.rout;
            di = 1.0 / pt.rout;
        }
    }

    void solvePorts()
    {
        double J[8][8], r[8], vf[8], dvf[8], di[8], dz[8];
        iters = 0;
        for (int it = 0; it < 40; ++it)
        {
            iters = it + 1;
            for (int m = 0; m < M; ++m)
                portEval (ports[(size_t) m], v[(size_t) m], vf[m], dvf[m], cur[(size_t) m], di[m]);
            double err = 0.0;
            for (int m = 0; m < M; ++m)
            {
                double s = vf[m] - p[(size_t) m];
                for (int k = 0; k < M; ++k) s -= F[(size_t) m * M + k] * cur[(size_t) k];
                r[m] = s;
                err = std::max (err, std::abs (s));
                for (int k = 0; k < M; ++k) J[m][k] = (m == k ? dvf[m] : 0.0) - F[(size_t) m * M + k] * di[k];
            }
            lastErr = err;
            if (err < 1e-8) break;
            if (! gauss (J, r, dz, M)) break;
            // damped Newton: scale the whole step so no diode moves more than 4 nVt
            // and no op-amp crosses its rails (keeps the coupled system consistent)
            double alpha = 1.0;
            for (int m = 0; m < M; ++m)
            {
                const auto& pt = ports[(size_t) m];
                double step = -dz[m];
                if (pt.type == Port::DiodePair)
                {
                    double lim = 4.0 * pt.nVt;
                    if (std::abs (step) * alpha > lim) alpha = lim / std::abs (step);
                }
                else
                {
                    double z = v[(size_t) m], edge = pt.vsat * (1.0 - 1e-12);
                    if (z + alpha * step > edge)  alpha = std::min (alpha, 0.5 * (edge - z) / step);
                    if (z + alpha * step < -edge) alpha = std::min (alpha, 0.5 * (-edge - z) / step);
                }
            }
            double maxStep = 0.0;
            for (int m = 0; m < M; ++m) { v[(size_t) m] -= alpha * dz[m]; maxStep = std::max (maxStep, std::abs (alpha * dz[m])); }
            if (maxStep < 1e-12) break;
        }
        for (int m = 0; m < M; ++m)
        {
            double a, b2, d;
            portEval (ports[(size_t) m], v[(size_t) m], a, b2, cur[(size_t) m], d);
        }
    }

    static bool gauss (double A[8][8], const double* rhs, double* out, int n)
    {
        double a[8][9];
        for (int i = 0; i < n; ++i) { for (int j = 0; j < n; ++j) a[i][j] = A[i][j]; a[i][n] = rhs[i]; }
        for (int c = 0; c < n; ++c)
        {
            int piv = c;
            for (int i = c + 1; i < n; ++i) if (std::abs (a[i][c]) > std::abs (a[piv][c])) piv = i;
            if (std::abs (a[piv][c]) < 1e-300) return false;
            if (piv != c) for (int j = 0; j <= n; ++j) std::swap (a[c][j], a[piv][j]);
            for (int i = c + 1; i < n; ++i)
            {
                double f = a[i][c] / a[c][c];
                for (int j = c; j <= n; ++j) a[i][j] -= f * a[c][j];
            }
        }
        for (int i = n - 1; i >= 0; --i)
        {
            double s = a[i][n];
            for (int j = i + 1; j < n; ++j) s -= a[i][j] * out[j];
            out[i] = s / a[i][i];
        }
        return true;
    }

    void invert()
    {
        // Gauss-Jordan on [G | I] using Ginv as workspace for the identity
        std::vector<double>& A = work;
        A = G;
        std::fill (Ginv.begin(), Ginv.end(), 0.0);
        for (int i = 0; i < N; ++i) Ginv[(size_t) i * N + i] = 1.0;
        for (int c = 0; c < N; ++c)
        {
            int piv = c;
            for (int i = c + 1; i < N; ++i)
                if (std::abs (A[(size_t) i * N + c]) > std::abs (A[(size_t) piv * N + c])) piv = i;
            if (piv != c)
                for (int j = 0; j < N; ++j)
                {
                    std::swap (A[(size_t) c * N + j], A[(size_t) piv * N + j]);
                    std::swap (Ginv[(size_t) c * N + j], Ginv[(size_t) piv * N + j]);
                }
            double d = A[(size_t) c * N + c];
            for (int j = 0; j < N; ++j) { A[(size_t) c * N + j] /= d; Ginv[(size_t) c * N + j] /= d; }
            for (int i = 0; i < N; ++i)
            {
                if (i == c) continue;
                double f = A[(size_t) i * N + c];
                if (f == 0.0) continue;
                for (int j = 0; j < N; ++j)
                {
                    A[(size_t) i * N + j] -= f * A[(size_t) c * N + j];
                    Ginv[(size_t) i * N + j] -= f * Ginv[(size_t) c * N + j];
                }
            }
        }
    }

    std::map<std::string, int> names;
    std::vector<Res> res;
    std::vector<Cap> caps;
    std::vector<Port> ports;
    int inNode = GND; double inG = 0.0;
    int N = 0, M = 0, iters = 0; double lastErr = 0.0;
    double T = 1.0;
    std::vector<double> G, Ginv, GinvK, F, NvGinv, b, x, xlin, v, p, cur, work;
};

} // namespace decade
