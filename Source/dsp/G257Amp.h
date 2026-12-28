// G257Amp.h - the Geloso G257 tube tape recorder (early 60s) used as a guitar amp, "Posizione Audio"
// (playback / public address), drawn from the maker's schematic "REGISTRATORE G.257" with the
// service voltages. The guitar goes into the "Micro" jack.
//
//   Micro jack (0.47M to ground) -> 20n -> 12AX7 / 1 (3.3M grid leak, 500p to ground, cathode
//   grounded: contact bias; 0.22M plate load on 170 V, 65 V on the plate) -> 10n -> VOLUME 0.5M log
//   -> 12AX7 / 2 (2.2k with 25u, 0.15M plate load on 175 V, 92 V on the plate) -> 25n -> 4.7k
//   -> EL95 (6AQ5 equivalent; 0.22M grid leak, 220R with 25u on the cathode, screen on the
//   183 V line) -> output transformer 257/2 -> EL712 speaker in the cream case.
//   Supply: selenium bridge B250-C75 -> 16u (196 V) -> 150R -> 16u (183 V) -> 3.9k -> 175 V -> 47k -> 170 V.
//
// VOLUME is the only control and it sits between the two triodes, so it is also the gain: past
// half way the second triode and the EL95 are driven into grid current and clipping (a fuzz at 100).
// The DM70 magic eye watches the EL95 grid. The record bias oscillator (EL95 + N.17646 coil), the
// record / playback EQ network and the tape heads are not in the playback path and are left out;
// the optional tape path is decade::TapeMachine, between the two halves (see G257Processor).
#pragma once
#include <cmath>
#include <algorithm>
#include "CityAmp.h"
#include "Filters.h"

namespace decade
{

namespace g257
{
    inline double logTaper (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }

    // EL95 (Koren pentode fitted to the data sheet: 24 mA at 250 / 250 V, -9 V; gm 5 mA/V)
    inline void el95 (double vg1k, double vg2k, double vpk, double& ia, double& ig2)
    {
        static constexpr double mu = 18.5, ex = 1.35, kg1 = 1168.0, kg2 = 1700.0, kp = 80.0, kvb = 12.0;
        vg2k = std::max (vg2k, 1.0);
        const double a = kp * (1.0 / mu + vg1k / vg2k);
        const double e1 = vg2k / kp * (a > 30.0 ? a : std::log1p (std::exp (a)));
        const double pe = e1 > 0.0 ? std::pow (e1, ex) : 0.0;
        ia = vpk > 0.0 ? pe / kg1 * 2.0 * std::atan (vpk / kvb) : 0.0;
        const double s = vg2k / mu + vg1k;
        ig2 = s > 0.0 ? std::pow (s, ex) / kg2 : 0.0;
        if (vpk < vg2k) ig2 += (pe / kg1 * 2.0) * (1.0 - 2.0 * std::atan (std::max (vpk, 0.0) / kvb) / 3.14159265358979) * 0.35;
    }

    // EL95 single-ended into the output transformer, bypassed cathode (220R / 25u), screen on the
    // 183 V line, both fed from the selenium bridge through 16u / 150R / 16u (it sags when the valve
    // is driven into grid current and its average current moves).
    class PowerStage
    {
    public:
        static constexpr double kRk = 220.0, kCk = 25e-6, kCc = 25e-9, kRleak = 220e3, kRgrid = 42e3;
        static constexpr double kRL = 10e3, kLp = 20.0, kRdc = 380.0;    // reflected load, primary inductance, winding
        static constexpr double kN = 50.0;                              // 10k : 4 ohm
        static constexpr double kCp = 5e-9;                             // the 5n / 3 kV across the primary (about 3 kHz with the load)
        static constexpr double kRsrc = 320.0, kC1 = 16e-6, kR2 = 150.0, kC2 = 16e-6, kIpre = 1.2e-3;

        void prepare (double fs)
        {
            dt = 1.0 / fs;
            leak.set (fs, 8500.0);
            // DC operating point with the supply loaded
            vk = 5.0; v2 = 183.0; ip = 0.02; ig2 = 0.004;
            for (int it = 0; it < 600; ++it)
            {
                solve (0.0, true);
                vk = 0.7 * vk + 0.3 * (ip + ig2) * kRk;
                v2 = 0.9 * v2 + 0.1 * (kVnl - (ip + ig2 + kIpre) * (kRsrc + kR2));
            }
            v1 = v2 + (ip + ig2 + kIpre) * kR2;
            ipq = ip; vkq = vk; v1q = v1; v2q = v2; ig2q = ig2;
            reset();
        }
        void reset() { ip = ipq; vk = vkq; v1 = v1q; v2 = v2q; ig2 = ig2q; iL = 0.0; vL = 0.0; vc = 0.0; vgPrev = 0.0; leak.reset(); grid = 0.0; }

