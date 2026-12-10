// MastersPreamp.h - the late-80s German half-rack "power valve" preamps, one model per unit
// (drawn from the maker's own schematics: CRUNCH MASTER 20.10.88, CREAM MACHINE II 05.09.90,
// METAL MASTER 25.01.90, BASS MASTER 28.03.90). All three share one board layout: an NE5532 input section, the valves,
// a 4066 bypass switch and a TL084 speaker simulator ("cabinet" output), and the first two drive a
// real output transformer into a 10 ohm load (1 W speaker output).
//
//   CRUNCH  NE5532 x8 (3k3 / 470) -> GAIN 10k -> NE5532 inverting (33k / 10k) -> 47k / 22n into an
//           ECC83 (100k, 1k5 bypassed) -> 100k-slope tone stack (220p, 2 x 47n bass, 47n mid; TREBLE 220k,
//           BASS 220k, MIDDLE 10k) -> ECC83 (100k, 1k5 bypassed) -> 15n / 470k -> MASTER 100k (BRIGHT: 100p + 10k
//           across the 470k, or to ground when off) -> EL84 single-ended, 220R unbypassed cathode, screen fed through 47k / 15u (starved
//           screen: it sags when the valve works) -> output transformer -> 10R load.
//   CREAM   NE5532 x7.8 (1k5 / 220) -> NE5532 inverting x8.3 (39k / 4k7) -> 4n7 / 2k2 and 2n2 / 220k
//           bass cut, 10k / 2n2 treble cut -> ECC83 (100k, 1k5 bypassed) -> 47n -> GAIN 500k ->
//           ECC83 (100k with 220p, 1k5 bypassed) -> 2n2 / 470k -> ECC82 (100k, 1k5 bypassed) ->
//           10n / 2k7 / 1n -> MASTER 100k -> ECC82 as the power valve (1k5 unbypassed) -> transformer.
//   METAL   NE5532 x12 (5k3 / 470) -> MID network (VR6 100k with 4n7, 15n, 3n3, 16k, 4k7 x2) ->
//           follower -> 15n -> GAIN 100k (330p bright) -> 470k grid stopper -> ECC83 (82k, 1k5) ->
//           6n8 / 470k / 68k || 470p -> ECC83 (100k, 820R) -> 47n / 100k -> MASTER 100k ->
//           ECC83 (100k, 1k5) -> 47n -> James tone stack (BASS 100k: 22k, 15n, 100n, 3k3;
//           TREBLE 100k: 4n7, 10n; 11k / 100R mixers) behind a 220k / 4k7 pad -> ECC83 (100k, 1k5)
//           -> 47n / 220k / 10k pad -> line out. Its power amp is solid state (TL071 + BC237 / BC238)
//           and stays clean, so the model stops at the valve output.
//   BASS    (BASS MASTER 28.03.90) NE5532 x4.2 -> GAIN (10k into 10k log) -> 1k / 100n into an ECC83 on
//           grid-leak bias (10M, 10R) -> TONE network (330n; 220p and 100n / 6n8 + 22n around a dual
//           100k, 150k, 22n + 220k; TREBLE BOOST 100p, MID BOOST shorts 18k) -> ECC83 (100k, 1k with
//           150n; BASS BOOST bypasses it fully) -> 47n, 560k / 220k -> EL84 (screen 260 V through 10k /
//           33u, 220R cathode) -> transformer -> 33R load. No speaker simulator; PRE takes the line
//           out from the second triode, POST from the speaker.
//   CAB     the speaker simulator they all share: 15n / 100k high-pass, op-amp low bump (33k || 22n
//           over 18k + 68n), 100n / (3n3 || 10k) / 10k shelf, two Sallen-Key low-passes
//           (47k, 150k, 1n, 220p: 4 kHz, Q 0.9 each).
//
// The op-amp sections and the passive networks are solved with CircuitStage; the triodes run on
// their load lines (Koren model, grid current, blocking) as tables; the power valve is solved every
// sample against its transformer load, cathode resistor and (EL84) the sagging screen supply.
// Where the scan is unclear the reading is noted inline.
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include "CircuitStage.h"
#include "CityAmp.h"
#include "Filters.h"

namespace decade
{
namespace masters
{
    constexpr city::TubeModel ECC82 { 21.5, 1.3, 1180.0, 84.0, 300.0 };

    // A-taper pot: fraction of the track below the wiper
    inline double logTaper (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }

    inline void splitPot (CircuitStage& c, int top, int bot, double R, double below)
    {
        c.setResistance (top, std::max (1.0, R * (1.0 - below)));
        c.setResistance (bot, std::max (1.0, R * below));
    }

