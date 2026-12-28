// CrocoAmp.h - CR0C0 5: a British 5 W all-transistor practice combo in crocodile vinyl, with tremolo. Whole circuit,
// from the "Mercury 5 Tremolo" schematic.
//
//   two inputs    each its own VOLUME 100k -> 4k7, both into 10u
//   Q1 (2N2222A)  4k7 from a rail behind 2k7 / 47u; collector to base through 10k + 5k6. The point between the two is what
//                 the tremolo works on: a 2N3819 FET grounds it through 100u. FET open = the feedback is there and the
//                 stage gives little; FET shut to ground = no feedback for the signal, the stage's whole gain
//   TONE          100n and a 10k pot (|| 1n) from that collector to ground
//   Q2, Q3        2N3053 (330 / 750 on its collector) -> 2N3055, 1 ohm, class A at 400 mA, transformer, 3 ohm speaker.
//                 No feedback around them but the one that holds the current: 470 and 100u, back to Q1's base bias
//   tremolo       BC169, phase shift of 1u / 470n / 1u, SPEED 100k -> 10u, 39k -> DEPTH 47k -> the FET's gate, with a
//                 1N4148 that lets it go no higher than about half a volt. The footswitch grounds the DEPTH pot's top:
//                 without tremolo the amp is at its LOUDEST, the tremolo only ever takes away
//
// Q1, the FET and both power transistors are one network of seven nodes solved at once; the oscillator is another one,
// solved 4000 times a second. All of it settles by itself at the note's "400 mA with no signal".
//
// Not on the drawing, chosen here: 25 V supply with 8 ohm behind it (5 W out of 400 mA asks for it), guitar source 10k,
// log tapers for VOLUME and TONE, transistor gains, the FET's pinch-off (-3 V, 12 mA; they vary a lot from one to the next), the transformer
// (4.3 : 1, 0.15 H) and the speaker's impedance curve. The preset is set as the note says.
#pragma once
#include "CameranoAmp.h"

namespace decade
{
class CrocoAmp
{
public:
    struct Params
    {
        double vol1 = 0.5, vol2 = 0.0, tone = 0.5, speed = 0.5, depth = 0.5;     // travel 0..1
        double syncHz = 0.0;                       // above 0: the DAW's tempo sets the tremolo rate, not SPEED
        bool in1 = true, in2 = false;              // which jacks the guitar is plugged into
        bool tremolo = true;                       // the footswitch
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const Params keep = cur;
        s = State(); lfo = Lfo(); sw = cur.tremolo ? 1.0 : 0.0;
        buildLfo (0.5, 1.0); measure();                        // its own rate half way up, for SYNC
        buildLfo (speedNow(), cur.depth); for (int i = 0; i < 8000; ++i) stepLfo();
        cur.tremolo = false; sw = 0.0; buildInput();
        // the big capacitors would take seconds: they get there with long steps first
        for (double step = 1.0e-3; ; step *= 0.25)
        {
            const double to = std::max (step, 1.0 / fs);
            setStep (to);
            for (int i = 0; i < 1500; ++i) amp (0.0);
            s.iT = s.i1 = 0.0;
            if (to == 1.0 / fs) break;
        }
        for (int i = 0, n = (int) (0.1 * fs); i < n; ++i) amp (0.0);
        cur = keep; sw = cur.tremolo ? 1.0 : 0.0; buildInput(); idle = s;
        reset();
    }

    void reset() { s = idle; eye = 0.0; sw = cur.tremolo ? 1.0 : 0.0; buildInput(); }

    // call at block rate (about every 32 host samples)
    void setParams (const Params& p)
    {
        const Params o = cur; cur = p;
        if (fs <= 0.0) return;
        if (p.vol1 != o.vol1 || p.vol2 != o.vol2 || p.tone != o.tone || p.in1 != o.in1 || p.in2 != o.in2) buildInput();
        if (p.speed != o.speed || p.depth != o.depth || (p.syncHz > 0.0) != (o.syncHz > 0.0)) buildLfo (speedNow(), p.depth);
        scale = p.syncHz > 0.0 ? std::clamp (p.syncHz / free, 0.01, 6.0) : 1.0;
    }

