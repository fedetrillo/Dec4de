// EcoBaby.h - Eco Baby: a small Spanish valve tape echo (four ECC83, half an ECC81, an EM87), from its schematic.
// On it a "K" beside a capacitor means nF, and P.A. (potenciometro ajustable) marks the presets inside; the four pots without
// it are the ones on the front: 500k RECORD, 200k REPEATS, 500k ECHO, 500k TONE.
//
//   input    47k, 47n -> ECC83 I (cathode to ground, 1M grid leak; plate at 95 V) -> 47n
//            -> preset -> 470k -> output: the original                                      -> 100k // 820p -> RECORD -> preset -> 10n
//   record   ECC83 II, BOTH halves on one 47k plate: the first for the signal (1k, not bypassed), the second for the repeats
//            (1k // 25u) -> 47n -> 330k over 150k + (560k // 10n): bass lift -> ECC83 III (47k plate, 1k8 // 22n: treble lift)
//            -> 47n -> head
//   eye      the same 47n -> preset -> ECC83 III (1k) -> diode, 100n -> EM87
//   playback head // 470p -> 2n2 -> ECC83 IV (cathode to ground, 2M2) -> 100n, 82k // 820p over 22n + 10k -> ECC83 IV (2k2 // 25u)
//            -> 22n -> 330k, 1n, preset, REPEATS -> second half of ECC83 II
//                   -> 330k, 1n, ECHO, preset (the PEDAL jack shorts its top: no echo) -> 330k -> output
//   output   1n in series with TONE from the echo's preset to ground; 22n, ECC83 I (100k plate to "C or D": D gives the printed 120 V; 2k2 // 22n: treble lift) -> 22n -> 47k
//   The printed voltages of every valve come out within a few volts (tests/test_ecobaby.cpp).
//
// Not in the papers, chosen here: the two resistors without a value (100k plate, 100k to the head), the presets, the DISTANCE between
// the heads (the drawing shows one of each and one motor speed: 19 cm/s and 5 cm are assumed, 263 ms; the knob that moves them is
// an addition), the heads' losses, saturation, wow, hiss, WEAR.
#pragma once
#include "EchoSuper.h"

