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
// What it costs: the linear part is one matrix, stored by columns so that the compiler does two or four rows at a time. The Jacobian is
// factorised only when the slopes of the ports have moved: in between, Newton goes on with the last one, a step of which is a few times
// cheaper, and stops when what is left is below 0.1 uV, as before.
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
#include "QuickMath.h"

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

    int addCapacitor (const std::string& a, const std::string& b, double farads)
    {
        caps.push_back ({ node (a), node (b), farads, 0.0, 0.0 });
        return (int) caps.size() - 1;
    }
    // A capacitor changes size keeping its voltage (no charge step, so no pop); call rebuild() after
    void setCapacitance (int index, double farads)
    {
        auto& c = caps[(size_t) index]; c.J *= farads / c.C; c.C = farads; c.G = 2.0 * farads / T;
    }

    // Magnetically coupled windings (a transformer; one winding = a plain inductor).
    // windings[j] = { a, b }: winding j runs from a to b, dotted end at a.
    // L is the inductance matrix in henries (row-major, size n x n, L[j][k] = k_jk sqrt(Lj Lk)
    // with the sign of the winding sense); it must be invertible (coupling below 1).
    // Each winding is a trapezoidal companion (conductance block + history source),
    // carried as a reactive state like a capacitor.
    void addCoupledInductors (const std::vector<std::pair<std::string, std::string>>& windings,
                              const std::vector<double>& L)
    {
        Xfmr t;
        const int n = (int) windings.size();
        t.n = n;
        t.gamma = L;
        invertSmall (t.gamma, n);
        for (auto& w : windings)
        {
            t.idx.push_back ((int) caps.size());
            caps.push_back ({ node (w.first), node (w.second), 0.0, 0.0, 0.0, (int) xfmrs.size() });
        }
        t.Y.assign ((size_t) n * n, 0.0);
        t.i.assign ((size_t) n, 0.0);
        xfmrs.push_back (t);
    }

    // Ideal transformer helper: windings with turns ratios N[j] on one core of inductance L0
    // per turn^2, coupling k (same for every pair). Winding j's inductance is L0 N[j]^2.
    void addTransformer (const std::vector<std::pair<std::string, std::string>>& windings,
                         const std::vector<double>& turns, double L0, double k)
    {
        const int n = (int) windings.size();
        std::vector<double> L ((size_t) n * n);
        for (int j = 0; j < n; ++j)
            for (int m = 0; m < n; ++m)
                L[(size_t) j * n + m] = L0 * turns[(size_t) j] * turns[(size_t) m] * (j == m ? 1.0 : k);
        addCoupledInductors (windings, L);
    }

    // Change a DC rail's voltage (call rebuild() afterwards).
    void setRailVoltage (int index, double volts) { rails[(size_t) index].V = volts; }

    // Signal voltage source in series with Rs, driving node a (Norton equivalent).
    void setInput (const std::string& a, double seriesOhms)
    {
        inNode = node (a);
        inG = 1.0 / seriesOhms;
    }

    // Change the input series resistance (call rebuild() afterwards).
    void setInputResistance (double seriesOhms) { inG = 1.0 / seriesOhms; }

    // Ideal-ish DC supply rail on node a (1 mOhm Norton source).
    int addRail (const std::string& a, double volts)
    {
        rails.push_back ({ node (a), volts });
        return (int) rails.size() - 1;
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

    // Single diode, anode a -> cathode b.
    void addDiode (const std::string& anode, const std::string& cathode, double Is, double n, double Vt = 0.02585)
    {
        Port p;
        p.type = Port::Junction;
        p.a = node (anode); p.b = node (cathode);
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

    // PNP transistor between NPNs (a circuit that is all PNP is simulated as its mirror image instead): the same two junctions, turned round.
    void addPNP (const std::string& b, const std::string& c, const std::string& e,
                 double Is, double betaF, double betaR, double n = 1.0, double Vt = 0.02585)
    {
        addNPN (b, c, e, Is, betaF, betaR, n, Vt);
        for (size_t k = ports.size() - 2; k < ports.size(); ++k) { std::swap (ports[k].a, ports[k].b); for (auto& i : ports[k].inj) i.second = -i.second; }
    }

    // N-channel MOSFET, square law from cutoff through triode: the current is f(Vgate - Vsource) - f(Vgate - Vdrain) with
    // f(v) = beta / 2 * (v - Vth)^2 above threshold, rounded off below it. No gate current, no body diode.
    void addNMOS (const std::string& g, const std::string& d, const std::string& s, double beta, double Vth, double n = 1.6, double Vt = 0.02585)
    {
        const int ng = node (g), nd = node (d), ns = node (s);
        for (int k = 0; k < 2; ++k)
        {
            Port p; p.type = Port::Square; p.a = ng; p.b = k == 0 ? ns : nd; p.Is = 0.5 * beta; p.A = Vth; p.nVt = 2.0 * n * Vt;
            p.inj = { { { nd, k == 0 ? -1.0 : 1.0 }, { ns, k == 0 ? 1.0 : -1.0 }, { GND, 0.0 } } };
            ports.push_back (p);
        }
    }

    void finalise (double sampleRate)
    {
        N = (int) names.size();
        M = (int) ports.size();
        setSampleRate (sampleRate);
        x.assign ((size_t) N, 0.0);
        v.assign ((size_t) M, 0.0);
        vPrev.assign ((size_t) M, 0.0);
        vOld.assign ((size_t) M, 0.0);
        vcap.assign (caps.size(), 0.0);
        Jprev.assign (caps.size(), 0.0);
        prepared.clear(); for (auto& q : ports) { perVt[prepared.size()] = q.type == Port::DiodePair || q.type == Port::Junction ? 1.0 / q.nVt : 0.0; prepared.push_back (Ready (q)); }
    }

    void setSampleRate (double sampleRate)
    {
        T = 1.0 / sampleRate;
        for (auto& c : caps) { const double was = c.G; c.G = c.grp < 0 ? 2.0 * c.C / T : 0.0; if (was > 0.0) c.J *= c.G / was; }      // the voltages stay
        for (auto& t : xfmrs)
            for (size_t q = 0; q < t.Y.size(); ++q) t.Y[q] = 0.5 * T * t.gamma[q];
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
        std::fill (vPrev.begin(), vPrev.end(), 0.0);
        std::fill (vOld.begin(), vOld.end(), 0.0);
        std::fill (vcap.begin(), vcap.end(), 0.0);
        std::fill (Jprev.begin(), Jprev.end(), 0.0);
        std::fill (cur.begin(), cur.end(), 0.0);
        for (auto& t : xfmrs) std::fill (t.i.begin(), t.i.end(), 0.0);
        lastVin = 0.0; xValid = false; factored = false;
    }

    // Bring a biased circuit to its DC operating point: simulate silence with a
    // long time step, then hand the capacitor voltages to the real-rate model.
    void settle (double realSampleRate, double seconds = 3.0)
    {
        const double coarse = 2000.0;
        setSampleRate (coarse);
        for (int i = 0; i < (int) (seconds * coarse); ++i) process (0.0, GND);
        std::vector<double> vc (caps.size());
        for (size_t k = 0; k < caps.size(); ++k) vc[k] = vcap[k];
        setSampleRate (realSampleRate);
        for (size_t k = 0; k < caps.size(); ++k)
            if (caps[k].grp < 0) caps[k].J = caps[k].G * vc[k]; // zero-current steady state
        for (auto& t : xfmrs)                                   // windings keep their DC current
            for (int j = 0; j < t.n; ++j)
            {
                double yv = 0.0;
                for (int m = 0; m < t.n; ++m) yv += t.Y[(size_t) j * t.n + m] * vc[(size_t) t.idx[(size_t) m]];
                caps[(size_t) t.idx[(size_t) j]].J = -(t.i[(size_t) j] + yv);
            }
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
        for (auto& c : caps) if (c.grp < 0) stamp (c.a, c.b, c.G);
        for (auto& t : xfmrs)
            for (int j = 0; j < t.n; ++j)
                for (int m = 0; m < t.n; ++m)
                {
                    // current a_j -> b_j through winding j: sum_m Y_jm (v_am - v_bm)
                    const auto& cj = caps[(size_t) t.idx[(size_t) j]];
                    const auto& cm = caps[(size_t) t.idx[(size_t) m]];
                    const double y = t.Y[(size_t) j * t.n + m];
                    auto add = [&] (int r, int c, double g) { if (r >= 0 && c >= 0) G[(size_t) r * N + c] += g; };
                    add (cj.a, cm.a, y); add (cj.a, cm.b, -y); add (cj.b, cm.a, -y); add (cj.b, cm.b, y);
                }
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
        for (int m = 0; m < M; ++m) { ownF[m] = std::abs (F[(size_t) m * M + m]); for (int k = 0; k < M; ++k) byColumn[k][m] = F[(size_t) m * M + k]; }
        buildReduced();
    }

    // One sample. vin drives the Norton input (if any); extPlus is v+ for an op-amp with an external input.
    // The settled state (after settle()), to go back to without allocating: right while the controls that moved since
    // then carry no DC. For one that does, keep the state at a few of its positions and go to a point between two.
    struct Rest { std::vector<double> J, v; };
    Rest rest() const { Rest r; for (auto& c : caps) r.J.push_back (c.J); r.v = v; return r; }
    void toRest (const Rest& r) { toRest (r, r, 0.0); }
    void toRest (const Rest& p0, const Rest& p1, double t)
    {
        if (p0.J.size() != caps.size() || p1.J.size() != caps.size()) { reset(); return; }
        for (size_t k = 0; k < caps.size(); ++k) caps[k].J = (1.0 - t) * p0.J[k] + t * p1.J[k];
        for (size_t m = 0; m < v.size(); ++m) vOld[m] = vPrev[m] = v[m] = (1.0 - t) * p0.v[m] + t * p1.v[m];
        xValid = false; factored = false;
    }

    // Works on a reduced state-space form: only capacitor voltages, port voltages and the
    // requested output are computed (O(nC^2) instead of O(N^2) per sample).
    double process (double vin, int outNode, double extPlus = 0.0)
    {
        if (outNode != outCached) buildOutputRow (outNode);
        const int C = (int) caps.size();
        lastVin = vin; xValid = false;
        double lin[kMaxPorts + kMaxRows];
        const int rows = M + C + 1;                 // port voltages, capacitor voltages, output
        double* const big = rows <= kMaxPorts + kMaxRows ? lin : spare.data();
        {
            const double* c0 = all.data(); const double* ci = c0 + stride;
            for (int i = 0; i < rows; ++i) big[i] = c0[i] + ci[i] * vin;
        }
        for (int k = 0; k < C; ++k) Jprev[(size_t) k] = caps[(size_t) k].J;
        addColumns (big, all.data() + 2 * stride, Jprev.data(), C, rows, stride);

        // port voltages of the linear part
        for (int m = 0; m < M; ++m) p[(size_t) m] = big[m] + (prepared[(size_t) m].extPlus ? extPlus : 0.0);

        solvePorts();

        addColumns (big + M, allK.data(), cur.data(), M, C + 1, strideK);
        const double y = big[M + C];

        // capacitor voltages -> trapezoidal state update
        for (int k = 0; k < C; ++k)
        {
            const double vc = big[M + k];
            auto& c = caps[(size_t) k];
            vcap[(size_t) k] = vc;
            if (c.grp >= 0) continue;
            c.J = 2.0 * c.G * vc - c.J;            // trapezoidal: J_new = 2 G v_n - J_old
            if (! std::isfinite (c.J)) c.J = 0.0;
        }
        // windings: i_n = Y v_n + H, H_new = i_n + Y v_n; the injected source is J = -H
        for (auto& t : xfmrs)
            for (int j = 0; j < t.n; ++j)
            {
                double yv = 0.0;
                for (int m = 0; m < t.n; ++m) yv += t.Y[(size_t) j * t.n + m] * vcap[(size_t) t.idx[(size_t) m]];
                auto& c = caps[(size_t) t.idx[(size_t) j]];
                t.i[(size_t) j] = yv - Jprev[(size_t) t.idx[(size_t) j]];
                c.J = Jprev[(size_t) t.idx[(size_t) j]] - 2.0 * yv;
                if (! std::isfinite (c.J)) { c.J = 0.0; t.i[(size_t) j] = 0.0; }
            }
        if (! std::isfinite (y)) { reset(); return 0.0; }
        return y;
    }

    // Full node voltages of the last sample (computed on demand, for diagnostics / probes).
    double nodeVoltage (int n) { if (n < 0) return 0.0; computeX(); return x[(size_t) n]; }
    double nodeVoltage (const std::string& name) { auto it = names.find (name); return it == names.end() ? 0.0 : nodeVoltage (it->second); }
    int numNodes() const { return N; }
    int lastIterations() const { return iters; }
    double lastError() const { return lastErr; }

private:
    static constexpr double kRailG = 1000.0;   // 1 mOhm source resistance
    static constexpr double kStale = 0.03;     // how far the slopes may move before the Jacobian is factorised again
    static constexpr int kMaxRows = 48;
#ifdef CIRCUITSTAGE_PORTS      // a test that solves a whole pedal at once
    static constexpr int kMaxPorts = CIRCUITSTAGE_PORTS;
#else
    static constexpr int kMaxPorts = 16;
#endif

    struct Res { int a, b; double R; };
    struct Cap { int a, b; double C, G, J; int grp = -1; };   // grp >= 0: a winding of xfmrs[grp]
    struct Xfmr { int n = 0; std::vector<int> idx; std::vector<double> gamma, Y, i; };
    struct Rail { int n; double V; };
    struct Lin { int plus, minus, out; double A, rout; };
    struct Port
    {
        enum Type { DiodePair, OpAmp, Junction, Square } type = DiodePair;
        int a = GND, b = GND, out = GND;
        bool extPlus = false;
        double Is = 0, nVt = 1, A = 1, vlo = -1, vhi = 1, rout = 1;
        std::array<std::pair<int, double>, 3> inj {};
    };
    // a port, with what does not change worked out
    struct Ready
    {
        Port::Type type; bool extPlus; double Is, nVt, slope, vcrit, c, h, u0, perA, g, weight;
        explicit Ready (const Port& q)
            : type (q.type), extPlus (q.type == Port::OpAmp && q.extPlus), Is (q.Is), nVt (q.nVt), slope (q.Is / q.nVt), vcrit (q.Is > 0.0 ? q.nVt * std::log (q.nVt / (1.41421356 * q.Is)) : 0.0), c (0.5 * (q.vhi + q.vlo)), h (0.5 * (q.vhi - q.vlo)), u0 (0.0), perA (1.0 / q.A), g (1.0 / q.rout), weight (q.type == Port::OpAmp ? std::min (1.0, 3.0 / h) : 1.0)      // weight: a step of an op-amp, against its rails
        { const double r0 = -c / h; u0 = r0 / std::sqrt (1.0 - r0 * r0); }
    };

    // ---- reduced operators -------------------------------------------------------
    // linear node voltages: x = Ginv * (sum_k J_k (e_a - e_b) + vin * inG * e_in + b_rail)
    double colJ (int i, const Cap& c) const   // d x_i / d J_c
    {
        return (c.a >= 0 ? Ginv[(size_t) i * N + c.a] : 0.0) - (c.b >= 0 ? Ginv[(size_t) i * N + c.b] : 0.0);
    }
    double colIn (int i) const { return inNode >= 0 ? Ginv[(size_t) i * N + inNode] * inG : 0.0; }
    double colRail (int i) const
    {
        double sacc = 0.0;
        for (auto& r : rails) if (r.n >= 0) sacc += Ginv[(size_t) i * N + r.n] * r.V * kRailG;
        return sacc;
    }
    // value of (x_a - x_b) for a linear functional f(i) of node i
    template <class Fn> static double diff (int a, int b, Fn f) { return (a >= 0 ? f (a) : 0.0) - (b >= 0 ? f (b) : 0.0); }

    void buildReduced()
    {
        const int C = (int) caps.size();
        // by columns: the constant, vin and each capacitor; the rows are the ports, the capacitors and the output
        stride = (M + C + 2) & ~1; strideK = (C + 2) & ~1;
        all.assign ((size_t) stride * (size_t) (C + 2), 0.0); allK.assign ((size_t) strideK * (size_t) M, 0.0); spare.assign ((size_t) stride, 0.0);
        auto put = [this] (int row, int col) -> double& { return all[(size_t) (col * stride + row)]; };
        for (int k = 0; k < C; ++k)
        {
            const auto& ck = caps[(size_t) k];
            for (int j = 0; j < C; ++j)
                put (M + k, 2 + j) = diff (ck.a, ck.b, [&] (int i) { return colJ (i, caps[(size_t) j]); });
            put (M + k, 1) = diff (ck.a, ck.b, [&] (int i) { return colIn (i); });
            put (M + k, 0) = diff (ck.a, ck.b, [&] (int i) { return colRail (i); });
            for (int m = 0; m < M; ++m)
                allK[(size_t) (m * strideK + k)] = diff (ck.a, ck.b, [&] (int i) { return GinvK[(size_t) i * M + m]; });
        }
        for (int m = 0; m < M; ++m)
        {
            const auto& pt = ports[(size_t) m];
            for (int j = 0; j < C; ++j)
                put (m, 2 + j) = diff (pt.a, pt.b, [&] (int i) { return colJ (i, caps[(size_t) j]); });
            put (m, 1) = diff (pt.a, pt.b, [&] (int i) { return colIn (i); });
            put (m, 0) = diff (pt.a, pt.b, [&] (int i) { return colRail (i); });
        }
        outCached = -2;   // force the output row to be rebuilt
        factored = false;
    }

    void buildOutputRow (int n)
    {
        const int C = (int) caps.size(); const size_t row = (size_t) (M + C);
        for (int j = 0; j < C; ++j) all[(size_t) ((2 + j) * stride) + row] = n >= 0 ? colJ (n, caps[(size_t) j]) : 0.0;
        for (int m = 0; m < M; ++m) allK[(size_t) (m * strideK + C)] = n >= 0 ? GinvK[(size_t) n * M + m] : 0.0;
        all[(size_t) stride + row] = n >= 0 ? colIn (n) : 0.0; all[row] = n >= 0 ? colRail (n) : 0.0;
        outCached = n;
    }

    // full node vector for the last processed sample (diagnostics only)
    void computeX()
    {
        if (xValid) return;
        const int C = (int) caps.size();
        for (int i = 0; i < N; ++i)
        {
            double sacc = colRail (i) + colIn (i) * lastVin;
            for (int k = 0; k < C; ++k) sacc += colJ (i, caps[(size_t) k]) * Jprev[(size_t) k];
            for (int m = 0; m < M; ++m) sacc += GinvK[(size_t) i * M + m] * cur[(size_t) m];
            x[(size_t) i] = sacc;
        }
        xValid = true;
    }

    double capVoltage (const Cap& c) const
    {
        return (c.a >= 0 ? x[(size_t) c.a] : 0.0) - (c.b >= 0 ? x[(size_t) c.b] : 0.0);
    }

    // y += A x, by columns, four at a time
    static void addColumns (double* __restrict y, const double* A, const double* x, int columns, int rows, int step)
    {
        int k = 0;
        for (; k + 4 <= columns; k += 4)
        {
            const double* __restrict a = A + k * step; const double* __restrict b = a + step; const double* __restrict c = b + step; const double* __restrict d = c + step;
            const double p0 = x[k], p1 = x[k + 1], p2 = x[k + 2], p3 = x[k + 3];
            for (int i = 0; i < rows; ++i) y[i] += a[i] * p0 + b[i] * p1 + c[i] * p2 + d[i] * p3;
        }
        for (; k < columns; ++k) { const double* __restrict a = A + k * step; const double p0 = x[k]; for (int i = 0; i < rows; ++i) y[i] += a[i] * p0; }
    }

    // vf(z): port voltage as a function of the unknown; i(z): port current.
    template <int K> void evalPorts (const double* z, double* vf, double* dvf, double* i, double* di) const
    {
        const int M = K > 0 ? K : this->M; alignas (16) double u[kMaxPorts], e[kMaxPorts];
        for (int m = 0; m < M; ++m) u[m] = std::min (60.0, std::max (-60.0, z[m] * perVt[m]));      // op-amps and MOSFETs: e^0
        for (int m = 0; m < M; ++m) e[m] = quick::exp (u[m]);
        for (int m = 0; m < M; ++m)
        {
            const auto& q = prepared[(size_t) m];
            if (q.type == Port::Junction)
            {
                vf[m] = z[m]; dvf[m] = 1.0;
                i[m] = q.Is * (e[m] - 1.0);
                di[m] = q.slope * e[m];
            }
            else if (q.type == Port::DiodePair)
            {
                const double ei = 1.0 / e[m];
                vf[m] = z[m]; dvf[m] = 1.0;
                i[m] = q.Is * (e[m] - ei);
                di[m] = q.slope * (e[m] + ei);
            }
            else if (q.type == Port::OpAmp)
            {
                // algebraic saturation keeps hard clipping representable in double precision;
                // centre c / half-range h allow asymmetric rails, u0 keeps w = 0 at zero input
                const double r = (z[m] - q.c) / q.h, w = 1.0 - r * r, sq = std::sqrt (w);
                vf[m] = q.perA * q.h * (r / sq - q.u0);
                dvf[m] = q.perA / (w * sq);
                i[m] = z[m] * q.g;
                di[m] = q.g;
            }
            else
            {
                const auto& pt = ports[(size_t) m];
                const double a = std::clamp ((z[m] - pt.A) / pt.nVt, -60.0, 400.0), x1 = std::exp (-a), w = pt.nVt * (a > 30.0 ? a : a + std::log1p (x1));     // softplus
                vf[m] = z[m]; dvf[m] = 1.0;
                i[m] = pt.Is * w * w;
                di[m] = 2.0 * pt.Is * w / (1.0 + x1);
            }
        }
    }

    // LU with row pivoting, in place
    template <int K> bool factorise (const double* dvf, const double* di)
    {
        const int n = K > 0 ? K : M; double scale[kMaxPorts];
        for (int m = 0; m < n; ++m) { const double* f = &F[(size_t) m * n]; for (int k = 0; k < n; ++k) lu[m][k] = -f[k] * di[k]; lu[m][m] += dvf[m]; }
        for (int c = 0; c < n; ++c)
        {
            int piv = c;
            for (int i = c + 1; i < n; ++i) if (std::abs (lu[i][c]) > std::abs (lu[piv][c])) piv = i;
            if (! (std::abs (lu[piv][c]) >= 1e-300)) return factored = false;
            pivot[c] = piv; if (piv != c) for (int j = 0; j < n; ++j) std::swap (lu[c][j], lu[piv][j]);
            scale[c] = 1.0 / lu[c][c];
            for (int i = c + 1; i < n; ++i)
            {
                const double f = lu[i][c] * scale[c]; lu[i][c] = f; if (f == 0.0) continue;
                double* __restrict to = lu[i]; const double* __restrict from = lu[c];
                for (int j = c + 1; j < n; ++j) to[j] -= f * from[j];
            }
        }
        for (int c = 0; c < n; ++c) lu[c][c] = scale[c];         // what is wanted of the diagonal is its inverse
        std::copy (dvf, dvf + n, dvAt); std::copy (di, di + n, diAt); return factored = true;
    }
    template <int K> void backSubstitute (const double* r, double* dz) const
    {
        const int n = K > 0 ? K : M; for (int c = 0; c < n; ++c) dz[c] = r[c];
        for (int c = 0; c < n; ++c) if (pivot[c] != c) std::swap (dz[c], dz[pivot[c]]);
        for (int c = 0; c < n; ++c) { const double* a = lu[c]; double s = dz[c]; for (int j = 0; j < c; ++j) s -= a[j] * dz[j]; dz[c] = s; }
        for (int c = n - 1; c >= 0; --c) { const double* a = lu[c]; double s = dz[c]; for (int j = c + 1; j < n; ++j) s -= a[j] * dz[j]; dz[c] = s * a[c]; }
    }
    // are the slopes still about those of the factorised one? Each port against its own row
    template <int K> bool sameSlopes (const double* dvf, const double* di) const
    {
        const int M = K > 0 ? K : this->M; bool same = true;
        for (int m = 0; m < M; ++m)
        {
            const double f = ownF[m];
            same &= std::abs (dvf[m] - dvAt[m]) + f * std::abs (di[m] - diAt[m]) <= kStale * (dvAt[m] + f * diAt[m]);
        }
        return same;
    }

    // the same for each number of ports, so that every loop is as long as it has to be and no longer
    void solvePorts()
    {
        switch (M)
        {
            case 0: iters = 0; lastErr = 0.0; return;
            case 1: solve<1>(); return;   case 2: solve<2>(); return;   case 3: solve<3>(); return;   case 4: solve<4>(); return;
            case 5: solve<5>(); return;   case 6: solve<6>(); return;   case 7: solve<7>(); return;   case 8: solve<8>(); return;
            default: solve<0>(); return;
        }
    }
    template <int K> void solve()
    {
        const int M = K > 0 ? K : this->M; double* const v = this->v.data(); double* const cur = this->cur.data(); const double* const p = this->p.data();
        alignas (16) double r[kMaxPorts], vf[kMaxPorts], dvf[kMaxPorts], di[kMaxPorts], dz[kMaxPorts];
        iters = 0;
        // start where a parabola through the last three solutions goes (a straight line where it bends too much),
        // kept inside the op-amp rails
        for (int m = 0; m < M; ++m)
        {
            const double z1 = v[m], z2 = vPrev[(size_t) m];
            const double line = 2.0 * z1 - z2, bend = z1 - 2.0 * z2 + vOld[(size_t) m];
            double g = std::abs (bend) < 0.02 ? line + bend : line;
            const auto& q = prepared[(size_t) m];
            if (q.type == Port::OpAmp)
            {
                // near the rails the transfer is very steep: start from the last solution there
                if (std::abs (g - q.c) > 0.8 * q.h || std::abs (z1 - q.c) > 0.8 * q.h) g = z1;
            }
            else if (std::abs (g - z1) > 0.1) g = z1;      // junctions: no wild guesses
            vOld[(size_t) m] = z2; vPrev[(size_t) m] = z1;
            v[m] = g;
        }
        bool current = false;               // cur belongs to v
        for (int it = 0; it < 200; ++it)
        {
            iters = it + 1;
            if (it == 60) for (int m = 0; m < M; ++m) v[m] = vPrev[(size_t) m];      // going round in circles: again from the last solution, in half steps
            evalPorts<K> (v, vf, dvf, cur, di);
            double err = 0.0;
            for (int m = 0; m < M; ++m) r[m] = vf[m] - p[m];
            for (int k = 0; k < M; ++k) { const double* f = byColumn[k]; const double c = cur[k]; for (int m = 0; m < M; ++m) r[m] -= f[m] * c; }
            for (int m = 0; m < M; ++m) err = std::max (err, std::abs (r[m]));
            lastErr = err;
            if (err < 1e-7) { current = true; break; }          // 0.1 uV: far below audibility
            // the last factors, while they are good and get there quickly
            const bool fresh = ! factored || (it > 2) || ! sameSlopes<K> (dvf, di);
            if (fresh && ! factorise<K> (dvf, di)) { current = true; break; }
            backSubstitute<K> (r, dz);

            // Exponential ports: SPICE-style junction limiting (pnjlim) per port.
            // Op-amps: keep strictly inside the rails.
            double maxStep = 0.0;
            for (int m = 0; m < M; ++m)
            {
                const auto& q = prepared[(size_t) m];
                const double zo = v[m];
                double zn = zo - (it < 60 ? 1.0 : 0.5) * dz[m];
                if (q.type == Port::Square)
                    zn = std::clamp (zn, zo - 1.0, zo + 1.0);
                else if (q.type != Port::OpAmp)
                {
                    const double nVt = q.nVt;
                    if (std::abs (zn - zo) > 2.0 * nVt)
                    {
                        auto lim = [&] (double vnew, double vold)
                        {
                            if (vnew > q.vcrit)
                            {
                                if (vold > 0.0)
                                {
                                    double arg = 1.0 + (vnew - vold) / nVt;
                                    return arg > 0.0 ? vold + nVt * std::log (arg) : q.vcrit;
                                }
                                return nVt * std::log (vnew / nVt);
                            }
                            return vnew;
                        };
                        if (q.type == Port::DiodePair)
                            zn = zn >= 0.0 ? lim (zn, zo) : -lim (-zn, -zo);   // symmetric pair
                        else
                            zn = lim (zn, zo);
                    }
                }
                else
                {
                    const double c = q.c, h = q.h * (1.0 - 1e-12);
                    if (zn > c + h) zn = 0.5 * (zo + c + h);
                    if (zn < c - h) zn = 0.5 * (zo + c - h);
                }
                v[m] = zn; dz[m] = zn - zo;
                maxStep = std::max (maxStep, q.weight * std::abs (zn - zo));
            }
            if (maxStep < (fresh ? 1e-5 : 1e-6))      // quadratic convergence: residual after this step ~ step^2 / nVt < 1e-8 V; with older factors, a thirtieth of the step
            {
                for (int m = 0; m < M; ++m) cur[m] += di[m] * dz[m];      // over so little, the slope says it
                current = true; break;
            }
        }
        if (! current) evalPorts<K> (v, vf, dvf, cur, di);
    }

    static void invertSmall (std::vector<double>& A, int n)
    {
        std::vector<double> I ((size_t) n * n, 0.0);
        for (int i = 0; i < n; ++i) I[(size_t) i * n + i] = 1.0;
        for (int c = 0; c < n; ++c)
        {
            int piv = c;
            for (int i = c + 1; i < n; ++i) if (std::abs (A[(size_t) i * n + c]) > std::abs (A[(size_t) piv * n + c])) piv = i;
            for (int j = 0; j < n; ++j) { std::swap (A[(size_t) c * n + j], A[(size_t) piv * n + j]); std::swap (I[(size_t) c * n + j], I[(size_t) piv * n + j]); }
            const double d = A[(size_t) c * n + c];
            for (int j = 0; j < n; ++j) { A[(size_t) c * n + j] /= d; I[(size_t) c * n + j] /= d; }
            for (int i = 0; i < n; ++i)
            {
                if (i == c) continue;
                const double f = A[(size_t) i * n + c];
                for (int j = 0; j < n; ++j) { A[(size_t) i * n + j] -= f * A[(size_t) c * n + j]; I[(size_t) i * n + j] -= f * I[(size_t) c * n + j]; }
            }
        }
        A = I;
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
    std::vector<Xfmr> xfmrs;
    int inNode = GND; double inG = 0.0;
    int N = 0, M = 0, iters = 0; double lastErr = 0.0;
    double T = 1.0;
    std::vector<double> G, Ginv, GinvK, F, b, x, xlin, v, p, cur, work;
    // reduced state-space operators
    std::vector<double> all, allK, spare, vcap, Jprev, vPrev, vOld; int stride = 0, strideK = 0;
    std::vector<Ready> prepared; alignas (16) double perVt[kMaxPorts] {}, ownF[kMaxPorts] {}, byColumn[kMaxPorts][kMaxPorts] {};
    double lastVin = 0.0;
    // the Jacobian as it was factorised, and the slopes it was made with
    double lu[kMaxPorts][kMaxPorts] {}, dvAt[kMaxPorts] {}, diAt[kMaxPorts] {}; int pivot[kMaxPorts] {}; bool factored = false;
    int outCached = -2;
    bool xValid = false;
};

} // namespace decade
