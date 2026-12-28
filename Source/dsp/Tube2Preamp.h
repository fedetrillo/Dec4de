// Tube2Preamp.h - TUB3 II: three-channel guitar preamp, op-amp channels into a 12AX7 on real plate
// voltage (drawn from a 1997 German service schematic of a desktop valve preamp, "preamp" + "power
// supply / select section" sheets).
//
//   input   1M, NE5532 x2 (gain 2, then 1 + 15k / 6k8; the lead channel switches 220R across the
//           6k8 for about +27 dB) -> 220n -> channel bus
//   CH1     CLEAN: 3k3 -> VOLUME 250k log (220p bright cap over the top) -> NE5532, 1 + 10k / 6k8,
//           treble lift through 1k + 15n
//   CH2     CRUNCH: 3k3 -> GAIN 250k log (470p bright cap) -> NE5532, 1 + 15k / 500R above ~340 Hz
//           -> 1k + 470R into a back-to-back 6V8 zener pair (hard symmetric clip)
//   CH3     LEAD: 3k3 -> 10n / 100k + 100k + 47n pre-shaping around GAIN 250k log -> NE5532,
//           1 + 10k / 470R with 3V9 + 4V7 zeners across the 10k (asymmetric soft clip)
//   valve   12AX7 on 280 V, both halves with 100k plate loads. V1a: 10k unbypassed cathode
//           (CH3 adds 4k7 + 470n across it), 10n / 330k coupling, about 1/2 divider with a
//           2n2 treble shunt into V1b (1k unbypassed cathode), 47n out.
//           CH1 drives the grid through 470k || 100p, CH2/CH3 through 47k (relay).
//   tone    passive TREBLE 250k log / BASS 1M log / MID 25k log with 680p, 22n, 22n and 33k,
//           NE5532 buffer
//   CH3     VOICING 50k lin bridged-T into a Sallen-Key low-pass (47k, 47k, 680p, 330p, gain 2.25)
//   out     per-channel VOLUME (CH2, CH3: 10k lin), MASTER 50k log, NE5532 gain 2
//   mixer   speaker emulation: 2nd-order high-pass at ~117 Hz (Q ~1.7), LC traps at 4.9 / 8.8 / 19 kHz
//
// The op-amp channels are solved with CircuitStage (exact linear network + Newton on the op-amps
// and diodes); the triodes run on their load lines (Koren model, cathode degeneration included,
// grid current and blocking); the tone stack and the voicing filter are solved as linear networks.
// Where the scan leaves the wiring ambiguous (the interstage network and the mixer-out LC filter)
// the model follows the component values with a plain topology, noted inline.
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include "CircuitStage.h"
#include "CityAmp.h"
#include "Filters.h"

namespace decade
{
namespace tube2
{
    // 250k A-taper (log) pot: fraction of the track below the wiper
    inline double logTaper (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }

    // A triode with plate load Rp and an unbypassed cathode resistor Rk, as a table: grid signal -> plate signal.
    struct TriodeTable
    {
        std::vector<double> out, ig;
        double vMin = -20.0, vMax = 8.0, scale = 1.0, gain0 = 0.0;
        static constexpr int kN = 1024;