namespace decade
{
class EcoBaby
{
public:
    struct Params
    {
        double record = 0.5, repeats = 0.4, echo = 0.6, tone = 1.0;      // tone: 1 = open
        double timeMs = kStockMs;
        bool motor = true, pedal = true;                                  // pedal: false = the footswitch down, no echo
        double wow = 0.3, wear = 0.2, hiss = 0.2, dry = 1.0; bool magnetic = false;      // which tape: tape::Oxide
        bool stereo = false;                                              // two machines side by side
    };
    static constexpr double kSpeed = 19.0, kStockMs = 263.0, kMinMs = 30.0, kMaxMs = 500.0, kMaxSeconds = 4.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs; deck.prepare (fs);
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            s.tape.prepare (kMaxSeconds, fs); s.oxide.prepare (fs); s.noise.s = c ? 0xBAB1u : 0xBAB7u;
            s.l1.setLowPass (fs, 1900.0); s.loss.setLowPass (fs, std::min (8000.0, 0.4 * fs), 0.72); s.ring.setLowPass (fs, std::min (10400.0, 0.4 * fs), 0.9);
            inputNet (s); recordNet (s); headNet (s); playNet (s);
        }
        first = true; wearNow = -1.0; set (par);
        settle (ch[0]); auto& a = ch[0]; auto& b = ch[1];
        b.in0 = a.in0; b.rec0 = a.rec0; b.head0 = a.head0; b.play0 = a.play0; b.out0 = a.out0;
        reset();
    }
    void reset()
    {
        deck.reset (kSpeed, par.motor, stretch()); meter = 0.0; gPedal = par.pedal ? 1.0 : 0.0; gDry = par.dry;
        for (auto& s : ch)
        {
            s.in.set (s.in0); s.rec.set (s.rec0); s.head.set (s.head0); s.play.set (s.play0); s.out.set (s.out0);
            s.tape.reset(); s.oxide.reset(); s.p = 0; s.fb = s.x1 = 0.0; s.vc = -s.in0.v[0];
            for (auto* o : { &s.l1, &s.lpFb, &s.lpEcho, &s.hpHead }) o->reset();
            s.loss.reset(); s.ring.reset(); s.wearLp.reset();
        }
    }

    // call every 32 samples or so
    void set (const Params& p)
    {
        par = p;
        const std::array<double, 3> k { std::clamp (p.repeats, 0.0, 1.0), std::clamp (p.echo, 0.0, 1.0), std::clamp (p.tone, 0.0, 1.0) };
        auto moved = [&] (int i) { return first || std::abs (k[(size_t) i] - at[(size_t) i]) > 1e-4; };
        gRec = divider (std::clamp (p.record, 0.0, 1.0), 500e3, 500e3) * kRecTrim;
        // 330k into 1n and a pot whose wiper is loaded: the 1n sees them side by side
        if (moved (0)) { gFb = kFbTrim * divider (k[0], 200e3, 1e6); for (auto& s : ch) s.lpFb.setLowPass (fs, 1.0 / (2.0 * kPi * par2 (330e3 + 38e3, 500e3) * 1e-9)); }
        if (moved (1))
        {
            const double load = 500e3 * (1.0 - k[1]) + par2 (500e3 * k[1] + 1.0, 500e3);
            gEcho = load / (load + 368e3) * par2 (500e3 * k[1] + 1.0, 500e3) / load * kEchoTrim;
            for (auto& s : ch) s.lpEcho.setLowPass (fs, 1.0 / (2.0 * kPi * par2 (368e3, load) * 1e-9));
        }
        if (moved (2)) for (auto& s : ch) outputNet (s, k[2]);
        first = false; at = k;
        if (std::abs (p.wear - wearNow) > 1e-3) { wearNow = p.wear; for (auto& s : ch) s.wearLp.setLowPass (fs, std::min (0.4 * fs, 20000.0 * std::pow (0.14, p.wear)), 0.6); }
    }

    // volts at the input -> volts at the output jack
    inline void process (const double (&in)[2], double (&out)[2])
    {
        if (deck.step (kSpeed, par.motor, stretch(), par.wow, par.wear)) for (auto& s : ch) { s.tape.reset(); s.p = 0; }
        gPedal += ((par.pedal ? 1.0 : 0.0) - gPedal) * 200.0 / fs; gDry += (par.dry - gDry) * 200.0 / fs;
        const double dp = deck.dropout (par.wear); const int n = par.stereo ? 2 : 1;
        for (int c = 0; c < n; ++c) out[c] = side (ch[c], in[c], dp);
        if (n == 1) out[1] = out[0];
    }
    double recordLevel() const { return meter / kEyeShut; }       // 1 = the eye just closes
    double tapeSpeed() const { return deck.speed; }

    struct Idle { double p1, p2, k2, p3, k3, p4a, p4b, k4b, pOut, kOut; };
    Idle idle() const { const auto& s = ch[0]; return { s.in0.v[1], s.rec0.v[2], s.rec0.v[3], s.head0.v[0], s.head0.v[1], s.play0.v[0], s.play0.v[4], kVk4, s.out0.v[3], s.out0.v[4] }; }
    double vIn = 0, vRec = 0, vHead = 0, vPlay = 0;              // for the tests

