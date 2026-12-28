// EchoNg4.h - Echolette NG 4: the gold valve tape echo of 1959, from its schematic (11.3.59).
//
//   input    5n / 10M grid leak -> EF86 (200k plate, 1M screen, cathode to ground) -> 1M level trimmer -> 200k
//   record   -> ECC81 (50k plate, 1k // 10u) -> 10k, 500p -> three 1M pots on the front, ONE PER RECORD HEAD -> 1M trimmers
//   original the same plate -> 1M trimmer -> 200k -> ECC81 cathode follower -> output
//   playback one head -> 10k, 1n -> EF86 -> REVERB CONTROL 1M -> 500k with 10n to ground: that pair undoes the head's rise
//            with frequency -> ECC81 pair (50k plates, feedback 5n + 200k + 200k with 500p) -> 25n
//            -> 100k, TONE 500k in series with 10n -> 300k -> cathode follower
//            -> trimmer, DURATION 1M with 500p -> 500k -> grid of the record valve
//   REVERB CONTROL sits ahead of DURATION: turned down, there are fewer repeats too, as on the machine.
//
// Tape speeds (22 / 44 cm/s) and echo times (76, 228, 380 / 38, 114, 190 ms) are those of the Hans Ohms archive at
// bandecho.de; the head distances follow from them. Not in the papers, chosen here: supply voltages (from the currents), the
// trimmers' positions (1 V out, as the archive gives), head inductance and losses, saturation, wow, hiss, WEAR.
// The ECC81 pair as drawn favours what is above 400 Hz by 10 dB; the archive's echo is flat (50 - 12000 Hz), so heads and tape
// are given the opposite slope (kLow).
#pragma once
#include "EchoSuper.h"

namespace decade
{
namespace echong4
{
    static constexpr city::TubeModel ECC81 { 60.0, 1.35, 460.0, 300.0, 300.0 };

    template <int A> inline void valve (const double* u, double* i, double (&d)[A][A], int p, int k, double vg)
    {   // grid known, cathode at an active node
        double gm, gp; const double I = mahaffay::korenD (ECC81, vg - u[k], u[p] - u[k], gm, gp);
        i[p] += I; i[k] -= I; d[p][p] += gp; d[p][k] -= gm + gp; d[k][p] -= gp; d[k][k] += gm + gp;
    }

    // a stage without memory as a table: grid volts -> plate volts around rest
    struct Table
    {
        static constexpr int kN = 2048;
        std::vector<float> t; double lo = -1.0, k = 1.0, rest = 0.0;
        template <typename F> void make (double from, double to, F&& plate)
        {
            lo = from; k = (kN - 1) / (to - from); t.resize (kN); rest = plate (0.0);
            for (int i = 0; i < kN; ++i) t[(size_t) i] = (float) (plate (from + i / k) - rest);
        }
        inline double operator() (double x) const
        {
            const double p = std::clamp ((x - lo) * k, 0.0, kN - 1.001); const int i = (int) p; const double f = p - i;
            return t[(size_t) i] + f * (t[(size_t) i + 1] - t[(size_t) i]);
        }
    };
    template <typename F> inline double root (double a, double b, F&& f) { for (int i = 0; i < 60; ++i) { const double m = 0.5 * (a + b); (f (m) > 0.0 ? b : a) = m; } return 0.5 * (a + b); }

    // EF86 with its screen held by 0.1u: fitted to the data sheet (3 mA, 2 mA/V at 250 / 140 / -2 V)
    inline double ef86 (double vg, double vs, double vp)
    {
        const double e = vs / 38.0 + vg;
        return e <= 0.0 || vp <= 0.0 ? 0.0 : 1.52e-3 * std::pow (e, 1.3) * std::atan (vp / 10.0) / 1.5707963;
    }
}

class EchoNg4
{
public:
    struct Params
    {
        double head[3] { 0.7, 0.0, 0.0 };                        // the pots 1, 2, 3
        double strength = 0.6, duration = 0.4, echoTone = 1.0;   // echoTone: 1 = open
        double input = 0.5;                                      // the trimmer behind the EF86
        bool fast = true, motor = true, echo = true;             // keys 2 / 1; echo off = key 0
        double stretch = 1.0, wow = 0.3, wear = 0.2, hiss = 0.2, dry = 1.0; bool magnetic = false;      // which tape: tape::Oxide
        bool stereo = false;
    };
    static constexpr double kSlow = 22.0, kFast = 44.0, kMaxSeconds = 4.0;
    static double headCm (int k) { return 22.0 * (0.076 + 0.152 * k); }
    static double echoMs (int k, bool fast, double stretch = 1.0) { return 1000.0 * stretch * headCm (k) / (fast ? kFast : kSlow); }

