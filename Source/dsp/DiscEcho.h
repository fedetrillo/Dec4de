// DiscEcho.h - an Italian valve echo of the sixties with a magnetic disc instead of tape (Echorec 2, model T7E: five 12AX7, a 12AU7 and an
// EM81), from the nine drawings and the measurements in Effectrode's knowledge base.
//
//   input    47n, 1M -> 12AX7 (cathode to ground, 100k plate) -> 47n: the original                     supplies 280, 220 and 160 V
//   mixer    INPUT CONTROL 500k -> 10n, 1M -> 12AX7 (560R) \  one 47k plate
//            repeats -> a trimmer -> LENGTH OF SWELL 250k over 47k -> 10n, 1M // 470p -> 12AX7 (560R) /   -> 47n
//   record   330k // 150p over 120k + (560k // 10n): lifts both ends -> 12AU7 (47k, 1k5 // 22n) -> 47n -> 27k -> record head, 300 mH
//   disc     steel wire wound on a drum of 4.7 in, 71 turns a minute: 44 cm/s. Four playback heads 1.3 in apart: 74, 148, 223, 297 ms
//   playback head 900 mH // 220p -> 2n2, 10M -> 12AX7 (cathode to ground, 47k plate; 22n + 10k trimmer, 330p) -> 10n -> 500k trimmer
//   selector SWITCH ties the outputs of the heads it picks together (12 ways). ECHO: they go to the output, through 330k. REPEAT: and back
//            to the mixer. SWELL: they go back, and the output hears all four heads, 330k each
//   echo     12AX7 (47k, 1k5 // 22n) -> 22n -> BASS/TREBLE 1M over 2n2 and 47k -> VOLUME 500k log -> 470k
//   output   that, and the original through a trimmer and 330k, on 47k -> a 12AX7 as a follower -> 270n -> out
//   The printed voltages and signal levels (1 V at the record head's resistor gives half a volt behind the playback valve) are the
//   ones used here: tests/test_discecho.cpp.
//
// Not in the papers, chosen here: where the trimmers stand (the original comes out as loud as it goes in; the echo valve gives the printed half volt; LENGTH OF SWELL runs away from 8 or
// 9 up, as the manual's test expects), what the grid of the echo's valve adds to its 330k, the wire's losses and saturation, wow,
// hiss, WEAR. The disc's speed knob is an addition. The four playback valves are alike, so what they are given is added up first.
#pragma once
#include "EchoSuper.h"

