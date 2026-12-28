// EchoSuper.h - Echocord Super 62: a German valve tape echo of 1962 - 64, from its schematics (076-103 rev. D,
// 076-104 rev. G = 62a) and its user manual (tape speeds, head spacing, key chart).
//
//   input    ECC83 (51k plate, 1.05 V of bias) -> 4n7 -> tone: 100k with 22k / 2n2 hung from a grounded 2M pot
//            -> VOLUME 500k -> 330k onto a bus shared by four such channels and the repeats
//   record   ECC83 (220k) -> ECC83 with a choke in the plate (treble pre-emphasis), feedback from its plate to the
//            first cathode through 220k, 680p, 510k -> 150k per record head
//   original taken below that choke: 2n2, 150k, 250k trimmer, 33k -> output. It goes through the record amp.
//   tape     22 cm/s (ADAGIO) or 44 cm/s (PRESTO), 51 cm loop; THREE record heads 48 mm apart, TWO playback heads
//            24 mm apart. ECHO 1, 2, 3 switch record heads in, one playback head listens. NACHHALL uses all of them:
//            six echoes, in pairs under three trimmers.
//   playback ECC83 per head -> 25n, 330k // 220p -> ECC83 (cathode 1k5 // 25n, feedback 2n2 + 51k) -> ECC83 -> 4n7
//            -> STRENGTH 500k -> 100k, TONE 500k with 4n7 -> 100k -> output
//            -> 330k / 8k2 -> DURATION 500k -> trimmer + 330k -> back onto the bus
//
// The record amp and the playback amp are solved as whole networks (valves, grid current, feedback loops).
// Not in the papers, chosen here: the distance from the last record head to the playback heads (48 and 72 mm: with it
// the manual's chart of "syllables" comes out and the shortest echo is its 0.1 s), the choke (1.5 H: with it the original comes out flat), the heads'
// losses, how much a record head wipes of what the one before it wrote, saturation of the oxide, wow, hiss, WEAR.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include "Filters.h"
#include "Tape.h"
#include "EchoMini.h"
#include "FastTubes.h"
#include "SupremAmp.h"

namespace decade
{
namespace echosuper
{
    // triode with its grid, plate and cathode at active nodes; -1: held at a fixed voltage (vgFix, vkFix)
    template <int A> inline void valve (const double* u, double* i, double (&d)[A][A], int g, int p, int k, double vgFix, double vkFix)
    {
        double gm, gp; const double vk = k >= 0 ? u[k] : vkFix, vg = g >= 0 ? u[g] : vgFix;
        const double I = fast::triode (vg - vk, u[p] - vk, gm, gp);
        i[p] += I; d[p][p] += gp;
        if (g >= 0) d[p][g] += gm;
        if (k >= 0) { i[k] -= I; d[p][k] -= gm + gp; d[k][p] -= gp; d[k][k] += gm + gp; if (g >= 0) d[k][g] -= gm; }
        if (g >= 0)
        {
            double dg; const double ig = mahaffay::gridD (vg - vk, dg);
            i[g] += ig; d[g][g] += dg;
            if (k >= 0) { i[k] -= ig; d[g][k] -= dg; d[k][g] -= dg; d[k][k] += dg; }
        }
    }

