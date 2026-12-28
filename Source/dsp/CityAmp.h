// CityAmp.h - 70s British 120 W valve head (L/B120 Mk IV schematic).
//
//   V1  ECC83 x2  Normal and Brilliant input triodes (220k plate, bypassed cathode)
//       Normal:    .02u into the 500k NORMAL VOLUME
//       Brilliant: .0047u into the 500k BRILLIANT VOLUME with the bright cap across its top half
//       both wipers mixed through 470k resistors (the "bridged" sound sums both)
//   V2/V3 ECC83   active BASS / MIDDLE / TREBLE section (gain, tone network, gain)
//   V4  ECC83     driver; the speaker feedback (22k from the output) and PRESENCE land here
//   V5  ECC81     long-tailed-pair phase inverter
//   6 x EL34      push-pull class AB on 450 V, fixed bias about -36 V, solid-state bridge supply
//
// Each triode is solved on its own load line with the Koren model (plate current against grid and
// plate voltage, plus grid current through the source resistance) and baked into a table, so the
// audio loop is a table read per stage. Grid current also charges the coupling cap in front of the
// stage (blocking: the bias shifts when the stage is hit hard, then recovers).
// The power stage is solved together with its negative feedback (zero-delay, Newton on one unknown),
// so PRESENCE and the feedback behave the same at every sample rate.
#pragma once
#include <cmath>
#include <vector>
#include <algorithm>
#include "Filters.h"

namespace decade
{
namespace city
{
    struct TubeModel { double mu, ex, kg1, kp, kvb; };
    static constexpr TubeModel ECC83 { 100.0, 1.4, 1060.0, 600.0, 300.0 };
    static constexpr TubeModel ECC81 { 60.0, 1.35, 460.0, 300.0, 300.0 };

    inline double korenIp (const TubeModel& t, double vgk, double vpk)
    {
        if (vpk <= 0.0) return 0.0;
        const double a = t.kp * (1.0 / t.mu + vgk / std::sqrt (t.kvb + vpk * vpk));
        const double e1 = vpk / t.kp * (a > 30.0 ? a : std::log1p (std::exp (a)));
        return e1 > 0.0 ? 2.0 * std::pow (e1, t.ex) / t.kg1 : 0.0;
    }
    // grid current once the grid goes positive (about 0.5 mA at +1 V for a 12AX7 section)
    inline double gridI (double vgk) { const double v = vgk + 0.25; return v > 0.0 ? 4.0e-4 * v * std::sqrt (v) : 0.0; }

    // TPT one-pole, low-pass output (high-pass = x - lp)
    struct OnePoleTPT
    {
        double G = 0.5, s = 0.0;
        void set (double fs, double fc) { const double g = std::tan (3.14159265358979 * std::min (fc, 0.45 * fs) / fs); G = g / (1.0 + g); }
        inline double lp (double x) { const double v = (x - s) * G; const double y = v + s; s = y + v; return y; }
        inline double hp (double x) { return x - lp (x); }
        void reset() { s = 0.0; }
    };
}

// One common-cathode triode stage with a bypassed cathode, as a table: grid signal -> plate signal.
class TriodeStage
{
public:
    struct Config
    {
        city::TubeModel tube = city::ECC83;
        double B = 290.0, Rp = 100e3, Rk = 1.5e3, Rsource = 47e3; // supply, plate load, cathode, drive impedance
        double Cc = 22e-9, Rleak = 1e6;                            // coupling cap in front and grid leak
        double millerHz = 20000.0;                                 // drive impedance x Miller capacitance
        double vMin = -40.0, vMax = 12.0;                          // table range (grid signal, volts)
    };

    void configure (const Config& c)
    {
        cfg = c;
        // quiescent point: Ip = (B - Vp)/Rp, Vk = Ip Rk, Vgk = -Vk
        double vk = 1.0, vp = cfg.B * 0.5;
        for (int it = 0; it < 60; ++it)
        {
            vp = solvePlate (-vk, vk);
            const double ip = (cfg.B - vp) / cfg.Rp;
            vk = 0.5 * vk + 0.5 * ip * cfg.Rk;
        }
        vkq = vk; vpq = solvePlate (-vkq, vkq);
        out.resize (kN); ig.resize (kN);
        for (int i = 0; i < kN; ++i)
        {
            const double v = cfg.vMin + (cfg.vMax - cfg.vMin) * i / (kN - 1);
            // grid conduction through the drive impedance: vgk + Rs Ig(vgk) = v - vk
            const double target = v - vkq;
            double lo = -200.0, hi = std::max (target, -199.0) + 1e-9;
            for (int it = 0; it < 60; ++it)
            {
                const double m = 0.5 * (lo + hi);
                (m + cfg.Rsource * city::gridI (m) > target ? hi : lo) = m;
            }
            const double vgk = 0.5 * (lo + hi);
            out[(size_t) i] = solvePlate (vgk, vkq) - vpq;
            ig[(size_t) i] = city::gridI (vgk);
        }
        scale = (kN - 1) / (cfg.vMax - cfg.vMin);
    }

