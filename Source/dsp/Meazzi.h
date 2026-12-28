// Meazzi.h - an Italian valve echo of the early sixties (six 12AX7 halves, a 6AT6, six playback heads), from two schematics:
// the echo unit on its own, redrawn with values and voltages, and the PA mixer built round the same echo (tone controls, output, keys).
//
//   MICRO    10n, 3.9M (grid leak bias, cathode to ground) -> 12AX7 (100k plate) -> 4.7n -> pot 500k with 680k from its top to its wiper
//            -> 220k: the straight way, a bus with two more such channels, 500k to ground
//            -> 680k: the record line, 100k to ground
//   record   line -> 220k / 220k -> 12AX7 (100k, 2k2 // 10u) -> 2.2n, 470k -> 12AX7 (47k // 200p, 1k5 bare) -> 100n, 68k -> head
//   heads    1 to 4 through 2k2, 2k2, 4k7, 4k7 (each with a switch of its own inside: "eff. var.") onto a bus; 5 and 6 on their own
//   keys     ECHO    head 6 through 4k7 to the playback valve, through 47k to the repeats
//            HALO    the bus of heads 1 to 4 to the playback valve, head 4 through 47k to the repeats
//            REPET.  head 5 through 10k to the playback valve, through 47k to the repeats, and cuts the other two off them
//            REVERB. lifts the repeats off ground: without it every key gives each echo once
//   playback 12AX7 (grid leak, 220k // 470p) -> 4.7n, 100k, 200p, 100k -> 47k // 470p -> ECHO/NORM 500k -> 220k
//   repeats  47k, 2n, 470k, 4.7n -> 12AX7 (1M // 470p) -> 2n, 220k -> 100k trimmer (REPEAT here) -> 330k -> the record line
//   output   both ways -> 12AX7 (220k, 2k2 // 16u) -> 100n -> TREBLE and BASS, 250k each -> 6AT6 follower -> VOLUME 500k
//   The printed plate voltages come out within a few volts (tests/test_meazzi.cpp).
//
// The head times are printed on neither sheet. 121, 280, 360, 420, 503 and 603 ms are the ones a maker of echo units publishes for the
// six-head version of this machine.
//
// Not in the papers, chosen here: the grid leak's contact voltage, the output valve's supply, the heads' losses and level, saturation, wow,
// hiss, WEAR. The speed knob is an addition.
#pragma once
#include "EchoSuper.h"