    // the tape as one track read at several places: a sample is stored with the length of tape (cm) wound by then
    struct Tape
    {
        std::vector<float> y; std::vector<double> at;
        int64_t w = 0; size_t mask = 0;
        void prepare (double seconds, double fs) { size_t n = 1; while ((double) n < seconds * fs) n <<= 1; y.assign (n, 0.0f); at.assign (n, 0.0); mask = n - 1; reset(); }
        void reset() { w = 0; }                                  // nothing past w is ever read: safe and quick on the audio thread
        inline void record (double v, double s) { y[(size_t) w & mask] = (float) v; at[(size_t) w & mask] = s; ++w; }
        // p: this head's own place in the store
        inline double play (double s, int64_t& p) const
        {
            p = std::max (p, std::max<int64_t> (0, w - (int64_t) mask + 4));
            while (p + 1 < w && at[(size_t) (p + 1) & mask] <= s) ++p;
            if (p + 2 >= w || at[(size_t) p & mask] > s) return 0.0;
            const double a0 = at[(size_t) p & mask], a1 = at[(size_t) (p + 1) & mask], t = std::clamp ((s - a0) / std::max (1e-12, a1 - a0), 0.0, 1.0);
            auto g = [this] (int64_t i) { return i < 0 ? 0.0 : (double) y[(size_t) i & mask]; };
            const double y0 = g (p - 1), y1 = g (p), y2 = g (p + 1), y3 = g (p + 2);
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * t + c2) * t + c1) * t + y1;
        }
    };

    // motor, capstan and the state of the tape, for the machines with two speeds (cm, seconds)
    struct Deck
    {
        double fs = 96000.0, h = 1.0 / 96000.0, motor = 1.0, cms = 44.0, speed = 44.0, S = 0.0, stopped = 0.0, stretch = 1.0, p1 = 0.1, p2 = 0.4, p3 = 0.7;
        double loop = kLoop;                                          // cm
        double drop = 1.0, dropTo = 1.0, dropT = 0.0, splice = 0.0;
        bool dirty = false;
        OnePole d1, d2; tape::Noise n, rnd;
        static constexpr double kLoop = 51.0;
        void prepare (double f) { fs = f; h = 1.0 / f; d1.setLowPass (f, 1.2); d2.setLowPass (f, 1.2); n.s = 0x6200u; rnd.s = 0x5EED62u; }
        void reset (double want, bool on, double str)
        {
            motor = on ? 1.0 : 0.0; cms = want; speed = motor * cms; S = stopped = 0.0; stretch = str; d1.reset(); d2.reset();
            drop = dropTo = 1.0; dropT = splice = 0.0; dirty = false;
        }
        // true: stood still for three seconds, wipe the tape
        inline bool step (double want, bool on, double str, double wow, double wear)
        {
            cms += (want - cms) * 9.0 / fs;                            // pole-changing motor: a tenth of a second and a bit
            motor = std::clamp (motor + (on ? 1.0 / 0.15 : -1.0 / 0.35) / fs, 0.0, 1.0);
            auto osc = [this] (double& p, double hz) { p += hz / fs; if (p >= 1.0) p -= 1.0; return std::sin (2.0 * kPi * p); };
            const double d = d2.lowPass (d1.lowPass (n.next())) * std::sqrt (fs / 1.2) * 0.9;
            const double w = 0.45 * osc (p1, cms / loop) + 0.30 * osc (p2, cms * 0.105) + 0.08 * osc (p3, 24.9) + 0.35 * std::clamp (d, -2.0, 2.0);
            speed = motor * motor * (3.0 - 2.0 * motor) * cms * (1.0 + 0.01 * (wow * 1.2 + wear * 0.5) * w);
            stretch += (str - stretch) * 7.0 / fs;
            if (speed >= 0.4) { S += speed * h; stopped = 0.0; dirty = true; return false; }
            speed = 0.0;
            if ((stopped += h) > 3.0 && dirty) { dirty = false; return true; }
            return false;
        }
        // worn oxide: short dips, and one at the splice each time the loop comes round
        inline double dropout (double wear)
        {
            if (wear < 0.01 || speed <= 0.0) return 1.0;
            dropT -= speed / (cms * fs); splice += speed * h;
            if (dropT <= 0.0)
            {
                const double r = 0.5 * (rnd.next() + 1.0);
                if (dropTo < 1.0) { dropTo = 1.0; dropT = (0.05 + 1.6 * r) * (1.3 - wear); }
                else { dropTo = 1.0 - wear * (0.15 + 0.65 * r); dropT = 0.008 + 0.05 * r; }
            }
            if (splice > loop) { splice = 0.0; dropTo = 1.0 - 0.6 * wear; dropT = 0.012; }
            drop += (dropTo - drop) * 250.0 / fs;
            return drop;
        }
    };
}

class EchoSuper
{
public:
    struct Params
    {
        double volume = 0.5, tone = 0.5;                         // INSTR. 1, 0..1
        double volume2 = 0.0, tone2 = 0.5;                       // INSTR. 2; at 0 it costs nothing
        double strength = 0.5, duration = 0.4, echoTone = 1.0;   // echoTone: 1 = open
        bool head[3] { true, false, false };                     // ECHO 1, 2, 3
        bool reverb = false;                                     // NACHHALL: overrides them
        double hall[3] { 0.7, 0.6, 0.5 };                        // the 62a's three trimmers
        bool presto = true, motor = true, send = true;
        double stretch = 1.0;                                    // a longer or shorter tape path (sync, long tape)
        double wow = 0.3, wear = 0.2, hiss = 0.2; bool magnetic = false;      // which tape: tape::Oxide
        double dry = 1.0;                                        // the original through the machine; 0 = echo alone
        bool stereo = false;                                     // two machines side by side
    };
    static constexpr double kPlayA = 4.8, kPlayB = 7.2, kStep = 4.8;       // cm from ECHO 1's head
    static constexpr double kSlow = 22.0, kFast = 44.0, kMaxSeconds = 4.0;
    // the echo time of a key, ms
    static double echoMs (int head, bool presto, double stretch = 1.0) { return 1000.0 * stretch * (kPlayA + kStep * head) / (presto ? kFast : kSlow); }