    void prepare (double fs)
    {
        dt = 1.0 / fs;
        miller.set (fs, cfg.millerHz);
        reset();
    }
    void reset() { vc = 0.0; miller.reset(); }

    // small-signal gain (plate volts per grid volt) at the quiescent point
    double gain() const { const int i = (int) ((0.0 - cfg.vMin) * scale); return (out[(size_t) i + 1] - out[(size_t) i - 1]) * scale * 0.5; }

    inline double process (double x)
    {
        // coupling cap into the grid leak, discharged by grid current (blocking)
        double v = miller.lp (x - vc);
        double f = (v - cfg.vMin) * scale;
        f = std::clamp (f, 0.0, (double) kN - 1.001);
        const int i = (int) f; const double t = f - i;
        const double y = out[(size_t) i] + t * (out[(size_t) i + 1] - out[(size_t) i]);
        const double g = ig[(size_t) i] + t * (ig[(size_t) i + 1] - ig[(size_t) i]);
        vc += dt / cfg.Cc * ((x - vc) / cfg.Rleak + g);
        return y;
    }

private:
    double solvePlate (double vgk, double vk) const
    {
        double lo = vk, hi = cfg.B;
        for (int it = 0; it < 60; ++it)
        {
            const double vp = 0.5 * (lo + hi);
            const double f = (cfg.B - vp) / cfg.Rp - city::korenIp (cfg.tube, vgk, vp - vk);
            (f > 0.0 ? lo : hi) = vp;
        }
        return 0.5 * (lo + hi);
    }
    static constexpr int kN = 2048;
    Config cfg;
    std::vector<double> out, ig;
    double vkq = 1.0, vpq = 150.0, scale = 1.0, vc = 0.0, dt = 1.0 / 48000.0;
    city::OnePoleTPT miller;
};

class CityPreamp
{
public:
    struct Params
    {
        double normal = 0.5, brilliant = 0.2, bass = 0.55, middle = 0.15, treble = 0.35, presence = 0.5;
        bool useNormal = true, useBrilliant = true, atten = false;
    };

    CityPreamp()
    {
        TriodeStage::Config v1; v1.B = 290; v1.Rp = 220e3; v1.Rk = 1.5e3; v1.Rsource = 22e3; v1.Cc = 22e-9; v1.Rleak = 1e6; v1.millerHz = 60000; v1.vMin = -12; v1.vMax = 6;
        v1n.configure (v1); v1b.configure (v1);
        TriodeStage::Config v2; v2.B = 290; v2.Rp = 100e3; v2.Rk = 1.25e3; v2.Rsource = 250e3; v2.Cc = 47e-9; v2.Rleak = 1e6; v2.millerHz = 7000; v2.vMin = -40; v2.vMax = 10;
        v2a.configure (v2);
        TriodeStage::Config v3 = v2; v3.Rsource = 100e3; v3.millerHz = 16000; v3.Cc = 100e-9;
        v3a.configure (v3);
        TriodeStage::Config v4 = v2; v4.B = 330; v4.Rk = 1.0e3; v4.Rsource = 100e3; v4.millerHz = 18000; v4.Cc = 22e-9; v4.Rleak = 1e6;
        v4a.configure (v4);
    }

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto* s : { &v1n, &v1b, &v2a, &v3a, &v4a }) s->prepare (fs);
        hpNormal.set (fs, 16.0); hpBrill.set (fs, 68.0);
        first = true;
        setParams (p);
        reset();
    }
    void reset()
    {
        for (auto* s : { &v1n, &v1b, &v2a, &v3a, &v4a }) s->reset();
        hpNormal.reset(); hpBrill.reset(); bright.reset();
        for (auto& b : eq) b.reset();
    }

    void setParams (const Params& np)
    {
        const bool tone = first || np.bass != p.bass || np.middle != p.middle || np.treble != p.treble;
        p = np;
        aN = taper (p.normal); aB = taper (p.brilliant);
        // bright cap (220p) across the top of the brilliant pot: corner falls as the wiper comes down
        bright.set (fs, 1.0 / (2.0 * 3.14159265 * std::max (2e3, (1.0 - aB) * 500e3) * 220e-12));
        if (tone)
        {
            // the active tone section: shelving bass, wide middle, shelving treble, flat at 5
            auto db = [] (double k, double cut, double boost) { const double d = (k - 0.5) * 2.0; return d < 0 ? d * cut : d * boost; };
            eq[0].setLowShelf (fs, 110.0, db (p.bass, 16.0, 13.0), 0.7);
            eq[1].setPeak (fs, 650.0, 0.55, db (p.middle, 14.0, 10.0));
            eq[2].setHighShelf (fs, 2600.0, db (p.treble, 16.0, 12.0), 0.75);
        }
        first = false;
    }

    // guitar volts in, driver (V4) plate volts out
    inline double process (double vin)
    {
        if (p.atten) vin *= 0.316;
        double mix = 0.0;
        if (p.useNormal)
        {
            const double n = hpNormal.hp (v1n.process (vin));
            mix += aN * n;
        }
        if (p.useBrilliant)
        {
            const double b = hpBrill.hp (v1b.process (vin));
            mix += aB * b + (1.0 - aB) * std::min (1.0, aB * 12.0) * bright.hp (b) * 0.55;
        }
        mix *= 0.5;                                   // 470k mixing resistors
        double x = v2a.process (mix);
        for (auto& b : eq) x = b.process (x);
        x *= kToneLoss;                               // recovery loss through the tone network
        x = cathodeFollower (x);                      // V3: the tone section's cathode follower
        x *= kDriveDivider;
        return v4a.process (x);
    }

    double stageGain (int i) const { const TriodeStage* s[] = { &v1n, &v2a, &v3a, &v4a }; return s[i]->gain(); }

    static constexpr double kToneLoss = 0.06;     // about -24 dB, typical of a recovery-type tone section
    static constexpr double kDriveDivider = 0.03; // divider into the driver grid (with the feedback injection)

