// Bass400Preamp.h
// Peavey Bass 400 preamp / A-Series (P/N 81515016), both channels, from the schematic.
//
// Discrete feedback amps are macro-modelled: the input amps (Q1 NPN + 2N4249 PNP +
// follower) with open-loop gain, dominant pole and asymmetric clipping around their
// 24 V bias point; the band filters and output amps (Q7/Q8, Q9/Q10) as linear gain
// blocks, since the power amp clips long before they do. The open-loop gain stages (Q5/Q6 in both channels) are simulated
// transistor by transistor (Ebers-Moll) with the real bias network. Every resistor,
// capacitor, pot and diode around them is the schematic value.
//
// Channel 1 ("Distortion" on the panel): VOLUME, HARMONICS (diode clipper in the feedback
//            loop, LEVELS), SLOPE, six-band equalizer +/-12 dB (100 Hz .. 5 kHz) and Q7/Q8.
//            The band filters are the schematic's single-transistor bandpass circuits
//            (component table); how their outputs are summed is not readable on the drawing,
//            so they are mixed as a classic graphic EQ: centre = flat, +/-12 dB at each band.
// Channel 2: VOLUME, MIDDLE (bridged-T), BASS / TREBLE (Baxandall around Q9/Q10).
#pragma once
#include "CircuitStage.h"
#include "PowerAmp.h"
#include <cstdio>

namespace decade
{

namespace b400
{
    static constexpr double kVcc = 24.0;
    // 2N3391A-ish small-signal NPN
    static constexpr double kIs = 2.0e-14, kBf = 300.0, kBr = 4.0;
    // 1N4003
    static constexpr double kDiodeIs = 14.1e-9, kDiodeN = 1.98;
    // Q7/Q8 and Q9/Q10 swing +14 / -8 V around their bias: soft ceiling applied to the
    // channel output (the linear model of those amps has no rails of its own)
    inline double outputCeiling (double v)
    {
        const double lim = v >= 0.0 ? 14.0 : 8.0, x = v / lim, a = std::abs (x);
        return lim * x / std::pow (1.0 + a * a * a * a, 0.25);
    }
    inline double pot (double total, double frac) { return std::max (1.0, total * std::clamp (frac, 0.0, 1.0)); }

    // input jack network + discrete feedback amp (Q1/2N4249/Q3) macro.
    // HIGH: 22k series. LOW: second jack's 22k to ground = -6 dB pad.
    inline void inputStage (CircuitStage& c, int& rLowPad)
    {
        c.setInput ("in", 10.0);
        c.addResistor ("in", "j", 22e3);
        c.addCapacitor ("j", "0", 180e-12);
        rLowPad = c.addResistor ("j", "0", 1e8);
        c.addCapacitor ("j", "b1", 0.05e-6);
        c.addResistor ("b1", "0", 319.7e3);                    // 470k || 1M bias
        // open loop ~2000, dominant pole ~1 kHz (39 pF Miller across the 2N4249),
        // output swing +8 / -14.5 V around the ~15.5 V quiescent point
        c.addAmpAsym ("b1", "e1", "q2c", 2000.0, -14.5, 8.0, 10e3);
        c.addCapacitor ("q2c", "0", 15.9e-9);
        c.addLinearAmp ("q2c", "0", "o1", 1.0, 5.0);          // emitter follower
    }
}

// ------------------------------------------------------------------ channel 1
// Split into small circuits so the solver stays cheap:
//   A: input amp + HARMONICS + SLOPE + Q5/Q6, driving the filter bus
//   6 x band filter (each one transistor), output current into the summing node
//   S: Q7/Q8 summing amp. Its input is a virtual ground (33k feedback, loop gain ~
//      hundreds), so the bands are coupled to it as a Norton source.
class Bass400Ch1
{
public:
    struct Params { double volume = 0.5, harmonics = 0.0, level = 0.5, slope = 0.5; bool harmOn = true, lowJack = false;
                    std::array<double, 6> band { 0.5, 0.5, 0.5, 0.5, 0.5, 0.5 }; };   // 0.5 = flat, 0 / 1 = -12 / +12 dB
    static constexpr double kBandHz[6] = { 100, 300, 600, 1200, 2500, 5000 };
    static double bandDb (double knob) { return 24.0 * (std::clamp (knob, 0.0, 1.0) - 0.5); }