    void prepare (double sampleRate)
    {
        fs = sampleRate; h = 1.0 / fs;
        deck.prepare (fs);
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            s.tape.prepare (kMaxSeconds, fs); s.noise.s = c ? 0x62B1u : 0x62A7u; s.oxide.prepare (fs);
            s.hpDry.setLowPass (fs, 181.0); s.head.setLowPass (fs, kHeadHz); s.hissHp.setHighPass (fs, 700.0, 0.6);
            s.loss.setPeak (fs, 1000.0, 1.0, 0.0);
        }
        last = {}; first = true; wearNow = -1.0;
        set (par);
        for (auto& s : ch) settle (s);
        reset();
    }
    void reset()
    {
        deck.reset (par.presto ? kFast : kSlow, par.motor, par.stretch); meter = 0.0;
        for (int k = 0; k < 3; ++k) gHead[k] = wantHead (k);
        gB = par.reverb ? 1.0 : 0.0; gSend = par.send ? 1.0 : 0.0;
        setLoss();
        for (auto& s : ch)
        {
            s.in.set (s.in0); s.in2.set (s.in0); s.rec.set (s.rec0); s.iL = s.iL0; s.play.set (s.play0); std::copy (s.rec.u, s.rec.u + 4, s.uRec); std::copy (s.play.u, s.play.u + 5, s.uPlay); s.out.guess ({}); s.fb = 0.0; s.last = 0.0;
            s.tape.reset(); s.oxide.reset(); s.hpDry.y = s.rec0.v[4]; s.head.reset(); s.hissHp.reset(); s.wearLp.reset(); s.loss.reset(); s.l1.reset();
            for (auto& a : s.p) a = 0;
        }
    }

    // call every 32 samples or so
    void set (const Params& p)
    {
        par = p;
        const std::array<double, 7> k { std::clamp (p.volume, 0.0, 1.0), std::clamp (p.tone, 0.0, 1.0), std::clamp (p.strength, 0.0, 1.0), std::clamp (p.echoTone, 0.0, 1.0), headLoad(),
                                        std::clamp (p.volume2, 0.0, 1.0), std::clamp (p.tone2, 0.0, 1.0) };
        auto moved = [&] (int i) { return first || std::abs (k[(size_t) i] - last[(size_t) i]) > 1e-4; };
        const bool a = moved (0) || moved (1), b = moved (2) || moved (3), c = moved (4), a2 = moved (5) || moved (6);
        for (auto& s : ch)
        {
            if (a) inputNet (s.in, echomini::logPot (k[0]), k[1]);
            if (a2) inputNet (s.in2, echomini::logPot (k[5]), k[6]);
            if (b) outputNet (s, k[2], k[3]);
            if (c) recordNet (s, k[4]);
            if (first) playNet (s);
        }
        if (first || a || b || c || a2) last = k;
        first = false;
        if (std::abs (p.wear - wearNow) > 1e-3) { wearNow = p.wear; for (auto& s : ch) s.wearLp.setLowPass (fs, 20000.0 * std::pow (0.14, p.wear), 0.6); }
        if (std::abs (deck.cms - lossAt) > 0.2) setLoss();
    }

    // volts at the INSTR. 1 jack -> volts at the output socket
    inline void process (const double (&in)[2], double (&out)[2]) { process (in, in, out); }
    inline void process (const double (&in)[2], const double (&in2)[2], double (&out)[2])
    {
        transport();
        const int n = par.stereo ? 2 : 1;
        const double dp = deck.dropout (par.wear);
        for (int c = 0; c < n; ++c) out[c] = side (ch[c], in[c], in2[c], dp);
        if (n == 1) out[1] = out[0];
    }

    double recordLevel() const { return meter / kNominal; }      // 1 = the magic band just closes
    double tapeSpeed() const { return deck.speed; }                   // cm/s
    bool running() const { return deck.speed > 0.4; }
    static constexpr double kNominal = 11.0;                     // peak volts at the record heads: 22 V behind the doubler shut an EM84

    struct Idle { double p1, p5a, k5a, p5b, p3b, k3b, p3a; };
    Idle idle() const { const auto& s = ch[0]; return { s.in0.v[0], s.rec0.v[0], s.rec0.v[1], s.rec0.v[3], s.play0.v[4], s.play0.v[5], s.play0.v[8] }; }
    // for the tests: small signals along the chain
    double vBus = 0, vPlate = 0, vChoke = 0, vHeads = 0, vPlay = 0;

