// SupremAmp.h - SUPR3M: two German valve heads of the 60s / 70s on one chassis, whole circuits, from the
// redrawn "Suprem Super 80 (1965) 55W Top" and "Luxor 30" schematics. Both: ECC83 with a grounded cathode
// and grid-leak bias at the input, passive tone controls, two EL34 in push-pull with fixed bias.
//
//   SUPER 80   (channel 2)                                 LUXOR 30   (its two channels are the same)
//   V1a  170k plate, 22n / 3M grid leak                    V1a  180k plate, 10n / 10M grid leak
//   22n -> full-range pot + 430k, low-pass (160k, 2n2,     470p -> treble pot, 178k + 22n / 10n -> bass pot
//          160k) -> pot + 180k; volume pot fed at the             (a passive Baxandall), 77k; volume pot fed at
//          wiper; 270k / 750k mixer of four channels              the wiper with 82p bright; 384k / 1M mixer
//   V1b -> MASTER 1M (180k foot) -> V2b                    V2a -> 470k / 470k -> V1b split-load inverter
//   V3b, V4b drivers on a 720 ohm tail                     V2b, V3b drivers
//   vibrato: ECC40 oscillator into that tail               vibrato: ECC83 phase-shift oscillator on the EL34 bias
//   GZ34, 473 V plates, 55 W                               silicon bridge, 357 V plates, 30 W
//   (no HALL on the drawing)                               HALL: ECC83, ECL80, four-spring tank back into V2a
//
// The valves (Koren models with grid current) are solved per sample inside the networks around them
// (Net below: linear network inverted once per knob position, Newton on the few nodes a valve touches).
//
// Where the drawings cannot be followed to the letter:
//  - SUPER 80 tone: the drawing names the low-passed pot "Hoehen" and the full-range one "Bass". The
//    circuit is kept; the knobs are named after what they do.
//  - SUPER 80 V1b / V2b: with the cathodes tied to one 1k5 as drawn the pair is a multivibrator, and the
//    printed plate voltages ask for about 1k5 each. Each has its own 1k5 here.
//  - SUPER 80 inverter: as drawn both EL34 get the same phase. V4b takes its signal from V3b's plate
//    instead (470k and a balancing resistor, the 22n of the drawing).
//  - SUPER 80 bias: -26 V would melt the EL34 at 463 V on the screens; -43 V (about 40 mA) is used.
//  - SUPER 80 node C: with 32u the amp motorboats at 16 Hz; 150u here (so there was more filtering than drawn),
//    and V1a hangs from a filtered copy of node B.
//  - LUXOR 30 feedback: 1k5 straight from a 357 V plate is impossible; it is taken from the secondary,
//    and in both amps it is kept as mild as these transformers allow (3 - 5 dB).
//  - LUXOR 30 supply: 10k to node C does not fit the currents and voltages printed; 4k does.
// Not on the drawings, chosen here: transformers (4k and 5k plate to plate), the two unmarked capacitors of
// the SUPER 80 (470p, 100p), vibrato rate range and depth, tank levels, pot tapers, load curve of the cab.
// The HALL of the LUXOR 30 is lent to the SUPER 80, whose front panel has one that its drawing leaves out.
#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "Filters.h"
#include "MahaffayAmp.h"   // korenD, gridD, aTaper, ECC83

namespace decade
{
namespace suprem
{
    using mahaffay::ECC83;
    using mahaffay::korenD;
    using mahaffay::gridD;

    // Linear network of N nodes with A "active" nodes where valves draw current. active[] lists them.
    template <int N, int A, int NC>
    struct Net
    {
        struct Cap { int a, b; double C; bool trap; double G; };
        Cap caps[NC] {};
        int nc = 0, active[A] {};
        double M[N][N] {}, Z[N][N] {}, Zaa[A][A] {}, h = 1.0 / 96000.0;
        double J[N] {}, v[N] {}, u[A] {}, capJ[NC] {};      // state: v, u, capJ
        double step[A];                                     // longest Newton step of each active node, volts
        int iterations = 14;
        double tolerance = 1e-3;                            // the step that counts as solved
        Net() { for (auto& x : step) x = 60.0; }

        void begin (double dt) { h = dt; for (auto& r : M) for (auto& x : r) x = 0.0; }
        void res (int a, int b, double r)
        {
            const double g = 1.0 / std::max (r, 50.0);
            M[a][a] += g; if (b >= 0) { M[b][b] += g; M[a][b] -= g; M[b][a] -= g; }
        }
        // list the capacitors once, in the same order (small ones trapezoidal, coupling ones backward Euler)
        void cap (int a, int b, double C) { if (nc < NC) caps[nc++] = { a, b, C, C < 4e-9, 0.0 }; }
        void build()
        {
            double G[N][2 * N] {};
            for (int i = 0; i < N; ++i) { for (int j = 0; j < N; ++j) G[i][j] = M[i][j]; G[i][N + i] = 1.0; }
            for (int c = 0; c < nc; ++c)
            {
                auto& k = caps[c]; k.G = (k.trap ? 2.0 : 1.0) * k.C / h;
                G[k.a][k.a] += k.G; if (k.b >= 0) { G[k.b][k.b] += k.G; G[k.a][k.b] -= k.G; G[k.b][k.a] -= k.G; }
            }
            for (int i = 0; i < N; ++i)      // symmetric positive definite: no pivoting needed
            {
                const double p = 1.0 / G[i][i];
                for (int j = 0; j < 2 * N; ++j) G[i][j] *= p;
                for (int r = 0; r < N; ++r) if (r != i) { const double f = G[r][i]; for (int j = 0; j < 2 * N; ++j) G[r][j] -= f * G[i][j]; }
            }
            for (int i = 0; i < N; ++i) for (int j = 0; j < N; ++j) Z[i][j] = G[i][N + j];
            for (int i = 0; i < A; ++i) for (int j = 0; j < A; ++j) Zaa[i][j] = Z[active[i]][active[j]];
        }
        void start() { for (auto& x : J) x = 0.0; }