    void prepare (double fs)
    {
        a = CircuitStage(); gs = CircuitStage(); sum = CircuitStage();
        for (auto& b : band) b = CircuitStage();
        buildA(); buildGain(); buildBands(); buildSum();
        built = true;
        a.finalise (fs); gs.finalise (fs); sum.finalise (fs);
        for (auto& b : band) b.finalise (fs);
        first = true;
        setParams (current);
        a.settle (fs);
        gs.settle (fs);
        measureBands (fs);
    }
    void reset() { a.reset(); gs.reset(); sum.reset(); for (auto& b : band) b.reset(); }

    void setParams (const Params& p)
    {
        current = p;
        if (! built) return;            // applied in prepare()
        using namespace b400;
        bool ra = first;
        if (first || p.volume != applied.volume)
        {
            // pot ends: 330-side (Ra) and output side (Rb), wiper to ground. CW -> wiper to the 330 end.
            a.setResistance (rVolA, pot (10e3, 1.0 - p.volume));
            a.setResistance (rVolB, pot (10e3, p.volume));
            ra = true;
        }
        if (first || p.harmonics != applied.harmonics || p.level != applied.level || p.harmOn != applied.harmOn)
        {
            a.setResistance (rHarm, 20.0 + pot (10e3, 1.0 - p.harmonics));   // CW = less resistance
            a.setResistance (rLevT, pot (10e3, 1.0 - p.level));             // CW = wiper toward feedback node
            a.setResistance (rLevB, pot (10e3, p.level));
            a.setResistance (rSwitch, p.harmOn ? 8.0 : 1.0e7);             // Q4 (footswitch) saturated / off
            ra = true;
        }
        if (first || p.slope != applied.slope)
        {
            a.setResistance (rSlope, pot (50e3, p.slope));                  // CW = more resistance = less bass cut
            ra = true;
        }
        if (first || p.lowJack != applied.lowJack)
        {
            a.setResistance (rPad, p.lowJack ? 22e3 : 1e8);
            ra = true;
        }
        for (int k = 0; k < 6; ++k)
            gain[k] = std::pow (10.0, bandDb (p.band[(size_t) k]) / 20.0) - 1.0;
        if (ra) a.rebuild();
        applied = p; first = false;
    }

    // returns the channel output (after its 2 uF coupling cap), volts
    inline double process (double vin)
    {
        const double sv = a.process (vin, nSlope);
        const double bus = gs.process (sv, nBusA);
        double eq = bus;
        for (int k = 0; k < 6; ++k) eq -= gain[k] * norm[k] * band[k].process (bus, nC[k]);   // bands invert
        return b400::outputCeiling (sum.process (eq, nOut));
    }

    CircuitStage& stageA() { return a; }
    CircuitStage& stageGain() { return gs; }
    CircuitStage& stageSum() { return sum; }

private:
    void buildA()
    {
        using namespace b400;
        auto& c = a;
        inputStage (c, rPad);
        c.addResistor ("o1", "e1", 15e3);                // DC + AC feedback
        c.addResistor ("o1", "0", 2.7e3);
        c.addResistor ("e1", "nE", 47e3);
        c.addCapacitor ("nE", "0", 0.02e-6);
        c.addCapacitor ("e1", "f2", 25e-6);
        c.addResistor ("f2", "L", 330.0);
        rVolA = c.addResistor ("L", "0", 5e3);           // volume pot, wiper grounded
        c.addCapacitor ("o1", "h", 25e-6);
        c.addResistor ("h", "v", 2.7e3);
        rVolB = c.addResistor ("v", "0", 5e3);
        // HARMONICS: output -> rheostat -> 1N4003 pair -> 1k -> Q4 (footswitch) -> LEVEL wiper -> feedback node
        rHarm = c.addResistor ("h", "d1", 5e3);
        c.addDiodePair ("d1", "x", kDiodeIs, kDiodeN);
        c.addResistor ("x", "y", 1e3);
        c.addResistor ("y", "0", 470.0);
        rSwitch = c.addResistor ("y", "wl", 8.0);
        rLevT = c.addResistor ("f2", "wl", 5e3);
        rLevB = c.addResistor ("wl", "0", 5e3);
        // SLOPE: .22 series, 1.5k + 50k rheostat to ground
        c.addCapacitor ("v", "s", 0.22e-6);
        c.addResistor ("s", "sl", 1.5e3);
        rSlope = c.addResistor ("sl", "0", 25e3);
        // load of the Q5 stage seen through its 0.1 uF (bias 1M || 100k || ~beta * 10k)
        c.addCapacitor ("s", "b5", 0.1e-6);
        c.addResistor ("b5", "0", 88e3);
        nSlope = c.node ("s");
    }