    // Single-ended power valve (EL84 pentode or ECC82 triode) into an output transformer.
    // Unknowns per sample: plate current and cathode voltage (2x2 Newton). The primary inductance
    // carries the DC and the low end; the screen (pentode) is fed from B+ through Rscreen with its
    // reservoir cap, so it sags under load.
    class SingleEndedStage
    {
    public:
        struct Config
        {
            bool pentode = true;
            double A = 330.0;          // plate supply (transformer centre)
            double Rscreen = 47e3, Cscreen = 15e-6;
            double Rk = 220.0;         // unbypassed cathode resistor
            double RL = 5000.0;        // reflected load
            double Lp = 10.0;          // primary inductance (H)
            double n = 22.4;           // turns ratio to the 10 ohm load
            double Rgrid = 50e3;       // drive impedance (grid current)
            double Cc = 15e-9, Rleak = 100e3;
            double leakHz = 9000.0;    // leakage inductance / winding capacitance
        };

        void configure (const Config& c)
        {
            cfg = c;
            // DC operating point: no signal, screen settled
            iL = 0.0; vs = cfg.A; ip = 0.02; vk = 2.0;
            ipq = 0.0;
            for (int it = 0; it < 400; ++it)
            {
                double ig2 = 0.0;
                solve (0.0, ig2, true);
                if (cfg.pentode) vs = cfg.A - cfg.Rscreen * ig2;
            }
            ipq = ip; vkq = vk; vsq = vs;
        }
        void prepare (double fs)
        {
            dt = 1.0 / fs;
            leak.set (fs, cfg.leakHz);
            reset();
        }
        void reset() { ip = ipq; vk = vkq; vs = vsq; iL = 0.0; vc = 0.0; leak.reset(); vgPrev = 0.0; }

        // grid drive (volts, before the coupling cap) -> load volts (10 ohm secondary)
        inline double process (double x)
        {
            // coupling cap into the grid leak, discharged by grid current
            const double v = x - vc;
            double vg = v;
            if (v - vk > -0.3)
            {   // grid conduction through the drive impedance: vg + Rg Ig(vg - vk) = v
                double g = std::max (vgPrev, vk - 0.3);
                for (int it = 0; it < 3; ++it)
                {
                    const double e = g - vk + 0.3;
                    const double ig = e > 0.0 ? kG * e * std::sqrt (e) : 0.0;
                    const double dig = e > 0.0 ? 1.5 * kG * std::sqrt (e) : 0.0;
                    const double f = g + cfg.Rgrid * ig - v;
                    g -= f / (1.0 + cfg.Rgrid * dig);
                }
                vg = std::min (g, v);
            }
            vgPrev = vg;
            const double e = vg - vk + 0.3;
            const double igrid = e > 0.0 ? kG * e * std::sqrt (e) : 0.0;
            vc += dt / cfg.Cc * ((x - vc) / cfg.Rleak + igrid);

            double ig2 = 0.0;
            solve (vg, ig2, false);
            const double vL = cfg.RL * (ip - ipq - iL);       // primary signal voltage (plate goes down)
            iL += dt * vL / cfg.Lp;
            if (cfg.pentode)
                vs += dt / cfg.Cscreen * ((cfg.A - vs) / cfg.Rscreen - ig2);
            return leak.lp (vL / cfg.n);
        }

        double idleCurrent() const { return ipq; }
        double screenVolts() const { return vs; }

    private:
        static constexpr double kG = 2.0e-3;    // power valve grid current (A / V^1.5)

        // EL84 (Koren): mu 19, ex 1.35, kg1 600, kg2 4500, kp 200, kvb 24
        static inline void pentode (double vg1k, double vg2k, double vpk, double& ia, double& ig2)
        {
            constexpr double mu = 19.0, ex = 1.35, kg1 = 600.0, kg2 = 4500.0, kp = 200.0, kvb = 24.0;
            vg2k = std::max (vg2k, 1.0);
            const double a = kp * (1.0 / mu + vg1k / vg2k);
            const double e1 = vg2k / kp * (a > 30.0 ? a : std::log1p (std::exp (a)));
            const double pe = e1 > 0.0 ? std::pow (e1, ex) : 0.0;
            ia = vpk > 0.0 ? pe / kg1 * 2.0 * std::atan (vpk / kvb) : 0.0;
            const double s = vg2k / mu + vg1k;
            ig2 = s > 0.0 ? std::pow (s, ex) / kg2 : 0.0;
            // when the plate bottoms out the screen takes the current the plate cannot
            if (vpk < vg2k) ig2 += (pe / kg1 * 2.0) * (1.0 - 2.0 * std::atan (std::max (vpk, 0.0) / kvb) / 3.14159265358979) * 0.35;
        }