        // dev (u, i, d): currents i[] the valves take out of the active nodes at voltages u[], and d[i][j] = di/du
        template <typename Dev> inline void solve (Dev&& dev)
        {
            for (int c = 0; c < nc; ++c) { const auto& k = caps[c]; J[k.a] += capJ[c]; if (k.b >= 0) J[k.b] -= capJ[c]; }
            double u0[A], i[A];
            for (int a = 0; a < A; ++a) { double s = 0.0; for (int j = 0; j < N; ++j) s += Z[active[a]][j] * J[j]; u0[a] = s; }
            for (int it = 0; it < iterations; ++it)
            {
                double d[A][A] {}, K[A][A + 1];
                for (auto& x : i) x = 0.0;
                dev (u, i, d);
                for (int a = 0; a < A; ++a)
                {
                    double f = u[a] - u0[a];
                    for (int b = 0; b < A; ++b) { f += Zaa[a][b] * i[b]; K[a][b] = a == b ? 1.0 : 0.0; }
                    K[a][A] = f;
                }
                for (int c = 0; c < A; ++c) for (int b = 0; b < A; ++b)      // most of d is empty
                    if (const double g = d[c][b]; g != 0.0) for (int a = 0; a < A; ++a) K[a][b] += Zaa[a][c] * g;
                for (int a = 0; a < A; ++a)
                {
                    int piv = a; for (int r = a + 1; r < A; ++r) if (std::abs (K[r][a]) > std::abs (K[piv][a])) piv = r;
                    if (piv != a) for (int c = a; c <= A; ++c) std::swap (K[a][c], K[piv][c]);
                    const double p = 1.0 / K[a][a];
                    for (int r = a + 1; r < A; ++r) { const double f = K[r][a] * p; for (int c = a; c <= A; ++c) K[r][c] -= f * K[a][c]; }
                }
                double mx = 0.0, x[A];
                for (int a = A - 1; a >= 0; --a) { double s = K[a][A]; for (int c = a + 1; c < A; ++c) s -= K[a][c] * x[c]; x[a] = s / K[a][a]; }
                for (int a = 0; a < A; ++a) { u[a] -= std::clamp (x[a], -step[a], step[a]) * (it < 14 ? 1.0 : 0.4); mx = std::max (mx, std::abs (x[a])); }
                if (mx < tolerance || it == iterations - 1)       // converged: the currents follow the last step linearly
                {
                    for (int a = 0; a < A; ++a) for (int b = 0; b < A; ++b) i[a] -= d[a][b] * x[b];
                    break;
                }
            }
            for (int a = 0; a < A; ++a) J[active[a]] -= i[a];
            for (int r = 0; r < N; ++r) { double s = 0.0; for (int j = 0; j < N; ++j) s += Z[r][j] * J[j]; v[r] = s; }
            for (int c = 0; c < nc; ++c)
            {
                const auto& k = caps[c];
                const double vv = v[k.a] - (k.b >= 0 ? v[k.b] : 0.0);
                capJ[c] = k.trap ? 2.0 * k.G * vv - capJ[c] : k.G * vv;
            }
        }
        // the state alone, to go back to the idle point
        struct State { double u[A], v[N], capJ[NC]; };
        State get() const { State s; std::copy (u, u + A, s.u); std::copy (v, v + N, s.v); std::copy (capJ, capJ + NC, s.capJ); return s; }
        void set (const State& s) { std::copy (s.u, s.u + A, u); std::copy (s.v, s.v + N, v); std::copy (s.capJ, s.capJ + NC, capJ); }
        // a starting guess: node voltages, capacitors charged to match
        void guess (std::initializer_list<double> volts)
        {
            int n = 0; for (double x : volts) if (n < N) v[n++] = x;
            for (int a = 0; a < A; ++a) u[a] = v[active[a]];
            for (int c = 0; c < nc; ++c) capJ[c] = caps[c].G * (v[caps[c].a] - (caps[c].b >= 0 ? v[caps[c].b] : 0.0));
        }
    };

    // stamps for the devices: a triode whose grid is known from outside, cathode at an active node or grounded
    template <int A> inline double triode (const double* u, double* i, double (&d)[A][A], int p, int k, double vg)
    {
        double gg, gp; const double vk = k >= 0 ? u[k] : 0.0;
        const double I = korenD (ECC83, vg - vk, u[p] - vk, gg, gp);
        i[p] += I; d[p][p] += gp;
        if (k >= 0) { i[k] -= I; d[p][k] -= gg + gp; d[k][p] -= gp; d[k][k] += gg + gp; }
        return I;
    }
    template <int A> inline void grid (const double* u, double* i, double (&d)[A][A], int g, double vk)
    {
        double dg; i[g] += gridD (u[g] - vk, dg); d[g][g] += dg;
    }