private:
    // a cathode follower: unity until the grid swings past the cathode (soft top) or cuts off (bottom)
    static inline double cathodeFollower (double x)
    {
        static constexpr double top = 60.0, bot = -110.0;
        return x > 0.0 ? top * std::tanh (x / top) : bot * std::tanh (x / bot);
    }
    static double taper (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }   // 500k A
    TriodeStage v1n, v1b, v2a, v3a, v4a;
    city::OnePoleTPT hpNormal, hpBrill, bright;
    Biquad eq[3];
    Params p;
    double fs = 48000.0, aN = 0.1, aB = 0.01;
    bool first = true;
};

// Phase inverter + 6 x EL34 push-pull + output transformer, solved together with the speaker feedback.
class CityPowerAmp
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        lp1.set (fs, 11000.0);      // output transformer leakage / pentode HF corner, inside the loop
        lp2.set (fs, 3500.0);       // presence: the feedback above this is shunted away
        otHp.set (fs, 24.0);        // output transformer low end (a bass head: goes low)
        sagEnv = 0.0; u = 0.0;
        lp1.reset(); lp2.reset(); otHp.reset();
        const double a = 1.0 / (0.12 * fs), r = 1.0 / (0.35 * fs);
        sagAtt = a; sagRel = r;
    }
    void setPresence (double p01) { pres = 0.9 * std::clamp (p01, 0.0, 1.0); }
    void setSag (double s01) { sagAmount = 0.22 * std::clamp (s01, 0.0, 1.0); }

    // driver plate volts in, speaker volts out
    inline double process (double x)
    {
        const double bplus = 1.0 - sagAmount * sagEnv;        // fraction of 450 V available
        isat = kIsat * bplus;
        const double c = 1.0 - pres + pres * lp2.G;
        const double A1 = (1.0 - lp1.G) * lp1.s;
        const double fbConst = kBeta * (c * A1 + pres * (1.0 - lp2.G) * lp2.s);
        const double kLoop = kBeta * c * lp1.G;
        // h(u) = u - x + kLoop g(u) + fbConst = 0
        double g = 0, dg = 0;
        for (int it = 0; it < 4; ++it)
        {
            pa (u, g, dg);
            const double h = u - x + kLoop * g + fbConst;
            const double step = h / (1.0 + kLoop * dg);
            u -= step;
            if (std::abs (step) < 1e-6) break;
        }
        pa (u, g, dg);
        const double y = lp1.lp (g);
        lp2.lp (y);
        // supply sag follows the average plate current above idle
        const double load = std::max (0.0, (i1 + i2) - 2.0 * kIdle) / kIsat;
        sagEnv += (load > sagEnv ? sagAtt : sagRel) * (load - sagEnv);
        return otHp.hp (y);
    }

    static constexpr double kFullScale = 44.0;   // speaker volts at full power (120 W / 8 ohm)

