// B115Preamp.h - an all-valve bass preamp: the 70s B-15R-style front end (input triode, ULTRA LO network,
// GAIN, driver triode with the ULTRA HI cathode cap) into the four-band active EQ of the later
// B-100R-style heads, then VOLUME and an output triode. Drawn from a 2021 KiCad schematic of a
// home-built "B115R" (rev 2.0, one 12AX7 pair, 200-380 V from a DC-DC converter; modelled at 300 V).
//
//   in      100n / 1M, 33k grid stopper, 1M grid leak
//   V1b     12AX7, 100k plate, 1k5 cathode bypassed by 22u                       (~ x 55)
//   ULTRA   100n -> 100k + 470p / 220k + 4n7 + 220k / 330k (two-pole switch). OFF: a flat -6.6 dB
//   LO      pad. ON: +2 dB at 40 Hz, -11 dB at 500 Hz, flat again above 4 kHz. The KiCad drawing
//           wires the second pole slightly differently from the B-15R service sheet it was copied
//           from (it would give a treble boost instead of the scoop); the model follows the
//           service sheet, which gives the published "ultra low" curve.
//   GAIN    1M log -> 100n -> V1a grid, 1M grid return to the middle of the cathode resistor
//   V1a     12AX7, 100k plate, 1k5 + 1k5 unbypassed (bias from the lower 1k5)             (~ x 20)
//   ULTRA   33n across the cathode (switch shorts the 100k in series with it): +9.7 dB shelf,
//   HI      1.6 kHz -> 4.9 kHz
//   EQ      100n -> 1M trim (at full) -> 680R / 15k / 15k / 680R Baxandall chain around V2b with four
//           50k lin pots (BASS 680n, LOW MID 33n, HI MID 4n7, TREBLE 680p) feeding a 22k-33k-68k-100k
//           ladder into the grid; 47k + 47k with 33p for HF stability. V1a's high plate impedance
//           drives it, so the boosts top out near +4..+5 dB while the cuts reach -11..-17 dB.
//   VOLUME  500k log -> V2a grid (1M)
//   V2a     12AX7, 100k plate, 1k5 bypassed, 100n into 470k: the line out                 (~ x 50)
//
// Triodes run on their load lines (Koren 12AX7, grid current with coupling-cap blocking, Miller
// roll-off from the source impedance); the passive networks and the EQ are solved exactly with
// CircuitStage. V2b never leaves its linear range inside the EQ loop, so it is a linear stage there.
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include "CircuitStage.h"
#include "CityAmp.h"

namespace decade
{
namespace b115
{
    // A-taper (log) pot: fraction of the track below the wiper
    inline double logTaper (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }

    // grid signal -> open-circuit plate signal of a 12AX7 with plate load Rp.
    // rkAc: the unbypassed cathode resistance the signal sees; rkBias: the resistance that sets the bias
    // (vgk at rest = -Ipq rkBias); rs: grid source resistance (grid current).
    struct TriodeTable
    {
        std::vector<double> out, ig;
        double vMin = -20.0, vMax = 8.0, scale = 1.0, gain0 = 0.0, ipq = 0.0;
        static constexpr int kN = 4096;

