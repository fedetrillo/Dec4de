// CircuitStage.h
// Small real-time circuit solver (nodal analysis + "K-method" reduction).
//
// The linear part (R, C, Norton input, DC rails, op-amp output resistance) is
// solved exactly with a precomputed inverse; nonlinear parts (diode pairs,
// op-amps, transistor junctions) are reduced to a handful of "ports" solved per
// sample with damped Newton. Capacitors use trapezoidal companion models.
//
// Each port has an unknown z, a port voltage selector (node a - node b) and an
// injection vector (how its current enters the nodes). That covers:
//   - antiparallel diode pairs   z = v,  i = 2 Is sinh(v / nVt)
//   - single junctions (BJT)     z = v,  i = Is (exp(v / nVt) - 1), custom injection
//   - op-amps                    z = internal output voltage w, |w| < vsat
//
// rebuild() is O(N^3) and must be called after setResistance(); it is cheap for
// the ~20-node stages used here and allocates nothing after finalise().

#pragma once
#include <vector>
#include <cmath>
#include <string>
#include <map>
#include <algorithm>
#include <array>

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

    // Signal voltage source in series with Rs, driving node a (Norton equivalent).
    void setInput (const std::string& a, double seriesOhms)
    {
        inNode = node (a);
        inG = 1.0 / seriesOhms;
    }

    // Change the input series resistance (call rebuild() afterwards).
    void setInputResistance (double seriesOhms) { inG = 1.0 / seriesOhms; }

    // Ideal-ish DC supply rail on node a (1 mOhm Norton source).
    void addRail (const std::string& a, double volts)
    {
        rails.push_back ({ node (a), volts });
    }

    // Antiparallel pair of identical diodes between a and b (Shockley model).
    void addDiodePair (const std::string& a, const std::string& b, double Is, double n, double Vt = 0.02585)
    {
        Port p;
        p.type = Port::DiodePair;
        p.a = node (a); p.b = node (b);
        p.Is = Is; p.nVt = n * Vt;
        p.inj = { { { p.a, -1.0 }, { p.b, 1.0 }, { GND, 0.0 } } };
        ports.push_back (p);
    }

    // Op-amp: w = vsat * u / sqrt(1 + u^2), u = A (v+ - v-) / vsat, through Rout to out.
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
        p.A = openLoopGain; p.vlo = -vsat; p.vhi = vsat; p.rout = rout;
        p.inj = { { { p.out, 1.0 }, { GND, 0.0 }, { GND, 0.0 } } };
        ports.push_back (p);
    }

    // Discrete-amp macro with asymmetric headroom around its bias point:
    // the output swings from vlo (< 0) to vhi (> 0) relative to its quiescent voltage,
    // and is 0 for zero input. Same port as addOpAmp otherwise.
    void addAmpAsym (const std::string& plusNode, const std::string& minusNode, const std::string& out,
                     double openLoopGain, double vlo, double vhi, double rout)
    {
        addOpAmp (plusNode, minusNode, out, openLoopGain, 1.0, rout);
        auto& p = ports.back();
        p.vlo = vlo; p.vhi = vhi;
    }

    // Linear amplifier stamped straight into the conductance matrix (no Newton port):
    // out is driven through rout by A * (v(plus) - v(minus)). plus or minus may be "0".
    // Used for stages that never reach their rails before a later stage clips.
    void addLinearAmp (const std::string& plusNode, const std::string& minusNode, const std::string& out,
                       double gain, double rout)
    {
        lin.push_back ({ node (plusNode), node (minusNode), node (out), gain, rout });
    }

    // NPN transistor, Ebers-Moll injection model (two junction ports).
    // (A PNP circuit is simulated as its mirror image: flip every supply's sign.)
    void addNPN (const std::string& b, const std::string& c, const std::string& e,
                 double Is, double betaF, double betaR, double n = 1.0, double Vt = 0.02585)
    {
        const int nb = node (b), nc = node (c), ne = node (e);
        const double aF = betaF / (1.0 + betaF), aR = betaR / (1.0 + betaR);
        Port f;                                   // base-emitter junction
        f.type = Port::Junction; f.a = nb; f.b = ne; f.Is = Is / aF; f.nVt = n * Vt;
        f.inj = { { { nc, -aF }, { nb, -(1.0 - aF) }, { ne, 1.0 } } };
        Port r;                                   // base-collector junction
        r.type = Port::Junction; r.a = nb; r.b = nc; r.Is = Is / aR; r.nVt = n * Vt;
        r.inj = { { { nc, 1.0 }, { nb, -(1.0 - aR) }, { ne, -aR } } };
        ports.push_back (f);
        ports.push_back (r);
    }

    void finalise (double sampleRate)
    {
        N = (int) names.size();
        M = (int) ports.size();
        setSampleRate (sampleRate);
        x.assign ((size_t) N, 0.0);
        v.assign ((size_t) M, 0.0);
    }

    void setSampleRate (double sampleRate)
    {
        T = 1.0 / sampleRate;
        for (auto& c : caps) c.G = 2.0 * c.C / T;
        G.assign ((size_t) N * N, 0.0);
        Ginv.assign ((size_t) N * N, 0.0);
        GinvK.assign ((size_t) N * M, 0.0);
        F.assign ((size_t) M * M, 0.0);
        b.assign ((size_t) N, 0.0);
        xlin.assign ((size_t) N, 0.0);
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

    // Bring a biased circuit to its DC operating point: simulate silence with a
    // long time step, then hand the capacitor voltages to the real-rate model.
    void settle (double realSampleRate, double seconds = 3.0)
    {
        const double coarse = 2000.0;
        setSampleRate (coarse);
        for (int i = 0; i < (int) (seconds * coarse); ++i) process (0.0, GND);
        std::vector<double> vc (caps.size());
        for (size_t k = 0; k < caps.size(); ++k) vc[k] = capVoltage (caps[k]);
        setSampleRate (realSampleRate);
        for (size_t k = 0; k < caps.size(); ++k) caps[k].J = caps[k].G * vc[k]; // zero-current steady state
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
        for (auto& r : rails) if (r.n >= 0) G[(size_t) r.n * N + r.n] += kRailG;
        if (inNode >= 0) G[(size_t) inNode * N + inNode] += inG;
        for (auto& pt : ports)
            if (pt.type == Port::OpAmp) G[(size_t) pt.out * N + pt.out] += 1.0 / pt.rout;
        for (auto& l : lin)
        {
            // i_into_out = (A (v+ - v-) - v_out) / rout  ->  G[out][out] += 1/r, G[out][+] -= A/r, G[out][-] += A/r
            const double g = 1.0 / l.rout;
            G[(size_t) l.out * N + l.out] += g;
            if (l.plus >= 0)  G[(size_t) l.out * N + l.plus]  -= l.A * g;
            if (l.minus >= 0) G[(size_t) l.out * N + l.minus] += l.A * g;
        }
        for (int i = 0; i < N; ++i) G[(size_t) i * N + i] += 1e-12; // keeps floating nodes regular

        invert();

        for (int m = 0; m < M; ++m)
        {
            const auto& pt = ports[(size_t) m];
            for (int i = 0; i < N; ++i)
            {
                double k = 0.0;
                for (auto& [n, coef] : pt.inj)
                    if (n >= 0 && coef != 0.0) k += coef * Ginv[(size_t) i * N + n];
                GinvK[(size_t) i * M + m] = k;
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
        std::fill (b.begin(), b.end(), 0.0);
        if (inNode >= 0) b[(size_t) inNode] += vin * inG;
        for (auto& r : rails) if (r.n >= 0) b[(size_t) r.n] += r.V * kRailG;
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
        for (auto& c : caps)
        {
            c.J = 2.0 * c.G * capVoltage (c) - c.J;   // trapezoidal: J_new = 2 G v_n - J_old
            if (! std::isfinite (c.J)) c.J = 0.0;
        }
        double y = outNode >= 0 ? x[(size_t) outNode] : 0.0;
        if (! std::isfinite (y)) { reset(); return 0.0; }
        return y;
    }

    double nodeVoltage (int n) const { return n >= 0 ? x[(size_t) n] : 0.0; }
    double nodeVoltage (const std::string& name) const { auto it = names.find (name); return it == names.end() ? 0.0 : x[(size_t) it->second]; }
    int numNodes() const { return N; }
    int lastIterations() const { return iters; }
    double lastError() const { return lastErr; }

private:
    static constexpr double kRailG = 1000.0;   // 1 mOhm source resistance

    struct Res { int a, b; double R; };
    struct Cap { int a, b; double C, G, J; };
    struct Rail { int n; double V; };
    struct Lin { int plus, minus, out; double A, rout; };
    struct Port
    {
        enum Type { DiodePair, OpAmp, Junction } type = DiodePair;
        int a = GND, b = GND, out = GND;
        bool extPlus = false;
        double Is = 0, nVt = 1, A = 1, vlo = -1, vhi = 1, rout = 1;
        std::array<std::pair<int, double>, 3> inj {};
    };

    double capVoltage (const Cap& c) const
    {
        return (c.a >= 0 ? x[(size_t) c.a] : 0.0) - (c.b >= 0 ? x[(size_t) c.b] : 0.0);
    }

    // vf(z): port voltage as a function of the unknown; i(z): port current.
    static inline void portEval (const Port& pt, double z, double& vf, double& dvf, double& i, double& di)
    {
        switch (pt.type)
        {
            case Port::DiodePair:
            {
                double u = std::clamp (z / pt.nVt, -60.0, 60.0);
                double e = std::exp (u), ei = 1.0 / e;
                vf = z; dvf = 1.0;
                i = pt.Is * (e - ei);
                di = pt.Is * (e + ei) / pt.nVt;
                break;
            }
            case Port::Junction:
            {
                double u = std::clamp (z / pt.nVt, -60.0, 60.0);
                double e = std::exp (u);
                vf = z; dvf = 1.0;
                i = pt.Is * (e - 1.0);
                di = pt.Is * e / pt.nVt;
                break;
            }
            case Port::OpAmp:
            default:
            {
                // algebraic saturation keeps hard clipping representable in double precision;
                // centre c / half-range h allow asymmetric rails, u0 keeps w = 0 at zero input
                const double c = 0.5 * (pt.vhi + pt.vlo), h = 0.5 * (pt.vhi - pt.vlo);
                double r = (z - c) / h;
                double q = 1.0 - r * r;
                double sq = std::sqrt (q);
                const double r0 = -c / h, u0 = r0 / std::sqrt (1.0 - r0 * r0);
                vf = (h / pt.A) * (r / sq - u0);
                dvf = (1.0 / pt.A) / (q * sq);
                i = z / pt.rout;
                di = 1.0 / pt.rout;
                break;
            }
        }
    }

    void solvePorts()
    {
        double J[8][8], r[8], vf[8], dvf[8], di[8], dz[8];
        iters = 0;
        if (M == 0) { lastErr = 0.0; return; }
        for (int it = 0; it < 100; ++it)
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

            // Exponential ports: SPICE-style junction limiting (pnjlim) per port.
            // Op-amps: keep strictly inside the rails.
            double maxStep = 0.0;
            for (int m = 0; m < M; ++m)
            {
                const auto& pt = ports[(size_t) m];
                const double zo = v[(size_t) m];
                double zn = zo - dz[m];
                if (pt.type != Port::OpAmp)
                {
                    const double nVt = pt.nVt;
                    const double vcrit = nVt * std::log (nVt / (1.41421356 * pt.Is));
                    auto lim = [&] (double vnew, double vold)
                    {
                        if (vnew > vcrit && std::abs (vnew - vold) > 2.0 * nVt)
                        {
                            if (vold > 0.0)
                            {
                                double arg = 1.0 + (vnew - vold) / nVt;
                                return arg > 0.0 ? vold + nVt * std::log (arg) : vcrit;
                            }
                            return nVt * std::log (vnew / nVt);
                        }
                        return vnew;
                    };
                    if (pt.type == Port::DiodePair)
                        zn = zn >= 0.0 ? lim (zn, zo) : -lim (-zn, -zo);   // symmetric pair
                    else
                        zn = lim (zn, zo);
                }
                else
                {
                    const double c = 0.5 * (pt.vhi + pt.vlo), h = 0.5 * (pt.vhi - pt.vlo) * (1.0 - 1e-12);
                    if (zn > c + h) zn = 0.5 * (zo + c + h);
                    if (zn < c - h) zn = 0.5 * (zo + c - h);
                }
                v[(size_t) m] = zn;
                maxStep = std::max (maxStep, std::abs (zn - zo));
            }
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
    std::vector<Rail> rails;
    std::vector<Lin> lin;
    std::vector<Port> ports;
    int inNode = GND; double inG = 0.0;
    int N = 0, M = 0, iters = 0; double lastErr = 0.0;
    double T = 1.0;
    std::vector<double> G, Ginv, GinvK, F, b, x, xlin, v, p, cur, work;
};

} // namespace decade