    // Q5 / Q6: open-loop gain stage, transistor level, real bias. Driven from the slope
    // node (whose own impedance is low next to this stage's input).
    void buildGain()
    {
        using namespace b400;
        auto& c = gs;
        c.setInput ("s", 600.0);
        c.addRail ("vcc", kVcc);
        c.addCapacitor ("s", "b5", 0.1e-6);
        c.addResistor ("vcc", "b5", 1e6);
        c.addResistor ("b5", "0", 100e3);
        c.addCapacitor ("b5", "c5", 180e-12);
        c.addResistor ("vcc", "c5", 47e3);
        c.addResistor ("e5", "0", 10e3);
        c.addResistor ("e5", "ne5", 1e3);
        c.addCapacitor ("ne5", "0", 0.02e-6);
        c.addNPN ("b5", "c5", "e5", kIs, kBf, kBr);
        c.addNPN ("c5", "vcc", "e6", kIs, kBf, kBr);
        c.addResistor ("e6", "0", 4.7e3);
        c.addCapacitor ("e6", "bus", 25e-6);
        c.addResistor ("bus", "0", 1.667e3);             // six 10k filter inputs
        nBusA = c.node ("bus");
    }

    // peak gain of each band filter, so that a knob at +/-12 means +/-12 dB at the band centre
    void measureBands (double fs)
    {
        for (int k = 0; k < 6; ++k)
        {
            double best = 1.0e-9;
            for (int j = 0; j < 16; ++j)
            {
                const double f = kBandHz[k] * std::pow (2.0, -1.5 + 2.5 * j / 15.0);
                band[k].reset();
                const int n = (int) (fs * std::max (0.03, 8.0 / f));
                double pk = 0.0;
                for (int i = 0; i < n; ++i)
                {
                    const double y = band[k].process (std::sin (2.0 * 3.14159265358979 * f * i / fs), nC[k]);
                    if (i > n / 2) pk = std::max (pk, std::abs (y));
                }
                best = std::max (best, pk);
            }
            norm[k] = 1.0 / best;
            band[k].reset();
        }
    }

    void buildBands()
    {
        // values per band: C1, C2, C3 (table on the schematic)
        const double C1[6] = { 0.05e-6, 0.02e-6, 0.01e-6, 0.005e-6, 0.002e-6, 470e-12 };
        const double C2[6] = { 0.1e-6, 0.02e-6, 0.01e-6, 0.005e-6, 0.003e-6, 0.002e-6 };
        const double C3[6] = { 2e-6, 0.47e-6, 0.22e-6, 0.1e-6, 0.05e-6, 0.02e-6 };
        for (int k = 0; k < 6; ++k)
        {
            auto& c = band[k];
            c.setInput ("bus", 5.0);                         // Q6 emitter follower via 25 uF
            c.addResistor ("bus", "n", 10e3);
            c.addCapacitor ("n", "c", C1[k]);
            c.addResistor ("n", "m", 1e3);
            c.addCapacitor ("m", "b", C2[k]);
            c.addResistor ("b", "0", 10e3);
            c.addResistor ("c", "b", 100e3);
            // single-transistor inverting amp: gm*Rc ~ 680, collector 10k, bias ~6.6 V
            c.addLinearAmp ("0", "b", "c", 680.0, 10e3);
            c.addCapacitor ("c", "t", C3[k]);
            c.addResistor ("t", "0", 25e3);                  // level pot load
            nC[k] = c.node ("c");
        }
    }