namespace decade
{
class DiscEcho
{
public:
    enum Selector { echoOnce = 0, repeat, swell };
    struct Params
    {
        double input = 0.5, length = 0.4, volume = 0.6, treble = 0.6;
        int selector = repeat, heads = 0;                        // heads: the SWITCH, 0..11
        double stretch = 1.0;                                    // a slower or faster disc: SYNC, LENGTH, DISC SPEED
        bool motor = true, send = true, finger = false;          // finger: somebody holds the disc
        double wow = 0.3, wear = 0.2, hiss = 0.2, dry = 1.0; bool magnetic = false;      // which tape: tape::Oxide
        bool stereo = false;                                     // two machines side by side
    };
    static constexpr double kSpeed = 44.4, kGap = 3.302, kTurn = 37.5, kMaxSeconds = 6.0;
    static double timeMs (int head) { return (head + 1) * kGap / kSpeed * 1000.0; }
    static bool picked (int place, int head)
    {
        static constexpr int bits[12] { 1, 2, 4, 8, 3, 6, 12, 5, 10, 7, 14, 15 }; return (bits[std::clamp (place, 0, 11)] >> head) & 1;
    }
    static bool heard (int selector, int place, int head) { return selector == swell || picked (place, head); }

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs; deck.prepare (fs); deck.loop = kTurn;
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c]; s.disc.prepare (kMaxSeconds, fs); s.oxide.prepare (fs); s.noise.s = c ? 0xEC01u : 0xEC07u;
            s.coil.setLowPass (fs, 27.4e3 / (2.0 * kPi * 0.300)); s.l1.setLowPass (fs, 2200.0); s.loss.setLowPass (fs, std::min (10000.0, 0.4 * fs), 0.72);
            for (int k = 0; k < 2; ++k) { s.ring[k].setLowPass (fs, std::min (11300.0, 0.42 * fs), 1.1); s.hpHead[k].setLowPass (fs, 7.2); }
            s.lpMix.setLowPass (fs, 7000.0); s.hpFb.setLowPass (fs, 14.0); s.hpIn.setLowPass (fs, 14.0); s.hpOut.setLowPass (fs, 19.0);
            inputNet (s); mixNet (s); recordNet (s); for (auto& n : s.play) playNet (n);
        }
        first = true; wearNow = -1.0; set (par); settle (ch[0]); auto& a = ch[0]; auto& b = ch[1];
        b.in0 = a.in0; b.mix0 = a.mix0; b.rec0 = a.rec0; b.play0 = a.play0; b.out0 = a.out0; reset();
    }
    void reset()
    {
        pull = par.finger ? 0.0 : 1.0; deck.reset (kSpeed * pull, par.motor, stretch()); meter = 0.0; gSend = par.send ? 1.0 : 0.0; gDry = par.dry; for (int k = 0; k < 4; ++k) { tied[k] = wantTied (k); all[k] = wantAll(); } back = par.selector == echoOnce ? 0.0 : 1.0; swelling = par.selector == swell ? 1.0 : 0.0;
        for (auto& s : ch)
        {
            s.in.set (s.in0); s.mix.set (s.mix0); s.rec.set (s.rec0); for (auto& n : s.play) n.set (s.play0); s.out.set (s.out0); s.vc = -s.in0.v[0]; s.vk6 = s.rec0.v[1];
            s.disc.reset(); s.oxide.reset(); for (auto& p : s.p) p = 0; s.fb = s.x1[0] = s.x1[1] = 0.0;
            for (auto* o : { &s.coil, &s.l1, &s.lpMix, &s.lpFb, &s.hpFb, &s.hpIn, &s.hpOut, &s.hpHead[0], &s.hpHead[1] }) o->reset(); for (auto* b : { &s.loss, &s.loss2, &s.ring[0], &s.ring[1], &s.wearLp, &s.wearLp2 }) b->reset();
            s.l12.reset();
        }
    }

    // call every 32 samples or so
    void set (const Params& p)
    {
        par = p; gIn = echomini::logPot (p.input); const double k = std::clamp (p.length, 0.0, 1.0), low = 47e3 + 250e3 * k, up = 250e3 * (1.0 - k) + 40e3;
        gBack = kSwellTrim * low / (low + up); const double v = echomini::logPot (p.volume); gVol = v; rVol = 470e3 + 500e3 * v * (1.0 - v);
        for (auto& s : ch) s.lpFb.setLowPass (fs, 1.0 / (2.0 * kPi * (low * up / (low + up)) * 470e-12));
        if (first || std::abs (p.treble - trebleNow) > 1e-4) { trebleNow = p.treble; for (auto& s : ch) outputNet (s, std::clamp (p.treble, 0.0, 1.0)); }
        first = false;
        if (std::abs (p.wear - wearNow) > 1e-3) { wearNow = p.wear; for (auto& s : ch) for (auto* b : { &s.wearLp, &s.wearLp2 }) b->setLowPass (fs, std::min (0.4 * fs, 20000.0 * std::pow (0.14, p.wear)), 0.6); }
        for (auto& s : ch) { s.l12.setLowPass (fs, 2200.0); s.loss2.setLowPass (fs, std::min (10000.0, 0.4 * fs), 0.72); }
    }

    // volts at the input -> volts at the output jack
    inline void process (const double (&in)[2], double (&out)[2])
    {
        // held, the disc stops at once under the finger while the motor slips; let go, the heavy drum takes most of a second to come back
        pull = par.finger ? pull * (1.0 - 16.0 / fs) : std::min (1.0, pull + 1.4 / fs);
        if (deck.step (kSpeed * pull, par.motor, stretch(), par.wow, par.wear)) for (auto& s : ch) { s.disc.reset(); for (auto& p : s.p) p = 0; }
        const double g = 200.0 / fs; gSend += ((par.send ? 1.0 : 0.0) - gSend) * g; gDry += (par.dry - gDry) * g; back += ((par.selector == echoOnce ? 0.0 : 1.0) - back) * g; swelling += ((par.selector == swell ? 1.0 : 0.0) - swelling) * g;
        for (int k = 0; k < 4; ++k) { tied[k] += (wantTied (k) - tied[k]) * g; all[k] += (wantAll() - all[k]) * g; }
        const double dp = deck.dropout (par.wear); const int n = par.stereo ? 2 : 1;
        for (int c = 0; c < n; ++c) out[c] = side (ch[c], in[c], dp);
        if (n == 1) out[1] = out[0];
    }
    double recordLevel() const { return meter / kEyeShut; }       // 1 = the fan of the eye is shut
    double discSpeed() const { return deck.speed; }

    struct Idle { double p4, pMix, kMix, p6, k6, pPlay, p3, k3; };
    Idle idle() const { const auto& s = ch[0]; return { s.in0.v[1], s.mix0.v[0], s.mix0.v[1], s.rec0.v[0], s.rec0.v[1], s.play0.v[0], s.out0.v[0], s.out0.v[1] }; }
    double vIn = 0, vRec = 0, vPlay = 0, vEcho = 0;              // for the tests