        // grid drive (volts at the second triode's plate) -> volts on the speaker
        inline double process (double x)
        {
            const double v = x - vc;
            double vg = v;
            if (v - vk > -0.3)
            {   // grid conduction through the drive impedance
                double g = std::max (vgPrev, vk - 0.3);
                for (int it = 0; it < 3; ++it)
                {
                    const double e = g - vk + 0.3;
                    const double igg = e > 0.0 ? kG * e * std::sqrt (e) : 0.0;
                    const double dig = e > 0.0 ? 1.5 * kG * std::sqrt (e) : 0.0;
                    const double f = g + kRgrid * igg - v;
                    g -= f / (1.0 + kRgrid * dig);
                }
                vg = std::min (g, v);
            }
            vgPrev = vg; grid = vg;
            const double e = vg - vk + 0.3;
            const double igrid = e > 0.0 ? kG * e * std::sqrt (e) : 0.0;
            vc += dt / kCc * ((x - vc) / kRleak + igrid);

            solve (vg, false);
            // primary node: load, primary inductance and the 5n plate cap
            vL += dt / kCp * ((ip - ipq) - vL / kRL - iL);
            iL += dt * vL / kLp;
            // cathode cap and the supply
            vk += dt / kCk * (ip + ig2 + igrid - vk / kRk);
            const double i2 = (v1 - v2) / kR2;
            v1 += dt / kC1 * ((kVnl - v1) / kRsrc - i2);
            v2 += dt / kC2 * (i2 - ip - ig2 - kIpre);
            return leak.lp (vL / kN);
        }

        double supply() const { return v2; }
        double gridVolts() const { return grid; }
        double idle() const { return ipq; }

    private:
        static constexpr double kG = 2.0e-3, kVnl = 206.0;

        inline void solve (double vg, bool dc)
        {
            const double A = v2 - kRdc * ipq;
            double I = ip, s = 0.0;
            for (int it = 0; it < 8; ++it)
            {
                auto f = [&] (double Ii, double& sc)
                {
                    const double vp = dc ? A : A - vL - kRp * (Ii - ip);
                    double ia; el95 (vg - vk, v2 - vk, vp - vk, ia, sc);
                    return Ii - ia;
                };
                const double f0 = f (I, s), h = 1e-6, f1 = f (I + h, s);
                const double d = (f1 - f0) / h;
                if (std::abs (d) < 1e-12) break;
                const double dI = std::clamp (f0 / d, -0.02, 0.02);
                I = std::max (0.0, I - dI);
                if (std::abs (dI) < 1e-9) break;
            }
            double sc; double ia; const double vp = dc ? A : A - vL - kRp * (I - ip);
            el95 (vg - vk, v2 - vk, vp - vk, ia, sc);
            ip = I; ig2 = sc;
        }

        city::OnePoleTPT leak;
        double vL = 0.0;
        static constexpr double kRp = 2000.0;   // short-term plate load inside one step (the cap holds the plate)
        double dt = 1.0 / 96000.0, ip = 0.02, ig2 = 0.004, vk = 5.0, v1 = 196.0, v2 = 183.0, iL = 0.0, vc = 0.0, vgPrev = 0.0, grid = 0.0;
        double ipq = 0.02, vkq = 5.0, v1q = 196.0, v2q = 183.0, ig2q = 0.004;
    };
}

// The two 12AX7 halves with the VOLUME pot between them. process() returns the second plate's
// signal (volts), which feeds either the EL95 or the tape.
class G257Preamp
{
public:
    void prepare (double fs)
    {
        TriodeStage::Config a;   // contact bias through 3.3M: about -0.6 V; 20n coupling from the jack
        a.B = 170.0; a.Rp = 220e3; a.Rk = 1.2e3; a.Rsource = 12e3; a.Cc = 20e-9; a.Rleak = 3.3e6;
        a.millerHz = 1.0 / (2.0 * 3.14159265358979 * 12e3 * 600e-12);   // pickup + 500p at the grid + Miller
        a.vMin = -10.0; a.vMax = 6.0;
        v1a.configure (a);
        TriodeStage::Config b;
        b.B = 175.0; b.Rp = 150e3; b.Rk = 2.2e3; b.Rsource = 60e3; b.Cc = 10e-9; b.Rleak = 500e3;
        b.millerHz = 16000.0; b.vMin = -80.0; b.vMax = 40.0;
        v1b.configure (b);
        v1a.prepare (fs); v1b.prepare (fs);
        reset();
    }
    void reset() { v1a.reset(); v1b.reset(); }
    void setVolume (double v01) { vol = g257::logTaper (v01); }

    inline double process (double vin)
    {
        const double x = v1a.process (vin);
        return v1b.process (x * vol);
    }

private:
    TriodeStage v1a, v1b;
    double vol = 0.1;
};

// EL712 speaker in the G257's cream plastic case: small elliptical cone, the case open at the back
// over the deck, louvred grille in front.
class G257Speaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 115.0, 0.95);
        f[1].setPeak (fs, 230.0, 1.3, 4.5);      // cone resonance in the case
        f[2].setPeak (fs, 750.0, 1.2, -2.0);
        f[3].setPeak (fs, 2300.0, 1.4, 4.5);     // paper cone break-up
        f[4].setPeak (fs, 4200.0, 2.5, -3.0);    // louvres
        f[5].setLowPass (fs, 6800.0, 0.8);
        reset();
    }
    void reset() { for (auto& b : f) b.reset(); }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return x; }
private:
    Biquad f[6];
};

} // namespace decade