private:
    static constexpr double kB1 = 160.0, kB2 = 185.0, kB3 = 165.0;     // the printed supplies
    static constexpr double kVk1 = 1.05, kVk5b = 0.83, kVk3a = 0.80;   // bypassed cathodes
    static constexpr double kChoke = 1.5, kOxide = 18.0;
    // the head's voltage rises with frequency until its inductance and the valve's 22p hold it: the playback amp's bass lift undoes that
    static constexpr double kHeadHz = 1300.0, kLossHz = 1500.0;
    static constexpr double kHead = 1.15 / 16.0;                       // set so that the echo at full STRENGTH is as loud as the original, as the manual says

    struct Side
    {
        suprem::Net<6, 1, 2> in, in2;
        suprem::Net<8, 4, 6> rec;
        suprem::Net<10, 5, 7> play;
        suprem::Net<4, 1, 1> out;
        suprem::Net<6, 1, 2>::State in0 {};
        suprem::Net<8, 4, 6>::State rec0 {};
        suprem::Net<10, 5, 7>::State play0 {};
        double uRec[4] {}, uPlay[5] {};
        double iL = 0.0, iL0 = 0.0, fb = 0.0, last = 0.0;
        echosuper::Tape tape; int64_t p[6] {};
        tape::Oxide oxide; tape::Noise noise;
        OnePole hpDry, l1, head; Biquad hissHp, wearLp, loss;
    };

    double wantHead (int k) const { return par.reverb ? std::clamp (par.hall[k], 0.0, 1.0) : par.head[k] ? 1.0 : 0.0; }
    double headLoad() const { int n = 0; for (bool b : par.head) n += b; return par.reverb ? 90e3 : n ? 150e3 / n : 2.0e6; }

    void inputNet (suprem::Net<6, 1, 2>& n, double vol, double t)
    {   // 0 plate, 1 behind the 4n7, 2 / 3 ends of the tone pot, 4 top of VOLUME, 5 its wiper
        n.begin (h); n.active[0] = 0; n.nc = 0;
        n.res (0, -1, 51e3); n.res (1, 4, 100e3); n.res (1, 2, 22e3); n.res (2, -1, 2e6 * (1.0 - t)); n.res (3, -1, 2e6 * t);
        n.res (4, 5, 500e3 * (1.0 - vol)); n.res (5, -1, 500e3 * vol); n.res (5, -1, 385e3);
        n.cap (0, 1, 4.7e-9); n.cap (4, 3, 2.2e-9);
        n.build();
    }
    void recordNet (Side& s, double load)
    {   // 0 plate, 1 cathode of the first; 2 grid, 3 plate of the second; 4 below the choke; 5, 6 feedback; 7 the head bus
        auto& n = s.rec; n.begin (h); n.nc = 0; for (int i = 0; i < 4; ++i) n.active[i] = i;
        n.res (0, -1, 220e3); n.res (1, -1, 1500.0); n.res (2, -1, 510e3); n.res (4, -1, 51e3);
        n.res (1, 5, 510e3); n.res (6, 3, 220e3); n.res (7, -1, load); n.res (4, -1, 400e3);
        n.res (3, 4, 2.0 * kChoke / h); n.res (3, 4, 150e3);      // the choke's companion, and its losses
        n.cap (1, -1, 25e-9); n.cap (0, 2, 50e-9); n.cap (5, -1, 68e-12); n.cap (5, 6, 680e-12); n.cap (3, 7, 0.1e-6); n.cap (3, 4, 60e-12);
        n.build();
    }
    void playNet (Side& s)
    {   // 0 plates of the two head valves (Thevenin), 1 behind 25n, 2 grid, 3 the 100k + 1n shelf, 4 plate, 5 cathode, 6 feedback, 7 grid, 8 plate of the second, 9 output
        auto& n = s.play; n.begin (h); n.nc = 0; const int a[5] { 2, 4, 5, 7, 8 }; std::copy (a, a + 5, n.active);
        n.res (0, -1, 24e3); n.res (1, 2, 165e3); n.res (2, -1, 330e3); n.res (2, 3, 100e3); n.res (4, -1, 100e3); n.res (5, -1, 1500.0);
        n.res (5, 6, 51e3); n.res (7, -1, 510e3); n.res (8, -1, 100e3); n.res (9, -1, 201.7e3);
        n.cap (0, 1, 50e-9); n.cap (1, 2, 440e-12); n.cap (3, -1, 1e-9); n.cap (5, -1, 25e-9); n.cap (4, 7, 25e-9); n.cap (8, 6, 2.2e-9); n.cap (8, 9, 4.7e-9);
        n.build();                                                 // the 22p from plate to grid is in the losses
    }
    void outputNet (Side& s, double g, double t)
    {   // 0 STRENGTH's wiper, 1 behind 100k, 2 TONE's wiper, 3 the output socket
        auto& n = s.out; n.begin (h); n.nc = 0; n.active[0] = 0;
        rTop = 500e3 * (1.0 - g) + 1e3;
        n.res (0, -1, rTop); n.res (0, -1, 500e3 * g); n.res (0, 1, 100e3); n.res (1, 2, 500e3 * (1.0 - logDark (t))); n.res (2, -1, 500e3 * logDark (t));
        n.res (1, 3, 100e3); n.res (3, -1, 51e3); n.res (3, -1, kDryR);
        n.cap (1, 2, 4.7e-9);
        n.build();
    }
    static double logDark (double t) { return echomini::logPot (t); }  // wiper to the ground end = 4n7 straight to ground
    static constexpr double kDryR = 33e3 + 60e3;                       // 33k and what the trimmer shows

    void settle (Side& s)
    {
        s.in.guess ({ 125, 0, 0, 0, 0, 0 }); s.rec.guess ({ 75, 0.6, 0, 125, 125, 0, 0, 0 }); s.play.guess ({ 0, 0, 0, 0, 105, 0.8, 0, 0, 105, 0 });
        s.iL = 1.2e-3; std::copy (s.rec.u, s.rec.u + 4, s.uRec); std::copy (s.play.u, s.play.u + 5, s.uPlay);
        for (int i = 0; i < (int) (0.8 * fs); ++i) { input (s.in, 0.0); recordAmp (s, 0.0); playAmp (s, 0.0); }
        s.in0 = s.in.get(); s.rec0 = s.rec.get(); s.play0 = s.play.get(); s.iL0 = s.iL;
    }

    inline double input (suprem::Net<6, 1, 2>& n, double x)
    {
        n.start(); n.J[0] = kB1 / 51e3;
        n.solve ([x] (const double* u, double* i, double (&d)[1][1]) { echosuper::valve<1> (u, i, d, -1, 0, -1, x, kVk1); });
        return n.v[5];
    }
    // bus -> the head bus; the original is below the choke
    inline double recordAmp (Side& s, double bus)
    {
        auto& n = s.rec; n.start(); predict<4> (n.u, s.uRec);
        n.J[0] = kB2 / 220e3; n.J[4] = kB2 / 51e3;
        n.J[3] -= s.iL; n.J[4] += s.iL;
        n.solve ([bus] (const double* u, double* i, double (&d)[4][4])
        {
            echosuper::valve<4> (u, i, d, -1, 0, 1, bus, 0.0);
            echosuper::valve<4> (u, i, d, 2, 3, -1, 0.0, kVk5b);
        });
        s.iL += (n.v[3] - n.v[4]) * h / kChoke;                    // trapezoidal: history = i + G v
        return n.v[7];
    }
    // Newton starts from where the last two samples point
    template <int A> static inline void predict (double* u, double* old) { for (int a = 0; a < A; ++a) { const double x = u[a]; u[a] += x - old[a]; old[a] = x; } }
    inline double playAmp (Side& s, double plate)
    {
        auto& n = s.play; n.start(); predict<5> (n.u, s.uPlay);
        n.J[0] = plate / 24e3; n.J[4] = n.J[8] = kB3 / 100e3;
        n.solve ([] (const double* u, double* i, double (&d)[5][5])
        {
            echosuper::valve<5> (u, i, d, 0, 1, 2, 0.0, 0.0);
            echosuper::valve<5> (u, i, d, 3, 4, -1, 0.0, kVk3a);
        });
        return n.v[9];
    }

    void setLoss()
    {   // spacing and gap losses go with the wavelength: at 22 cm/s they start an octave lower
        lossAt = deck.cms; const double r = std::max (0.2, deck.cms / kFast);
        for (auto& s : ch) { s.l1.setLowPass (fs, kLossHz * r); s.loss.setLowPass (fs, std::min (12000.0 * r, 0.4 * fs), 0.72); }
    }

    inline void transport()
    {
        if (deck.step (par.presto ? kFast : kSlow, par.motor, par.stretch, par.wow, par.wear))
            for (auto& s : ch) { s.tape.reset(); for (auto& q : s.p) q = 0; }
        for (int k = 0; k < 3; ++k) gHead[k] += (wantHead (k) - gHead[k]) * 200.0 / fs;       // keys: no clicks
        gB += ((par.reverb ? 1.0 : 0.0) - gB) * 200.0 / fs; gSend += ((par.send ? 1.0 : 0.0) - gSend) * 200.0 / fs;
    }

    inline double side (Side& s, double x, double x2, double dp)
    {
        const double w = input (s.in, x) + (par.volume2 > 0.0 ? input (s.in2, x2) : 0.0);
        // six resistors of about 330k meet here, the others at rest
        const double bus = (w * 0.98 + s.fb * 0.86) / 6.0 * 1.02;
        const double heads = recordAmp (s, bus);
        const double orig = s.rec.v[4];
        s.last = heads; meter = std::max (meter * (1.0 - 6.0 / fs), std::abs (heads));
        double v = 0.0;
        if (deck.speed > 0.0)
        {
            const double worn = 1.0 + 0.8 * par.wear, at = kOxide / worn;
            s.tape.record (s.oxide.process (heads * gSend / at, par.magnetic) * at, deck.S);
            // the tape passes ECHO 3's head first, then 2, then 1; each one that is on wipes part of what is there
            const double keep1 = 1.0 - 0.35 * std::min (1.0, gHead[0]), keep2 = keep1 * (1.0 - 0.35 * std::min (1.0, gHead[1]));
            const double g[3] { gHead[0], gHead[1] * keep1, gHead[2] * keep2 };
            for (int k = 0; k < 3; ++k)
            {
                const double a = s.tape.play (deck.S - deck.stretch * (kPlayA + kStep * k), s.p[k]);
                v += g[k] * a;
                if (gB > 1e-3) v += g[k] * gB * s.tape.play (deck.S - deck.stretch * (kPlayB + kStep * k), s.p[3 + k]);
                else s.p[3 + k] = s.p[k] > 0 ? std::min (s.p[3 + k], s.p[k]) : 0;
            }
            v *= dp * std::min (1.0, deck.speed / kSlow) * (1.0 - 0.3 * gB);
        }
        v += s.hissHp.process (s.noise.next()) * par.hiss * par.hiss * 0.45 * (deck.speed > 0.0 ? 1.0 : 0.3);
        v = s.head.highPass (s.loss.process (s.l1.lowPass (v)));
        if (par.wear > 1e-3) v = s.wearLp.process (v);
        const double o = playAmp (s, echomini::rails (-v * kHead, 90.0, 35.0));
        s.fb = o * (8.2 / 338.2) * std::clamp (par.duration, 0.0, 1.0) * kTrim;
        vBus = bus; vPlate = s.rec.v[0]; vChoke = orig; vHeads = heads; vPlay = o;

        auto& n = s.out; n.start();
        n.J[0] = o / rTop;
        // 2n2 and 150k + 250k: the original loses its lowest octave, which the feedback of the record amp gives back
        n.J[3] = par.dry * s.hpDry.highPass (orig) * kDryG / kDryR;
        n.solve ([] (const double*, double*, double (&)[1][1]) {});
        return n.v[3];
    }
    static constexpr double kDryG = 0.305, kTrim = 0.35;
    Params par;
    std::array<double, 7> last {};
    bool first = true;
    double fs = 96000.0, h = 1.0 / 96000.0, rTop = 250e3, wearNow = -1.0, lossAt = 0.0, meter = 0.0;
    double gHead[3] {}, gB = 0.0, gSend = 1.0;
    echosuper::Deck deck;
    Side ch[2];
};

} // namespace decade
