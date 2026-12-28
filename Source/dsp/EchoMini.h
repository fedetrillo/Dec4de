// EchoMini.h - 3CH0 M1N1: a small German transistor tape echo of the 70s, from its schematic (8.10.75), its
// service manual (February 1973: levels, response curves) and its user manuals.
//
//   input I   T1 -> VOLUME I  -> T2 (pnp) \  one common collector node   TONE (bridge: bass and treble by-pass
//   input II  T3 -> VOLUME II -> T4 (npn) /  ------------------------->  round a 250k pot) -> T5 -> output
//   record    after the tone control: T11 (+ T10, the echo bus of other amps: not used) -> 82k -> T12 with treble
//             pre-emphasis (430R + 33n in the emitter), two back-to-back zeners across it -> record head
//   tape      endless loop at 35 cm/s, about 51 cm long. The RECORD head slides along it: 60 .. 360 ms
//   playback  head -> T9 -> T8 -> T7 -> DURATION 50k (+ 1n) -> 220k -> back into T12
//                                    -> 150k -> ECHO TONE 250k + 6n8 -> STRENGTH 50k -> T6 -> output (load shared with T5)
//
// The tape is a real one, not a delay time: every sample is stored with the place on the tape where it was
// recorded, and is heard when that place reaches the playback head. So moving the slider bends the pitch of
// what is being recorded and it is heard one echo later, wow and flutter act on both heads, and stopping the
// motor lets the pitch fall and leaves the last bit of sound lying on the tape.
//
// The playback response is fitted to picture 6 of the service manual; everything else comes from the part
// values. Not in the papers, chosen here: the zener voltage (6.2 V), the oxide's saturation level, wow, hiss,
// motor run-up times, and what WEAR does. Added: longer times, stereo / ping-pong (two such machines on one tape).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>
#include "Filters.h"
#include "Tape.h"

namespace decade
{
namespace echomini
{
    // linear RC network of N nodes, capacitors as trapezoidal companions; inverted when a knob moves
    template <int N, int NC>
    struct RcNet
    {
        struct Cap { int a, b; double C; };
        Cap caps[NC] {};
        int nc = 0;
        double G[N][N] {}, Z[N][N] {}, v[N] {}, q[NC] {}, J[N] {}, h = 1.0 / 96000.0;

        void begin (double fs) { h = 1.0 / fs; nc = 0; for (auto& r : G) for (auto& x : r) x = 0.0; }
        void res (int a, int b, double r)
        {
            const double g = 1.0 / std::max (r, 100.0);
            G[a][a] += g; if (b >= 0) { G[b][b] += g; G[a][b] -= g; G[b][a] -= g; }
        }
        void cap (int a, int b, double C)
        {
            const double g = 2.0 * C / h;
            caps[nc++] = { a, b, C };
            G[a][a] += g; if (b >= 0) { G[b][b] += g; G[a][b] -= g; G[b][a] -= g; }
        }
        void build()
        {
            double M[N][2 * N] {};
            for (int i = 0; i < N; ++i) { for (int j = 0; j < N; ++j) M[i][j] = G[i][j]; M[i][N + i] = 1.0; }
            for (int i = 0; i < N; ++i)
            {
                const double p = 1.0 / M[i][i];
                for (int j = 0; j < 2 * N; ++j) M[i][j] *= p;
                for (int r = 0; r < N; ++r) if (r != i) { const double f = M[r][i]; for (int j = 0; j < 2 * N; ++j) M[r][j] -= f * M[i][j]; }
            }
            for (int i = 0; i < N; ++i) for (int j = 0; j < N; ++j) Z[i][j] = M[i][N + j];
        }
        void reset() { for (auto& x : v) x = 0.0; for (auto& x : q) x = 0.0; }
        // current i into node 0
        inline void step (double i)
        {
            for (auto& x : J) x = 0.0;
            J[0] = i;
            for (int c = 0; c < nc; ++c) { J[caps[c].a] += q[c]; if (caps[c].b >= 0) J[caps[c].b] -= q[c]; }
            for (int r = 0; r < N; ++r) { double s = 0.0; for (int k = 0; k < N; ++k) s += Z[r][k] * J[k]; v[r] = s; }
            for (int c = 0; c < nc; ++c)
            {
                const double vc = v[caps[c].a] - (caps[c].b >= 0 ? v[caps[c].b] : 0.0);
                q[c] = 4.0 * caps[c].C / h * vc - q[c];
            }
        }
    };