    // hold the tremolo to a position in its cycle (0 = the loudest point): it runs a bit faster or slower until it is there
    void steerTremolo (double cycle)
    {
        const double d = cycle - phase();
        lean = std::clamp (3.0 * (d - std::round (d)), -0.5, 0.5);
    }

    void freeTremolo() { lean = 0.0; }

    // guitar volts in -> speaker volts out
    inline double process (double vin)
    {
        const double want = cur.tremolo ? 1.0 : 0.0;
        if (sw != want) sw = want > sw ? std::min (want, sw + 150.0 / fs) : std::max (want, sw - 150.0 / fs);
        lfo.t += scale * (1.0 + lean) * kLfoRate / fs;
        while (lfo.t >= 1.0) { lfo.t -= 1.0; stepLfo(); }
        gate = sw * (lfo.g0 + lfo.t * (lfo.g1 - lfo.g0));
        const double spk = amp (vin);
        eye = std::max (std::abs (spk) * (1.0 / 6.0), eye * (1.0 - 12.0 / fs));
        if (! std::isfinite (spk)) { reset(); return 0.0; }
        return spk;
    }

    struct Report { double b1, d, c1, e2, e3, c2, c3, vf, vr, B, gate, rate; };
    Report report() const { return { s.u[0], s.u[1], s.u[2], s.u[3], s.u[4], s.u[5], s.u[6], s.vf, s.vr, s.B, gate, free }; }
    double supply() const { return s.B; }
    double level() const { return eye; }                      // 1 = as far as the output stage goes
    double glow() const { return std::clamp (1.0 + gate * (1.0 / 3.0), 0.0, 1.0); }      // the tremolo's cycle: 1 loudest
    double freeRate() const { return free; }                  // of the oscillator with SPEED half way
    double phase() const { return std::fmod (lfo.count * free / kLfoRate - crest + 1.0, 1.0); }
    int worst = 0;                                            // most Newton steps a sample has needed

private:
    static constexpr double kLfoRate = 4000.0, Vt = 0.0259;
    static constexpr double kE = 25.0 + 0.43 * 8.0, kRs = 8.0;               // rectifier and mains transformer
    static constexpr double kTrim = 5.0e3;                                   // the preset
    static constexpr double kBeta = 1.3e-3, kVp = -3.0;                      // 2N3819
    static constexpr double n1 = 4.3, kLp = 0.15, kRw = 0.35, kRcore = 1200.0;
    static constexpr double kRe = 2.6, kLe = 0.16e-3, kRle = 6.0, kRr = 10.0, kCr = 670e-6, kLr = 4.2e-3;   // a 3 ohm 10", ~95 Hz

    struct State
    {
        double u[7] { 0.62, 0.0, 1.75, 1.1, 0.4, 14.0, 25.0 };               // Q1 base, FET drain, Q1 collector, Q2 emitter, Q3 emitter, Q2 collector, Q3 collector
        double be[3] { 0.62, 0.65, 0.63 }, bc[3] { -1.1, -12.0, -24.0 };
        double vIn = -0.62, vC = 0.9, vf = 0.38, vr = 16.0, B = 25.0, vBc = -1.1, vPi = 0.63;     // capacitors
        double vT = 1.75, iT = 0.0, v1 = 0.0, i1 = 0.0;                      // TONE's 100n and 1n
        double iLp = 0.42, iLe = 0.0, eLe = 0.0, vRes = 0.0, iLr = 0.0;
    } s, idle;

    double speedNow() const { return cur.syncHz > 0.0 ? 0.5 : cur.speed; }