    void prepare (double sampleRate)
    {
        using namespace echong4;
        fs = sampleRate; h = 1.0 / fs; deck.prepare (fs);
        // EF86 at rest: grid leak bias, screen fed through 1M
        vs = root (5.0, kB3, [&] (double s) { const double p = root (0.0, kB3, [&] (double v) { return ef86 (kLeak, s, v) - (kB3 - v) / 200e3; }); return s - kB3 + 1e6 * 0.2 * ef86 (kLeak, s, p); });
        vpIn = root (0.0, kB3, [&] (double v) { return ef86 (kLeak, vs, v) - (kB3 - v) / 200e3; });
        ef.make (-3.0, 1.5, [&] (double x) { return root (0.0, 400.0, [&] (double v) { return ef86 (kLeak + x, vs, v) - (vpIn > 0 ? (kB3 - vpIn) / 200e3 : 0.0) - (vpIn - v) / 167e3; }); });
        // ECC81 with a bypassed cathode: record valve and the last playback valve; grid current through what feeds the grid
        auto triode = [&] (Table& t, double Rk, double load, double Rg, double range, double& vk, double& vp)
        {
            double a, b;
            const double I = root (0.0, 0.02, [&] (double i) { return i - mahaffay::korenD (ECC81, -i * Rk, kB2 - i * (50e3 + Rk), a, b); });
            vk = I * Rk; const double vp0 = kB2 - I * 50e3, vk0 = vk; vp = vp0; const double RL = 50e3 * load / (50e3 + load);
            t.make (-range, range, [&, vp0, vk0, I, RL, Rg] (double x)
            {
                const double vg = root (-range - 1.0, range + 1.0, [&] (double g) { double d; return g + Rg * mahaffay::gridD (g - vk0, d) - x; });
                return root (0.0, 500.0, [&] (double v) { double c, e; return mahaffay::korenD (ECC81, vg - vk0, v - vk0, c, e) - I - (vp0 - v) / RL; });
            });
        };
        triode (rec, 1000.0, 200e3, 85e3, 20.0, vkRec, vpRec);
        triode (last, 2000.0, 90e3, 40e3, 25.0, vkLast, vpLast);
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            for (int k = 0; k < 3; ++k) { s.tape[k].prepare (kMaxSeconds, fs); s.oxide[k].prepare (fs); }
            s.noise.s = c ? 0x59B1u : 0x59A7u;
            s.hpIn.setLowPass (fs, 3.2); s.hpRec.setLowPass (fs, 7.0); s.hpPl.setLowPass (fs, 20.0); s.hpEf.setLowPass (fs, 6.0); s.hpLast.setLowPass (fs, 6.4); s.cRec.setLowPass (fs, 34000.0); s.hpDry.setLowPass (fs, 20.0); s.low.setLowPass (fs, 330.0);
            s.ring.setLowPass (fs, 11500.0, 1.25);               // 0.2 H of head against 1n and 10k
            pairNet (s);
        }
        first = true; wearNow = -1.0; set (par);
        settle (ch[0]); ch[1].pair0 = ch[0].pair0;
        reset();
    }
    void reset()
    {
        deck.reset (par.fast ? kFast : kSlow, par.motor, par.stretch); meter = 0.0; gEcho = par.echo ? 1.0 : 0.0;
        for (int k = 0; k < 3; ++k) gHead[k] = pot (k);
        setLoss();
        for (auto& s : ch)
        {
            s.pair.set (s.pair0); s.tone.guess ({}); s.fb = s.x1 = s.last1 = 0.0;
            for (int k = 0; k < 3; ++k) { s.tape[k].reset(); s.oxide[k].reset(); s.p[k] = 0; }
            for (auto* o : { &s.hpIn, &s.hpRec, &s.hpPl, &s.hpLast, &s.hpDry, &s.hpEf, &s.cRec, &s.lpFb, &s.integ, &s.l1, &s.low }) o->reset();
            s.ring.reset(); s.loss.reset(); s.wearLp.reset();
        }
    }