        inline void valve (double vgk, double vpk, double& ia, double& ig2) const
        {
            if (cfg.pentode) pentode (vgk, vs - (cfg.A - vpk - (cfg.A - vpk)) - vk, vpk, ia, ig2);
            else { ia = city::korenIp (ECC82, vgk, vpk); ig2 = 0.0; }
        }

        // solve plate current and cathode voltage for this grid voltage
        inline void solve (double vg, double& ig2Out, bool dc)
        {
            const double il = dc ? 0.0 : iL, iq = dc ? 0.0 : ipq;
            auto eval = [&] (double I, double K, double& f1, double& f2, double& g2)
            {
                const double vp = dc ? cfg.A : cfg.A - cfg.RL * (I - iq - il);
                double ia, s;
                if (cfg.pentode) pentode (vg - K, vs - K, vp - K, ia, s);
                else { ia = city::korenIp (ECC82, vg - K, vp - K); s = 0.0; }
                f1 = I - ia;
                f2 = K - cfg.Rk * (I + s);
                g2 = s;
            };
            double I = ip, K = vk, g2 = 0.0;
            for (int it = 0; it < 6; ++it)
            {
                double f1, f2; eval (I, K, f1, f2, g2);
                const double hI = 1.0e-6, hK = 1.0e-4;
                double a1, a2, b1, b2, t;
                eval (I + hI, K, a1, a2, t);
                eval (I, K + hK, b1, b2, t);
                const double j11 = (a1 - f1) / hI, j21 = (a2 - f2) / hI;
                const double j12 = (b1 - f1) / hK, j22 = (b2 - f2) / hK;
                const double det = j11 * j22 - j12 * j21;
                if (std::abs (det) < 1e-12) break;
                double dI = (f1 * j22 - f2 * j12) / det;
                double dK = (j11 * f2 - j21 * f1) / det;
                dI = std::clamp (dI, -0.05, 0.05); dK = std::clamp (dK, -20.0, 20.0);
                I -= dI; K -= dK;
                I = std::max (I, 0.0);
                if (std::abs (dI) < 1e-8 && std::abs (dK) < 1e-5) break;
            }
            eval (I, K, t1, t2, g2);
            ip = I; vk = K; ig2Out = g2;
        }

        Config cfg;
        city::OnePoleTPT leak;
        double dt = 1.0 / 96000.0, ip = 0.0, vk = 0.0, vs = 330.0, iL = 0.0, vc = 0.0, vgPrev = 0.0;
        double ipq = 0.0, vkq = 0.0, vsq = 330.0, t1 = 0.0, t2 = 0.0;
    };
}

class MastersPreamp
{
public:
    enum Model { crunch = 0, cream, metal, bass, kNumModels };
    struct Params
    {
        int model = crunch;
        double gain = 0.5, bass = 0.5, mid = 0.5, treble = 0.5, master = 0.5;
        bool bright = false;
        bool trebleBoost = false, midBoost = false, bassBoost = false, post = true;   // BASS: S2, S3, S4, PRE / POST
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (int m = 0; m < kNumModels; ++m)
        {
            front[m] = CircuitStage(); buildFront (m); front[m].finalise (fs);
        }
        stackC = CircuitStage(); buildStackCrunch(); stackC.finalise (fs);
        masterC = CircuitStage(); buildMasterCrunch(); masterC.finalise (fs);
        stackM = CircuitStage(); buildStackMetal(); stackM.finalise (fs);
        toneB = CircuitStage(); buildToneBass(); toneB.finalise (fs);
        cab = CircuitStage(); buildCab(); cab.finalise (fs); cab.rebuild();
        configureValves();
        first = true;
        setParams (cur);
        reset();
    }

    void reset()
    {
        for (auto& f : front) f.reset();
        stackC.reset(); masterC.reset(); stackM.reset(); toneB.reset(); cab.reset();
        for (auto* t : { &cV1a, &cV1b, &rV1a, &rV1b, &rV2a, &mV1a, &mV1b, &mV2a, &mV2b, &bV2a, &bV2b }) t->reset();
        cPow.reset(); rPow.reset(); bPow.reset();
        for (auto* f : { &rPlate, &rGrid2, &mPad, &bShelf }) f->reset();
        lastModel = cur.model;
    }