    void buildSum()
    {
        auto& c = sum;
        c.setInput ("sum", 33e3);                            // equalised signal in; unity gain with the 33k feedback
        c.addCapacitor ("sum", "b7", 0.1e-6);
        // Q7/Q8: linear (the power amp clips long before its +14 / -8 V rails)
        c.addLinearAmp ("0", "b7", "c7", 550.0, 22e3);
        c.addCapacitor ("c7", "0", 470e-12);
        c.addLinearAmp ("c7", "0", "o7", 1.0, 5.0);
        c.addResistor ("o7", "n33", 4.7e3);
        c.addResistor ("n33", "0", 330.0);
        c.addResistor ("n33", "b7", 100e3);
        c.addCapacitor ("o7", "out", 2e-6);
        c.addResistor ("out", "sum", 33e3);
        c.addResistor ("out", "0", 20e3);                    // 10k mixing resistor into the power amp
        nOut = c.node ("out");
    }

    CircuitStage a, gs, sum;
    std::array<CircuitStage, 6> band;
    Params current, applied;
    bool first = true;
    double gain[6] {}, norm[6] { 1, 1, 1, 1, 1, 1 };
    bool built = false;
    int rPad = 0, rVolA = 0, rVolB = 0, rHarm = 0, rSwitch = 0, rLevT = 0, rLevB = 0, rSlope = 0;
    int nC[6] {};
    int nBusA = 0, nOut = 0, nSlope = 0;
};

// ------------------------------------------------------------------ channel 2
class Bass400Ch2
{
public:
    struct Params { double volume = 0.5, middle = 0.5, bass = 0.5, treble = 0.5; bool lowJack = false; };

    void prepare (double fs)
    {
        c = CircuitStage(); t = CircuitStage();
        build(); buildTone();
        built = true;
        c.finalise (fs); t.finalise (fs);
        first = true;
        setParams (current);
        c.settle (fs);
        e6dc = c.process (0.0, nE6);      // quiescent emitter voltage, removed before the tone stage
    }
    void reset() { c.reset(); t.reset(); }

    void setParams (const Params& p)
    {
        current = p;
        if (! built) return;            // applied in prepare()
        using namespace b400;
        bool r = first;
        if (first || p.volume != applied.volume)
        {
            c.setResistance (rVolA, pot (10e3, 1.0 - p.volume));
            c.setResistance (rVolB, pot (10e3, p.volume));
            r = true;
        }
        if (first || p.middle != applied.middle) { c.setResistance (rMid, pot (10e3, p.middle)); r = true; }
        bool rt = first;
        if (first || p.bass != applied.bass)
        {
            t.setResistance (rBassL, pot (50e3, 1.0 - p.bass));   // CW -> wiper to the input side = boost
            t.setResistance (rBassR, pot (50e3, p.bass));
            rt = true;
        }
        if (first || p.treble != applied.treble)
        {
            t.setResistance (rTrebL, pot (50e3, 1.0 - p.treble));
            t.setResistance (rTrebR, pot (50e3, p.treble));
            rt = true;
        }
        if (rt) t.rebuild();
        if (first || p.lowJack != applied.lowJack) { c.setResistance (rPad, p.lowJack ? 22e3 : 1e8); r = true; }
        if (r) c.rebuild();
        applied = p; first = false;
    }

    inline double process (double vin) { return b400::outputCeiling (t.process (c.process (vin, nE6) - e6dc, nOut)); }
    CircuitStage& stage() { return c; }
    CircuitStage& toneStage() { return t; }

private:
    void build()
    {
        using namespace b400;
        inputStage (c, rPad);
        c.addResistor ("o1", "e1", 22e3);
        c.addResistor ("o1", "0", 4.7e3);
        c.addResistor ("e1", "nE", 2.7e3);
        c.addCapacitor ("nE", "0", 0.02e-6);
        c.addCapacitor ("e1", "f2", 2e-6);
        c.addResistor ("f2", "L", 330.0);
        rVolA = c.addResistor ("L", "0", 5e3);
        c.addCapacitor ("o1", "h", 2e-6);
        c.addResistor ("h", "A", 2.7e3);
        rVolB = c.addResistor ("A", "0", 5e3);
        // MIDDLE: bridged-T, depth set by the 10k rheostat
        c.addResistor ("A", "M", 10e3);
        c.addResistor ("M", "B", 4.7e3);
        c.addCapacitor ("A", "B", 0.01e-6);
        c.addCapacitor ("M", "mm", 0.22e-6);
        rMid = c.addResistor ("mm", "0", 5e3);
        // gain stage, transistor level
        c.addRail ("vcc", kVcc);
        c.addCapacitor ("B", "b5", 0.1e-6);
        c.addResistor ("vcc", "b5", 2.2e6);
        c.addResistor ("b5", "0", 100e3);
        c.addCapacitor ("b5", "c5", 180e-12);
        c.addResistor ("vcc", "c5", 100e3);
        c.addResistor ("e5", "0", 4.7e3);
        c.addNPN ("b5", "c5", "e5", kIs, kBf, kBr);
        c.addNPN ("c5", "vcc", "e6", kIs, kBf, kBr);
        c.addResistor ("e6", "0", 4.7e3);
        nE6 = c.node ("e6");                             // open-circuit voltage: Thevenin source for the tone stage
    }

