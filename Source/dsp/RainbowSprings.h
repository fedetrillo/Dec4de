// RainbowSprings.h - a hi-fi reverberation amplifier of the early seventies, for between the record player and the living room (Sansui RA-500),
// from its service manual: eleven transistors and one tank with two springs, a pick-up for each.
//
//   in       each channel 2k2, 0u15 and a follower whose bias hangs from its own output (56k, 33u)
//   driver   68k from each side into ONE amplifier, so the springs hear the two together: 2.83 times (3k3 over 1k8), a complementary pair
//            with 15 ohms each, 47u and 22 ohms into the coil
//   recovery one spring is the left, the other the right: 30n and one transistor with 560 ohms bare and 39k above
//   time     REVERBERATION TIME is a 50k pot after that: it does not touch the springs, it lets more of them be heard, and so they last longer
//   mix      one transistor per side: the springs enter by its base, the straight sound by its emitter (3k3, 10u) and so does not turn over
//
// The driver and the two output amplifiers are the drawing solved whole (CircuitStage); the followers are taken as what they are, wires.
// The manual's figures are matched: 200 mV in, 300 mV out; 3 V in at most; the sound takes 3.2 s to go with the pot right up.
// Where the drawing and the parts list differ (0u01 or 0u03 into the recovery) this follows the list. Not in the manual: the gain of the
// transistors (400 the small ones, 150 the driver, 100 the pair), the coil (8 ohms, 1.25 mH) and how much the springs lose, which was put
// where the last figure and its "+-10 dB" response, with the springs as loud as the straight sound, come out.
//
// Additions: dry. And the TAPE MODE switch, which chose between two recorders and has none here, plays with the springs instead: only A,
// only B, or one after the other, as in dubbing a tape: the coil moves the first, and what comes out of it goes into the second.
// The springs have nothing above 5 kHz: driver and tank run at about 48 kHz.
#pragma once
#include <algorithm>
#include <cmath>
#include "CircuitStage.h"
#include "Filters.h"
#include "SpringTank.h"

namespace decade
{
class RainbowSprings
{
public:
    enum Path { onlyB, onlyA, both, aIntoB, bIntoA };              // in the order of the switch
    struct Params { double time = 0.5, dry = 1.0; Path path = both; };      // 0..1; dry = 0: the springs alone

    void prepare (double sampleRate)
    {
        rate = sampleRate; div = std::max (1, (int) std::lround (rate / 48000.0)); fs = rate / div;
        slew = 1.0 - std::exp (-32.0 / (0.012 * rate)); turn = 1.0 - std::exp (-1.0 / (0.010 * fs));
        build(); ring (1.0);
        for (int k = 0; k < 2; ++k) { spring[k].only (k); spring[k].prepare (fs); fold[k].setLowPass (rate, 16e3, k ? 1.31 : 0.54); }
        reset();
    }
    void reset()
    {
        p = want; drive.toRest (restDrive); for (auto& m : mix) { pot (m); m.rebuild(); m.toRest (restMix); }
        for (auto& t : spring) t.reset();
        for (auto& f : fold) f.reset();
        core = amps = 0.0; count = 0; tick = 0; for (int k = 0; k < 2; ++k) { y0[k] = y1[k] = picked[k] = 0.0; aim (k); now[k] = goal[k]; }
    }
    void set (const Params& np) { want = np; }      // every chunk; the pot and the switch glide by themselves

    // volts in, volts at the output jacks, in place. mono: one output amplifier with both springs, both sides the same
    void process (double& left, double& right, bool mono)
    {
        if ((++tick & 31) == 0) glide();
        const double sum = fold[1].process (fold[0].process (0.5 * (left + right)));
        if (++count >= div) { count = 0; for (int k = 0; k < 2; ++k) y0[k] = y1[k]; throughTank (sum); }
        const double t = div == 1 ? 1.0 : (double) count / (double) div; double wet[2]; for (int k = 0; k < 2; ++k) wet[k] = y0[k] + (y1[k] - y0[k]) * t;
        if (mono) { left = right = mix[0].process (p.dry * 0.5 * (left + right), out, 0.5 * (wet[0] + wet[1])); return; }
        left = mix[0].process (p.dry * left, out, wet[0]); right = mix[1].process (p.dry * right, out, wet[1]);
    }