    void setParams (const Params& p)
    {
        cur = p;
        if (fs <= 0.0) return;
        auto changed = [&] (double a, double b) { return first || a != b; };
        using masters::splitPot; using masters::logTaper;
        if (changed (p.gain, applied.gain))
        {
            splitPot (front[crunch], fGainTop[crunch], fGainBot[crunch], 10e3, logTaper (p.gain));
            splitPot (front[metal], fGainTop[metal], fGainBot[metal], 100e3, logTaper (p.gain));
            front[crunch].rebuild(); front[metal].rebuild();
        }
        if (changed (p.mid, applied.mid))
        {   // VR6 MID 100k lin rheostat: up = less resistance in the 15n branch -> more low mids through
            front[metal].setResistance (fMid, std::max (50.0, 100e3 * (1.0 - std::clamp (p.mid, 0.0, 1.0))));
            front[metal].rebuild();
        }
        if (changed (p.treble, applied.treble) || changed (p.bass, applied.bass) || changed (p.mid, applied.mid))
        {
            splitPot (stackC, sTrebTop, sTrebBot, 220e3, logTaper (p.treble));
            stackC.setResistance (sBass, std::max (10.0, 220e3 * logTaper (p.bass)));
            stackC.setResistance (sMid, std::max (10.0, 10e3 * std::clamp (p.mid, 0.0, 1.0)));
            stackC.rebuild();
            splitPot (stackM, mTrebTop, mTrebBot, 100e3, std::clamp (p.treble, 0.0, 1.0));
            splitPot (stackM, mBassTop, mBassBot, 100e3, std::clamp (p.bass, 0.0, 1.0));
            stackM.rebuild();
        }
        if (changed (p.master, applied.master) || first || p.bright != applied.bright)
        {
            splitPot (masterC, mcTop, mcBot, 100e3, logTaper (p.master));
            masterC.setResistance (rBrightOn, p.bright ? 1e-3 : 1e9);
            masterC.setResistance (rBrightOff, p.bright ? 1e9 : 1e-3);
            masterC.rebuild();
        }
        if (changed (p.treble, applied.treble) || p.trebleBoost != applied.trebleBoost || p.midBoost != applied.midBoost)
        {   // BASS TONE (dual 100k): the 220p treble pot and the rheostat beside it turn together
            const double t = std::clamp (p.treble, 0.0, 1.0);
            splitPot (toneB, bTop, bBot, 100e3, t);
            toneB.setResistance (bRheo, std::max (10.0, 100e3 * (1.0 - t)));
            toneB.setResistance (bTreb, p.trebleBoost ? 1e-3 : 10e6);
            toneB.setResistance (bMid, p.midBoost ? 1e-3 : 18e3);
            toneB.rebuild();
        }
        // BASS GAIN: R43 10k into VR3 10k log to ground
        gainBass = (10e3 * logTaper (p.gain) + 1.0) / (10e3 + 10e3 * logTaper (p.gain) + 1.0);
        // pots outside the solved networks
        gainCream = logTaper (p.gain);
        const double m = logTaper (p.master);
        masterFrac = m;
        // Metal MASTER (VR8 100k log after R75 100k): at most half
        metalMaster = 100e3 * m / (100e3 + 100e3);
        applied = p; first = false;
    }

    // guitar volts in -> volts at the speaker simulator input (CRUNCH / CREAM: the 10R load;
    // METAL: the line output)
    inline double process (double vin)
    {
        if (cur.model != lastModel) reset();
        switch (cur.model)
        {
            case crunch:
            {
                double x = front[crunch].process (vin, fOut[crunch]);
                x = cV1a.process (x);
                x = stackC.process (x, sOut);
                x = cV1b.process (x);
                return cPow.process (masterC.process (x, mcOut));
            }
            case cream:
            {
                double x = front[cream].process (vin, fOut[cream]);
                x = rV1a.process (x);
                x = rV1b.process (x * gainCream);
                x = rPlate.lp (x);                       // 220p across the 100k plate load
                x = rV2a.process (x);
                x = rGrid2.lp (x);                       // 2k7 / 1n
                return rPow.process (x * masterFrac);
            }
            case bass:
            {
                double x = front[bass].process (vin, fOut[bass]);
                x = bV2a.process (x * gainBass);
                x = toneB.process (x, bOut);
                // 1k cathode with 150n: the low end loses about 4 dB of gain unless BASS BOOST bypasses it fully
                if (! cur.bassBoost) x -= 0.39 * bShelf.lp (x); else bShelf.lp (x);
                x = bV2b.process (x);
                bPre = x;
                const double y = bPow.process (x * (220.0 / 780.0));     // 47n, 560k / 220k into the EL84 grid
                return cur.post ? y : x * kBassPre;
            }
            default:
            {
                double x = front[metal].process (vin, fOut[metal]);
                x = mV1a.process (x);
                x = mPad.lp (x * (68.0 / 538.0));        // 470k / 68k || 470p
                x = mV1b.process (x);
                x = mV2a.process (x * metalMaster);
                x = stackM.process (x, mOut);
                x = mV2b.process (x);
                return x * (10.0 / 230.0);                // 220k / 10k pad to the line output
            }
        }
    }