namespace decade
{
class Meazzi
{
public:
    static constexpr int kHeads = 6;
    struct Params
    {
        double micro = 0.5, repeat = 0.5, treble = 0.5, bass = 0.5, volume = 0.6, echo = 0.5;      // echo: 1 = ECHO, 0 = NORM.
        bool keyEcho = true, keyHalo = false, keyReverb = true, keyRepet = false;
        bool halo[4] { true, true, true, true };                                                  // the switches inside
        double stretch = 1.0;
        bool motor = true, pedal = true;
        double wow = 0.3, wear = 0.2, hiss = 0.2, dry = 1.0; bool magnetic = false;      // which tape: tape::Oxide
        bool stereo = false;
    };
    static constexpr double kSpeed = 19.0, kMs[kHeads] { 121, 280, 360, 420, 503, 603 }, kMaxSeconds = 4.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs; deck.prepare (fs); deck.loop = 42.0;
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c]; s.tape.prepare (kMaxSeconds, fs); s.oxide.prepare (fs); s.noise.s = c ? 0x3041u : 0x3047u;
            s.l1.setLowPass (fs, 900.0); s.l2.setLowPass (fs, 900.0); for (auto* q : { &s.loss, &s.loss2 }) q->setLowPass (fs, std::min (8500.0, 0.4 * fs), 0.72); s.ring.setLowPass (fs, std::min (13000.0, 0.4 * fs), 0.8);
            s.hpHead.setLowPass (fs, 12.0); s.hpRep.setLowPass (fs, 154.0);
            recordNet (s); headNet (s); playNet (s); repeatNet (s);
        }
        first = true; wearNow = -1.0; set (par); settle (ch[0]); auto& a = ch[0]; auto& b = ch[1];
        b.mic0 = a.mic0; b.rec0 = a.rec0; b.head0 = a.head0; b.play0 = a.play0; b.rep0 = a.rep0; b.out0 = a.out0; reset();
    }
    void reset()
    {
        deck.reset (kSpeed, par.motor, stretch()); meterRec = meterEcho = meterOut = 0.0; gPedal = par.pedal ? 1.0 : 0.0; gDry = par.dry;
        for (int k = 0; k < kHeads; ++k) { gPlay[k] = wPlay[k]; gRep[k] = wRep[k]; }
        for (auto& s : ch)
        {
            s.mic.set (s.mic0); s.rec.set (s.rec0); s.head.set (s.head0); s.play.set (s.play0); s.rep.set (s.rep0); s.out.set (s.out0);
            s.tape.reset(); s.oxide.reset(); for (auto& p : s.p) p = 0; s.fb = s.x1 = s.x2 = 0.0; s.vk2 = s.head0.v[1];
            for (auto* o : { &s.l1, &s.l2, &s.hpHead, &s.hpRep }) o->reset(); s.loss.reset(); s.loss2.reset(); s.ring.reset(); s.wearLp.reset();
        }
    }

    // call every 32 samples or so
    void set (const Params& p)
    {
        par = p; using echomini::logPot;
        const double r[4] { 2200.0, 2200.0, 4700.0, 4700.0 }; double g[kHeads] {}, G = 1e-9;
        if (p.keyHalo) for (int k = 0; k < 4; ++k) if (p.halo[k]) g[k] = 1.0 / r[k];
        if (p.keyRepet) g[4] = 1.0 / 10e3; if (p.keyEcho) g[5] = 1.0 / 4700.0;
        for (double x : g) G += x; for (int k = 0; k < kHeads; ++k) { wPlay[k] = g[k] / G; wRep[k] = 0.0; }
        if (p.keyReverb) { if (p.keyRepet) wRep[4] = 1.0; else if (p.keyEcho && p.keyHalo) wRep[3] = wRep[5] = 0.5; else if (p.keyEcho) wRep[5] = 1.0; else if (p.keyHalo) wRep[3] = 1.0; }
        const double mi = logPot (p.micro), rp = std::clamp (p.repeat, 0.0, 1.0), t = std::clamp (p.treble, 0.0, 1.0), b = std::clamp (p.bass, 0.0, 1.0);
        gRepeat = rp * rp; rRepeat = 330e3 + 100e3 * gRepeat * (1.0 - gRepeat); gVol = logPot (p.volume);
        const double e = std::clamp (p.echo, 0.0, 1.0); gEcho = e * e;                           // a pot that opens slowly
        if (first || std::abs (mi - micNow) > 1e-5) { micNow = mi; for (auto& s : ch) micNet (s, mi); }
        if (first || std::abs (t - trNow) + std::abs (b - bsNow) > 1e-5) { trNow = t; bsNow = b; for (auto& s : ch) outNet (s, t, b); }
        first = false;
        if (std::abs (p.wear - wearNow) > 1e-3) { wearNow = p.wear; for (auto& s : ch) s.wearLp.setLowPass (fs, std::min (0.4 * fs, 20000.0 * std::pow (0.14, p.wear)), 0.6); }
    }

    // volts at the socket -> volts at the output
    inline void process (const double (&in)[2], double (&out)[2])
    {
        if (deck.step (kSpeed, par.motor, stretch(), par.wow, par.wear)) for (auto& s : ch) { s.tape.reset(); for (auto& p : s.p) p = 0; }
        const double g = 200.0 / fs; gPedal += ((par.pedal ? 1.0 : 0.0) - gPedal) * g; gDry += (par.dry - gDry) * g;
        for (int k = 0; k < kHeads; ++k) { gPlay[k] += (wPlay[k] - gPlay[k]) * g; gRep[k] += (wRep[k] - gRep[k]) * g; }
        const double dp = deck.dropout (par.wear); const int n = par.stereo ? 2 : 1;
        for (int c = 0; c < n; ++c) out[c] = side (ch[c], in[c], dp);
        if (n == 1) out[1] = out[0];
    }
    double recordLevel() const { return meterRec / kOxide; }     // 1 = the tape is full
    double echoLevel() const { return meterEcho / 0.35; }        // 1 = what a full tape gives back
    double outputLevel() const { return meterOut; }
    double tapeSpeed() const { return deck.speed; }

    struct Idle { double mic, rec1, k1, rec2, k2, play, rep, out, kOut; };
    Idle idle() const { const auto& s = ch[0]; return { s.mic0.v[2], s.rec0.v[1], s.rec0.v[2], s.head0.v[0], s.head0.v[1], s.play0.v[0], s.rep0.v[0], s.out0.v[1], s.out0.v[2] }; }
    double vBus = 0, vLine = 0, vHead = 0, vGrid = 0, vPlay = 0, vRep = 0;       // for the tests