        static TriodeTable build (double B, double Rp, double Rk, double Rs, double vMin, double vMax)
        {
            TriodeTable t; t.vMin = vMin; t.vMax = vMax;
            const auto& tube = city::ECC83;
            auto plateCurrent = [&] (double v, double& igOut)
            {
                // unknown Ip: Vk = Ip Rk, grid through Rs with grid current, Vp = B - Ip Rp
                double lo = 0.0, hi = B / (Rp + Rk);
                double vgk = 0.0;
                for (int it = 0; it < 48; ++it)
                {
                    const double ip = 0.5 * (lo + hi), vk = ip * Rk;
                    // vg + Rs Ig(vg - vk) = v
                    double gl = v - 300.0, gh = v;
                    for (int j = 0; j < 40; ++j)
                    {
                        const double m = 0.5 * (gl + gh);
                        (m + Rs * city::gridI (m - vk) > v ? gh : gl) = m;
                    }
                    vgk = 0.5 * (gl + gh) - vk;
                    const double f = ip - city::korenIp (tube, vgk, B - ip * Rp - vk);
                    (f > 0.0 ? hi : lo) = ip;
                }
                igOut = city::gridI (vgk);
                return 0.5 * (lo + hi);
            };
            double dummy;
            const double ipq = plateCurrent (0.0, dummy);
            t.out.resize (kN); t.ig.resize (kN);
            for (int i = 0; i < kN; ++i)
            {
                const double v = vMin + (vMax - vMin) * i / (kN - 1);
                double g = 0.0;
                t.out[(size_t) i] = -(plateCurrent (v, g) - ipq) * Rp;
                t.ig[(size_t) i] = g;
            }
            t.scale = (kN - 1) / (vMax - vMin);
            const int i0 = (int) ((0.0 - vMin) * t.scale);
            t.gain0 = (t.out[(size_t) i0 + 1] - t.out[(size_t) i0 - 1]) * t.scale * 0.5;
            return t;
        }
    };

    // the three tables, built once and shared by every instance
    inline const TriodeTable& v1aClean() { static const TriodeTable t = TriodeTable::build (280.0, 100e3, 10e3, 48e3, -60.0, 12.0); return t; }
    inline const TriodeTable& v1aLead()  { static const TriodeTable t = TriodeTable::build (280.0, 100e3, 3.2e3, 48e3, -40.0, 12.0); return t; }
    inline const TriodeTable& v1b()      { static const TriodeTable t = TriodeTable::build (280.0, 100e3, 1.0e3, 220e3, -30.0, 10.0); return t; }

    // runs a table with its coupling cap / grid leak (blocking) and the Miller roll-off
    class Triode
    {
    public:
        void setup (const TriodeTable* table, double cc, double rleak, double millerHz) { t = table; Cc = cc; Rleak = rleak; mHz = millerHz; }
        void prepare (double fs) { dt = 1.0 / fs; miller.set (fs, mHz); reset(); }
        void reset() { vc = 0.0; miller.reset(); }
        double gain() const { return t->gain0; }
        inline double process (double x)
        {
            const double v = miller.lp (x - vc);
            double f = std::clamp ((v - t->vMin) * t->scale, 0.0, (double) TriodeTable::kN - 1.001);
            const int i = (int) f; const double a = f - i;
            const double y = t->out[(size_t) i] + a * (t->out[(size_t) i + 1] - t->out[(size_t) i]);
            const double g = t->ig[(size_t) i] + a * (t->ig[(size_t) i + 1] - t->ig[(size_t) i]);
            vc += dt / Cc * ((x - vc) / Rleak + g);
            return y;
        }
    private:
        const TriodeTable* t = nullptr;
        double Cc = 22e-9, Rleak = 1e6, mHz = 20000.0, vc = 0.0, dt = 1.0 / 48000.0;
        city::OnePoleTPT miller;
    };
}

// One channel of the preamp, from the input jack to the master output.
class Tube2Preamp
{
public:
    enum Channel { clean = 0, crunch = 1, lead = 2 };
    struct Params
    {
        double gain = 0.5, volume = 0.5, voicing = 0.5;   // per channel (CH1: volume only)
        double bass = 0.5, mid = 0.5, treble = 0.5, master = 0.5;
    };

    explicit Tube2Preamp (int channel = crunch) : ch (std::clamp (channel, 0, 2))
    {
        v1a.setup (ch == lead ? &tube2::v1aLead() : &tube2::v1aClean(), 100e-9, 1e6, ch == clean ? 9000.0 : 30000.0);
        v1b.setup (&tube2::v1b(), 10e-9, 330e3, 14000.0);
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        front = CircuitStage(); buildFront(); front.finalise (fs);
        post = CircuitStage(); buildPost(); post.finalise (fs);
        first = true;
        setParams (current);
        front.reset(); post.reset();
        v1a.prepare (fs); v1b.prepare (fs);
        inter.set (fs, 6000.0);
        inter.reset();
    }
    void reset() { front.reset(); post.reset(); v1a.reset(); v1b.reset(); inter.reset(); }