    struct Pent { double ip = 0, is = 0, dp = 0; };
    // EL34 (Koren): plate and screen current at a known grid and screen voltage
    struct EL34Drive
    {
        double sat = 0, base = 0;
        EL34Drive (double vg, double vs)
        {
            static constexpr double mu = 11.0, ex = 1.35, kg1 = 650.0, kg2 = 4200.0, kp = 60.0;
            if (vs < 1.0) return;
            const double a = kp * (1.0 / mu + vg / vs);
            const double L = a > 30.0 ? a : a < -30.0 ? 0.0 : std::log1p (std::exp (a));
            if (L > 0.0) sat = 2.0 * std::pow (vs / kp * L, ex) / kg1;
            const double es = vs / mu + vg;
            base = es > 0.0 ? es * std::sqrt (es) / kg2 : 0.0;
        }
        inline Pent at (double vp) const
        {
            static constexpr double kvb = 24.0;
            const double v = vp > 0.0 ? vp : 0.0, t = std::atan (v / kvb);
            return { sat * t, base + 0.35 * sat * (1.5707963 - t), vp > -3.0 ? sat * kvb / (kvb * kvb + v * v) : 0.0 };
        }
    };

    // Four-spring tank (two long lines, each two springs in series): the chirp comes from chains of first-order
    // allpasses, run at about 9.6 kHz since the springs carry nothing above 4 kHz or so.
    class Tank
    {
    public:
        void prepare (double fs)
        {
            div = std::max (1, (int) std::round (fs / 9600.0)); r = fs / div;
            for (auto* q : { &aaIn, &aaOut })
            {
                (*q)[0].setLowPass (fs, 3700.0, 0.5412); (*q)[1].setLowPass (fs, 3700.0, 1.3066);
            }
            for (int l = 0; l < 2; ++l)
            {
                auto& s = lines[l];
                s.buf.assign ((size_t) (0.08 * r) + 64, 0.0);
                s.damp.setLowPass (r, l == 0 ? 3600.0 : 3200.0);
                s.dc.setLowPass (r, 70.0);
                s.lfo = l * 2.1;
            }
            out.setHighPass (fs, 120.0, 0.6);
            reset();
        }
        void reset()
        {
            for (auto& s : lines) { std::fill (s.buf.begin(), s.buf.end(), 0.0); for (auto& z : s.z) z = 0.0; for (auto& z : s.zi) z = 0.0; s.damp.reset(); s.dc.reset(); s.fb = 0; s.pos = 0; }
            for (auto* q : { &aaIn, &aaOut }) for (auto& b : *q) b.reset();
            out.reset(); n = 0; held = 0.0;
        }
        inline double process (double x)
        {
            x = aaIn[1].process (aaIn[0].process (x));
            double y = 0.0;
            if (++n >= div) { n = 0; y = div * tick (x); }      // zero-stuffed, smoothed by aaOut
            return out.process (aaOut[1].process (aaOut[0].process (y)));
        }
    private:
        static constexpr int kAp = 72, kIn = 26;
        struct Line { std::vector<double> buf; double z[kAp] {}, zi[kIn] {}, fb = 0, lfo = 0; int pos = 0; OnePole damp, dc; };
        static inline double chain (double x, double* z, int n, double a)
        {
            for (int i = 0; i < n; ++i) { const double y = a * x + z[i]; z[i] = x - a * y; x = y; }
            return x;
        }
        inline double tick (double x)
        {
            static constexpr double ms[2] { 30.5, 38.5 }, gain[2] { -0.945, -0.93 }, ap[2] { 0.62, 0.58 };
            double y = 0.0;
            for (int l = 0; l < 2; ++l)
            {
                auto& s = lines[l];
                const int N = (int) s.buf.size();
                s.lfo += 6.2831853 * (l == 0 ? 0.43 : 0.61) / r; if (s.lfo > 6.2831853) s.lfo -= 6.2831853;
                const double d = ms[l] * 0.001 * r + 0.9 * std::sin (s.lfo);
                const double in = chain (x, s.zi, kIn, -0.45) + s.fb;     // the way in smears the attack
                s.buf[(size_t) s.pos] = in;
                double rp = s.pos - d; if (rp < 0) rp += N;
                const int i0 = (int) rp; const double fr = rp - i0;
                double w = s.buf[(size_t) i0] + fr * (s.buf[(size_t) ((i0 + 1) % N)] - s.buf[(size_t) i0]);
                if (++s.pos >= N) s.pos = 0;
                w = chain (w, s.z, kAp, ap[l]);
                w = s.damp.lowPass (w);
                w = s.dc.highPass (w);
                s.fb = gain[l] * w + 1e-20;
                y += l == 0 ? w : -0.9 * w;
            }
            return y;
        }
        int div = 10, n = 0; double r = 9600.0, held = 0.0;
        Biquad aaIn[2], aaOut[2], out; Line lines[2];
    };
}

class SupremAmp
{
public:
    enum Model { super80 = 0, luxor30 };
    struct Params
    {
        double volume = 0.5, bass = 0.5, treble = 0.5, master = 0.5;   // knob travel 0..1 (master: SUPER 80 only)
        double hall = 0.0, tempo = 0.5, vibrato = 0.0;
        double syncHz = 0.0;               // above 0: the DAW's tempo sets the vibrato rate, not the TEMPO knob
        bool vibOn = false, standby = false;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        leak.setLowPass (fs, std::min (15000.0, 0.4 * fs), 0.6);   // transformer capacitance
        tank.prepare (fs);
        wire();
        const Params keep = cur; const int m = model;
        cur.hall = 0.0; cur.vibOn = false; cur.standby = false;
        for (int k = 0; k < 2; ++k) { model = k; buildNets(); initial(); settle(); idle[k] = snapshot(); }
        cur = keep; model = m;
        buildNets(); reset();
    }