    // collector current swing of a common-emitter stage with an AC emitter resistance: exponential junction,
    // cut-off at -I0. Tabulated once.
    struct Bjt
    {
        static constexpr int kN = 2048;
        std::vector<float> t;
        double lo = -1.0, hi = 1.0, k = 1.0;
        void make (double I0, double Re, double range)
        {
            lo = -range; hi = range; k = (kN - 1) / (hi - lo); t.resize (kN);
            const double Vt = 0.0259;
            for (int n = 0; n < kN; ++n)
            {
                const double vb = lo + n / k;
                double x = 0.0;                                   // x = ln (Ic / I0)
                for (int it = 0; it < 60; ++it)
                {
                    const double e = std::exp (x), f = Vt * x + Re * I0 * (e - 1.0) - vb;
                    x -= std::clamp (f / (Vt + Re * I0 * e), -2.0, 2.0);
                }
                t[(size_t) n] = (float) (I0 * (std::exp (x) - 1.0));
            }
        }
        inline double operator() (double v) const
        {
            const double p = (std::clamp (v, lo, hi) - lo) * k;
            const int i = std::min ((int) p, kN - 2); const double f = p - i;
            return t[(size_t) i] + f * (t[(size_t) i + 1] - t[(size_t) i]);
        }
    };

    // the collector runs into the supply (up) or into saturation (down): straight to 85 %, then round
    inline double rails (double v, double up, double down)
    {
        const double lim = v > 0.0 ? up : down, a = std::abs (v), k = 0.85 * lim;
        if (a <= k) return v;
        const double y = k + (lim - k) * std::tanh ((a - k) / (lim - k));
        return v > 0.0 ? y : -y;
    }

    // log pot
    inline double logPot (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }

    // one transport for both tracks: where the tape is, how fast it runs, where the record head stands
    struct Transport
    {
        double fs = 96000.0, S = 0.0, x = 0.0, vx = 0.0, speed = 1.0, motor = 1.0, target = 0.0, stopped = 0.0;
        double p1 = 0.1, p2 = 0.4, p3 = 0.7, up = 0.0, dn = 0.0, k1 = 0.0, k2 = 0.0;
        OnePole drift1, drift2; tape::Noise n;
        bool on = true;
        static constexpr double kLoopSeconds = 0.51 / 0.35;       // 51 cm at 35 cm/s

        void prepare (double f)
        {
            fs = f; drift1.setLowPass (fs, 1.2); drift2.setLowPass (fs, 1.2); n.s = 0x3C40u;
            up = 1.0 / (0.12 * fs); dn = 1.0 / (0.30 * fs);
            const double w = 2.0 * kPi * 3.2 / fs;                // the hand on the slider
            k1 = w * w; k2 = 2.0 * w;
        }
        void reset (double delaySamples) { S = 0.0; x = target = delaySamples; vx = 0.0; motor = on ? 1.0 : 0.0; speed = motor; stopped = 0.0; drift1.reset(); drift2.reset(); }
        inline void step (double wow)
        {
            motor = std::clamp (motor + (on ? up : -dn), 0.0, 1.0);
            auto osc = [this] (double& p, double hz) { p += hz / fs; if (p >= 1.0) p -= 1.0; return std::sin (2.0 * kPi * p); };
            const double d = drift2.lowPass (drift1.lowPass (n.next())) * std::sqrt (fs / 1.2) * 0.9;
            // loop turn, pressure roller, motor shaft, and a slow random part; 1 = about 1 % peak
            const double w = 0.45 * osc (p1, 1.0 / kLoopSeconds) + 0.30 * osc (p2, 3.7) + 0.08 * osc (p3, 24.7) + 0.35 * std::clamp (d, -2.0, 2.0);
            speed = motor * motor * (3.0 - 2.0 * motor) * (1.0 + 0.01 * wow * w);
            if (speed < 0.02) { stopped += 1.0 / fs; return; }     // the head cannot be dragged into a standing tape
            stopped = 0.0;
            S += speed;
            vx += k1 * (target - x) - k2 * vx;
            vx = std::clamp (vx, -0.5, 0.6);                       // slower than the tape, or the recording would fold over
            x += vx;
        }
        bool running() const { return speed >= 0.02; }
    };