private:
    static constexpr double kA = 175.0, kB = 250.0;              // supplies: "A" and the last record valve's, from the printed plates
    static constexpr double kContactMic = 0.38, kContact = 0.57, kContactRep = 0.40;  // what a grid behind megohms leaks itself to
    static constexpr double kOxide = 28.0;                       // volts ahead of the record head's 68k
    static constexpr double kLevel = 0.0024;                     // grid volts per volt recorded, at 1 kHz

    struct Side
    {
        suprem::Net<7, 2, 2> mic; suprem::Net<7, 2, 2>::State mic0 {};
        suprem::Net<4, 4, 2> rec; suprem::Net<4, 4, 2>::State rec0 {};
        suprem::Net<3, 2, 2> head; suprem::Net<3, 2, 2>::State head0 {};
        suprem::Net<4, 1, 4> play; suprem::Net<4, 1, 4>::State play0 {};
        suprem::Net<3, 1, 2> rep; suprem::Net<3, 1, 2>::State rep0 {};
        suprem::Net<10, 3, 6> out; suprem::Net<10, 3, 6>::State out0 {};
        echosuper::Tape tape; int64_t p[kHeads] {}; tape::Oxide oxide; tape::Noise noise; OnePole l1, l2, hpHead, hpRep; Biquad loss, loss2, ring, wearLp;
        double fb = 0.0, x1 = 0.0, x2 = 0.0, vk2 = 1.5;
    };
    double stretch() const { return std::clamp (par.stretch, 0.15, 12.0); }

    void micNet (Side& s, double a)
    {   // 0 socket, 1 grid, 2 plate, 3 top of the pot, 4 wiper, 5 the straight bus, 6 the record line
        auto& n = s.mic; n.begin (h); n.nc = 0; n.active[0] = 1; n.active[1] = 2;
        n.res (0, -1, 1000.0); n.res (1, -1, 3.9e6); n.res (2, -1, 100e3); n.res (3, 4, 1.0 / (1.0 / (500e3 * (1.0 - a) + 50.0) + 1.0 / 680e3)); n.res (4, -1, 500e3 * a);
        n.res (4, 5, 220e3); n.res (5, -1, 110e3); n.res (5, -1, 500e3); n.res (5, -1, 440e3); n.res (4, 6, 680e3); n.res (6, -1, 100e3); n.res (6, -1, 440e3); n.res (6, -1, 350e3);
        n.cap (0, 1, 10e-9); n.cap (2, 3, 4.7e-9); n.build();
    }
    void recordNet (Side& s)
    {   // 0 grid, 1 plate, 2 cathode, 3 the next grid
        auto& n = s.rec; n.begin (h); n.nc = 0; for (int k = 0; k < 4; ++k) n.active[k] = k;
        n.res (0, -1, 110e3); n.res (1, -1, 100e3); n.res (2, -1, 2200.0); n.res (3, -1, 470e3); n.cap (2, -1, 10e-6); n.cap (1, 3, 2.2e-9); n.build();
    }
    void headNet (Side& s)
    {   // 0 plate, 1 cathode, 2 behind the 100n
        auto& n = s.head; n.begin (h); n.nc = 0; n.active[0] = 0; n.active[1] = 1;
        n.res (0, -1, 47e3); n.res (1, -1, 1500.0); n.res (2, -1, 70e3); n.cap (0, -1, 200e-12); n.cap (0, 2, 100e-9); n.build();
    }
    void playNet (Side& s)
    {   // 0 plate, 1 behind the 4.7n, 2 between the two 100k, 3 top of ECHO/NORM
        auto& n = s.play; n.begin (h); n.nc = 0; n.active[0] = 0;
        n.res (0, -1, 220e3); n.res (1, 2, 100e3); n.res (2, 3, 100e3); n.res (3, -1, 47e3); n.res (3, -1, 500e3);
        n.cap (0, -1, 470e-12); n.cap (0, 1, 4.7e-9); n.cap (2, -1, 200e-12); n.cap (3, -1, 470e-12); n.build();
    }
    void repeatNet (Side& s)
    {   // 0 plate, 1 behind the 2n, 2 top of the trimmer
        auto& n = s.rep; n.begin (h); n.nc = 0; n.active[0] = 0;
        n.res (0, -1, 1e6); n.res (1, 2, 220e3); n.res (2, -1, 100e3); n.cap (0, -1, 470e-12); n.cap (0, 1, 2e-9); n.build();
    }
    void outNet (Side& s, double t, double b)
    {   // 0 grid, 1 plate, 2 cathode, 3 behind the 100n; TREBLE 4 top, 6 bottom, 7 below its 4k7; BASS 8 top, 9 bottom; 5 both wipers
        auto& n = s.out; n.begin (h); n.nc = 0; for (int k = 0; k < 3; ++k) n.active[k] = k; const double bb = echomini::logPot (b);
        n.res (0, -1, 110e3); n.res (1, -1, 220e3); n.res (2, -1, 2200.0); n.res (3, 8, 100e3); n.res (4, 5, 250e3 * (1.0 - t) + 100.0); n.res (5, 6, 250e3 * t + 100.0);
        n.res (6, 7, 4700.0); n.res (8, 5, 250e3 * (1.0 - bb) + 100.0); n.res (5, 9, 250e3 * bb + 100.0); n.res (9, -1, 10e3); n.res (5, -1, 10e6);
        n.cap (2, -1, 16e-6); n.cap (1, 3, 100e-9); n.cap (3, 4, 2.2e-9); n.cap (7, -1, 27e-9); n.cap (8, 5, 2.2e-9); n.cap (5, 9, 27e-9); n.build();
    }

    void settle (Side& s)
    {
        s.mic.guess ({ 0, 0, 90, 0, 0, 0, 0 }); s.rec.guess ({ 0, 125, 1.1, 0 }); s.head.guess ({ 200, 1.5, 0 }); s.play.guess ({ 88, 0, 0, 0 }); s.rep.guess ({ 51, 0, 0 }); s.out.guess ({ 0, 150, 1, 0, 0, 0, 0, 0, 0, 0 }); s.vk2 = 1.5;
        for (int i = 0; i < (int) (1.2 * fs); ++i) { micStage (s, 0.0); recordStage (s, 0.0); headStage (s, s.rec.v[3]); playStage (s, 0.0); repeatStage (s, 0.0); outStage (s, 0.0); }
        s.mic0 = s.mic.get(); s.rec0 = s.rec.get(); s.head0 = s.head.get(); s.play0 = s.play.get(); s.rep0 = s.rep.get(); s.out0 = s.out.get();
    }
    using R = const double*; using W = double*;
    inline void micStage (Side& s, double x)
    {
        auto& n = s.mic; n.start(); n.J[0] = x / 1000.0; n.J[2] = kA / 100e3; n.J[6] = s.fb / rRepeat;
        n.solve ([] (R u, W i, double (&d)[2][2]) { echosuper::valve<2> (u, i, d, 0, 1, -1, 0.0, kContactMic); });
    }
    inline void recordStage (Side& s, double line)
    {
        auto& n = s.rec; n.start(); n.J[0] = line / 220e3; n.J[1] = kA / 100e3; const double vk = s.vk2;
        n.solve ([vk] (R u, W i, double (&d)[4][4]) { echosuper::valve<4> (u, i, d, 0, 1, 2, 0.0, 0.0); suprem::grid<4> (u, i, d, 3, vk); });
    }
    inline double headStage (Side& s, double g)
    {
        auto& n = s.head; n.start(); n.J[0] = kB / 47e3; n.solve ([g] (R u, W i, double (&d)[2][2]) { echosuper::valve<2> (u, i, d, -1, 0, 1, g, 0.0); }); s.vk2 = n.v[1]; return n.v[2];
    }
    inline double playStage (Side& s, double e)
    {
        auto& n = s.play; n.start(); n.J[0] = kA / 220e3; n.solve ([e] (R u, W i, double (&d)[1][1]) { echosuper::valve<1> (u, i, d, -1, 0, -1, e, kContact); }); return n.v[3];
    }
    inline double repeatStage (Side& s, double e)
    {
        auto& n = s.rep; n.start(); n.J[0] = kA / 1e6; n.solve ([e] (R u, W i, double (&d)[1][1]) { echosuper::valve<1> (u, i, d, -1, 0, -1, e, kContactRep); }); return n.v[2];
    }
    // amps into the grid's 110k -> both wipers
    inline double outStage (Side& s, double amps)
    {
        auto& n = s.out; n.start(); n.J[0] = amps; n.J[1] = kB / 220e3; n.solve ([] (R u, W i, double (&d)[3][3]) { echosuper::valve<3> (u, i, d, 0, 1, 2, 0.0, 0.0); }); return n.v[5];
    }
    // what a head picks up -> volts at a grid: it gives the rate of change
    inline double pickUp (OnePole& a, Biquad& b, double& x1, double v) { v = b.process (a.lowPass (v)); const double e = (v - x1) * fs / (2.0 * kPi * 1000.0); x1 = v; return e; }

    inline double side (Side& s, double x, double dp)
    {
        micStage (s, x); recordStage (s, s.mic.v[6]); const double head = headStage (s, s.rec.v[3]);
        const double fall = 1.0 - 5.0 / fs; meterRec = std::max (meterRec * fall, std::abs (head)); double v = 0.0, w = 0.0;
        if (deck.speed > 0.0)
        {
            const double lim = kOxide / (1.0 + 0.8 * par.wear); s.tape.record (s.oxide.process (head / lim, par.magnetic) * lim, deck.S);
            for (int k = 0; k < kHeads; ++k) if (gPlay[k] + gRep[k] > 1e-4) { const double y = s.tape.play (deck.S - deck.stretch * kMs[k] * 0.001 * kSpeed, s.p[k]); v += gPlay[k] * y; w += gRep[k] * y; }
            const double g = dp * std::min (1.0, deck.speed / kSpeed); v *= g; w *= g;
        }
        if (par.wear > 1e-3) v = s.wearLp.process (v);
        const double hiss = s.noise.next() * par.hiss * par.hiss * 0.8 * (deck.speed > 0.0 ? 1.0 : 0.4);
        const double e = s.ring.process (pickUp (s.l1, s.loss, s.x1, v) + hiss), grid = s.hpHead.highPass (echomini::rails (e * kLevel, 0.5, 3.0));
        const double top = playStage (s, grid); meterEcho = std::max (meterEcho * fall, std::abs (top));
        const double r = s.hpRep.highPass (echomini::rails (pickUp (s.l2, s.loss2, s.x2, w) * kLevel * 0.91, 0.4, 3.0)); vRep = repeatStage (s, r); s.fb = vRep * gRepeat;
        const double wiper = top * gEcho * gPedal; vBus = s.mic.v[5]; vLine = s.mic.v[6]; vHead = head; vGrid = grid; vPlay = top;
        const double y = outStage (s, (vBus * gDry + wiper * 0.8) / 220e3) * gVol * 0.98; meterOut = std::max (meterOut * fall, std::abs (y)); return y;
    }

    Params par; bool first = true;
    double fs = 96000.0, h = 1.0 / 96000.0, wearNow = -1.0, micNow = -1.0, trNow = -1.0, bsNow = -1.0, meterRec = 0.0, meterEcho = 0.0, meterOut = 0.0, gPedal = 1.0, gDry = 1.0, gVol = 0.3, gEcho = 0.25, gRepeat = 0.5, rRepeat = 350e3;
    double wPlay[kHeads] {}, wRep[kHeads] {}, gPlay[kHeads] {}, gRep[kHeads] {};
    echosuper::Deck deck; Side ch[2];
};
} // namespace decade