    // the shared speaker simulator
    inline double cabinet (double x) { return cab.process (x, cabOut); }

    double idle() const { return cPow.idleCurrent(); }

private:
    void configureValves()
    {
        auto tri = [] (city::TubeModel t, double B, double Rp, double Rk, double Rs, double Cc, double Rleak, double mHz, double vMin, double vMax)
        {
            TriodeStage::Config c; c.tube = t; c.B = B; c.Rp = Rp; c.Rk = Rk; c.Rsource = Rs; c.Cc = Cc; c.Rleak = Rleak;
            c.millerHz = mHz; c.vMin = vMin; c.vMax = vMax; return c;
        };
        // CRUNCH: preamp plates on about 285 V (22k dropper)
        cV1a.configure (tri (city::ECC83, 285.0, 100e3, 1.5e3, 47e3, 22e-9, 1e6, 30000.0, -40.0, 12.0));
        cV1b.configure (tri (city::ECC83, 285.0, 100e3, 1.5e3, 60e3, 47e-9, 470e3, 22000.0, -40.0, 12.0));
        masters::SingleEndedStage::Config pc;
        pc.pentode = true; pc.A = 330.0; pc.Rk = 220.0; pc.RL = 5000.0; pc.Lp = 10.0; pc.Rgrid = 30e3; pc.Cc = 1e-3; pc.Rleak = 100e3;   // the coupling is in masterC
        cPow.configure (pc);
        // CREAM: 2n2 / 220k into V1a, 10k / 2n2 + Miller ahead of the grid
        rV1a.configure (tri (city::ECC83, 320.0, 100e3, 1.5e3, 25e3, 2.2e-9, 220e3, 3600.0, -40.0, 12.0));
        rV1b.configure (tri (city::ECC83, 320.0, 100e3, 1.5e3, 60e3, 4.7e-9, 500e3, 20000.0, -40.0, 12.0));
        rV2a.configure (tri (masters::ECC82, 330.0, 100e3, 1.5e3, 60e3, 2.2e-9, 470e3, 40000.0, -40.0, 12.0));
        masters::SingleEndedStage::Config pr;
        pr.pentode = false; pr.A = 335.0; pr.Rk = 1.5e3; pr.RL = 5000.0; pr.Lp = 10.0; pr.Rgrid = 35e3; pr.Cc = 10e-9; pr.Rleak = 100e3;
        rPow.configure (pr);
        // METAL: 470k grid stopper on V1a, padded V1b, everything on 310-330 V
        mV1a.configure (tri (city::ECC83, 310.0, 82e3, 1.5e3, 470e3, 15e-9, 1e6, 2900.0, -40.0, 12.0));
        mV1b.configure (tri (city::ECC83, 310.0, 270e3, 820.0, 59e3, 6.8e-9, 538e3, 25000.0, -40.0, 12.0));
        mV2a.configure (tri (city::ECC83, 330.0, 100e3, 1.5e3, 51e3, 47e-9, 1e6, 25000.0, -40.0, 12.0));
        mV2b.configure (tri (city::ECC83, 330.0, 100e3, 1.5e3, 11e3, 47e-9, 1e6, 40000.0, -40.0, 12.0));
        // BASS: V2a on grid-leak bias (10M, 10R cathode), V2b 100k / 1k; plates on 270 V
        bV2a.configure (tri (city::ECC83, 270.0, 100e3, 10.0, 6e3, 100e-9, 10e6, 30000.0, -30.0, 6.0));
        bV2b.configure (tri (city::ECC83, 270.0, 100e3, 1e3, 100e3, 100e-9, 1e6, 15000.0, -40.0, 12.0));
        masters::SingleEndedStage::Config pb;
        pb.pentode = true; pb.A = 295.0; pb.Rscreen = 10e3; pb.Cscreen = 33e-6; pb.Rk = 220.0; pb.RL = 5000.0; pb.Lp = 12.0;
        pb.n = std::sqrt (5000.0 / 33.0); pb.Rgrid = 160e3; pb.Cc = 47e-9; pb.Rleak = 780e3; pb.leakHz = 12000.0;
        bPow.configure (pb);
        for (auto* t : { &cV1a, &cV1b, &rV1a, &rV1b, &rV2a, &mV1a, &mV1b, &mV2a, &mV2b, &bV2a, &bV2b }) t->prepare (fs);
        cPow.prepare (fs); rPow.prepare (fs); bPow.prepare (fs);
        bShelf.set (fs, 1.0 / (2.0 * 3.14159265358979 * 1e3 * 150e-9));
        rPlate.set (fs, 1.0 / (2.0 * 3.14159265358979 * 62e3 * 220e-12));   // ~11.7 kHz with the plate impedance
        rGrid2.set (fs, 1.0 / (2.0 * 3.14159265358979 * 10e3 * 1e-9));      // 2k7 + plate impedance with 1n
        mPad.set (fs, 1.0 / (2.0 * 3.14159265358979 * 59e3 * 570e-12));     // 470k || 68k with 470p + Miller
    }