    // one track of the tape
    struct Track
    {
        std::vector<float> y; std::vector<double> at;   // sample, and the tape position at which it is heard
        int64_t w = 0, p = 0; size_t mask = 0;
        void prepare (double seconds, double fs) { size_t n = 1; while ((double) n < seconds * fs) n <<= 1; y.assign (n, 0.0f); at.assign (n, 0.0); mask = n - 1; reset(); }
        void reset() { w = p = 0; }                              // nothing past w is ever read: safe and quick on the audio thread
        inline void record (double v, double place)
        {
            if (w > 0) place = std::max (place, at[(size_t) (w - 1) & mask] + 1.0e-3);
            y[(size_t) w & mask] = (float) v; at[(size_t) w & mask] = place; ++w;
            if (w - p > (int64_t) mask - 4) p = w - (int64_t) mask + 4;
        }
        inline double play (double S)
        {
            while (p + 1 < w && at[(size_t) (p + 1) & mask] <= S) ++p;
            if (p + 2 >= w || at[(size_t) p & mask] > S) return 0.0;
            const double a0 = at[(size_t) p & mask], a1 = at[(size_t) (p + 1) & mask], t = (S - a0) / (a1 - a0);
            auto g = [this] (int64_t i) { return i < 0 ? 0.0 : (double) y[(size_t) i & mask]; };
            const double y0 = g (p - 1), y1 = g (p), y2 = g (p + 1), y3 = g (p + 2);
            const double c1 = 0.5 * (y2 - y0), c2 = y0 - 2.5 * y1 + 2.0 * y2 - 0.5 * y3, c3 = 0.5 * (y3 - y0) + 1.5 * (y1 - y2);
            return ((c3 * t + c2) * t + c1) * t + y1;
        }
    };
}

class EchoMini
{
public:
    enum Output { mono = 0, stereo, pingpong };
    struct Params
    {
        double vol1 = 0.5, vol2 = 0.0, tone = 0.5;              // 0..1
        double strength = 0.5, duration = 0.4, echoTone = 1.0;  // echoTone: 1 = open
        double timeMs = 210.0;
        double wow = 0.3, wear = 0.2, hiss = 0.2; bool magnetic = false;      // which tape: tape::Oxide
        bool motor = true, hall = true;                         // grey key; the HALL footswitch (off = nothing more is recorded)
        int output = mono;
        double dry = 1.0;                                       // the original through T5; 0 = echo alone
    };
    static constexpr double kMaxSeconds = 2.2;
    static constexpr double kPad = 2.2 / 30.0;     // high-impedance pin of the inputs: 30 mV there are 2.2 mV at T1