    void setParams (const Params& p)
    {
        current = p;
        if (fs <= 0.0) return;
        bool rf = first, rp = first;
        auto changed = [&] (double a, double b) { return first || a != b; };
        auto splitPot = [] (CircuitStage& c, int top, int bot, double R, double below)
        {
            c.setResistance (top, std::max (1.0, R * (1.0 - below)));
            c.setResistance (bot, std::max (1.0, R * below));
        };
        if (ch == clean && changed (p.volume, applied.volume)) { splitPot (front, rPotTop, rPotBot, 250e3, tube2::logTaper (p.volume)); rf = true; }
        if (ch != clean && changed (p.gain, applied.gain))     { splitPot (front, rPotTop, rPotBot, 250e3, tube2::logTaper (p.gain)); rf = true; }
        if (changed (p.treble, applied.treble) || changed (p.bass, applied.bass) || changed (p.mid, applied.mid))
        {
            splitPot (post, rTrebTop, rTrebBot, 250e3, tube2::logTaper (p.treble));
            post.setResistance (rBass, std::max (10.0, 1e6 * tube2::logTaper (p.bass)));
            post.setResistance (rMid, std::max (10.0, 25e3 * tube2::logTaper (p.mid)));
            rp = true;
        }
        if (ch == lead && changed (p.voicing, applied.voicing))
        {
            const double x = std::clamp (p.voicing, 0.0, 1.0);
            post.setResistance (rVoiceA, std::max (10.0, 50e3 * (1.0 - x)));
            post.setResistance (rVoiceB, std::max (10.0, 50e3 * x));
            rp = true;
        }
        if (rf) front.rebuild();
        if (rp) post.rebuild();
        // channel volume (CH2/CH3: 4k7 over a 10k lin pot) and MASTER (50k log, IC buffer x2)
        const double v = std::clamp (p.volume, 0.0, 1.0);
        chanVol = ch == clean ? 1.0 : (10e3 * v) / (4.7e3 + 10e3);
        masterGain = 2.0 * tube2::logTaper (p.master);
        applied = p; first = false;
    }

    // guitar volts in, preamp line-out volts
    inline double process (double vin)
    {
        const double g = front.process (vin, nGrid);
        double x = v1a.process (g);
        x = inter.lp (x) * 0.5;                    // 10n / 330k into the ~1/2 divider with its 2n2 shunt
        x = v1b.process (x);
        x = post.process (x, nPostOut);
        return x * chanVol * masterGain;
    }

