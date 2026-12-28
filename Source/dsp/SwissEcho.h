// SwissEcho.h - a Swiss valve tape echo of 1963 (type 463: two ECC83, two ECC85, an EM84), from its schematic and its manual.
//
//   input    pot 100k, 470k (its neighbour's 470k and 390k to ground) -> ECC83 (220k plate, 1k5 // 47n: treble lift) -> 0.1u
//            -> a bus the two input valves share
//   record   bus -> MODULATION 500k log -> 470k; repeats through 330k; 330k to ground -> ECC83 (220k, 1k5) -> 22n, 470k
//            -> ECC83 (330k // 470p, 4k7 // 10n: treble lift) -> 47n -> 100k to each record head that is switched in
//   eye      the same plate -> 68k, 10n -> diode -> EM84
//   playback one of two heads (the fourth key), 68k -> 47n -> ECC85 (cathode to ground, 10M; 220k plate; TONE: 47n into a 1M pot)
//            -> 68k, 10n + 4k7: the tape's equalisation -> 10n, 1M -> ECC85 (220k plate, 4k7)
//            -> plate: 22n -> VOLUME 500k log -> 100k -> output        -> cathode: 10n -> DURATION 500k log -> 330k -> the record valve
//   output   220k from the bus, 100k from VOLUME, 100k to ground
//   The printed plate voltages come out within a few volts (tests/test_swissecho.cpp).
//
// The heads. The manual draws the deck to scale (the case is 350 mm wide): the last record head sits 41.5 mm before playback head A, the
// other two at 83 and 100.5 mm; B comes 17 mm after A. And 50 m of tape last four minutes and a half: 19 cm/s. Hence 218, 437 and 528 ms
// at A, 90 more at B. Taking the first of the six in the drawing for the eraser is a reading of it, not something it says.
//
// Not in the papers, chosen here: the input pots (full up, as the manual asks), the heads' losses and level, how much of what is on the
// tape a later record head wipes, saturation, wow, hiss, WEAR. The speed knob is an addition.
#pragma once
#include "EchoSuper.h"