    void prepare (double sampleRate)
    {
        using namespace echomini;
        fs = sampleRate;
        q1.make (0.55e-3, 356.0, 0.6);             // T1, T3: 180 + 180 ohm in the emitter
        q2.make (0.75e-3, 320.0, 3.0);             // T2, T4: 1k8 // 390
        q5.make (0.56e-3, 2200.0, 8.0);            // T5, T6
        q12.make (1.0e-3, 1000.0, 9.0);            // T12
        tr.prepare (fs);
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[c];
            s.track.prepare (kMaxSeconds * 3.0, fs);       // up to three times the length while the motor runs down
            s.noise.s = c ? 0xB0B0B1u : 0xA11CE5u;
            s.hpIn.setLowPass (fs, 8.0); s.hpIn2.setLowPass (fs, 8.0); s.hpVol.setLowPass (fs, 10.0); s.hpRec.setLowPass (fs, 6.0);
            s.oxide.prepare (fs);
            // T12's emitter: 1k // (430 + 33n): +10.4 dB shelf, 3.4 -> 11.2 kHz; undone at playback
            s.emph.set (fs, 1.0 / (2.0 * kPi * 33e-9 * 1430.0), 1.0 / (2.0 * kPi * 33e-9 * 430.0));
            s.deem.set (fs, 1.0 / (2.0 * kPi * 33e-9 * 430.0), 1.0 / (2.0 * kPi * 33e-9 * 1430.0));
            // record + playback response, fitted to picture 6 (within 1 dB from 24 Hz to 17 kHz)
            s.low1.setLowPass (fs, 88.8);
            s.f[0].setHighPass (fs, 24.0, 0.992);
            s.f[1].setPeak (fs, 1002.0, 0.65, -2.52);
            s.f[2].setPeak (fs, 564.6, 0.6, 1.94);
            s.f[3].setLowPass (fs, 12100.0, 1.18);
            s.f[4].setLowPass (fs, 14315.0, 0.582);
            s.f[5].setLowPass (fs, 15446.0, 0.584);
            s.hissHp.setHighPass (fs, 700.0, 0.6);
        }
        lastTone = lastDur = lastEt = lastStr = lastWear = -1.0;
        set (par); reset();
    }
    void reset()
    {
        tr.reset (par.timeMs * 0.001 * fs);
        for (auto& s : ch) s.reset();
        dropT = 0.0; dropG = dropTo = 1.0; dirty = false;
    }

    // call every 32 samples or so
    void set (const Params& p)
    {
        par = p;
        g1 = echomini::logPot (p.vol1); g2 = echomini::logPot (p.vol2);
        tr.on = p.motor;
        tr.target = std::clamp (p.timeMs * 0.001, 0.02, kMaxSeconds) * fs;
        if (std::abs (p.tone - lastTone) > 1e-4)
        {
            lastTone = p.tone;
            const double k = std::clamp (p.tone, 0.0, 1.0);
            for (auto& s : ch)
            {   // 0 = common collectors (33k // 33k), 1 = top of the pot, 2 = bottom, 3 = wiper
                auto& n = s.tone; n.begin (fs);
                n.res (0, -1, 16.5e3); n.res (0, 1, 56e3); n.res (2, -1, 56e3);
                n.res (1, 3, 250e3 * k); n.res (3, 2, 250e3 * (1.0 - k)); n.res (3, -1, 230e3);
                n.cap (1, -1, 10e-9); n.cap (0, 2, 1.5e-9);
                n.build();
            }
        }
        if (std::abs (p.duration - lastDur) + std::abs (p.echoTone - lastEt) + std::abs (p.strength - lastStr) > 1e-4)
        {
            lastDur = p.duration; lastEt = p.echoTone; lastStr = p.strength;
            const double d = std::clamp (p.duration, 0.0, 1.0), e = std::clamp (p.echoTone, 0.0, 1.0), h = std::clamp (p.strength, 0.0, 1.0);
            for (auto& s : ch)
            {   // 0 = T7's collector (27k), 1 = top of DURATION, 2 = its wiper, 3 = top of STRENGTH, 4 = ECHO TONE wiper, 5 = STRENGTH wiper
                auto& n = s.play; n.begin (fs);
                n.res (0, -1, 27e3); n.res (0, 1, 47e3); n.res (1, 2, 50e3 * (1.0 - d)); n.res (2, -1, 50e3 * d); n.res (2, -1, 330e3);
                n.res (0, 3, 150e3); n.res (3, 4, 250e3 * e); n.res (4, -1, 250e3 * (1.0 - e));
                n.res (3, 5, 50e3 * (1.0 - h)); n.res (5, -1, 50e3 * h); n.res (5, -1, 600e3);
                n.cap (1, -1, 1e-9); n.cap (4, -1, 6.8e-9);
                n.build();
            }
        }
        if (std::abs (p.wear - lastWear) > 1e-3)
        {
            lastWear = p.wear;
            for (auto& s : ch) s.wearLp.setLowPass (fs, 20000.0 * std::pow (0.14, p.wear), 0.6);
        }
    }