    double tubeGain (int i) const { return i == 0 ? v1a.gain() : v1b.gain(); }
    CircuitStage& frontStage() { return front; }
    int channel() const { return ch; }

private:
    void buildFront()
    {
        static constexpr double kA = 1.0e5, kSat = 10.5, kRo = 50.0;   // NE5532 on +/-12 V
        auto& k = front;
        // ---- input buffer and gain stage
        k.setInput ("j", 1e3);
        k.addCapacitor ("j", "p1", 22e-9);
        k.addResistor ("p1", "0", 1e6);
        k.addOpAmp ("p1", "m1", "o1", kA, kSat, kRo);
        k.addResistor ("o1", "m1", 3.3e3);
        k.addCapacitor ("o1", "m1", 220e-12);
        k.addResistor ("m1", "g1", 3.3e3);
        k.addCapacitor ("g1", "0", 10e-6);
        k.addCapacitor ("o1", "p2", 47e-9);
        k.addResistor ("p2", "0", 22e3);
        k.addOpAmp ("p2", "m2", "o2", kA, kSat, kRo);
        k.addResistor ("o2", "m2", 15e3);
        k.addCapacitor ("o2", "m2", 220e-12);
        k.addCapacitor ("m2", "n9", 2.2e-6);
        k.addResistor ("n9", "0", 6.8e3);
        if (ch == lead) k.addResistor ("n9", "0", 220.0);           // lead boost (switched by the 4053)
        k.addCapacitor ("o2", "bus", 220e-9);
        k.addResistor ("bus", "0", 10e3);

        if (ch == clean)
        {
            k.addResistor ("bus", "t", 3.3e3);
            rPotTop = k.addResistor ("t", "w", 125e3);
            rPotBot = k.addResistor ("w", "0", 125e3);
            k.addCapacitor ("t", "w", 220e-12);
            k.addOpAmp ("w", "m", "o", kA, kSat, kRo);
            k.addResistor ("o", "m", 10e3);
            k.addCapacitor ("o", "m", 47e-12);
            k.addResistor ("m", "a", 1e3);    k.addCapacitor ("a", "0", 15e-9);
            k.addResistor ("m", "b", 6.8e3);  k.addCapacitor ("b", "0", 470e-9);
            k.addResistor ("o", "x", 1e3);
            // relay: 470k || 100p into the 1M grid leak
            k.addCapacitor ("x", "c", 100e-9);
            k.addResistor ("c", "r", 470e3);
            k.addCapacitor ("c", "r", 100e-12);
        }
        else if (ch == crunch)
        {
            k.addResistor ("bus", "t", 3.3e3);
            rPotTop = k.addResistor ("t", "w", 125e3);
            rPotBot = k.addResistor ("w", "0", 125e3);
            k.addCapacitor ("t", "w", 470e-12);
            k.addOpAmp ("w", "m", "o", kA, kSat, kRo);
            k.addResistor ("o", "m", 15e3);
            k.addCapacitor ("o", "m", 47e-12);
            k.addResistor ("m", "a", 1e3);    k.addCapacitor ("a", "0", 2.2e-6);
            k.addResistor ("m", "b", 1e3);    k.addCapacitor ("b", "0", 470e-9);
            k.addResistor ("o", "x1", 1e3);
            k.addResistor ("x1", "x", 470.0);
            k.addDiodePair ("x", "0", 4.2e-14, 12.0);                // 6V8 + 6V8 back to back: knee ~ +/-7.4 V
            k.addCapacitor ("x", "c", 100e-9);
            k.addResistor ("c", "r", 47e3);
        }
        else
        {
            k.addResistor ("bus", "n1", 3.3e3);
            k.addCapacitor ("n1", "n2", 10e-9);
            k.addResistor ("n1", "n3", 100e3);
            k.addResistor ("n3", "w", 100e3);
            k.addCapacitor ("n3", "0", 47e-9);
            rPotTop = k.addResistor ("n2", "w", 125e3);
            rPotBot = k.addResistor ("w", "0", 125e3);
            k.addCapacitor ("n2", "n2b", 220e-12);
            k.addResistor ("n2b", "w", 22e3);
            k.addOpAmp ("w", "m", "o", kA, kSat, kRo);
            k.addResistor ("o", "m", 10e3);
            k.addDiode ("o", "m", 7.6e-15, 8.0);                    // 4V7 zener + 3V9 forward: ~5.3 V
            k.addDiode ("m", "o", 3.6e-13, 8.0);                    // 3V9 zener + 4V7 forward: ~4.5 V
            k.addResistor ("m", "a", 470.0); k.addCapacitor ("a", "0", 1e-6);
            k.addCapacitor ("o", "c", 100e-9);
            k.addResistor ("c", "r", 47e3);
        }
        k.addResistor ("r", "0", 1e6);                                   // R48 grid leak
        k.addResistor ("r", "g", 1e3);                                   // R47 grid stopper
        k.addResistor ("g", "0", 10e6);                                  // (keeps the node defined)
        nGrid = k.node ("g");
    }