        static TriodeTable build (double B, double Rp, double rkAc, double rkBias, double rkDcTotal, double rs, double vMin, double vMax)
        {
            TriodeTable t; t.vMin = vMin; t.vMax = vMax;
            const auto& tube = city::ECC83;
            // quiescent point: Ip = f(-Ip rkBias, B - Ip (Rp + rkDcTotal))
            double lo = 0.0, hi = B / (Rp + rkDcTotal);
            for (int it = 0; it < 60; ++it)
            {
                const double ip = 0.5 * (lo + hi);
                const double f = ip - city::korenIp (tube, -ip * rkBias, B - ip * (Rp + rkDcTotal));
                (f > 0.0 ? hi : lo) = ip;
            }
            const double ipq = 0.5 * (lo + hi);
            t.ipq = ipq;
            const double vkq = ipq * rkDcTotal, vbias = -ipq * rkBias;
            auto plate = [&] (double v, double& igOut)
            {
                double l = 0.0, h = B / Rp;
                double vgk = 0.0;
                for (int it = 0; it < 48; ++it)
                {
                    const double ip = 0.5 * (l + h);
                    const double dvk = (ip - ipq) * rkAc;
                    // grid: v through rs with grid current: vg' + rs Ig(vg') = v (vg' relative to rest)
                    double gl = v - 300.0, gh = v;
                    for (int j = 0; j < 40; ++j)
                    {
                        const double m = 0.5 * (gl + gh);
                        (m + rs * city::gridI (vbias + m - dvk) > v ? gh : gl) = m;
                    }
                    vgk = vbias + 0.5 * (gl + gh) - dvk;
                    const double vpk = B - ip * Rp - (vkq + dvk);
                    const double f = ip - city::korenIp (tube, vgk, vpk);
                    (f > 0.0 ? h : l) = ip;
                }
                igOut = city::gridI (vgk);
                return 0.5 * (l + h);
            };
            t.out.resize (kN); t.ig.resize (kN);
            double dummy;
            const double ip0 = plate (0.0, dummy);
            for (int i = 0; i < kN; ++i)
            {
                const double v = vMin + (vMax - vMin) * i / (kN - 1);
                double g = 0.0;
                t.out[(size_t) i] = -(plate (v, g) - ip0) * Rp;
                t.ig[(size_t) i] = g;
            }
            t.scale = (kN - 1) / (vMax - vMin);
            const int i0 = (int) ((0.0 - vMin) * t.scale);
            t.gain0 = (t.out[(size_t) i0 + 1] - t.out[(size_t) i0 - 1]) * t.scale * 0.5;
            return t;
        }
    };

    // V1 runs about 20 V below the 300 V rail (10k dropper), V2 straight off it
    inline const TriodeTable& v1b() { static const TriodeTable t = TriodeTable::build (280.0, 100e3, 0.0,   1.5e3, 1.5e3, 33e3,  -40.0, 12.0);  return t; }
    inline const TriodeTable& v1a() { static const TriodeTable t = TriodeTable::build (280.0, 100e3, 3.0e3, 1.5e3, 3.0e3, 100e3, -160.0, 24.0); return t; }
    inline const TriodeTable& v2a() { static const TriodeTable t = TriodeTable::build (300.0, 100e3, 0.0,   1.5e3, 1.5e3, 68e3,  -120.0, 16.0); return t; }

    class Triode
    {
    public:
        void setup (const TriodeTable* table, double cc, double rleak) { t = table; Cc = cc; Rleak = rleak; }
        void prepare (double fs) { this->fs = fs; dt = 1.0 / fs; miller.set (fs, mHz); reset(); }
        void setMiller (double hz) { mHz = hz; if (fs > 0.0) miller.set (fs, hz); }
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
        double Cc = 100e-9, Rleak = 1e6, mHz = 20000.0, vc = 0.0, dt = 1.0 / 48000.0, fs = 0.0;
        city::OnePoleTPT miller;
    };

    // first-order shelf by bilinear transform: unity at DC, (fp / fz) at HF; fz < fp boosts
    struct Shelf1
    {
        double b0 = 1, b1 = 0, a1 = 0, z = 0;
        void set (double fs, double fz, double fp, bool on)
        {
            if (! on) { b0 = 1; b1 = 0; a1 = 0; return; }
            const double c = 2.0 * fs;
            const double wz = 2.0 * 3.14159265358979 * fz, wp = 2.0 * 3.14159265358979 * std::min (fp, 0.45 * fs);
            // H(s) = (1 + s / wz) / (1 + s / wp)
            const double n0 = 1.0 + c / wz, n1 = 1.0 - c / wz, d0 = 1.0 + c / wp, d1 = 1.0 - c / wp;
            b0 = n0 / d0; b1 = n1 / d0; a1 = d1 / d0;
        }
        void reset() { z = 0; }
        inline double process (double x) { const double y = b0 * x + z; z = b1 * x - a1 * y; return y; }
    };
}

class B115Preamp
{
public:
    struct Params
    {
        double gain = 0.5, bass = 0.5, loMid = 0.5, hiMid = 0.5, treble = 0.5, volume = 0.5;
        bool ultraLo = false, ultraHi = false;
    };