namespace decade
{
class SwissEcho
{
public:
    struct Params
    {
        double modulation = 0.5, strength = 0.6, duration = 0.4, tone = 1.0;      // tone: 1 = open
        bool head[3] { true, false, false }, playB = false;                        // the keys: 1 is the shortest echo
        double stretch = 1.0;                                                     // of the tape's way: speed, SYNC, long tape
        bool motor = true, pedal = true;                                          // pedal: false = the footswitch, no echo
        double wow = 0.3, wear = 0.2, hiss = 0.2, dry = 1.0; bool magnetic = false;      // which tape: tape::Oxide
        bool stereo = false;                                                      // two machines side by side
    };
    static constexpr double kSpeed = 19.0, kHead[3] { 4.15, 8.30, 10.05 }, kNext = 1.71, kMaxSeconds = 4.0;
    static double timeMs (int head, bool b) { return (kHead[head] + (b ? kNext : 0.0)) / kSpeed * 1000.0; }

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs; deck.prepare (fs);
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c]; s.tape.prepare (kMaxSeconds, fs); s.oxide.prepare (fs); s.noise.s = c ? 0x4631u : 0x4637u;
            s.l1.setLowPass (fs, 2400.0); s.loss.setLowPass (fs, std::min (11000.0, 0.4 * fs), 0.72); s.ring.setLowPass (fs, std::min (14000.0, 0.4 * fs), 0.8); s.hpHead.setLowPass (fs, 9.0);
            inputNet (s); driveNet (s); headNet (s, 1);
        }
        first = true; wearNow = -1.0; set (par); settle (ch[0]); auto& a = ch[0]; auto& b = ch[1];
        b.in0 = a.in0; b.drive0 = a.drive0; b.head0 = a.head0; b.play0 = a.play0; reset();
    }
    void reset()
    {
        deck.reset (kSpeed, par.motor, stretch()); meter = 0.0; gPedal = par.pedal ? 1.0 : 0.0; gDry = par.dry; where = par.playB ? 1.0 : 0.0; for (int k = 0; k < 3; ++k) gHead[k] = wantHead (k);
        for (auto& s : ch)
        {
            s.in.set (s.in0); s.drive.set (s.drive0); s.head.set (s.head0); s.play.set (s.play0); s.tape.reset(); s.oxide.reset(); for (auto& p : s.p) p = 0; s.fb = s.x1 = 0.0; s.vk2 = s.head0.v[1]; s.bias = s.play0.v[5];
            s.l1.reset(); s.loss.reset(); s.ring.reset(); s.wearLp.reset(); s.hpHead.reset(); s.hpFb.reset();
        }
    }

    // call every 32 samples or so
    void set (const Params& p)
    {
        const int heads = std::max (1, (int) p.head[0] + (int) p.head[1] + (int) p.head[2]); par = p;
        const double m = echomini::logPot (p.modulation), t = echomini::logPot (p.tone);
        rMod = 470e3 + 500e3 * m * (1.0 - m); gMod = m;
        const double d = echomini::logPot (p.duration), low = 500e3 * d + 20.0; rFb = 330e3 + 500e3 * (1.0 - d);
        for (auto& s : ch) s.hpFb.setLowPass (fs, 1.0 / (2.0 * kPi * (low * rFb / (low + rFb) + 700.0) * 10e-9));
        const double v = echomini::logPot (p.strength); gVol = v; rVol = 100e3 + 500e3 * v * (1.0 - v);
        if (first || std::abs (t - toneNow) > 1e-5) { toneNow = t; for (auto& s : ch) playNet (s, t); }
        if (first || heads != headsNow) { headsNow = heads; for (auto& s : ch) headNet (s, heads); }
        first = false;
        if (std::abs (p.wear - wearNow) > 1e-3) { wearNow = p.wear; for (auto& s : ch) s.wearLp.setLowPass (fs, std::min (0.4 * fs, 20000.0 * std::pow (0.14, p.wear)), 0.6); }
    }

    // volts at the input -> volts at the output jack
    inline void process (const double (&in)[2], double (&out)[2])
    {
        if (deck.step (kSpeed, par.motor, stretch(), par.wow, par.wear)) for (auto& s : ch) { s.tape.reset(); for (auto& p : s.p) p = 0; }
        const double g = 200.0 / fs; gPedal += ((par.pedal ? 1.0 : 0.0) - gPedal) * g; gDry += (par.dry - gDry) * g; where += ((par.playB ? 1.0 : 0.0) - where) * g; for (int k = 0; k < 3; ++k) gHead[k] += (wantHead (k) - gHead[k]) * g;
        const double dp = deck.dropout (par.wear); const int n = par.stereo ? 2 : 1;
        for (int c = 0; c < n; ++c) out[c] = side (ch[c], in[c], dp);
        if (n == 1) out[1] = out[0];
    }
    double recordLevel() const { return meter / kEyeShut; }       // 1 = the two bars of the eye touch
    double tapeSpeed() const { return deck.speed; }

    struct Idle { double p1, k1, p2, k2, p3, k3, p4, p5, k5; };
    Idle idle() const { const auto& s = ch[0]; return { s.in0.v[1], s.in0.v[2], s.drive0.v[1], s.drive0.v[2], s.head0.v[0], s.head0.v[1], s.play0.v[0], s.play0.v[4], s.play0.v[5] }; }
    double vBus = 0, vHead = 0, vGrid = 0, vPlay = 0;            // for the tests