private:
    // PI (ECC81 LTP, about x27, swings +-60 V per side) -> grids at -36 V -> 3 x EL34 per side
    inline void pa (double uu, double& g, double& dg)
    {
        const double th = std::tanh (kApi * uu / kPiSwing);
        const double pi = kPiSwing * th, dpi = kApi * (1.0 - th * th);
        double d1, d2;
        i1 = side (-kBias + pi, d1);
        i2 = side (-kBias - pi, d2);
        g = kOut * (i1 - i2);
        dg = kOut * dpi * (d1 + d2);
    }
    inline double side (double vg, double& d)
    {
        double c = vg, dc = 1.0;
        if (vg > 0.0) { const double q = 1.0 + vg * 0.5; c = vg / q; dc = 1.0 / (q * q); }   // grid conduction
        const double z = (c + kCutoff) / kW;
        const double sp = z > 30.0 ? z * kW : kW * std::log1p (std::exp (z));
        const double sg = 1.0 / (1.0 + std::exp (-z));
        const double ia = kK * sp * std::sqrt (sp);
        const double dia = 1.5 * kK * std::sqrt (sp) * sg * dc;
        const double t = std::tanh (ia / isat);
        d = (1.0 - t * t) * dia;
        return isat * t;
    }

    static constexpr double kApi = 27.0, kPiSwing = 60.0, kBias = 36.0, kCutoff = 48.0, kW = 2.0;
    static constexpr double kK = 0.0025;      // three EL34s per side
    static constexpr double kIsat = 0.9;      // plate current where the plates bottom out (A, per side)
    static constexpr double kIdle = 0.104;
    static constexpr double kOut = 53.0;      // plate current difference -> speaker volts
    static constexpr double kBeta = 0.06;     // speaker feedback into the PI (about 10 dB)

    city::OnePoleTPT lp1, lp2, otHp;
    double fs = 48000.0, u = 0.0, pres = 0.45, sagAmount = 0.06, sagEnv = 0.0, sagAtt = 0.0, sagRel = 0.0;
    double i1 = 0.0, i2 = 0.0, isat = kIsat;
};

// 12" guitar cabs: open 1x12, 2x12, closed 4x12, closed 4x12 with V30-type speakers
class GuitarCab12
{
public:
    enum Size { c1x12 = 0, c2x12, c4x12, c4x12v30 };
    void prepare (double sampleRate) { fs = sampleRate; current = -1; setSize (c4x12v30); reset(); }
    void reset() { for (auto& f : f5) f.reset(); hp2.reset(); }
    void setSize (int s)
    {
        if (s == current) return;
        current = s;
        // closed 12" cabs fall away fast below their resonance: a second high-pass makes it 24 dB/oct
        hp2.setHighPass (fs, s == c1x12 ? 70.0 : 62.0, 0.6);
        switch (s)
        {
            case c1x12:  f5[0].setHighPass (fs, 85, 0.8);  f5[1].setPeak (fs, 120, 1.2, 1.5); f5[2].setPeak (fs, 900, 1.0, -1.5); f5[3].setPeak (fs, 2400, 1.2, 4.0); f5[4].setLowPass (fs, 5200, 0.9); break;
            case c2x12:  f5[0].setHighPass (fs, 75, 0.9);  f5[1].setPeak (fs, 115, 1.3, 2.5); f5[2].setPeak (fs, 800, 1.0, -2.0); f5[3].setPeak (fs, 2300, 1.2, 4.0); f5[4].setLowPass (fs, 5000, 0.95); break;
            case c4x12:  f5[0].setHighPass (fs, 68, 1.0);  f5[1].setPeak (fs, 105, 1.4, 4.0); f5[2].setPeak (fs, 650, 0.9, -2.5); f5[3].setPeak (fs, 2000, 1.1, 3.0); f5[4].setLowPass (fs, 4800, 1.0); break;
            case c4x12v30:
            default:     f5[0].setHighPass (fs, 70, 1.0);  f5[1].setPeak (fs, 110, 1.4, 4.0); f5[2].setPeak (fs, 500, 0.9, -2.0); f5[3].setPeak (fs, 2700, 1.6, 6.0); f5[4].setLowPass (fs, 5400, 1.1); break;
        }
    }
    inline double process (double x) { for (auto& f : f5) x = f.process (x); return hp2.process (x); }
private:
    double fs = 48000; int current = -1; Biquad f5[5], hp2;
};

} // namespace decade