    B115Preamp()
    {
        v1b.setup (&b115::v1b(), 100e-9, 1e6);
        v1a.setup (&b115::v1a(), 100e-9, 1e6);
        v2a.setup (&b115::v2a(), 100e-9, 333e3);
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        ulo = CircuitStage(); buildUltraLo(); ulo.finalise (fs);
        eq = CircuitStage(); buildEq(); eq.finalise (fs);
        first = true;
        v1b.prepare (fs); v1a.prepare (fs); v2a.prepare (fs);
        v1b.setMiller (45000.0);
        setParams (current);
        ulo.reset(); eq.reset(); hi.reset();
        outHp.set (fs, 3.4); outHp.reset();
    }
    void reset() { ulo.reset(); eq.reset(); v1b.reset(); v1a.reset(); v2a.reset(); hi.reset(); outHp.reset(); }

    void setParams (const Params& p)
    {
        current = p;
        if (fs <= 0.0) return;
        auto changed = [&] (double a, double b) { return first || a != b; };
        bool ru = false, re = false;
        auto splitPot = [] (CircuitStage& c, int top, int bot, double R, double below)
        {
            c.setResistance (top, std::max (1.0, R * (1.0 - below)));
            c.setResistance (bot, std::max (1.0, R * below));
        };
        if (changed (p.gain, applied.gain))
        {
            const double k = b115::logTaper (p.gain);
            splitPot (ulo, rGainTop, rGainBot, 1e6, k);
            // wiper source impedance x ~35 pF of Miller input capacitance
            const double rs = std::max (2e3, 1e6 * k * (1.0 - k) + 4e3);
            v1a.setMiller (1.0 / (2.0 * 3.14159265358979 * rs * 35e-12));
            ru = true;
        }
        if (first || p.ultraLo != applied.ultraLo)
        {
            static constexpr double kOn = 0.05, kOff = 1e9;
            ulo.setResistance (sOutPQ,  p.ultraLo ? kOff : kOn);
            ulo.setResistance (sOutR9,  p.ultraLo ? kOff : kOn);
            ulo.setResistance (sInCQ,   p.ultraLo ? kOn : kOff);
            ulo.setResistance (sInD,    p.ultraLo ? kOn : kOff);
            ru = true;
        }
        if (first || p.ultraHi != applied.ultraHi)
            hi.set (fs, 1.6e3, 4.9e3, p.ultraHi);
        auto band = [&] (double knob, double prev, int toIn, int toOut)
        {
            if (! changed (knob, prev)) return;
            const double k = std::clamp (knob, 0.0, 1.0);   // clockwise: wiper towards the input end (boost)
            eq.setResistance (toIn,  std::max (1.0, 50e3 * (1.0 - k)));
            eq.setResistance (toOut, std::max (1.0, 50e3 * k));
            re = true;
        };
        band (p.bass,   applied.bass,   rB[0], rB[1]);
        band (p.loMid,  applied.loMid,  rL[0], rL[1]);
        band (p.hiMid,  applied.hiMid,  rH[0], rH[1]);
        band (p.treble, applied.treble, rT[0], rT[1]);
        if (changed (p.volume, applied.volume))
        {
            const double k = b115::logTaper (p.volume);
            splitPot (eq, rVolTop, rVolBot, 500e3, k);
            const double rs = std::max (2e3, 500e3 * k * (1.0 - k) + 2e3);
            v2a.setMiller (1.0 / (2.0 * 3.14159265358979 * rs * 100e-12));
            re = true;
        }
        if (ru) ulo.rebuild();
        if (re) eq.rebuild();
        applied = p; first = false;
    }

    // bass volts in, line-out volts
    inline double process (double vin)
    {
        double x = vin * (1e6 / 1.033e6);          // 100n / 1M, 33k into the 1M grid leak
        x = v1b.process (x);
        x = ulo.process (x, nGrid1a);
        x = v1a.process (hi.process (x));
        x = eq.process (x, nGrid2a);
        x = v2a.process (x);
        return outHp.hp (x) * (470e3 / 508.5e3);   // 100n into 470k
    }