    // call every 32 samples or so
    void set (const Params& p)
    {
        par = p;
        const std::array<double, 3> k { std::clamp (p.strength, 0.0, 1.0), std::clamp (p.duration, 0.0, 1.0), std::clamp (p.echoTone, 0.0, 1.0) };
        auto moved = [&] (int i) { return first || std::abs (k[(size_t) i] - at[(size_t) i]) > 1e-4; };
        if (moved (0)) for (auto& s : ch) s.integ.setLowPass (fs, 1.0 / (2.0 * kPi * (500e3 + 1e6 * k[0] * (1.0 - k[0])) * 10e-9));
        if (moved (1))
        {   // trimmer, 1M pot, wiper into 500k // (500k + the grid); 500p there darkens the repeats
            const double up = kTrim + 1e6 * (1.0 - k[1]) + 1.0, dn = 1.0 / (1.0 / (1e6 * k[1] + 1.0) + 1.0 / 500e3 + 1.0 / 583e3);
            gFb = dn / (up + dn); const double R = up * dn / (up + dn);
            for (auto& s : ch) s.lpFb.setLowPass (fs, std::min (0.4 * fs, 1.0 / (2.0 * kPi * std::max (R, 1e3) * 500e-12)));
        }
        if (moved (2)) for (auto& s : ch)
        {   // 0 between 100k and 300k, 1 the cathode follower's grid, 2 the pot under the 10n
            auto& n = s.tone; n.begin (h); n.nc = 0; n.active[0] = 1;
            n.res (0, -1, 100e3); n.res (0, 1, 300e3); n.res (1, -1, 200e3); n.res (1, -1, 5e6); n.res (2, -1, 500e3 * k[2] * k[2] + 100.0); n.cap (0, 2, 10e-9); n.build();
        }
        first = false; at = k;
        if (std::abs (p.wear - wearNow) > 1e-3) { wearNow = p.wear; for (auto& s : ch) s.wearLp.setLowPass (fs, 20000.0 * std::pow (0.14, p.wear), 0.6); }
        if (std::abs (deck.cms - lossAt) > 0.2) setLoss();
    }

    // volts at input 1 -> volts at pin 3 of the output
    inline void process (const double (&in)[2], double (&out)[2])
    {
        if (deck.step (par.fast ? kFast : kSlow, par.motor, par.stretch, par.wow, par.wear)) for (auto& s : ch) for (int k = 0; k < 3; ++k) { s.tape[k].reset(); s.p[k] = 0; }
        for (int k = 0; k < 3; ++k) gHead[k] += (pot (k) - gHead[k]) * 200.0 / fs;
        gEcho += ((par.echo ? 1.0 : 0.0) - gEcho) * 200.0 / fs;
        const double dp = deck.dropout (par.wear); const int n = par.stereo ? 2 : 1;
        for (int c = 0; c < n; ++c) out[c] = side (ch[c], in[c], dp);
        if (n == 1) out[1] = out[0];
    }
    double recordLevel() const { return meter / kOxide; }        // 1 = the oxide's limit
    double tapeSpeed() const { return deck.speed; }

    struct Idle { double vs, efPlate, recPlate, recK, pA, kA, pB, kB; };
    Idle idle() const { return { vs, vpIn, vpRec, vkRec, ch[0].pair0.v[0], ch[0].pair0.v[1], vpLast, vkLast }; }
    double vEf = 0, vRec = 0, vHead = 0, vK = 0;                 // for the tests

private:
    static constexpr double kB2 = 200.0, kB3 = 180.0, kLeak = -0.55;      // 1M's worth of volts lost in the 10k and 20k of the supply
    static constexpr double kTrim = 450e3, kOxide = 18.0, kDry = 0.17;    // trimmers: DURATION; 1 V out for 10 V at the record plate
    static constexpr double kLow = 3.2;                                   // weight of the long waves
    static constexpr double kHead = 0.00022;                              // plate volts of the playback EF86 per volt recorded, at 1 kHz

    struct Side
    {
        suprem::Net<6, 2, 6> pair; suprem::Net<6, 2, 6>::State pair0 {};
        suprem::Net<3, 1, 1> tone;
        echosuper::Tape tape[3]; int64_t p[3] {}; tape::Oxide oxide[3]; tape::Noise noise;
        OnePole hpIn, hpRec, hpPl, hpLast, hpDry, hpEf, cRec, lpFb, integ, l1, low;
        Biquad ring, loss, wearLp;
        double fb = 0.0, x1 = 0.0, last1 = 0.0;
    };