    void reset() { restore (idle[model]); leak.reset(); tank.reset(); hallTail = 0; }

    // switching models restarts the amp at the new one's idle point (fade the output around it)
    void setModel (int m) { m = m == luxor30 ? luxor30 : super80; if (m == model) return; model = m; if (fs > 0.0) { buildNets(); reset(); } }
    int getModel() const { return model; }

    void setParams (const Params& p)
    {
        const bool net = p.volume != cur.volume || p.bass != cur.bass || p.treble != cur.treble, ms = p.master != cur.master;
        if (p.tempo != cur.tempo || p.syncHz != cur.syncHz)
            rate = p.syncHz > 0.0 ? p.syncHz : 2.2 * std::pow (4.5, std::clamp (p.tempo, 0.0, 1.0));      // 2.2 ... 9.9 Hz
        cur = p;
        if (fs <= 0.0) return;
        if (net) buildTone();
        if (ms && model == super80) buildMaster();
    }

    // pull the vibrato towards a position in its cycle (0 = the loudest point, so 0 on the beat), a bit per call
    void steerVibrato (double cycle, double amount)
    {
        // the SUPER 80's coupling capacitors make the loudness lag its oscillator, more so at high rates (measured, fitted)
        const double d = cycle + (model == super80 ? 0.75 + 0.42 * rate / (rate + 4.2) : 0.25) - s.phase;
        s.phase += amount * (d - std::round (d));
        s.phase -= std::floor (s.phase);
    }

    // guitar volts in -> speaker volts out (8 ohm secondary)
    inline double process (double vin)
    {
        const double spk = model == super80 ? process80 (vin) : processLux (vin);
        if (! std::isfinite (spk) || ! std::isfinite (s.D)) { reset(); return 0.0; }
        return leak.process (spk);
    }

    struct Report { double D, S, C, v1ap, g1, a, ak, b, bk, bj, d1, d1k, d2, d2k, i1, i2, is, bias, G1, G2; };
    Report report() const
    {
        if (model == super80)
            return { s.D, s.S, s.C, tone80.v[0], s.g1, n1b.v[0], n1b.v[1], n2b.v[0], n2b.v[1], s.tail, d1.v[0], d1.v[1], d2.v[0], d2.v[1], s.i1, s.i2, s.is, biasV(), d1.u[2], d2.u[2] };
        return { s.D, s.S, s.C, toneLx.v[0], s.g1, n2a.v[0], n2a.v[1], split.v[0], split.v[1], split.v[2], d1.v[0], d1.v[1], d2.v[0], d2.v[1], s.i1, s.i2, s.is, biasV(), d1.u[2], d2.u[2] };
    }
    double supply() const { return s.D; }
    double idleSupply() const { return idle[model].s.D; }
    double lamp() const { return vibNow; }       // -1..1, for the vibrato lamp
    double feedbackScale = 1.0;                  // for the tests

private:
    static constexpr double kCin = 110e-12, kOther = 270e3 + 1e6;     // Miller capacitance; another channel, turned down

    struct State
    {
        double g1 = -0.1, vcIn = 0.1;
        double D = 473, S = 463, C = 290, rx = 0.4;
        double e = 0, iLm = 0, i1 = 0.04, i2 = 0.04, is = 0.01, v7 = 473, spk = 0;
        double vLe = 0, iLe = 0, vRes = 0, iLr = 0;       // speaker (reflected)
        double tail = 1.0, phase = 0, vib = 0;
        double Sf = 463, bleedS = 0, bleedC = 0;
        double hk = 1.1, hk2 = 10.0, iTank = 0, tankOut = 0;
    } s;

    suprem::Net<11, 2, 5> tone80, toneLx;     // V1a's plate ... the next grid
    suprem::Net<5, 3, 3> n1b;                 // SUPER 80 V1b, MASTER
    suprem::Net<3, 3, 2> n2b;                 // SUPER 80 V2b
    suprem::Net<2, 2, 1> n2a;                 // LUXOR 30 V2a
    suprem::Net<10, 5, 6> split;              // LUXOR 30 V1b, from V2a's plate to the drivers' grids
    suprem::Net<6, 4, 4> d1;                  // driver of the first EL34 (and the SUPER 80's paraphase tap)
    suprem::Net<4, 3, 2> d2;                  // driver of the second
    suprem::Net<4, 2, 2> hallNet;             // HALL: V4b's plate, ECL80 plate, tank coil

    struct Snapshot
    {
        State s;
        decltype (tone80.get()) tone; decltype (n1b.get()) a; decltype (n2b.get()) b; decltype (n2a.get()) c; decltype (split.get()) e;
        decltype (d1.get()) p; decltype (d2.get()) q; decltype (hallNet.get()) w;
    };
    Snapshot snapshot() const { return { s, (model == super80 ? tone80 : toneLx).get(), n1b.get(), n2b.get(), n2a.get(), split.get(), d1.get(), d2.get(), hallNet.get() }; }
    void restore (const Snapshot& k)
    {
        const double ph = s.phase; s = k.s; s.phase = ph;
        (model == super80 ? tone80 : toneLx).set (k.tone); n1b.set (k.a); n2b.set (k.b); n2a.set (k.c); split.set (k.e); d1.set (k.p); d2.set (k.q); hallNet.set (k.w);
    }

    double biasV() const { return model == super80 ? -43.0 : -29.0; }