private:
    static constexpr double kC = 200.0, kD = 170.0;              // the printed supplies
    static constexpr double kVk2 = 1.0, kVk4 = 1.1;              // bypassed cathodes
    static constexpr double kContact = 0.5;                      // what a grid of an ECC83 leaks itself to behind 1M: gives the printed 95 and 90 V
    static constexpr double kRecTrim = 0.30, kDryTrim = 0.30, kEchoTrim = 0.62, kFbTrim = 0.041;     // the presets
    static constexpr double kOxide = 34.0, kEyeShut = 18.0;      // volts ahead of the record head's resistor
    static constexpr double kHead = 0.0016;                      // grid volts of ECC83 IV per volt recorded, at 1 kHz

    struct Side
    {
        suprem::Net<4, 2, 3> in; suprem::Net<4, 2, 3>::State in0 {};
        suprem::Net<7, 4, 4> rec; suprem::Net<7, 4, 4>::State rec0 {};
        suprem::Net<3, 2, 2> head; suprem::Net<3, 2, 2>::State head0 {};
        suprem::Net<6, 3, 4> play; suprem::Net<6, 3, 4>::State play0 {};
        suprem::Net<6, 3, 4> out; suprem::Net<6, 3, 4>::State out0 {};
        echosuper::Tape tape; int64_t p = 0; tape::Oxide oxide; tape::Noise noise;
        OnePole l1, lpFb, lpEcho, hpHead; Biquad loss, ring, wearLp;
        double fb = 0.0, x1 = 0.0, vc = 0.0;              // vc: across the input's 47n
    };

    static double par2 (double a, double b) { return a * b / (a + b); }
    // a pot of R ohms at k with its wiper loaded: wiper volts per volt at its top
    static double divider (double k, double R, double load) { const double dn = par2 (R * k + 1.0, load); return dn / (dn + R * (1.0 - k)); }
    double stretch() const { return std::clamp (par.timeMs, 20.0, 3500.0) / kStockMs; }
    static constexpr double kGapCm = kSpeed * kStockMs * 0.001;

    void inputNet (Side& s)
    {   // 0 grid, 1 plate; 2 behind the 47n; 3 top of RECORD
        auto& n = s.in; n.begin (h); n.nc = 0; n.active[0] = 0; n.active[1] = 1;
        n.res (0, -1, 1e6); n.res (1, -1, 100e3); n.res (2, -1, 500e3); n.res (2, 3, 100e3); n.res (3, -1, 420e3);
        n.res (0, -1, 1.0 / (47e-9 / h));                         // the input's 47n, fed as a source below
        n.cap (1, 2, 47e-9); n.cap (2, 3, 820e-12); n.build();
    }
    void recordNet (Side& s)
    {   // 0 ahead of the 10n (the presets' own resistance), 1 grid, 2 the common plate, 3 cathode; 4 behind the 47n, 5 grid of III, 6 under the 150k
        auto& n = s.rec; n.begin (h); n.nc = 0; const int a[4] { 1, 2, 3, 5 }; std::copy (a, a + 4, n.active);
        n.res (0, -1, 100e3); n.res (1, -1, 1e6); n.res (2, -1, 47e3); n.res (3, -1, 1e3); n.res (4, -1, 500e3); n.res (4, 5, 330e3); n.res (5, 6, 150e3); n.res (6, -1, 560e3);
        n.cap (0, 1, 10e-9); n.cap (2, 4, 47e-9); n.cap (6, -1, 10e-9); n.build();
    }
    void headNet (Side& s)
    {   // 0 plate, 1 cathode of III; 2 behind its 47n
        auto& n = s.head; n.begin (h); n.nc = 0; n.active[0] = 0; n.active[1] = 1;
        n.res (0, -1, 47e3); n.res (1, -1, 1800.0); n.res (2, -1, 100e3); n.cap (1, -1, 22e-9); n.cap (0, 2, 47e-9); n.build();
    }
    void playNet (Side& s)
    {   // 0 plate of the first, 1 behind the 100n, 2 grid of the second, 3 above the 10k, 4 plate of the second, 5 behind its 22n
        auto& n = s.play; n.begin (h); n.nc = 0; const int a[3] { 0, 2, 4 }; std::copy (a, a + 3, n.active);
        n.res (0, -1, 100e3); n.res (1, 0, 82e3); n.res (2, -1, 1e6); n.res (3, -1, 10e3); n.res (4, -1, 100e3); n.res (5, -1, 300e3);
        n.cap (0, 2, 820e-12); n.cap (1, 2, 100e-9); n.cap (2, 3, 22e-9); n.cap (4, 5, 22e-9); n.build();
    }
    void outputNet (Side& s, double t)
    {   // 0 the echo's preset, 1 TONE's wiper, 2 grid, 3 plate, 4 cathode, 5 the jack
        auto& n = s.out; n.begin (h); n.nc = 0; const int a[3] { 2, 3, 4 }; std::copy (a, a + 3, n.active);
        n.res (0, -1, kEchoR); n.res (0, 2, 330e3); n.res (1, -1, 500e3 * echomini::logPot (t) + 100.0); n.res (2, -1, kDryR); n.res (2, -1, 1e6);
        n.res (3, -1, 100e3); n.res (4, -1, 2200.0); n.res (5, -1, 47e3);
        n.cap (0, 1, 1e-9); n.cap (4, -1, 22e-9); n.cap (3, 5, 22e-9); n.build();
    }
    static constexpr double kEchoR = 110e3, kDryR = 470e3 + 105e3;      // what each preset shows

    void settle (Side& s)
    {
        s.vc = 0.5; s.in.guess ({ -0.5, 95, 0, 0 }); s.rec.guess ({ 0, 0, 120, 0.8, 0, 0, 0 }); s.head.guess ({ 165, 1.2, 0 }); s.play.guess ({ 90, 90, 0, 0, 120, 0 }); s.out.guess ({ 0, 0, 0, 120, 1.1, 0 });
        for (int i = 0; i < (int) (1.2 * fs); ++i) { inputStage (s, 0.0); recordStage (s, 0.0, 0.0); headStage (s, 0.0); playStage (s, 0.0); outputStage (s, 0.0, 0.0); }
        s.in0 = s.in.get(); s.rec0 = s.rec.get(); s.head0 = s.head.get(); s.play0 = s.play.get(); s.out0 = s.out.get();
    }

    using R = const double*; using W = double*;
    // -> top of RECORD; the original is taken behind the 47n
    inline double inputStage (Side& s, double x)
    {
        auto& n = s.in; n.start(); n.J[0] = (x - s.vc) * 47e-9 / h - kContact / 1e6; n.J[1] = kD / 100e3;
        n.solve ([] (R u, W i, double (&d)[2][2]) { echosuper::valve<2> (u, i, d, 0, 1, -1, 0.0, 0.0); });
        s.vc = x - n.v[0];
        return n.v[3];
    }
    inline double recordStage (Side& s, double x, double repeats)
    {
        auto& n = s.rec; n.start(); n.J[0] = x / 100e3; n.J[2] = kC / 47e3;
        n.solve ([repeats] (R u, W i, double (&d)[4][4])
        {
            echosuper::valve<4> (u, i, d, 0, 1, 2, 0.0, 0.0);
            echosuper::valve<4> (u, i, d, -1, 1, -1, repeats, kVk2);
            suprem::grid<4> (u, i, d, 3, 1.3);
        });
        return n.v[5];
    }
    inline double headStage (Side& s, double g)
    {
        auto& n = s.head; n.start(); n.J[0] = kC / 47e3;
        n.solve ([g] (R u, W i, double (&d)[2][2]) { echosuper::valve<2> (u, i, d, -1, 0, 1, g, 0.0); });
        return n.v[2];
    }
    inline double playStage (Side& s, double e)
    {
        auto& n = s.play; n.start(); n.J[0] = n.J[4] = kD / 100e3; const double g = e - kContact;
        n.solve ([g] (R u, W i, double (&d)[3][3])
        {
            echosuper::valve<3> (u, i, d, -1, 0, -1, g, 0.0);
            echosuper::valve<3> (u, i, d, 1, 2, -1, 0.0, kVk4);
        });
        return n.v[5];
    }
    inline double outputStage (Side& s, double echo, double original)
    {
        auto& n = s.out; n.start(); n.J[0] = echo / kEchoR; n.J[2] = original / kDryR; n.J[3] = kD / 100e3;
        n.solve ([] (R u, W i, double (&d)[3][3]) { echosuper::valve<3> (u, i, d, 0, 1, 2, 0.0, 0.0); });
        return n.v[5];
    }

    inline double side (Side& s, double x, double dp)
    {
        const double top = inputStage (s, x), orig = s.in.v[2];
        const double heads = headStage (s, recordStage (s, top * gRec, s.fb));
        meter = std::max (meter * (1.0 - 5.0 / fs), std::abs (heads));
        double v = 0.0;
        if (deck.speed > 0.0)
        {
            const double lim = kOxide / (1.0 + 0.8 * par.wear);
            s.tape.record (s.oxide.process (heads / lim, par.magnetic) * lim, deck.S);
            v = s.tape.play (deck.S - deck.stretch * kGapCm, s.p) * dp * std::min (1.0, deck.speed / kSpeed);
        }
        v = s.loss.process (s.l1.lowPass (v));
        if (par.wear > 1e-3) v = s.wearLp.process (v);
        // the head gives the rate of change; its inductance and the 470p end it; tape noise comes in there
        double e = (v - s.x1) * fs / (2.0 * kPi * 1000.0); s.x1 = v;
        e = s.ring.process (e + s.noise.next() * par.hiss * par.hiss * 1.6 * (deck.speed > 0.0 ? 1.0 : 0.4));
        const double pl = playStage (s, echomini::rails (e * kHead, 0.6, 3.0));
        s.fb = s.lpFb.lowPass (pl) * gFb;
        const double echo = s.lpEcho.lowPass (pl) * gEcho * gPedal;
        vIn = orig; vRec = heads; vHead = e * kHead; vPlay = pl;
        return outputStage (s, echo, orig * kDryTrim * gDry);
    }

    Params par;
    std::array<double, 3> at {};
    bool first = true;
    double fs = 96000.0, h = 1.0 / 96000.0, wearNow = -1.0, meter = 0.0, gRec = 0.0, gFb = 0.0, gEcho = 0.0, gPedal = 1.0, gDry = 1.0;
    echosuper::Deck deck;
    Side ch[2];
};

} // namespace decade