    // a 1M pot into its 1M trimmer
    double pot (int k) const { const double a = std::clamp (par.head[k], 0.0, 1.0); return a / (1.0 + a * (1.0 - a)); }
    void pairNet (Side& s)
    {   // 0 plate, 1 cathode of the first valve; 2 the second's plate (driven); 3, 4 the feedback's 5n, 500p; 5 the second's grid
        auto& n = s.pair; n.begin (h); n.nc = 0; n.active[0] = 0; n.active[1] = 1;
        n.res (0, -1, 50e3); n.res (1, -1, 2e3); n.res (2, -1, 100.0); n.res (3, 4, 200e3); n.res (4, 1, 200e3); n.res (5, -1, 1e6);
        n.cap (1, -1, 0.5e-6); n.cap (2, 3, 5e-9); n.cap (4, -1, 500e-12); n.cap (0, 5, 25e-9);
        n.build();
    }
    inline double pairAmp (Side& s, double g, double plateB)
    {
        auto& n = s.pair; n.start(); n.J[0] = kB2 / 50e3; n.J[2] = plateB / 100.0;
        n.solve ([g] (const double* u, double* i, double (&d)[2][2]) { echong4::valve<2> (u, i, d, 0, 1, g); });
        return n.v[5];
    }
    void settle (Side& s)
    {
        s.pair.guess ({ 120.0, 2.0, 0, 0, 0, 0 });
        for (int i = 0; i < (int) (0.5 * fs); ++i) pairAmp (s, 0.0, 0.0);
        s.pair0 = s.pair.get(); s.last1 = 0.0;
    }
    void setLoss()
    {
        lossAt = deck.cms; const double r = std::max (0.2, deck.cms / kFast);
        for (auto& s : ch) { s.l1.setLowPass (fs, std::min (0.4 * fs, 9000.0 * r)); s.loss.setLowPass (fs, std::min (17000.0 * r, 0.4 * fs), 0.75); }
    }

    inline double side (Side& s, double x, double dp)
    {
        // EF86: the grid clamps what is above it and the 5n remembers it for 50 ms
        double g = x - s.hpIn.y; const double over = std::max (0.0, g - 0.35);
        s.hpIn.lowPass (x); s.hpIn.y += over * 0.004; g -= 0.8 * over;
        const double a = s.hpEf.highPass (ef (g)); vEf = a;
        // the record valve's grid: 200k from the level trimmer, 500k from DURATION, 200k to ground
        const double vg = (a * echomini::logPot (par.input) / 200e3 + s.fb * gEcho / 500e3) / 12e-6;
        const double pl = s.cRec.lowPass (s.hpRec.highPass (rec (vg))); vRec = pl;
        meter = std::max (meter * (1.0 - 6.0 / fs), std::abs (pl) * std::max ({ gHead[0], gHead[1], gHead[2] }));
        double v = 0.0;
        if (deck.speed > 0.0)
        {
            const double lim = kOxide / (1.0 + 0.8 * par.wear);
            double keep = 1.0;
            for (int k = 0; k < 3; ++k)                          // 3 writes first; 2 and 1 wipe part of it
            {
                s.tape[k].record (gHead[k] > 1e-4 ? s.oxide[k].process (pl * gHead[k] * gEcho / lim, par.magnetic) * lim : 0.0, deck.S);
                v += keep * s.tape[k].play (deck.S - deck.stretch * headCm (k), s.p[k]);
                keep *= 1.0 - 0.35 * std::min (1.0, 2.0 * gHead[k]);
            }
            v *= dp * std::min (1.0, deck.speed / kSlow);
        }
        v = s.loss.process (s.l1.lowPass (v));
        v += kLow * s.low.lowPass (v);                           // long waves: see the header
        if (par.wear > 1e-3) v = s.wearLp.process (v);
        // the head gives the rate of change; the noise of the tape and the EF86 comes in there
        double e = (v - s.x1) * fs / (2.0 * kPi * 1000.0); s.x1 = v; vHead = e;
        e = s.ring.process (e + s.noise.next() * par.hiss * par.hiss * 1.1 * (deck.speed > 0.0 ? 1.0 : 0.4)) * kHead * 200.0;
        const double ef2 = echomini::rails (-s.hpPl.highPass (e), 90.0, 30.0) * std::clamp (par.strength, 0.0, 1.0);
        const double g5 = s.integ.lowPass (ef2);
        const double p5 = pairAmp (s, g5, s.last1);
        s.last1 = last (p5);
        const double k = s.hpLast.highPass (s.last1) * 0.72; vK = k;   // its load: 100k, DURATION
        s.fb = s.lpFb.lowPass (k * gFb);

        auto& n = s.tone; n.start(); n.J[0] = k * gEcho / 100e3; n.J[1] = par.dry * s.hpDry.highPass (pl) * kDry / 200e3;
        n.solve ([] (const double*, double*, double (&)[1][1]) {});
        return n.v[1] * 0.93;
    }

    Params par;
    std::array<double, 3> at {};
    bool first = true;
    double fs = 96000.0, h = 1.0 / 96000.0, wearNow = -1.0, lossAt = 0.0, meter = 0.0, gFb = 0.0, gEcho = 1.0, gHead[3] {};
    double vs = 0, vpIn = 0, vkRec = 0, vpRec = 0, vkLast = 0, vpLast = 0;
    echong4::Table ef, rec, last;
    echosuper::Deck deck;
    Side ch[2];
};

} // namespace decade