    void wire()
    {
        auto act = [] (auto& n, std::initializer_list<int> a) { int i = 0; for (int x : a) n.active[i++] = x; n.nc = 0; };
        // 0 plate, 1 pot top, 2 wiper (full range), 3 low-pass, 4 pot top, 5 wiper (lows), 6 foot, 7 VOLUME wiper, 8 VOLUME top, 9 mixer, 10 grid
        act (tone80, { 0, 10 });
        tone80.cap (0, 1, 22e-9); tone80.cap (3, -1, 2.2e-9); tone80.cap (5, 6, 470e-12); tone80.cap (10, -1, kCin); tone80.cap (0, -1, 40e-12);
        // 0 plate, 1 after 178k, 2 treble top, 3 treble foot, 4 VOLUME wiper, 5 bass top, 6 bass wiper, 7 bass foot, 8 VOLUME top, 9 mixer, 10 grid
        act (toneLx, { 0, 10 });
        toneLx.cap (0, 2, 470e-12); toneLx.cap (1, 6, 22e-9); toneLx.cap (1, 7, 10e-9); toneLx.cap (4, 8, 82e-12); toneLx.cap (10, -1, kCin);
        // 0 plate, 1 cathode, 2 wiper / next grid, 3 MASTER top, 4 MASTER foot
        act (n1b, { 0, 1, 2 });
        n1b.cap (0, 3, 22e-9); n1b.cap (3, 2, 100e-12); n1b.cap (2, -1, kCin);
        act (n2b, { 0, 1, 2 });
        n2b.cap (0, 2, 22e-9); n2b.cap (2, -1, 130e-12);
        act (n2a, { 0, 1 });
        n2a.cap (0, -1, 60e-12);
        // 0 plate, 1 cathode, 2 top of the 100k, 3 / 4 next grids, 5 V2a's plate, 6 after 22n, 7 divider, 8 after 180k, 9 grid
        act (split, { 0, 1, 3, 4, 9 });
        split.cap (0, 3, 22e-9); split.cap (2, 4, 22e-9); split.cap (3, -1, 130e-12); split.cap (4, -1, 130e-12);
        split.cap (5, 6, 22e-9); split.cap (8, 9, 22e-9);
        // 0 plate, 1 cathode, 2 EL34 grid, 3 after 22n, 4 paraphase tap, 5 before its 470k
        act (d1, { 0, 1, 2, 4 });
        d1.cap (0, 3, 22e-9); d1.cap (0, 5, 100e-9); d1.cap (2, -1, 40e-12); d1.cap (4, -1, kCin);
        act (d2, { 0, 1, 2 });
        d2.cap (0, 3, 22e-9); d2.cap (2, -1, 40e-12);
        // 0 V4b plate, 1 ECL80 grid, 2 ECL80 plate, 3 tank coil
        act (hallNet, { 0, 2 });
        hallNet.cap (0, 1, 22e-9); hallNet.cap (2, 3, 220e-9);
    }

    // resistances of the pots (ends and wiper)
    static double lin (double k) { return std::clamp (k, 0.0, 1.0); }

    void buildTone()
    {
        static constexpr double P = 1e6;
        const double v = model == super80 ? (std::pow (10.0, 3.0 * lin (cur.volume)) - 1.0) / 999.0 : mahaffay::aTaper (cur.volume);
        if (model == super80)
        {
            auto& n = tone80; const double t = lin (cur.treble), b = lin (cur.bass);
            n.begin (h);
            n.res (0, -1, 170e3); n.res (1, 2, P * (1 - t)); n.res (2, -1, P * t);
            n.res (1, 3, 160e3); n.res (3, 4, 160e3); n.res (4, 5, P * (1 - b)); n.res (5, 6, P * b); n.res (6, -1, 30e3);
            n.res (5, 7, 180e3); n.res (2, 7, 430e3);
            n.res (7, -1, P * v); n.res (7, 8, P * (1 - v)); n.res (8, 9, 270e3); n.res (9, -1, kOther);
            n.res (9, 10, 750e3); n.res (10, -1, 750e3); n.res (10, -1, 750e3 + 0.5 * kOther); n.res (10, -1, kHallR80);
            n.build();
        }
        else
        {
            auto& n = toneLx; const double t = mahaffay::aTaper (cur.treble), b = lin (cur.bass);
            n.begin (h);
            n.res (0, -1, 180e3); n.res (0, 1, 178e3); n.res (2, 4, P * (1 - t)); n.res (4, 3, P * t); n.res (3, 5, 90e3);
            n.res (5, 6, P * (1 - b)); n.res (6, 7, P * b); n.res (7, -1, 10e3); n.res (3, 4, 77e3); n.res (4, -1, P);   // the last one: HALL pot
            n.res (4, -1, P * v); n.res (4, 8, P * (1 - v)); n.res (8, 9, 384e3); n.res (9, -1, 384e3 + 1e6);
            n.res (9, 10, 1e6); n.res (10, -1, 500e3);
            n.build();
        }
    }
    void buildMaster()
    {
        const double m = mahaffay::aTaper (cur.master);
        n1b.begin (h);
        n1b.res (0, -1, 100e3); n1b.res (1, -1, 1.5e3); n1b.res (3, 2, 1e6 * (1 - m)); n1b.res (2, 4, 1e6 * m); n1b.res (4, -1, 180e3);
        n1b.build();
    }
    void buildNets()
    {
        buildTone();
        const bool S8 = model == super80;
        if (S8)
        {
            buildMaster();
            n2b.begin (h); n2b.res (0, -1, 100e3); n2b.res (1, -1, 1.5e3); n2b.res (1, -1, 2e6); n2b.res (2, -1, 800e3); n2b.build();
        }
        else
        {
            n2a.begin (h); n2a.res (0, -1, 100e3); n2a.res (1, -1, 750.0); n2a.build();
            split.begin (h); split.res (0, -1, 100e3); split.res (1, 2, 1.5e3); split.res (2, -1, 100e3); split.res (3, -1, 470e3); split.res (4, -1, 470e3);
            split.res (5, -1, 100.0); split.res (6, 7, 470e3); split.res (7, -1, 470e3); split.res (7, 8, 180e3); split.res (9, 2, 470e3); split.build();
        }
        d1.begin (h); d1.res (0, -1, 100e3); d1.res (1, -1, 1.5e3); d1.res (3, 2, S8 ? 10e3 : 6e3); d1.res (3, -1, S8 ? 470e3 : 123e3);
        d1.res (5, 4, S8 ? 470e3 : 1e9); d1.res (4, -1, kBalance); d1.build();
        d2.begin (h); d2.res (0, -1, 100e3); d2.res (1, -1, 1.5e3); d2.res (3, 2, S8 ? 10e3 : 6e3); d2.res (3, -1, S8 ? 470e3 : 123e3); d2.build();
        hallNet.begin (h); hallNet.res (0, -1, 100e3); hallNet.res (1, -1, 470e3); hallNet.res (2, -1, 24e3); hallNet.res (3, -1, 10e3);
        hallNet.res (3, -1, 200.0 + 0.2 / h); hallNet.build();      // the coil: 200 ohm + 0.2 H, 1.5k at 1 kHz
    }