    double tubeGain (int i) const { return i == 0 ? v1b.gain() : i == 1 ? v1a.gain() : v2a.gain(); }
    CircuitStage& ultraLoStage() { return ulo; }
    CircuitStage& eqStage() { return eq; }

private:
    void buildUltraLo()
    {
        auto& k = ulo;
        k.setInput ("pl", 38.5e3);                 // V1b plate: 100k || rp
        k.addCapacitor ("pl", "X", 100e-9);        // C3
        k.addResistor ("X", "A", 100e3);           // R4
        k.addCapacitor ("A", "Cc", 470e-12);       // C4
        k.addResistor ("Cc", "0", 3.3e6);          // R12
        k.addResistor ("X", "P", 220e3);           // R6
        k.addCapacitor ("P", "D", 4.7e-9);         // C2
        k.addResistor ("D", "0", 3.3e6);           // R10
        k.addResistor ("P", "Q", 220e3);           // R8
        k.addResistor ("P", "E", 330e3);           // R9
        sOutPQ = k.addResistor ("P", "Q", 0.05);   // ULTRA LO off: R8 shorted
        sOutR9 = k.addResistor ("E", "0", 0.05);   //               R9 to ground
        sInCQ  = k.addResistor ("Cc", "Q", 1e9);   // ULTRA LO on:  the 470p branch to the pot
        sInD   = k.addResistor ("D", "0", 1e9);    //               4n7 to ground
        rGainTop = k.addResistor ("Q", "W", 5e5);  // GAIN 1M log
        rGainBot = k.addResistor ("W", "0", 5e5);
        k.addCapacitor ("W", "G", 100e-9);         // C5
        k.addResistor ("G", "0", 1e6);             // R13 (to the cathode tap: bootstrapping ignored)
        nGrid1a = k.node ("G");
    }

    void buildEq()
    {
        auto& k = eq;
        k.setInput ("pl", 78.5e3);                 // V1a plate: 100k || (rp + 101 x 3k)
        k.addCapacitor ("pl", "c8", 100e-9);       // C8
        k.addResistor ("c8", "0", 1e6);            // trim, at full
        k.addResistor ("c8", "n1", 680.0);         // R23
        k.addResistor ("n1", "n2", 15e3);          // R17
        k.addResistor ("n2", "n3", 15e3);          // R21
        k.addResistor ("n3", "o", 680.0);          // R24
        const char* wipers[] = { "wb", "wl", "wh", "wt" };
        int* pots[] = { rB, rL, rH, rT };
        const double caps[] = { 680e-9, 33e-9, 4.7e-9, 680e-12 };
        const char* ladder[] = { "n2", "l2", "l3", "l4" };
        for (int i = 0; i < 4; ++i)
        {
            pots[i][0] = k.addResistor ("n1", wipers[i], 25e3);
            pots[i][1] = k.addResistor (wipers[i], "n3", 25e3);
            k.addCapacitor (wipers[i], ladder[i], caps[i]);
        }
        k.addResistor ("n2", "l2", 22e3);          // R28
        k.addResistor ("l2", "l3", 33e3);          // R29
        k.addResistor ("l3", "l4", 68e3);          // R30
        k.addResistor ("l4", "g", 100e3);          // R31
        k.addResistor ("n1", "m", 47e3);           // R18
        k.addResistor ("m", "n3", 47e3);           // R22
        k.addCapacitor ("m", "g", 33e-12);         // C16
        k.addResistor ("g", "0", 1e6);             // R32
        k.addLinearAmp ("0", "g", "pb", 61.7, 38.5e3);   // V2b: mu Rp / (rp + Rp), rp || Rp, inverting
        k.addCapacitor ("pb", "o", 100e-9);        // C12
        rVolTop = k.addResistor ("o", "vw", 250e3);// VOLUME 500k log
        rVolBot = k.addResistor ("vw", "0", 250e3);
        k.addResistor ("vw", "0", 1e6);            // R26
        nGrid2a = k.node ("vw");
    }

    CircuitStage ulo, eq;
    b115::Triode v1b, v1a, v2a;
    b115::Shelf1 hi;
    city::OnePoleTPT outHp;
    Params current, applied;
    double fs = 0.0;
    bool first = true;
    int rGainTop = 0, rGainBot = 0, rVolTop = 0, rVolBot = 0;
    int sOutPQ = 0, sOutR9 = 0, sInCQ = 0, sInD = 0;
    int rB[2] {}, rL[2] {}, rH[2] {}, rT[2] {};
    int nGrid1a = 0, nGrid2a = 0;
};

} // namespace decade