    SpringTank& springs (int k) { return spring[k]; }
    void ring (double k) { for (auto& t : spring) t.ring (kRing * k); }          // 1 = the tank, which goes on for longer than the one of SpringTank.h
    double coil() const { return amps; }                                         // the current in the tank
    CircuitStage& stage (int k) { return k == 0 ? drive : mix[k - 1]; }          // for the test
    static constexpr double kGain = 1.5;                                         // of the straight sound, what the manual says

private:
    static constexpr double kRaw = 29.0, kSupply = 26.0, kIs = 1e-14, kL = 1.25e-3, kR = 0.8, kCore = 0.3, kLoss = 0.024, kDub = 0.65, kRing = 1.085;

    struct Route { double coil, other, heard[2]; };       // for each spring: what comes from the coil, from the other spring, and into which side it goes
    Route goalOf (int k) const
    {
        switch (want.path)
        {
            case onlyA:  return { 1.0, 0.0, { k == 0 ? 1.0 : 0.0, k == 0 ? 1.0 : 0.0 } };
            case onlyB:  return { 1.0, 0.0, { k == 1 ? 1.0 : 0.0, k == 1 ? 1.0 : 0.0 } };
            case aIntoB: return { k == 0 ? 1.0 : 0.0, k == 1 ? kDub : 0.0, { k == 0 ? 1.0 : 0.0, k == 1 ? 1.0 : 0.0 } };
            case bIntoA: return { k == 1 ? 1.0 : 0.0, k == 0 ? kDub : 0.0, { k == 0 ? 1.0 : 0.0, k == 1 ? 1.0 : 0.0 } };
            default:     return { 1.0, 0.0, { k == 0 ? 1.0 : 0.0, k == 1 ? 1.0 : 0.0 } };
        }
    }
    void aim (int k) { goal[k] = goalOf (k); }

    void throughTank (double sum)
    {
        drive.process (sum, coilTop); amps = drive.nodeVoltage (coilLow) / 0.01;     // 10 milliohms under the coil read its current
        const double c = amps / std::sqrt (1.0 + (amps / kCore) * (amps / kCore)), u = kLoss * (kR * c + kL * fs * (c - core)); core = c;      // the core fills up; the springs feel the coil's voltage
        double heard[2]; const double was[2] { picked[0], picked[1] };
        for (int k = 0; k < 2; ++k)
        {
            auto go = [this] (double& a, double b) { a += turn * (b - a); };
            go (now[k].coil, goal[k].coil); go (now[k].other, goal[k].other); for (int s = 0; s < 2; ++s) go (now[k].heard[s], goal[k].heard[s]);
            picked[k] = spring[k].process (now[k].coil * u + now[k].other * was[1 - k]);
        }
        for (int s = 0; s < 2; ++s) heard[s] = now[0].heard[s] * picked[0] + now[1].heard[s] * picked[1];
        for (int s = 0; s < 2; ++s) y1[s] = heard[s];
    }

    void pot (CircuitStage& m) { m.setResistance (rHi, 50e3 * (1.0 - p.time) + 1.0); m.setResistance (rLo, 50e3 * p.time + 0.1); }
    void glide()
    {
        auto go = [this] (double& a, double b) { const bool moved = a != b; a = std::abs (b - a) < 1e-4 ? b : a + slew * (b - a); return moved; };
        if (go (p.time, want.time)) for (auto& m : mix) { pot (m); m.rebuild(); }
        go (p.dry, want.dry); if (p.path != want.path) { p.path = want.path; for (int k = 0; k < 2; ++k) aim (k); }
    }