    void initial()
    {
        s = State();
        if (model == super80)
        {
            tone80.guess ({ 110 }); n1b.guess ({ 207, 1.2, 0, 0, 0 }); n2b.guess ({ 202, 1.4, 0 });
            d1.guess ({ 212, 2.0, biasV(), biasV(), 0, 0 }); d2.guess ({ 207, 2.0, biasV(), biasV() });
        }
        else
        {
            s.D = 357; s.S = 342; s.C = 308; s.v7 = 357; s.g1 = -0.4; s.vcIn = 0.4; s.tail = 0;
            toneLx.guess ({ 108, 108 }); n2a.guess ({ 185, 0.9 }); split.guess ({ 202, 74, 72, 0, 0, 185, 0, 0, 0, 72 });
            d1.guess ({ 186, 1.4, biasV(), biasV(), 0, 0 }); d2.guess ({ 189, 1.4, biasV(), biasV() });
        }
        hallNet.guess ({ 146, 0, 180, 0 });
    }

    // V1a's grid: source 10k, coupling cap, grid leak, grid current. shift: contact potential, set for the printed plate voltage
    inline double inputGrid (double vin, double Cc, double leakR, double shift)
    {
        using suprem::gridD;
        const double Gs = 1.0 / (10e3 + h / Cc), Gm = kCin / h;
        double g = s.g1;
        for (int it = 0; it < 8; ++it)
        {
            double d; const double ig = gridD (g - shift, d);
            const double f = (vin - s.vcIn - g) * Gs - g / leakR - ig - Gm * (g - s.g1);
            const double dg = f / (Gs + 1.0 / leakR + d + Gm);
            g += dg;
            if (std::abs (dg) < 1e-7) break;
        }
        s.vcIn += (vin - s.vcIn - g) * Gs * h / Cc;
        return s.g1 = g;
    }

    // HALL: pot -> 193k -> V4b (1k5 || 1u) -> ECL80 as a triode -> 220n -> tank. In: volts at the pot's top. Out: tank volts.
    inline double hallSend (double top)
    {
        using namespace suprem;
        if (cur.hall > 0.001) hallTail = (int) (4.0 * fs); else if (hallTail > 0) --hallTail; else return s.tankOut = 0.0;
        const double a = mahaffay::aTaper (cur.hall), vg = top * a * 193e3 / (386e3 + 1e6 * a * (1 - a));
        hallNet.start();
        hallNet.J[0] += s.C / 100e3; hallNet.J[2] += s.S / 24e3;
        const double gc = 1.0 / (200.0 + 0.2 / h);
        hallNet.J[3] -= gc * (0.2 / h) * s.iTank;
        double i1 = 0, i2 = 0;
        const double g2 = std::min (hallNet.v[1], s.hk2 + 0.5);
        hallNet.solve ([&] (const double* u, double* i, double (&d)[2][2])
        {
            double gg, gp;
            i1 = korenD (ECC83, std::min (vg, s.hk + 0.3) - s.hk, u[0] - s.hk, gg, gp); i[0] += i1; d[0][0] += gp;
            static constexpr city::TubeModel ecl80 { 9.0, 1.4, 1730.0, 40.0, 300.0 };
            i2 = korenD (ecl80, g2 - s.hk2, u[1] - s.hk2, gg, gp); i[1] += i2; d[1][1] += gp;
        });
        s.iTank = gc * (hallNet.v[3] + 0.2 / h * s.iTank);
        s.hk += h / 1e-6 * (i1 - s.hk / 1.5e3);
        s.hk2 += h / 22e-6 * (i2 - s.hk2 / 1.5e3);
        return s.tankOut = kTank * tank.process (s.iTank);
    }

    inline void vibrato()
    {
        s.phase += h * rate;
        if (s.phase >= 1.0) s.phase -= 1.0;
        const double p = 6.283185307 * s.phase;
        vibNow = std::sin (p) + 0.12 * std::cos (2.0 * p);
        s.vib += (cur.vibOn ? cur.vibrato - s.vib : -s.vib) * std::min (1.0, h * 60.0);
    }