private:
    static constexpr double kB = 230.0;                          // "+2"
    static constexpr double kContact = 1.30;                     // what the grid behind 10M leaks itself to: gives the printed 90 V
    static constexpr double kOxide = 40.0, kEyeShut = 15.0;      // volts ahead of the record heads' 100k
    static constexpr double kLevel = 0.00105;                    // grid volts of the first ECC85 per volt recorded, at 1 kHz
    static constexpr double kWipe = 0.72;                        // what a later record head leaves of an earlier echo

    struct Side
    {
        suprem::Net<4, 3, 2> in; suprem::Net<4, 3, 2>::State in0 {};
        suprem::Net<4, 4, 1> drive; suprem::Net<4, 4, 1>::State drive0 {};
        suprem::Net<3, 2, 3> head; suprem::Net<3, 2, 3>::State head0 {};
        suprem::Net<8, 4, 4> play; suprem::Net<8, 4, 4>::State play0 {};
        echosuper::Tape tape; int64_t p[3] {}; tape::Oxide oxide; tape::Noise noise; OnePole l1, hpHead, hpFb; Biquad loss, ring, wearLp;
        double fb = 0.0, x1 = 0.0, vk2 = 1.0, bias = 2.0;        // vk2: cathode of the last record valve; bias: of the last ECC85 at rest
    };
    double stretch() const { return std::clamp (par.stretch, 0.15, 12.0); }
    double wantHead (int k) const { if (! par.head[k]) return 0.0; double g = 1.0; for (int j = 0; j < k; ++j) if (par.head[j]) g *= kWipe; return g; }      // the nearer heads come after it on the tape

    static constexpr city::TubeModel ECC85 { 57.0, 1.4, 572.0, 380.0, 300.0 };      // 10 mA, 5.9 mA/V and 57 at 250 V and -2.3 V
    static double ecc85 (double vg, double vp, double& gm, double& gp) { return mahaffay::korenD (ECC85, vg, vp, gm, gp); }

    void inputNet (Side& s)
    {   // 0 grid, 1 plate, 2 cathode; 3 the bus, with the other input valve (its plate and 220k: 48k) and the way to the output on it
        auto& n = s.in; n.begin (h); n.nc = 0; for (int k = 0; k < 3; ++k) n.active[k] = k;
        n.res (0, -1, kInR); n.res (1, -1, 220e3); n.res (2, -1, 1500.0); n.res (3, -1, 48e3); n.res (3, -1, 500e3); n.res (3, -1, 270e3);
        n.cap (2, -1, 47e-9); n.cap (1, 3, 100e-9); n.build();
    }
    void driveNet (Side& s)
    {   // 0 grid, 1 plate, 2 cathode, 3 the next grid
        auto& n = s.drive; n.begin (h); n.nc = 0; for (int k = 0; k < 4; ++k) n.active[k] = k;
        n.res (0, -1, 194e3); n.res (1, -1, 220e3); n.res (2, -1, 1500.0); n.res (3, -1, 470e3); n.cap (1, 3, 22e-9); n.build();
    }
    void headNet (Side& s, int heads)
    {   // 0 plate, 1 cathode, 2 behind the 47n
        auto& n = s.head; n.begin (h); n.nc = 0; n.active[0] = 0; n.active[1] = 1;
        n.res (0, -1, 330e3); n.res (0, -1, 68e3 + 1e6); n.res (1, -1, 4700.0); n.res (2, -1, 100e3 / heads); n.cap (1, -1, 10e-9); n.cap (0, -1, 470e-12); n.cap (0, 2, 47e-9); n.build();
    }
    void playNet (Side& s, double t)
    {   // 0 plate of the first, 1 behind the 68k, 2 above the 4k7, 3 grid of the second, 4 its plate, 5 its cathode, 6 top of VOLUME, 7 TONE's wiper
        auto& n = s.play; n.begin (h); n.nc = 0; const int a[4] { 0, 3, 4, 5 }; std::copy (a, a + 4, n.active);
        n.res (0, -1, 220e3); n.res (0, 1, 68e3); n.res (2, -1, 4700.0); n.res (3, -1, 1e6); n.res (4, -1, 220e3); n.res (5, -1, 4700.0); n.res (6, -1, 500e3); n.res (7, -1, 1e6 * t + 100.0);
        n.cap (0, 7, 47e-9); n.cap (1, 2, 10e-9); n.cap (1, 3, 10e-9); n.cap (4, 6, 22e-9); n.build();
    }
    static constexpr double kInR = 146e3, kInG = 0.312;          // the 470k against the other 470k and the 390k

    void settle (Side& s)
    {
        s.in.guess ({ 0, 110, 0.8, 0 }); s.drive.guess ({ 0, 110, 0.8, 0 }); s.head.guess ({ 130, 1.4, 0 }); s.play.guess ({ 90, 90, 0, 0, 110, 2.5, 0, 0 }); s.vk2 = 1.4;
        for (int i = 0; i < (int) (1.2 * fs); ++i) { inputStage (s, 0.0); driveStage (s, 0.0); headStage (s, s.drive.v[3]); playStage (s, 0.0); }
        s.in0 = s.in.get(); s.drive0 = s.drive.get(); s.head0 = s.head.get(); s.play0 = s.play.get();
    }
    using R = const double*; using W = double*;
    inline double inputStage (Side& s, double x)
    {
        auto& n = s.in; n.start(); n.J[0] = x * kInG / kInR; n.J[1] = kB / 220e3; n.solve ([] (R u, W i, double (&d)[3][3]) { echosuper::valve<3> (u, i, d, 0, 1, 2, 0.0, 0.0); }); return n.v[3];
    }
    // amps into the grid's 194k -> the next grid
    inline double driveStage (Side& s, double amps)
    {
        auto& n = s.drive; n.start(); n.J[0] = amps; n.J[1] = kB / 220e3; const double vk = s.vk2;
        n.solve ([vk] (R u, W i, double (&d)[4][4]) { echosuper::valve<4> (u, i, d, 0, 1, 2, 0.0, 0.0); suprem::grid<4> (u, i, d, 3, vk); }); return n.v[3];
    }
    inline double headStage (Side& s, double g)
    {
        auto& n = s.head; n.start(); n.J[0] = kB / 330e3; n.solve ([g] (R u, W i, double (&d)[2][2]) { echosuper::valve<2> (u, i, d, -1, 0, 1, g, 0.0); }); s.vk2 = n.v[1]; return n.v[2];
    }
    inline void playStage (Side& s, double e)
    {
        auto& n = s.play; n.start(); n.J[0] = n.J[4] = kB / 220e3; const double g = e - kContact;
        n.solve ([g] (R u, W i, double (&d)[4][4])
        {
            double gm, gp; i[0] += ecc85 (g, u[0], gm, gp); d[0][0] += gp;
            const double I = ecc85 (u[1] - u[3], u[2] - u[3], gm, gp); i[2] += I; d[2][1] += gm; d[2][2] += gp; d[2][3] -= gm + gp; i[3] -= I; d[3][1] -= gm; d[3][2] -= gp; d[3][3] += gm + gp;
            double dg; const double ig = mahaffay::gridD (u[1] - u[3], dg); i[1] += ig; d[1][1] += dg; d[1][3] -= dg; i[3] -= ig; d[3][1] -= dg; d[3][3] += dg;
        });
    }

    inline double side (Side& s, double x, double dp)
    {
        const double bus = inputStage (s, x), heads = headStage (s, driveStage (s, bus * gMod / rMod + s.fb / rFb));
        meter = std::max (meter * (1.0 - 5.0 / fs), std::abs (heads)); double v = 0.0;
        if (deck.speed > 0.0)
        {
            const double lim = kOxide / (1.0 + 0.8 * par.wear); s.tape.record (s.oxide.process (heads / lim, par.magnetic) * lim, deck.S);
            for (int k = 0; k < 3; ++k) if (gHead[k] > 1e-4) v += gHead[k] * s.tape.play (deck.S - deck.stretch * (kHead[k] + where * kNext), s.p[k]);
            v *= dp * std::min (1.0, deck.speed / kSpeed);
        }
        v = s.loss.process (s.l1.lowPass (v)); if (par.wear > 1e-3) v = s.wearLp.process (v);
        double e = (v - s.x1) * fs / (2.0 * kPi * 1000.0); s.x1 = v;                       // the head gives the rate of change
        e = s.ring.process (e + s.noise.next() * par.hiss * par.hiss * 0.8 * (deck.speed > 0.0 ? 1.0 : 0.4)); const double grid = s.hpHead.highPass (echomini::rails (e * kLevel, 0.6, 3.0));
        playStage (s, grid); s.fb = s.hpFb.highPass (s.play.v[5] - s.bias);
        const double wiper = s.play.v[6] * gVol * gPedal; vBus = bus; vHead = heads; vGrid = grid; vPlay = s.play.v[6];
        return (bus * gDry / 220e3 + wiper / rVol) / (1 / 220e3 + 1 / 100e3 + 1 / rVol);
    }

    Params par; bool first = true; int headsNow = 1;
    double fs = 96000.0, h = 1.0 / 96000.0, wearNow = -1.0, toneNow = 1.0, meter = 0.0, gMod = 0.0, rMod = 5e5, rFb = 5e5, gVol = 0.0, rVol = 1e5, gPedal = 1.0, gDry = 1.0, gHead[3] {}, where = 0.0;
    echosuper::Deck deck; Side ch[2];
};
} // namespace decade