    // Baxandall BASS / TREBLE in the feedback of Q9/Q10, fed by the Q6' emitter follower
    // (output impedance re + 100k / beta ~ 340 ohm)
    void buildTone()
    {
        auto& c = t;
        c.setInput ("e6", 340.0);
        c.addCapacitor ("e6", "I", 2e-6);
        c.addResistor ("I", "BL", 4.7e3);
        c.addResistor ("I", "TL", 1e3);
        rBassL = c.addResistor ("BL", "BW", 25e3);
        rBassR = c.addResistor ("BW", "BR", 25e3);
        c.addCapacitor ("BL", "BR", 0.05e-6);
        c.addResistor ("BR", "out", 4.7e3);
        rTrebL = c.addResistor ("TL", "TW", 25e3);
        rTrebR = c.addResistor ("TW", "TR", 25e3);
        c.addResistor ("TR", "out", 1e3);
        c.addResistor ("BW", "C", 10e3);
        c.addCapacitor ("TW", "C", 0.02e-6);
        c.addCapacitor ("C", "b9", 0.1e-6);
        // Q9/Q10: linear (the power amp clips long before its +14 / -8 V rails)
        c.addLinearAmp ("0", "b9", "c9", 550.0, 22e3);
        c.addCapacitor ("c9", "0", 470e-12);
        c.addLinearAmp ("c9", "0", "o9", 1.0, 5.0);
        c.addResistor ("o9", "n33", 4.7e3);
        c.addResistor ("n33", "0", 330.0);
        c.addResistor ("n33", "b9", 100e3);
        c.addCapacitor ("o9", "out", 2e-6);
        c.addResistor ("out", "0", 20e3);
        nOut = c.node ("out");
    }

    CircuitStage c, t;
    int nE6 = 0;
    double e6dc = 0.0;
    Params current, applied;
    bool first = true;
    bool built = false;
    int rPad = 0, rVolA = 0, rVolB = 0, rMid = 0, rBassL = 0, rBassR = 0, rTrebL = 0, rTrebR = 0, nOut = 0;
};

// ------------------------------------------------------------------ power amp
// Solid-state power amp: ~1 V rms sensitivity, hard-ish clipping at the rails.
// Output normalised so full power = 1.0.
inline double bass400PowerAmp (double v) { return solidStatePowerAmp (v, 1.41) / 1.41; }

// "Valve feel" ahead of the power amp (asked for by Fede, not in the schematic): a supply-sag
// style compressor, ~2:1 above the knee with a soft onset, fast attack and a slow release so
// the notes bloom instead of the solid-state power amp slamming into its rails.
class Bass400Sag
{
public:
    void prepare (double fs)
    {
        att = 1.0 - std::exp (-1.0 / (kAttackS * fs));
        rel = 1.0 - std::exp (-1.0 / (kReleaseS * fs));
        env = 0.0;
    }
    void reset() { env = 0.0; }
    inline double process (double v)
    {
        const double a = std::abs (v);
        env += (a > env ? att : rel) * (a - env);
        const double r = env / kKnee;
        return v * std::pow (1.0 + r * r, -0.25);   // gain -> 1/sqrt(r) far above the knee = 2:1
    }
    static constexpr double kKnee = 0.6, kAttackS = 0.006, kReleaseS = 0.16;
private:
    double att = 0.01, rel = 0.001, env = 0.0;
};

} // namespace decade