    void setStep (double step)
    {
        h = step;
        const double ga = 1.0 / 10e3, gb = 1.0 / 5.6e3, gd = 100e-6 / h, S = ga + gb + gd;       // the star around the feedback's middle
        gab = ga * gb / S; gad = ga * gd / S; gbd = gb * gd / S; fromC = ga / S; fromB = gb / S; toD = gd / S; gD = gd;
        zLe = 1.0 / (1.0 / kRle + h / (2.0 * kLe)); zRes = 1.0 / (1.0 / kRr + kCr / h + h / kLr); gLoad = 1.0 / (kRe + kRw + zLe + zRes);
        gT = 2.0 * 100e-9 / h; g1n = 2.0 * 1e-9 / h;
        buildInput();
    }

    // everything ahead of the 10u as one source behind one resistance, and the TONE branch
    void buildInput()
    {
        const double r1 = 100e3 * std::max (1e-5, mahaffay::aTaper (std::clamp (cur.vol1, 0.0, 1.0))), r2 = 100e3 * std::max (1e-5, mahaffay::aTaper (std::clamp (cur.vol2, 0.0, 1.0)));
        const double a = 1.0 / (100e3 - r1 + 50.0), b = 1.0 / (100e3 - r2 + 50.0), g0 = 1.0 / 10e3, gs = 1.0 / 4.7e3;
        const double on1 = cur.in1 ? a : 0.0, on2 = cur.in2 ? b : 0.0;
        // 0 the guitar's jack, 1 / 2 the wipers, 3 where the two 4k7 meet; a second right side puts 1 A into node 3
        double A[4][6] { { g0 + on1 + on2, -on1, -on2, 0, g0, 0 }, { -on1, on1 + 1.0 / r1 + gs, 0, -gs, 0, 0 },
                         { -on2, 0, on2 + 1.0 / r2 + gs, -gs, 0, 0 }, { 0, -gs, -gs, 2.0 * gs, 0, 1 } };
        for (int i = 0; i < 4; ++i) for (int r = i + 1; r < 4; ++r) { const double f = A[r][i] / A[i][i]; for (int c = i; c < 6; ++c) A[r][c] -= f * A[i][c]; }
        inGain = A[3][4] / A[3][3]; inG = 1.0 / (A[3][5] / A[3][3] + h / 10e-6);
        // the pot is wired so that all of it in series is the bright end
        const double g = g1n + 1.0 / (10e3 * mahaffay::aTaper (std::clamp (cur.tone, 0.0, 1.0)) + 30.0);
        toneT = gT / (gT + g); toneG = g * toneT;
    }

    // ---- a transistor's currents and their slopes into the matrix; its junctions stay near their last value and go on along the tangent
    template <int b, int c, int e> inline double transistor (int k, double (&A)[7][8], const double* v, double Is, double bf)
    {
        const double crit = k == 2 ? 0.52 : 0.68;
        const double vbe = std::min (0.95, camerano::Bjt::limit (v[b] - v[e], s.be[k], crit)), vbc = std::min (0.95, camerano::Bjt::limit (v[b] - v[c], s.bc[k], crit));
        const double held = std::abs (vbe - v[b] + v[e]) + std::abs (vbc - v[b] + v[c]);
        s.be[k] = vbe; s.bc[k] = vbc;
        static constexpr double r = 0.25;
        const double x = vbe > -0.5 ? Is * std::exp (vbe * (1.0 / Vt)) : 0.0, y = vbc > -0.5 ? Is * std::exp (vbc * (1.0 / Vt)) : 0.0;
        const double gf = x * (1.0 / Vt) + 1e-12, gr = y * (1.0 / Vt) + 1e-12;
        const double iF = x - Is + gf * (v[b] - v[e] - vbe), iR = y - Is + gr * (v[b] - v[c] - vbc);
        const double iC = iF - iR * (1.0 + r), iB = iF / bf + iR * r, gbf = gf / bf, gbr = gr * r, gcr = gr * (1.0 + r);
        A[c][7] += iC; A[b][7] += iB; A[e][7] -= iC + iB;
        A[c][b] += gf - gcr; A[c][e] -= gf; A[c][c] += gcr;
        A[b][b] += gbf + gbr; A[b][e] -= gbf; A[b][c] -= gbr;
        A[e][b] -= gf - gcr + gbf + gbr; A[e][e] += gf + gbf; A[e][c] += gbr - gcr;
        return held;
    }