    void buildPost()
    {
        auto& k = post;
        // V1b plate (output impedance ~ 100k || (rp + (mu+1) Rk) ~ 62k) -> 47n -> tone stack
        k.setInput ("pl", 62e3);
        k.addCapacitor ("pl", "T", 47e-9);
        k.addResistor ("T", "0", 1e6);
        k.addCapacitor ("T", "tt", 680e-12);                              // treble cap
        rTrebTop = k.addResistor ("tt", "tw", 125e3);
        rTrebBot = k.addResistor ("tw", "tb", 125e3);
        k.addResistor ("T", "s", 33e3);                                   // slope resistor
        k.addCapacitor ("s", "tb", 22e-9);                                // bass cap
        rBass = k.addResistor ("tb", "mt", 500e3);
        k.addCapacitor ("s", "mt", 22e-9);                                // mid cap
        rMid = k.addResistor ("mt", "0", 12.5e3);
        k.addResistor ("tw", "0", 1e6);                                   // buffer input
        k.addLinearAmp ("tw", "0", "b1", 1.0, 50.0);                      // NE5532 follower
        k.addResistor ("b1", "0", 10e3);
        if (ch == lead)
        {
            // 220n / 4k7 into the VOICING bridged-T, then the Sallen-Key low-pass (x2.25)
            k.addCapacitor ("b1", "va", 220e-9);
            k.addResistor ("va", "A", 4.7e3);
            k.addCapacitor ("A", "B", 1e-9);
            k.addResistor ("A", "D", 33e3);
            k.addResistor ("D", "B", 47e3);
            k.addCapacitor ("D", "P", 22e-9);
            rVoiceA = k.addResistor ("P", "0", 25e3);
            k.addCapacitor ("A", "E", 47e-9);
            rVoiceB = k.addResistor ("E", "0", 25e3);
            k.addCapacitor ("E", "F", 47e-9);
            k.addResistor ("F", "0", 2.2e3);
            k.addResistor ("B", "0", 100e3);
            k.addResistor ("B", "sp", 47e3);
            k.addCapacitor ("sp", "0", 330e-12);
            k.addCapacitor ("out", "B", 680e-12);
            k.addLinearAmp ("sp", "0", "out", 2.25, 50.0);
            k.addResistor ("out", "0", 10e3);
        }
        else
        {
            k.addCapacitor ("b1", "out", 220e-9);
            k.addResistor ("out", "0", 47e3);
        }
        nPostOut = k.node ("out");
    }

    int ch;
    CircuitStage front, post;
    tube2::Triode v1a, v1b;
    city::OnePoleTPT inter;
    Params current, applied;
    double fs = 0.0, chanVol = 1.0, masterGain = 1.0;
    bool first = true;
    int rPotTop = 0, rPotBot = 0, rTrebTop = 0, rTrebBot = 0, rBass = 0, rMid = 0, rVoiceA = 0, rVoiceB = 0;
    int nGrid = 0, nPostOut = 0;
};

// The MIXER output: the preamp's own speaker emulation (op-amp high-pass + LC traps).
class Tube2SpeakerSim
{
public:
    void prepare (double fs)
    {
        // Sallen-Key high-pass: 47k / 3k9 with 2 x 100n -> 117 Hz, Q 1.7 (the cab's low resonance)
        f[0].setHighPass (fs, 117.0, 1.7);
        f[1].setLowPass (fs, 4900.0, 0.85);        // 4.7 mH / 220n
        f[2].setPeak (fs, 8800.0, 1.1, -18.0);     // 2.2 mH / 150n trap (10R + 100R)
        f[3].setPeak (fs, std::min (18900.0, 0.42 * fs), 0.5, -12.0);   // 470 uH / 150n trap
        f[4].setPeak (fs, 2400.0, 0.9, 2.5);       // upper-mid bump left by the low-pass corner
        for (auto& b : f) b.reset();
    }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[5];
};

} // namespace decade