private:
    static constexpr double kB1 = 280.0, kB2 = 220.0, kB3 = 160.0;      // the printed supplies
    static constexpr double kContact = 0.35, kContact10 = 0.72;  // what a 12AX7's grid leaks itself to behind 1M and behind 10M
    static constexpr double kOxide = 16.0, kEyeShut = 7.5;       // volts at the record head's 27k
    static constexpr double kHead = 0.0200;                      // grid volts per volt recorded, at 1 kHz
    static constexpr double kSwellTrim = 0.093, kDryTrim = 0.176, kEchoTrim = 0.08;      // T2, T1

    struct Side
    {
        suprem::Net<3, 2, 1> in; suprem::Net<3, 2, 1>::State in0 {};
        suprem::Net<6, 4, 3> mix; suprem::Net<6, 4, 3>::State mix0 {};
        suprem::Net<3, 2, 2> rec; suprem::Net<3, 2, 2>::State rec0 {};
        suprem::Net<3, 1, 3> play[2]; suprem::Net<3, 1, 3>::State play0 {};      // the heads the SWITCH picks, and all four
        suprem::Net<4, 2, 3> out; suprem::Net<4, 2, 3>::State out0 {};
        echosuper::Tape disc; int64_t p[4] {}; tape::Oxide oxide; tape::Noise noise;
        OnePole coil, l1, l12, lpMix, lpFb, hpFb, hpIn, hpOut, hpHead[2]; Biquad loss, loss2, ring[2], wearLp, wearLp2;
        double fb = 0.0, x1[2] {}, vc = 0.0, vk6 = 4.8;          // vc: across the input's 47n; vk6: cathode of the 12AU7
    };
    double stretch() const { return std::clamp (par.stretch, 0.1, 25.0); }
    double wantTied (int k) const { int n = 0; for (int j = 0; j < 4; ++j) n += picked (par.heads, j); return picked (par.heads, k) ? 1.0 / n : 0.0; }
    double wantAll() const { return par.selector == swell ? 0.25 : 0.0; }

    void inputNet (Side& s)
    {   // 0 grid, 1 plate, 2 the original
        auto& n = s.in; n.begin (h); n.nc = 0; n.active[0] = 0; n.active[1] = 1;
        n.res (0, -1, 1e6); n.res (0, -1, 1.0 / (47e-9 / h)); n.res (1, -1, 100e3); n.res (2, -1, 500e3); n.res (2, -1, 1e6); n.cap (1, 2, 47e-9); n.build();
    }
    void mixNet (Side& s)
    {   // 0 the common plate, 1 and 2 the cathodes; 3 behind the 47n, 4 grid of the 12AU7, 5 above the 560k
        auto& n = s.mix; n.begin (h); n.nc = 0; const int a[4] { 0, 1, 2, 4 }; std::copy (a, a + 4, n.active);
        n.res (0, -1, 47e3); n.res (1, -1, 560.0); n.res (2, -1, 560.0); n.res (3, 4, 330e3); n.res (4, 5, 120e3); n.res (5, -1, 560e3);
        n.cap (0, 3, 47e-9); n.cap (3, 4, 150e-12); n.cap (5, -1, 10e-9); n.build();
    }
    void recordNet (Side& s)
    {   // 0 plate, 1 cathode, 2 ahead of the head's 27k
        auto& n = s.rec; n.begin (h); n.nc = 0; n.active[0] = 0; n.active[1] = 1;
        n.res (0, -1, 47e3); n.res (1, -1, 1500.0); n.res (2, -1, 27.4e3); n.cap (1, -1, 22e-9); n.cap (0, 2, 47e-9); n.build();
    }
    void playNet (suprem::Net<3, 1, 3>& n)
    {   // 0 plate, 1 above the tone trimmer (a quarter), 2 top of the output trimmer
        n.begin (h); n.nc = 0; n.active[0] = 0; n.res (0, -1, 47e3); n.res (1, -1, 2500.0); n.res (2, -1, 250e3); n.cap (0, -1, 330e-12); n.cap (0, 1, 22e-9); n.cap (0, 2, 10e-9); n.build();
    }
    void outputNet (Side& s, double t)
    {   // 0 plate, 1 cathode, 2 top of VOLUME, 3 wiper of BASS/TREBLE
        auto& n = s.out; n.begin (h); n.nc = 0; n.active[0] = 0; n.active[1] = 1;
        n.res (0, -1, 47e3); n.res (1, -1, 1500.0); n.res (2, -1, 500e3); n.res (2, 3, 1e6 * (1.0 - t) + 200.0); n.res (3, -1, 1e6 * t + 200.0); n.res (3, -1, 47e3);
        n.cap (1, -1, 22e-9); n.cap (0, 2, 22e-9); n.cap (2, 3, 2.2e-9); n.build();
    }

    void settle (Side& s)
    {
        s.vc = kContact; s.in.guess ({ -0.5, 80, 0 }); s.mix.guess ({ 130, 0.7, 0.7, 0, 0, 0 }); s.rec.guess ({ 130, 4.8, 0 }); s.play[0].guess ({ 120, 0, 0 }); s.out.guess ({ 170, 1.4, 0, 0 });
        for (int i = 0; i < (int) (1.0 * fs); ++i) { inputStage (s, 0.0); mixStage (s, 0.0, 0.0); recordStage (s, s.mix.v[4]); playStage (s.play[0], 0.0); echoStage (s, 0.0); }
        s.in0 = s.in.get(); s.mix0 = s.mix.get(); s.rec0 = s.rec.get(); s.play0 = s.play[0].get(); s.out0 = s.out.get();
    }
    using R = const double*; using W = double*;
    inline double inputStage (Side& s, double x)
    {
        auto& n = s.in; n.start(); n.J[0] = (x - s.vc) * 47e-9 / h - kContact / 1e6; n.J[1] = kB3 / 100e3;
        n.solve ([] (R u, W i, double (&d)[2][2]) { echosuper::valve<2> (u, i, d, 0, 1, -1, 0.0, 0.0); }); s.vc = x - n.v[0]; return n.v[2];
    }
    inline double mixStage (Side& s, double a, double b)
    {
        auto& n = s.mix; n.start(); n.J[0] = kB2 / 47e3; const double vk = s.vk6;
        n.solve ([a, b, vk] (R u, W i, double (&d)[4][4]) { echosuper::valve<4> (u, i, d, -1, 0, 1, a, 0.0); echosuper::valve<4> (u, i, d, -1, 0, 2, b, 0.0); suprem::grid<4> (u, i, d, 3, vk); });
        return n.v[4];
    }
    inline double recordStage (Side& s, double g)
    {
        auto& n = s.rec; n.start(); n.J[0] = kB1 / 47e3;
        n.solve ([g] (R u, W i, double (&d)[2][2])
        {
            double gm, gp; const double I = mahaffay::korenD (mahaffay::ECC82, g - u[1], u[0] - u[1], gm, gp);
            i[0] += I; i[1] -= I; d[0][0] += gp; d[0][1] -= gm + gp; d[1][0] -= gp; d[1][1] += gm + gp;
        });
        s.vk6 = n.v[1]; return n.v[2];
    }
    inline double playStage (suprem::Net<3, 1, 3>& n, double e)
    {
        n.start(); n.J[0] = kB3 / 47e3; const double g = e - kContact10; n.solve ([g] (R u, W i, double (&d)[1][1]) { echosuper::valve<1> (u, i, d, -1, 0, -1, g, 0.0); }); return n.v[2];
    }
    inline double echoStage (Side& s, double g)
    {
        auto& n = s.out; n.start(); n.J[0] = kB2 / 47e3; n.solve ([g] (R u, W i, double (&d)[2][2]) { echosuper::valve<2> (u, i, d, -1, 0, 1, g, 0.0); }); return n.v[2];
    }

    // what the disc gives -> behind the playback valve. The head gives the rate of change; its inductance and the 220p end it
    inline double head (Side& s, int k, double v, double hiss)
    {
        auto& loss = k ? s.loss2 : s.loss; v = loss.process ((k ? s.l12 : s.l1).lowPass (v)); if (par.wear > 1e-3) v = (k ? s.wearLp2 : s.wearLp).process (v);
        double e = (v - s.x1[k]) * fs / (2.0 * kPi * 1000.0); s.x1[k] = v; e = s.ring[k].process (e + hiss);
        return playStage (s.play[k], s.hpHead[k].highPass (echomini::rails (e * kHead, 0.6, 3.0)));
    }
    inline double side (Side& s, double x, double dp)
    {
        const double orig = inputStage (s, x), rec = s.coil.lowPass (recordStage (s, mixStage (s, s.hpIn.highPass (orig * gIn) * gSend, s.fb)));
        meter = std::max (meter * (1.0 - 5.0 / fs), std::abs (rec)); double v = 0.0, w = 0.0;
        if (deck.speed > 0.0)
        {
            const double lim = kOxide / (1.0 + 0.8 * par.wear); s.disc.record (s.oxide.process (rec / lim, par.magnetic) * lim, deck.S);
            for (int k = 0; k < 4; ++k) if (tied[k] > 1e-4 || all[k] > 1e-4) { const double r = s.disc.play (deck.S - deck.stretch * kGap * (k + 1), s.p[k]); v += tied[k] * r; w += all[k] * r; }
            const double g = dp * std::min (1.0, deck.speed / kSpeed); v *= g; w *= g;
        }
        const double hiss = s.noise.next() * par.hiss * par.hiss * 0.10 * (deck.speed > 0.0 ? 1.0 : 0.4);
        const double a = head (s, 0, v, hiss), b = swelling > 1e-4 ? head (s, 1, w, hiss) : 0.0;
        s.fb = s.hpFb.highPass (s.lpFb.lowPass (echomini::rails (a * back * gBack, 1.0, 8.0)));
        const double heard = a * (1.0 - swelling) + b * swelling, line = echoStage (s, s.lpMix.lowPass (heard) * kEchoTrim);
        vIn = orig; vRec = rec; vPlay = a; vEcho = line;
        const double top = (orig * kDryTrim * gDry / 370e3 + line * gVol / rVol) / (1 / 370e3 + 1 / rVol + 1 / 47e3);
        return 0.97 * s.hpOut.highPass (top);
    }

    Params par; bool first = true;
    double fs = 96000.0, h = 1.0 / 96000.0, pull = 1.0, wearNow = -1.0, trebleNow = 0.5, meter = 0.0, gIn = 0.0, gBack = 0.0, gVol = 0.0, rVol = 5e5, gSend = 1.0, gDry = 1.0, back = 0.0, swelling = 0.0, tied[4] {}, all[4] {};
    echosuper::Deck deck; Side ch[2];
};
} // namespace decade