    inline double amp (double vin)
    {
        auto& u = s.u; double v[7]; for (int i = 0; i < 7; ++i) v[i] = u[i];
        const double Vs = vin * inGain + s.vIn, gM = 8e-12 / h, gP = 1.0e-6 / h;
        const double jT = gT * s.vT + s.iT, j1 = g1n * s.v1 + s.i1, toneJ = jT - toneT * (jT - j1);      // trapezoidal: i = g (v - v0) - i0
        const double hLe = zLe * (s.iLe + h / (2.0 * kLe) * s.eLe), hRes = zRes * (kCr / h * s.vRes - s.iLr);
        const double gL = gLoad / (n1 * n1) + 1.0 / kRcore + h / kLp, jL = s.iLp - gLoad * (hRes - hLe) / n1;
        const double c2s = s.B * (750.0 / 1080.0); static constexpr double g2 = 1080.0 / (330.0 * 750.0), g47 = 1.0 / 470.0;
        for (int it = 0; it < 40; ++it)
        {
            worst = std::max (worst, it + 1);
            double A[7][8] {};
            const double dd = v[1] + s.vC;
            // Q1's base
            A[0][0] = inG + gab + gbd + 1.0 / kTrim + gM; A[0][1] = -gbd; A[0][2] = -gab - gM;
            A[0][7] = (v[0] - Vs) * inG + (v[0] - v[2]) * gab + (v[0] - dd) * gbd + (v[0] - s.vf) / kTrim + (v[0] - v[2] - s.vBc) * gM;
            // the FET
            {
                const double a = std::max (0.0, gate - kVp), b = std::max (0.0, gate - v[1] - kVp);
                A[1][1] = gbd + gad + 1e-7 + 2.0 * kBeta * b; A[1][0] = -gbd; A[1][2] = -gad;
                A[1][7] = (dd - v[0]) * gbd + (dd - v[2]) * gad + v[1] * 1e-7 + kBeta * (a * a - b * b);
            }
            // Q1's collector, TONE
            A[2][2] = 1.0 / 4.7e3 + gab + gad + toneG + gM; A[2][0] = -gab - gM; A[2][1] = -gad;
            A[2][7] = (v[2] - s.vr) / 4.7e3 + (v[2] - v[0]) * gab + (v[2] - dd) * gad + v[2] * toneG - toneJ - (v[0] - v[2] - s.vBc) * gM;
            // the emitters
            { const double i = (v[3] - v[4]) * g47 + (v[3] - v[4] - s.vPi) * gP; A[3][3] = g47 + gP; A[3][4] = -g47 - gP; A[4][3] = -g47 - gP; A[4][4] = 1.0 + 2.0 * g47 + gP; A[3][7] = i; A[4][7] = v[4] + (v[4] - s.vf) * g47 - i; }
            A[5][5] = g2; A[5][7] = (v[5] - c2s) * g2;
            // the transformer
            A[6][6] = gL; A[6][7] = -(s.B - v[6]) * gL - jL;
            const double held = transistor<0, 2, 0> (A, v) + transistor<2, 5, 3> (1, A, v, 5.0e-14, 100.0) + transistor<3, 6, 4> (2, A, v, 1.0e-11, 60.0);

            for (int a = 0; a < 7; ++a)
            {
                int p = a; for (int r = a + 1; r < 7; ++r) if (std::abs (A[r][a]) > std::abs (A[p][a])) p = r;
                if (p != a) for (int c = a; c < 8; ++c) std::swap (A[a][c], A[p][c]);
                const double q = 1.0 / A[a][a];
                for (int r = a + 1; r < 7; ++r) if (A[r][a] != 0.0) { const double f = A[r][a] * q; for (int c = a + 1; c < 8; ++c) A[r][c] -= f * A[a][c]; }
            }
            double big = held;
            for (int a = 6; a >= 0; --a)
            {
                double x = A[a][7]; for (int c = a + 1; c < 7; ++c) x -= A[a][c] * u7[c];
                u7[a] = x / A[a][a];
            }
            for (int i = 0; i < 7; ++i) { v[i] -= u7[i]; big = std::max (big, std::abs (u7[i]) * kWeight[i]); }
            if (big < 3.0e-6) break;
        }
        // ---- the capacitors move on
        for (int i = 0; i < 7; ++i) u[i] = v[i];
        s.vIn += (v[0] - Vs) * inG * h / 10e-6;
        { const double dd = v[1] + s.vC, m = fromC * v[2] + fromB * v[0] + toD * dd; s.vC += (m - dd) * gD * h / 100e-6; }
        s.vBc = v[0] - v[2]; s.vPi = v[3] - v[4];
        {
            const double t = (gT * v[2] - jT + j1) * toneT / gT;
            const double a = gT * (v[2] - t) - jT, b = g1n * (t - s.v1) - s.i1;
            s.vT = v[2] - t; s.iT = a; s.v1 = t; s.i1 = b;
        }
        s.vf += h / 100e-6 * ((v[0] - s.vf) / kTrim + (v[4] - s.vf) / 470.0 - s.vf / 10e3);
        s.vr += h / 47e-6 * ((s.B - s.vr) / 2.7e3 - (s.vr - v[2]) / 4.7e3);
        const double vp = s.B - v[6], is = (vp / n1 - hRes + hLe) * gLoad;
        s.iLp += h / kLp * vp;
        const double eLe = is * zLe - hLe, eRes = is * zRes + hRes;
        s.iLe += h / (2.0 * kLe) * (eLe + s.eLe); s.eLe = eLe;
        s.vRes = eRes; s.iLr += h / kLr * eRes;
        s.B += h / 1000e-6 * (std::max (0.0, kE - s.B) / kRs - s.iLp - is / n1 - vp / kRcore - (s.B - v[5]) / 330.0 - (s.B - s.vr) / 2.7e3);
        return is * kRe + eLe + eRes;
    }
    template <int b, int c, int> inline double transistor (double (&A)[7][8], const double* v)        // Q1: its emitter is the ground
    {
        const double vbe = std::min (0.95, camerano::Bjt::limit (v[b], s.be[0], 0.68)), vbc = std::min (0.95, camerano::Bjt::limit (v[b] - v[c], s.bc[0], 0.68));
        const double held = std::abs (vbe - v[b]) + std::abs (vbc - v[b] + v[c]);
        s.be[0] = vbe; s.bc[0] = vbc;
        static constexpr double Is = 1.4e-14, bf = 200.0, r = 0.25;
        const double x = vbe > -0.5 ? Is * std::exp (vbe * (1.0 / Vt)) : 0.0, y = vbc > -0.5 ? Is * std::exp (vbc * (1.0 / Vt)) : 0.0;
        const double gf = x * (1.0 / Vt) + 1e-12, gr = y * (1.0 / Vt) + 1e-12, iF = x + gf * (v[b] - vbe), iR = y + gr * (v[b] - v[c] - vbc);
        A[c][7] += iF - iR * (1.0 + r); A[b][7] += iF / bf + iR * r;
        A[c][b] += gf - gr * (1.0 + r); A[c][c] += gr * (1.0 + r); A[b][b] += gf / bf + gr * r; A[b][c] -= gr * r;
        return held;
    }