    void buildFront (int m)
    {
        constexpr double kA = 1.0e5, kSat = 13.5, kRo = 50.0;   // NE5532 on +/-15 V
        auto& k = front[m];
        if (m == crunch)
        {
            k.setInput ("j", 470.0);
            k.addCapacitor ("j", "0", 10e-9);
            k.addResistor ("j", "0", 1e6);
            k.addOpAmp ("j", "m1", "o1", kA, kSat, kRo);
            k.addResistor ("o1", "m1", 3.3e3);
            k.addCapacitor ("o1", "m1", 1e-9);
            k.addResistor ("m1", "x", 470.0);
            k.addCapacitor ("x", "0", 47e-6);
            k.addCapacitor ("o1", "gt", 4.7e-6);
            fGainTop[m] = k.addResistor ("gt", "gw", 5e3);
            fGainBot[m] = k.addResistor ("gw", "0", 5e3);
            k.addResistor ("gw", "m2", 10e3);
            k.addResistor ("p2", "0", 10e3);
            k.addOpAmp ("p2", "m2", "o2", kA, kSat, kRo);
            k.addResistor ("o2", "m2", 33e3);
            k.addCapacitor ("o2", "m2", 100e-12);
            k.addResistor ("o2", "0", 100e3);
            fOut[m] = k.node ("o2");
        }
        else if (m == cream)
        {
            k.setInput ("j", 220.0);
            k.addCapacitor ("j", "0", 10e-9);
            k.addResistor ("j", "0", 1e6);
            k.addOpAmp ("j", "m1", "o1", kA, kSat, kRo);
            k.addResistor ("o1", "m1", 1.5e3);
            k.addCapacitor ("o1", "m1", 1e-9);
            k.addResistor ("m1", "x", 220.0);
            k.addCapacitor ("x", "0", 47e-6);
            k.addCapacitor ("o1", "y", 1e-6);
            k.addResistor ("y", "m2", 4.7e3);
            k.addResistor ("p2", "0", 10e3);
            k.addOpAmp ("p2", "m2", "o2", kA, kSat, kRo);
            k.addResistor ("o2", "m2", 39e3);
            k.addCapacitor ("o2", "m2", 100e-12);
            // C6 4n7 in series, R10 2k2 to ground (a treble-booster high-pass) (the 2n2 / 220k and 10k / 2n2 follow in the valve stage)
            k.addCapacitor ("o2", "J", 4.7e-9);
            k.addResistor ("J", "0", 2.2e3);               // R10 2,2K (the comma reads as "22K" on the scan)
            k.addResistor ("J", "g", 10e3);
            k.addResistor ("g", "0", 220e3);
            fOut[m] = k.node ("J");
        }
        else if (m == bass)
        {
            // R45 10k, C27 100n, R47 1M; NE5532 x4.2 (1k5 || 220p over 470 + 47u)
            k.setInput ("i", 10e3);
            k.addCapacitor ("i", "j", 100e-9);
            k.addResistor ("j", "0", 1e6);
            k.addOpAmp ("j", "m1", "o1", kA, kSat, kRo);
            k.addResistor ("o1", "m1", 1.5e3);
            k.addCapacitor ("o1", "m1", 220e-12);
            k.addResistor ("m1", "x", 470.0);
            k.addCapacitor ("x", "0", 47e-6);
            k.addResistor ("o1", "0", 20e3);            // R43 + VR3 (the GAIN divider is applied after)
            fOut[m] = k.node ("o1");
        }
        else
        {
            k.setInput ("j", 1e3);
            k.addCapacitor ("j", "0", 15e-9);
            k.addResistor ("j", "0", 1e6);
            k.addOpAmp ("j", "m1", "o1", kA, kSat, kRo);
            k.addResistor ("o1", "m1", 5.3e3);
            k.addCapacitor ("o1", "m1", 1e-9);
            k.addResistor ("m1", "x", 470.0);
            k.addCapacitor ("x", "0", 47e-6);
            // MID: C36 4n7 + R52 16k in one branch, VR6 + C31 15n + C28 3n3 in the other, both into
            // R55 4k7. R51 (4k7 to ground between the branches) and the link to it are dashed on the
            // drawing: not fitted.
            k.addCapacitor ("o1", "n", 4.7e-9);
            k.addResistor ("n", "b", 16e3);
            fMid = k.addResistor ("o1", "r", 50e3);
            k.addCapacitor ("r", "q", 15e-9);
            k.addCapacitor ("q", "b", 3.3e-9);
            k.addResistor ("q", "0", 10e6);
            k.addResistor ("b", "0", 4.7e3);
            k.addLinearAmp ("b", "0", "f", 1.0, 50.0);              // IC6b as a follower (10k / 220p feedback)
            k.addCapacitor ("f", "gt", 15e-9);
            fGainTop[m] = k.addResistor ("gt", "gw", 50e3);
            fGainBot[m] = k.addResistor ("gw", "0", 50e3);
            k.addCapacitor ("gt", "gw", 330e-12);
            k.addResistor ("gw", "0", 1e6);
            fOut[m] = k.node ("gw");
        }
    }