    // in: what goes into input I and input II (volts at the jacks), per side. out: volts at the 1 V output
    inline void process (const double (&in1)[2], const double (&in2)[2], double (&out)[2])
    {
        const int nPre = par.output == mono ? 1 : 2;
        tr.step (par.wow * 1.2 + par.wear * 0.5);
        const bool run = tr.running();
        if (! run && dirty && tr.stopped > 3.0) { for (auto& s : ch) s.track.reset(); dirty = false; }   // left alone: a clean start
        double w[2] {}, fb[2] {}, echo[2] {};
        const double drop = dropout (run);
        for (int c = 0; c < nPre; ++c) w[c] = preamp (ch[c], in1[c], in2[c]);
        if (nPre == 1) w[1] = w[0];
        for (int c = 0; c < nPre; ++c) playback (ch[c], run, drop, echo[c], fb[c]);
        if (nPre == 1) { echo[1] = echo[0]; fb[1] = fb[0]; }
        double send[2] { w[0], w[1] };
        if (par.output == pingpong) { send[0] = 0.5 * (w[0] + w[1]); send[1] = 0.0; std::swap (fb[0], fb[1]); }
        for (int c = 0; c < nPre; ++c) record (ch[c], send[c], fb[c], run);
        for (int c = 0; c < 2; ++c)
        {
            if (c >= nPre) { out[c] = out[0]; continue; }
            // T5 and T6 share their load, 22k // 22k
            out[c] = echomini::rails ((par.dry * q5 (w[c]) + q5 (echo[c])) * kLoad, 12.0, 9.0);
        }
        meterRec = std::max (meterRec * 0.99995, std::abs (ch[0].lastRec) + std::abs (ch[1].lastRec) * (nPre - 1));
    }

    double recordLevel() const { return meterRec / kZener; }                  // 1 = the zeners
    double timeNowMs() const { return tr.x / fs * 1000.0; }
    double tapeSpeed() const { return tr.speed; }

private:
    static constexpr double kLoad = 11e3, kZener = 6.2;
    static constexpr double kRecNominal = 1.2 * 1.41421356;     // 1.2 V at the record head plays back as 1 V at T7

    struct Shelf     // (1 + s / wz) / (1 + s / wp), bilinear
    {
        double b0 = 1, b1 = 0, a1 = 0, z = 0;
        void set (double fs, double fz, double fp)
        {
            const double kz = fs / (kPi * fz), kp = fs / (kPi * fp);
            b0 = (1 + kz) / (1 + kp); b1 = (1 - kz) / (1 + kp); a1 = (1 - kp) / (1 + kp);
        }
        inline double process (double x) { const double y = b0 * x + z; z = b1 * x - a1 * y; return y; }
    };
    struct Side
    {
        echomini::RcNet<4, 2> tone;
        echomini::RcNet<6, 2> play;
        echomini::Track track;
        OnePole hpIn, hpIn2, hpVol, hpRec, low1;
        Shelf emph, deem;
        tape::Oxide oxide; tape::Noise noise;
        Biquad f[6], wearLp, hissHp;
        double lastRec = 0.0;
        void reset()
        {
            tone.reset(); play.reset(); track.reset(); oxide.reset(); emph.z = deem.z = 0.0; lastRec = 0.0;
            for (auto* o : { &hpIn, &hpIn2, &hpVol, &hpRec, &low1 }) o->reset();
            for (auto& b : f) b.reset();
            wearLp.reset(); hissHp.reset();
        }
    };