    // ---- the oscillator. 0 base, 1 collector, 2 emitter, 3 / 4 between the phase shift's capacitors, 5 its rail, 6 after 10u, 7 DEPTH's top, 8 the gate
    struct Lfo
    {
        double q[6] {}, t = 0.0, g0 = 0.0, g1 = 0.0, diode = 0.0, mean = 7.0, last = 0.0, count = 0.0;
        camerano::Bjt tr { 1.0e-14, 400.0 };
    } lfo;
    void buildLfo (double speed, double depth)
    {
        auto& n = osc; n.clear();
        const double w = std::clamp (depth, 0.0, 1.0);
        n.res (5, 0, 180e3); n.res (0, -1, 47e3); n.res (5, 1, 10e3); n.res (2, -1, 3.9e3); n.res (5, 3, 6.8e3);
        n.res (5, 4, 10e3 + 100e3 * (1.0 - std::clamp (speed, 0.0, 1.0))); n.res (5, -1, 22e3);
        n.res (6, 7, 39e3); n.res (7, 8, 47e3 * (1.0 - w)); n.res (8, -1, 47e3 * w);
        const typename std::remove_reference_t<decltype (n)>::Cap c[6] { { 1, 3, 1e-6 }, { 3, 4, 470e-9 }, { 4, 0, 1e-6 }, { 2, -1, 100e-6 }, { 5, -1, 47e-6 }, { 1, 6, 10e-6 } };
        n.build (c, { 0, 1, 2, 5, 8 }, { -1, -1, -1, -1, -1 }, { 0, 1, 2, 8 }, 1.0 / kLfoRate);
    }
    inline void stepLfo()
    {
        auto& n = osc;
        n.open (lfo.q); n.j[3] = 25.0 / 22e3; n.j[4] = -lfo.diode;
        lfo.tr.solve (n);
        const double vg = n.seen (3, 4), Z = n.D[3][4]; double g = std::min (vg, 0.5);
        for (int i = 0; i < 20; ++i) { const double e = 2.5e-9 * std::exp (g * (1.0 / 0.0453)), d = (g - vg + Z * (e - 2.5e-9)) / (1.0 + Z * e / 0.0453); g -= std::clamp (d, -0.2, 0.05); if (std::abs (d) < 1e-6) break; }
        lfo.diode = (vg - g) / std::max (Z, 1.0); n.j[4] = -lfo.diode;
        const double c = n.out (1); n.advance (lfo.q);
        lfo.g0 = lfo.g1; lfo.g1 = g;
        lfo.mean += (c - lfo.mean) * (0.5 / kLfoRate); lfo.count += 1.0;
        if (c >= lfo.mean && lfo.last < 0.0 && lfo.count > 0.02 * kLfoRate) lfo.count = 0.0;
        lfo.last = c - lfo.mean;
    }
    void measure()
    {
        for (int i = 0; i < 24000; ++i) stepLfo();
        while (lfo.count != 0.0) stepLfo();
        int n = 0, top = 0, turns = 0; double high = -99.0;
        while (turns < 20 && n < 60000) { stepLfo(); ++n; if (turns == 0 && lfo.last + lfo.mean > high) { high = lfo.last + lfo.mean; top = n; } if (lfo.count == 0.0) ++turns; }
        free = turns * kLfoRate / n; crest = top * free / kLfoRate;
    }

    sportsman::Net<9, 6, 5, 4> osc;
    static constexpr double kWeight[7] { 1.0, 0.2, 0.3, 0.3, 0.3, 0.02, 0.02 };       // how exact each node has to be
    Params cur;
    double fs = 0.0, h = 1.0 / 96000.0, gate = 0.0, sw = 1.0, scale = 1.0, lean = 0.0, free = 7.0, crest = 0.25, eye = 0.0;
    double gab = 0, gad = 0, gbd = 0, gD = 0, fromC = 0, fromB = 0, toD = 0, zLe = 0, zRes = 0, gLoad = 0, gT = 0, g1n = 0, inGain = 0, inG = 0, toneT = 0, toneG = 0;
    double u7[7] {};
};
} // namespace decade