    void build()
    {
        // TR507 to TR510 and the coil. The two 68k are one source of 34k
        drive = CircuitStage(); auto& d = drive; d.addRail ("raw", kRaw); d.addRail ("v", kSupply); d.setInput ("i", 34e3 + 2.2e3); d.addCapacitor ("i", "b1", 30e-9);
        d.addResistor ("v", "b1", 220e3); d.addResistor ("b1", "0", 68e3); d.addNPN ("b1", "c1", "e1", kIs, 150, 4); d.addResistor ("e1", "0", 1.8e3); d.addResistor ("v", "c1", 6.8e3);
        d.addCapacitor ("c1", "b2", 10e-6); d.addResistor ("m", "b2", 68e3); d.addResistor ("b2", "0", 6.8e3); d.addCapacitor ("b2", "lo", 150e-12); d.addNPN ("b2", "lo", "e2", kIs, 400, 4); d.addResistor ("e2", "0", 180);
        d.addResistor ("v", "up", 2.7e3); d.addCapacitor ("up", "m", 47e-6); d.addResistor ("up", "hi", 1e3); d.addDiode ("hi", "dd", 1e-9, 1.8); d.addDiode ("dd", "lo", 1e-9, 1.8);
        d.addNPN ("hi", "raw", "eu", 1e-13, 100, 4); d.addResistor ("eu", "m", 15); d.addPNP ("lo", "0", "el", 1e-13, 100, 4); d.addResistor ("m", "el", 15);
        d.addCapacitor ("m", "f", 10e-6); d.addResistor ("f", "e1", 3.3e3);
        d.addCapacitor ("m", "o", 47e-6); d.addResistor ("o", "t", 22); d.addResistor ("t", "u", kR); d.addCoupledInductors ({ { "u", "w" } }, { kL }); d.addResistor ("w", "0", 0.01);
        coilTop = d.node ("t"); coilLow = d.node ("w"); d.finalise (fs); d.settle (fs, 6.0); restDrive = d.rest();

        // the pick-up and TR503, the pot, TR505 with the straight sound at its emitter
        for (auto& m : mix)
        {
            m = CircuitStage(); m.addRail ("v", kSupply); m.setInput ("a", 16.0); m.addResistor ("a", "a1", 3.3e3); m.addCapacitor ("a1", "e", 10e-6);
            m.addOpAmp ("", "g", "g", 1e5, 20.0, 1.0); m.addResistor ("g", "g1", 200 + 2.2e3); m.addCoupledInductors ({ { "g1", "g2" } }, { 0.35 }); m.addCapacitor ("g2", "rb", 30e-9);
            m.addResistor ("v", "rb", 820e3); m.addResistor ("rb", "0", 68e3); m.addNPN ("rb", "rc", "re", kIs, 400, 4); m.addResistor ("re", "rk", 2.2e3); m.addCapacitor ("re", "rk", 100e-6); m.addResistor ("rk", "0", 560); m.addResistor ("v", "rc", 39e3);
            m.addCapacitor ("rc", "p", 10e-6); rHi = m.addResistor ("p", "s", 25e3); rLo = m.addResistor ("s", "0", 25e3);
            m.addResistor ("s", "s1", 6.8e3); m.addCapacitor ("s1", "b", 47e-9); m.addResistor ("v", "b", 560e3); m.addResistor ("b", "0", 120e3); m.addNPN ("b", "c", "e", kIs, 400, 4); m.addResistor ("e", "0", 2.2e3); m.addResistor ("v", "c", 6.8e3);
            m.addCapacitor ("c", "o", 3.3e-6); m.addResistor ("o", "0", 39e3); m.addResistor ("o", "0", 100e3);       // the last is what was plugged in
            out = m.node ("o"); p = {}; pot (m); m.finalise (rate); m.settle (rate, 25.0); restMix = m.rest();
        }
    }

    CircuitStage drive, mix[2]; CircuitStage::Rest restDrive, restMix; SpringTank spring[2]; Biquad fold[2]; Params p, want; Route now[2] {}, goal[2] {};
    int coilTop = 0, coilLow = 0, out = 0, rHi = 0, rLo = 0, div = 2, count = 0; unsigned tick = 0;
    double rate = 96000, fs = 48000, slew = 0.1, turn = 0.01, core = 0, amps = 0, y0[2] {}, y1[2] {}, picked[2] {};
};
} // namespace decade