    inline double process80 (double vin)
    {
        using namespace suprem;
        vibrato();
        const double g1 = inputGrid (vin, 22e-9, 3e6, 0.23);
        auto& t = tone80;
        t.start(); t.J[0] += s.Sf / 170e3; t.J[10] += 3.0 * s.tankOut / kHallR80;
        const double vk1 = n1b.v[1];
        t.solve ([&] (const double* u, double* i, double (&d)[2][2]) { triode (u, i, d, 0, -1, g1); grid (u, i, d, 1, vk1); });
        hallSend (t.v[7]);

        const double ga = t.u[1], vk2 = n2b.v[1];
        n1b.start(); n1b.J[0] += s.C / 100e3;
        n1b.solve ([&] (const double* u, double* i, double (&d)[3][3]) { triode (u, i, d, 0, 1, ga); grid (u, i, d, 2, vk2); });

        const double gb = n1b.u[2], vk3 = d1.v[1];
        n2b.start(); n2b.J[0] += s.C / 100e3; n2b.J[1] += (s.D + kFb80 * feedbackScale * (s.v7 - s.D)) / 2e6;
        n2b.solve ([&] (const double* u, double* i, double (&d)[3][3]) { triode (u, i, d, 0, 1, gb); grid (u, i, d, 2, vk3); });

        // the oscillator reaches the 720 ohm tail through 40k: the drivers' bias, and so their gain, goes up and down
        const double tail = s.tail;
        drive (n2b.u[2], d1.u[3], tail, biasV() / 470e3);
        const double ik = (d1.v[1] - tail) / 1.5e3 + (d2.v[1] - tail) / 1.5e3;
        s.tail = 720.0 * ik + kVib80 * s.vib * (1.0 + vibNow);
        return finish();
    }

    inline double processLux (double vin)
    {
        using namespace suprem;
        vibrato();
        const double g1 = inputGrid (vin, 10e-9, 10e6, -0.13);
        auto& t = toneLx;
        t.start(); t.J[0] += s.C / 180e3; t.J[10] += s.tankOut / 500e3;
        const double vk1 = n2a.v[1];
        t.solve ([&] (const double* u, double* i, double (&d)[2][2]) { triode (u, i, d, 0, -1, g1); grid (u, i, d, 1, vk1); });
        hallSend (t.v[4]);

        const double ga = t.u[1], ka = d1.v[1], kb = d2.v[1];
        n2a.start(); n2a.J[0] += s.C / 100e3 - (n2a.v[0] - split.v[5]) / 100.0; n2a.J[1] -= kFbLux * feedbackScale * s.spk / 1.5e3;
        n2a.solve ([&] (const double* u, double* i, double (&d)[2][2]) { triode (u, i, d, 0, 1, ga); });
        split.start(); split.J[0] += s.C / 100e3; split.J[5] += n2a.v[0] / 100.0;
        split.solve ([&] (const double* u, double* i, double (&d)[5][5])
        {
            double gg, gp, dg;
            const double I = korenD (ECC83, u[4] - u[1], u[0] - u[1], gg, gp), G = gridD (u[4] - u[1], dg);
            i[0] += I; d[0][0] += gp; d[0][1] -= gg + gp; d[0][4] += gg;
            i[4] += G; d[4][4] += dg; d[4][1] -= dg;
            i[1] -= I + G; d[1][0] -= gp; d[1][1] += gg + gp + dg; d[1][4] -= gg + dg;
            grid (u, i, d, 2, ka); grid (u, i, d, 3, kb);
        });

        // the oscillator moves the EL34 grids through the second pair of 246k
        const double swing = kVibLux * s.vib * vibNow;
        drive (split.u[2], split.u[3], 0.0, (biasV() + biasV() + swing) / 246e3);
        return finish();
    }

    // both drivers: grid voltages, tail, and the current their EL34 grid leaks bring in
    inline void drive (double ga, double gb, double tail, double leakI)
    {
        using namespace suprem;
        d1.start(); d1.J[0] += s.C / 100e3; d1.J[1] += tail / 1.5e3; d1.J[3] += leakI;
        const double k2 = d2.v[1];
        d1.solve ([&] (const double* u, double* i, double (&d)[4][4]) { triode (u, i, d, 0, 1, ga); grid (u, i, d, 2, 0.0); grid (u, i, d, 3, k2); });
        d2.start(); d2.J[0] += s.C / 100e3; d2.J[1] += tail / 1.5e3; d2.J[3] += leakI;
        const double g = model == super80 ? d1.u[3] : gb;
        d2.solve ([&] (const double* u, double* i, double (&d)[3][3]) { triode (u, i, d, 0, 1, g); grid (u, i, d, 2, 0.0); });
    }