    // CRUNCH tone stack between the two ECC83 halves (V1a plate impedance ~38k): the plate drives it
    // directly; C14 and C13 (47n each) are both drawn from the slope resistor to the BASS top, C12 47n to MIDDLE
    void buildStackCrunch()
    {
        auto& k = stackC;
        k.setInput ("T", 38e3);
        k.addResistor ("T", "0", 10e6);
        k.addCapacitor ("T", "tt", 220e-12);        // C15
        sTrebTop = k.addResistor ("tt", "tw", 110e3);
        sTrebBot = k.addResistor ("tw", "tb", 110e3);
        k.addResistor ("T", "s", 100e3);            // R14 slope
        k.addCapacitor ("s", "tb", 94e-9);          // C14 + C13
        sBass = k.addResistor ("tb", "mt", 110e3);
        k.addCapacitor ("s", "mt", 47e-9);          // C12
        sMid = k.addResistor ("mt", "0", 5e3);
        k.addResistor ("tw", "g", 10e3);            // R17
        k.addResistor ("g", "0", 470e3);            // R18
        sOut = k.node ("g");
    }

    // CRUNCH: V1b plate -> C16 15n -> R21 470k -> MASTER 100k -> EL84 grid. BRIGHT (S1) sends
    // C17 100p + R22 10k either across R21 (treble skips the 470k) or to ground (treble shunted)
    void buildMasterCrunch()
    {
        auto& k = masterC;
        k.setInput ("pl", 38e3);
        k.addCapacitor ("pl", "a", 15e-9);
        k.addResistor ("a", "0", 10e6);
        k.addResistor ("a", "mt", 470e3);
        k.addCapacitor ("mt", "cb", 100e-12);
        k.addResistor ("cb", "r22", 10e3);
        rBrightOn = k.addResistor ("r22", "a", 1e9);
        rBrightOff = k.addResistor ("r22", "0", 1e-3);
        mcTop = k.addResistor ("mt", "w", 50e3);
        mcBot = k.addResistor ("w", "0", 50e3);
        mcOut = k.node ("w");
    }

    // METAL James stack between V2a and V2b
    void buildStackMetal()
    {
        auto& k = stackM;
        k.setInput ("pl", 38e3);
        k.addCapacitor ("pl", "T", 47e-9);          // C49
        k.addResistor ("T", "U", 22e3);             // R78 (scan unclear: 22k or 220k; 22k keeps V2b in play)
        k.addResistor ("U", "0", 4.7e3);
        // BASS (VR5 100k lin): 22k into the pot, 15n / 100n from its ends to the wiper, 3k3 at the foot
        k.addResistor ("U", "bt", 22e3);
        mBassTop = k.addResistor ("bt", "bw", 50e3);
        mBassBot = k.addResistor ("bw", "bb", 50e3);
        k.addCapacitor ("bt", "W", 15e-9);
        k.addResistor ("bw", "W", 1.0);
        k.addCapacitor ("bb", "W", 100e-9);
        k.addResistor ("bb", "0", 3.3e3);
        k.addResistor ("W", "Z", 11e3);
        // TREBLE (VR7 100k lin): 4n7 in, 10n at the foot, wiper through 100R
        k.addCapacitor ("U", "tt", 4.7e-9);
        mTrebTop = k.addResistor ("tt", "tw", 50e3);
        mTrebBot = k.addResistor ("tw", "tf", 50e3);
        k.addCapacitor ("tf", "0", 10e-9);
        k.addResistor ("tw", "Z", 100.0);
        k.addResistor ("Z", "0", 1e6);
        mOut = k.node ("Z");
    }