    inline double preamp (Side& s, double a, double b)
    {
        // T1, T3: 18k // the 50k pot
        const double v1 = echomini::rails (q1 (s.hpIn.highPass (a) * kPad) * 13.2e3, 9.0, 8.0);
        const double v3 = echomini::rails (q1 (s.hpIn2.highPass (b) * kPad) * 13.2e3, 9.0, 8.0);
        // T4 (npn) pulls the node down, T2 (pnp) pushes it up: their curvatures are opposite
        double i = q2 (v3 * g2) - q2 (-v1 * g1);
        i = s.hpVol.highPass (i);
        const double lim = echomini::rails (i * 14.0e3, 11.0, 9.5) / 14.0e3;     // 11 V standing on 24 V
        s.tone.step (lim);
        return s.tone.v[3];
    }

    inline void record (Side& s, double w, double fb, bool run)
    {
        // T11 (0.16 V in, 0.17 V out) through 28k + 82k; the wiper of DURATION through 220k; T12's bootstrapped base, about 300k
        static constexpr double g = 1.0 / 110e3 + 1.0 / 220e3 + 1.0 / 300e3;
        const double vb = par.hall ? s.hpRec.highPass ((w * 1.06 / 82e3 * 0.98 + fb / 220e3) / g) : s.hpRec.highPass (0.0);
        double v = q12 (s.emph.process (vb)) * 10.3e3;
        const double a = std::abs (v);                               // zeners behind the 12k collector load
        if (a > 0.7 * kZener) v = std::copysign (0.7 * kZener + 0.38 * kZener * std::tanh ((a - 0.7 * kZener) / (0.38 * kZener)), v);
        s.lastRec = v;
        if (! run) return;
        const double worn = 1.0 + 0.8 * par.wear;                    // a worn tape saturates earlier
        const double m = s.oxide.process (v * worn / kOxide, par.magnetic) * kOxide / worn;
        s.track.record (m * std::min (1.0, tr.speed * 1.2), tr.S + tr.x);
        dirty = true;
    }

    inline void playback (Side& s, bool run, double drop, double& echo, double& fb)
    {
        double v = run ? s.track.play (tr.S) * std::min (1.0, tr.speed) * drop : 0.0;     // a head gives the rate of change: slow = quiet
        const double h = s.hissHp.process (s.noise.next()) * par.hiss * par.hiss * 0.035 * (run ? 1.0 : 0.3);
        v = s.deem.process (v + h);
        v = s.low1.highPass (v);
        for (auto& b : s.f) v = b.process (v);
        if (par.wear > 1e-3) v = s.wearLp.process (v);
        // 1.2 V recorded -> 1 V at T7's collector, whose load (27k and the network) is in the matrix
        v = echomini::rails (v * kPlay, 14.0, 7.5);
        s.play.step (v / 27e3 * 1.43);
        fb = s.play.v[2]; echo = s.play.v[5];
    }

    // worn oxide: now and then a short dip, and one at the splice each time the loop comes round
    inline double dropout (bool run)
    {
        if (par.wear < 0.01) return 1.0;
        if (run)
        {
            dropT -= tr.speed / fs;
            splice += tr.speed / fs;
            if (dropT <= 0.0)
            {
                const double r = 0.5 * (rnd.next() + 1.0);
                if (dropTo < 1.0) { dropTo = 1.0; dropT = (0.05 + 1.6 * r) * (1.3 - par.wear); }
                else { dropTo = 1.0 - par.wear * (0.15 + 0.65 * r); dropT = 0.008 + 0.05 * r; }
            }
            if (splice > echomini::Transport::kLoopSeconds) { splice = 0.0; dropTo = 1.0 - 0.6 * par.wear; dropT = 0.012; }
        }
        dropG += (dropTo - dropG) * 250.0 / fs;
        return dropG;
    }

    static constexpr double kOxide = 5.2, kPlay = 1.0 / 1.2;
    double fs = 96000.0, g1 = 0.1, g2 = 0.0, meterRec = 0.0;
    double lastTone = -1, lastDur = -1, lastEt = -1, lastStr = -1, lastWear = -1;
    double dropT = 0.0, dropG = 1.0, dropTo = 1.0, splice = 0.0;
    bool dirty = false;
    Params par;
    echomini::Bjt q1, q2, q5, q12;
    echomini::Transport tr;
    tape::Noise rnd { 0x5EED1u };
    Side ch[2];
};

} // namespace decade