    // the two EL34 against the transformer and the speaker's impedance, then the supply
    inline double finish()
    {
        using namespace suprem;
        const bool S8 = model == super80;
        const double Zp = S8 ? 1000.0 : 1250.0, turns = S8 ? 11.18 : 12.5, Lh = S8 ? 14.0 : 10.0, Rdc = S8 ? 45.0 : 60.0;   // half primary : 8 ohm
        const double k = Zp / 8.0;
        const double Re = 6.4 * k, Le = 0.6e-3 * k, Rle = 24.0 * k, Rr = 26.0 * k, Cr = 230e-6 / k, Lr = 20e-3 * k;
        const double z1 = 1.0 / (1.0 / Rle + h / Le), h1 = -s.iLe * z1;
        const double z2 = 1.0 / (1.0 / Rr + Cr / h + h / Lr), h2 = (Cr / h * s.vRes - s.iLr) * z2;
        const double Gl = 1.0 / (Re + z1 + z2), Vh = h1 + h2;
        const double Gc = 3.5e-9 / h;                               // winding capacitance
        const double Gt = Gl + h / Lh + Gc, I0 = s.iLm - Vh * Gl - Gc * s.e;       // i1 - i2 = Gt e + I0
        const EL34Drive t1 (d1.u[2], s.S), t2 (d2.u[2], s.S);
        Pent a, b; double e = s.e;
        for (int it = 0; it < 16; ++it)
        {
            a = t1.at (s.D - Rdc * s.i1 - e); b = t2.at (s.D - Rdc * s.i2 + e);
            const double de = std::clamp ((a.ip - b.ip - Gt * e - I0) / (a.dp + b.dp + Gt), -150.0, 150.0);
            e += de;
            if (std::abs (de) < 1e-2) break;
        }
        s.e = e; s.i1 = a.ip; s.i2 = b.ip; s.is = a.is + b.is; s.v7 = s.D + e; s.spk = e / turns;
        const double il = (e - Vh) * Gl;
        s.iLe += h / Le * (il * z1 + h1);
        s.vRes = il * z2 + h2; s.iLr += h / Lr * s.vRes;
        s.iLm += h * e / Lh;

        // supply: rectifier -> D (plates) -> 750 -> S (screens) -> C (ECC83 plates)
        const double raw = S8 ? 503.0 : 371.0, kr = S8 ? 90.0 : 0.0, rr = S8 ? 135.0 : 140.0;    // GZ34 / silicon, plus windings
        const double drop = std::max (0.0, raw - s.D);
        double x = s.rx;
        for (int it = 0; it < 3; ++it) x = std::max (1e-3, x - (rr * x * x * x + kr * x * x - drop) / (3.0 * rr * x * x + 2.0 * kr * x + 1e-9));
        s.rx = x;
        const double iRect = drop > 0.0 && ! cur.standby ? x * x * x : 0.0;
        const double Rc = S8 ? 25e3 : 4e3, Cd = S8 ? 50e-6 : 47e-6, Cc = S8 ? 150e-6 : 47e-6;   // 32u drawn: motorboats, see above
        const double iDS = (s.D - s.S) / 750.0, iSC = (s.S - s.C) / Rc;
        const double iC = (4.0 * s.C - (S8 ? n1b.v[0] + n2b.v[0] : n2a.v[0] + split.v[0]) - d1.v[0] - d2.v[0]) / 100e3 + (S8 ? 0.0 : (s.C - toneLx.v[0]) / 180e3);
        const double iS = S8 ? (s.S - tone80.v[0]) / 170e3 : 0.0;
        if (settling)      // the rest of each node's load (other channels, oscillator, HALL), so that it idles at the printed voltage
        {
            s.bleedC += h * 8.0 * (iSC - iC - s.bleedC); s.bleedS += h * 8.0 * (iDS - s.is - iSC - iS - s.bleedS);
            s.D += h / Cd * (iRect - s.i1 - s.i2 - iDS);
            return s.spk;
        }
        s.D += h / Cd * (iRect - s.i1 - s.i2 - iDS);
        s.S += h / Cd * (iDS - s.is - iSC - iS - s.bleedS);
        s.Sf += h * 3.0 * (s.S - s.Sf);
        s.C += h / Cc * (iSC - iC - s.bleedC);
        return s.spk;
    }

    // run to the idle point with the two filtered supply nodes held at the printed voltages
    void settle()
    {
        settling = true;
        for (int i = 0; i < (int) (0.7 * fs); ++i) process (0.0);
        settling = false;
        cur.hall = 1.0; for (int i = 0; i < (int) (0.05 * fs); ++i) hallSend (0.0);
        cur.hall = 0.0; hallTail = 0; s.tankOut = 0.0; tank.reset();
    }

    static constexpr double kHallR80 = 1.5e6;     // return resistor of the borrowed HALL
    static constexpr double kBalance = 16e3;      // paraphase tap: makes both EL34 swing alike
    static constexpr double kTank = 3.0;         // tank output (V per A in the coil)
    static constexpr double kVib80 = 1.8, kVibLux = 14.0;
    static constexpr double kFb80 = 0.12, kFbLux = 0.003;   // feedback: what stays stable with these transformers (3 - 5 dB)

    double fs = 0.0, h = 1.0 / 96000.0, vibNow = 0.0, rate = 4.67;
    bool settling = false;
    int model = super80, hallTail = 0;
    Params cur;
    Snapshot idle[2] {};
    Biquad leak;
    suprem::Tank tank;
};

// Suprem sold these as heads: the closed 2x12" of the time (Isophon / Celestion style cones), close-miked.
class SupremSpeaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 72.0, 0.8);
        f[1].setPeak (fs, 120.0, 0.9, 3.0);       // closed box
        f[2].setPeak (fs, 420.0, 0.9, -1.0);
        f[3].setPeak (fs, 1700.0, 1.2, 1.5);
        f[4].setPeak (fs, 2900.0, 1.6, 2.0);
        f[5].setLowPass (fs, 4900.0, 0.9);
        f[6].setLowPass (fs, 7500.0, 0.7);
        reset();
    }
    void reset() { for (auto& b : f) b.reset(); }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[7];
};

} // namespace decade