    // BASS tone network between V2a and V2b (TONE dual 100k, TREBLE BOOST S2, MID BOOST S3)
    void buildToneBass()
    {
        auto& k = toneB;
        k.setInput ("pl", 38e3);
        k.addCapacitor ("pl", "P", 330e-9);         // C15
        k.addResistor ("P", "0", 10e6);
        k.addCapacitor ("P", "c19", 100e-12);       // C19, R51 10M (S2 shorts it)
        bTreb = k.addResistor ("c19", "X", 10e6);
        k.addCapacitor ("P", "A", 220e-12);         // C17 to the top of the TONE pot
        k.addResistor ("P", "L", 100e3);            // R37
        k.addCapacitor ("L", "J", 100e-9);          // C18
        k.addCapacitor ("L", "M", 6.8e-9 + 22e-9);  // C21 6n8 with C20 22n beside it
        bTop = k.addResistor ("A", "W", 50e3);
        bBot = k.addResistor ("W", "J", 50e3);
        bRheo = k.addResistor ("J", "M", 50e3);     // second gang, wiper tied to its end
        bMid = k.addResistor ("M", "0", 18e3);      // S3 MID BOOST shorts the 18k
        k.addResistor ("W", "X", 150e3);            // R34
        k.addCapacitor ("X", "c22", 22e-9);         // C22 + R39 220k
        k.addResistor ("c22", "0", 220e3);
        k.addCapacitor ("X", "g", 100e-9);          // C13
        k.addResistor ("g", "0", 1e6);              // R31
        bOut = k.node ("g");
    }

    void buildCab()
    {
        auto& k = cab;
        k.setInput ("i", 300.0);
        k.addCapacitor ("i", "p", 15e-9);
        k.addResistor ("p", "0", 100e3);
        k.addLinearAmp ("p", "m", "o", 1.0e5, 50.0);
        k.addResistor ("o", "m", 33e3);
        k.addCapacitor ("o", "m", 22e-9);
        k.addResistor ("m", "q", 18e3);
        k.addCapacitor ("q", "0", 68e-9);
        k.addCapacitor ("o", "P", 100e-9);
        k.addCapacitor ("P", "Q", 3.3e-9);
        k.addResistor ("P", "Q", 10e3);
        k.addResistor ("Q", "0", 10e3);
        k.addResistor ("Q", "n1", 47e3);
        k.addResistor ("n1", "n2", 150e3);
        k.addCapacitor ("n2", "0", 220e-12);
        k.addCapacitor ("n1", "o2", 1e-9);
        k.addLinearAmp ("n2", "0", "o2", 1.0, 50.0);
        k.addResistor ("o2", "n3", 47e3);
        k.addResistor ("n3", "n4", 150e3);
        k.addCapacitor ("n4", "0", 220e-12);
        k.addCapacitor ("n3", "o3", 1e-9);
        k.addLinearAmp ("n4", "0", "o3", 1.0, 50.0);
        k.addResistor ("o3", "r", 1e3);
        k.addCapacitor ("r", "out", 4.7e-6);
        k.addResistor ("out", "0", 47e3);
        cabOut = k.node ("out");
    }

    CircuitStage front[kNumModels], stackC, masterC, stackM, toneB, cab;
    TriodeStage cV1a, cV1b, rV1a, rV1b, rV2a, mV1a, mV1b, mV2a, mV2b, bV2a, bV2b;
    masters::SingleEndedStage cPow, rPow, bPow;
    city::OnePoleTPT rPlate, rGrid2, mPad, bShelf;
    Params cur, applied;
    static constexpr double kBassPre = 0.05;      // PRE tap: 47n / 470k into the line buffer (level matched)
    double bPre = 0.0, gainBass = 0.5;
    double fs = 0.0, gainCream = 0.5, masterFrac = 0.5, metalMaster = 0.25;
    bool first = true;
    int lastModel = -1;
    int fGainTop[kNumModels] {}, fGainBot[kNumModels] {}, fOut[kNumModels] {}, fMid = 0;
    int sTrebTop = 0, sTrebBot = 0, sBass = 0, sMid = 0, sOut = 0;
    int rBrightOn = 0, rBrightOff = 0, mcTop = 0, mcBot = 0, mcOut = 0;
    int bTop = 0, bBot = 0, bRheo = 0, bMid = 0, bTreb = 0, bOut = 0;
    int mTrebTop = 0, mTrebBot = 0, mBassTop = 0, mBassBot = 0, mOut = 0, cabOut = 0;
};

} // namespace decade
