// Tk46.h - the Grundig TK46 (4-track stereo valve tape recorder, mid 60s) as a track processor,
// drawn from the service schematic (pages 1 and 2) for TK4G.
//
//   Record amplifier (one per channel):
//     Mic jack -> 10n -> EF86 (pentode, 150k plate, 820k screen with 0.22u, cathode bypassed)
//     -> 47n -> P = R110 500k log record level ("Aussteuerung") -> 470k -> ECC81 / a (220k plate)
//     -> 10n -> 1M -> ECC81 / b (68k plate, 470R + 10u) -> 0.1u -> record EQ -> record head.
//     The Radio input reaches the same EF86 grid through a divider (about -20 dB).
//     The EM84 eye watches the record amplifier output.
//   Bias: EL95 oscillator; the HF bias current into each head is set by the 10-65p trimmers
//     (C106 / C206) and 150k (R105 / R205): a tape adjustment, so it lives in Tk46Tape.
//   Playback: head -> EF86 (switched) -> ECC83 with the tone control -> ELL80 (not modelled: TK4G
//     is a line processor, the power stage and speakers are left out).
//
//   Tk46Preamp  EF86 + record level + both ECC81 halves, small-signal gain normalised to 1, so DRIVE
//               changes only the colour. BIAS (not on the machine) moves ECC81 / a's cathode
//               resistor (hot = more current and gain: earlier, thicker clipping).
//   Tk46Tape    stereo tape path with one transport: speed 4.75 / 9.5 / 19 cm/s, repro or sync head,
//               HF bias, wow, flutter, hiss.
//   Tk46Echo    stereo tape echo: time in ms (the processor converts host-synced divisions), feedback,
//               wear, low / high cut inside the loop, spread and mono / stereo / ping-pong.
#pragma once
#include <cmath>
#include <algorithm>
#include <vector>
#include <array>
#include "CityAmp.h"
#include "Filters.h"
#include "Tape.h"

namespace decade
{

namespace tk46
{
    // EF86 used as a pentode with a 150k load: fitted as a high-mu triode-equivalent (gain about 90,
    // plate bottoming near 30 V, soft top) so it can share TriodeStage.
    constexpr city::TubeModel EF86p { 210.0, 1.35, 2600.0, 1400.0, 40.0 };

    inline double logPot (double k) { k = std::clamp (k, 0.0, 1.0); return (std::pow (10.0, 2.0 * k) - 1.0) / 99.0; }
}

class Tk46Preamp
{
public:
    static constexpr int kBiasSteps = 5;
    static inline double kPotLoDb = -47.0, kPotHiDb = -27.0;   // record level pot travel actually used

    void prepare (double fs)
    {
        TriodeStage::Config e;
        e.tube = tk46::EF86p; e.B = 200.0; e.Rp = 150e3; e.Rk = 1.0e3; e.Rsource = 2e3;
        e.Cc = 10e-9; e.Rleak = 10e6; e.millerHz = 30000.0; e.vMin = -6.0; e.vMax = 3.0;
        ef86.configure (e);
        const double rk[kBiasSteps] { 10e3, 4.7e3, 2.2e3, 1.2e3, 680.0 };   // cold .. hot
        for (int i = 0; i < kBiasSteps; ++i)
        {
            TriodeStage::Config a;
            a.tube = city::ECC81; a.B = 250.0; a.Rp = 220e3; a.Rk = rk[i]; a.Rsource = 470e3;
            a.Cc = 47e-9; a.Rleak = 500e3; a.millerHz = 9000.0; a.vMin = -40.0; a.vMax = 12.0;
            v2a[i].configure (a);
            gA[i] = std::abs (v2a[i].gain());
        }
        TriodeStage::Config b;
        b.tube = city::ECC81; b.B = 250.0; b.Rp = 68e3; b.Rk = 470.0; b.Rsource = 60e3;
        b.Cc = 10e-9; b.Rleak = 1e6; b.millerHz = 30000.0; b.vMin = -40.0; b.vMax = 12.0;
        v2b.configure (b);
        gE = std::abs (ef86.gain()); gB = std::abs (v2b.gain());
        ef86.prepare (fs); v2b.prepare (fs);
        for (auto& s : v2a) s.prepare (fs);
        reset();
    }
    void reset() { ef86.reset(); v2b.reset(); for (auto& s : v2a) s.reset(); }

    // drive 0..1 (record level pot), bias 0..1 (0 = cold, 0.5 = original, 1 = hot), inGain = volts at the EF86 grid per unit in
    void set (double drive, double bias, double inGain)
    {
        pot = std::pow (10.0, (kPotLoDb + (kPotHiDb - kPotLoDb) * std::clamp (drive, 0.0, 1.0)) / 20.0);
        const double b = std::clamp (bias, 0.0, 1.0) * (kBiasSteps - 1);
        bi = std::min ((int) b, kBiasSteps - 2); bt = b - bi;
        vin = inGain;
        const double ga = (1.0 - bt) * gA[bi] + bt * gA[bi + 1];
        norm = 1.0 / (vin * gE * pot * ga * gB);
    }

    // x in signal units (1 = 0 dBFS); returns the same scale, small-signal gain 1, polarity kept
    inline double process (double x)
    {
        double v = ef86.process (x * vin);
        v *= pot;
        double a = 0.0;
        // all bias versions run so moving the knob never clicks; only two are heard
        for (int i = 0; i < kBiasSteps; ++i)
        {
            const double y = v2a[i].process (v);
            if (i == bi) a += (1.0 - bt) * y; else if (i == bi + 1) a += bt * y;
        }
        // 470k into the 1M grid leak of the second half, 10n coupling handled inside the stage
        return -v2b.process (a * 0.68) * norm / 0.68;
    }

    // record-amp output relative to the point where ECC81 / b starts to clip (for the EM84 and the screen)
    double headroomVolts() const { return 30.0; }

private:
    TriodeStage ef86, v2a[kBiasSteps], v2b;
    double gE = 90.0, gA[kBiasSteps] {}, gB = 15.0;
    double pot = 0.3, vin = 0.5, norm = 1.0, bt = 0.0;
    int bi = 1;
};

// Playback tone (the TK46's treble control around the ECC83): 0 = dark .. 0.5 = flat .. 1 = bright.
class Tk46Tone
{
public:
    void prepare (double fs) { sr = fs; set (0.5); }
    void set (double t)
    {
        if (std::abs (t - last) < 1e-4) return;
        last = t;
        const double d = (t - 0.5) * 2.0;     // -1 .. 1
        hi.setHighShelf (sr, 2800.0, 9.0 * d, 0.7);
        lo.setLowShelf (sr, 160.0, -2.5 * d, 0.7);
    }
    void reset() { hi.reset(); lo.reset(); }
    inline double process (double x) { return lo.process (hi.process (x)); }
    static double tiltDb (double t) { return (t - 0.5) * 2.0 * 9.0; }
private:
    double sr = 48000.0, last = -1.0;
    Biquad hi, lo;
};

class Tk46Tape
{
public:
    struct Params
    {
        int speed = 1;          // 0 = 4.75, 1 = 9.5, 2 = 19 cm/s
        int head = 0;           // 0 = repro head, 1 = sync (record head used for playback)
        double bias = 0.5;      // 0 = under, 0.5 = normal, 1 = over
        double wow = 0.3, flutter = 0.15, hiss = 0.2;
        double driveDb = 0.0;   // extra record level into the oxide
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& c : ch) { c.line.prepare ((int) std::ceil (fs * 0.04)); c.oxide.prepare (fs); }
        noiseL.s = 0x1234567u; noiseR.s = 0x89ABCDEu; rnd.s = 0x5EEDu;
        driftLp.setLowPass (fs, 0.7);
        applied = Params(); applied.speed = -1;
        set (par);
        reset();
    }
    void reset()
    {
        for (auto& c : ch)
        {
            c.line.reset(); c.oxide.reset();
            for (auto* b : c.filters()) b->reset();
        }
        ph1 = 0.13; ph2 = 0.71; ph3 = 0.4; driftLp.reset();
    }

    void set (const Params& p)
    {
        par = p;
        if (p.speed == applied.speed && p.head == applied.head && std::abs (p.bias - applied.bias) < 1e-3) return;
        applied = p;
        // speed: record EQ, gap loss, head bump, hiss
        static const double emphF[3] { 2000.0, 3000.0, 4500.0 }, emphDb[3] { 10.0, 8.0, 6.0 };
        static const double gapA[3] { 6000.0, 11000.0, 17000.0 }, gapB[3] { 8500.0, 14000.0, 20000.0 };
        static const double bumpF[3] { 48.0, 68.0, 95.0 }, bumpDb[3] { 3.0, 2.5, 2.0 };
        static const double hissLv[3] { 1.7, 1.0, 0.6 }, wowK[3] { 1.6, 1.0, 0.6 };
        const int s = std::clamp (p.speed, 0, 2);
        const double ny = 0.45 * fs;
        const double headK = p.head == 1 ? 0.55 : 1.0;          // record head: wider gap, earlier loss
        const double b = std::clamp (p.bias, 0.0, 1.0) - 0.5;   // -0.5 under .. +0.5 over
        // over-bias erases its own treble (and saturates later); under-bias is brighter and dirtier
        const double biasHf = b > 0.0 ? -14.0 * b : -6.0 * b;
        oxDrive = b < 0.0 ? 1.0 - 1.6 * b : 1.0 - 0.6 * b;
        for (auto& c : ch)
        {
            c.preEmph.setHighShelf (fs, emphF[s], emphDb[s], 0.8);
            c.deEmph.setHighShelf (fs, emphF[s], -emphDb[s], 0.8);
            c.gap1.setLowPass (fs, std::min (gapA[s] * headK, ny), 0.6);
            c.gap2.setLowPass (fs, std::min (gapB[s] * headK, ny), 0.75);
            c.bump.setPeak (fs, bumpF[s], 1.3, bumpDb[s] + (p.head == 1 ? 1.0 : 0.0));
            c.lowLoss.setHighPass (fs, p.head == 1 ? 55.0 : 32.0, 0.7);
            c.biasShelf.setHighShelf (fs, 5000.0, biasHf, 0.7);
            c.syncMid.setPeak (fs, 2500.0, 0.9, p.head == 1 ? -2.0 : 0.0);
            c.hissHp.setHighPass (fs, 900.0, 0.6);
            c.hissLp.setLowPass (fs, std::min (gapB[s] * headK, ny), 0.7);
        }
        hissK = hissLv[s]; wowScale = wowK[s];
    }

    // stereo frame; 1.0 = 0 VU on the record meter (the processor puts 0 VU at -12 dBFS)
    inline void process (double& l, double& r)
    {
        const double d = (kCentreMs + transport()) * 0.001 * fs;
        const double drive = std::pow (10.0, par.driveDb / 20.0) * oxDrive;
        auto run = [&] (Chan& c, double x, tape::Noise& nz)
        {
            double v = c.preEmph.process (x * drive);
            v = c.oxide.process (v * 0.7) / 0.7;
            v = c.deEmph.process (v);
            v = c.biasShelf.process (v);
            v = c.gap2.process (c.gap1.process (v));
            v = c.lowLoss.process (c.bump.process (c.syncMid.process (v)));
            c.line.push (v);
            v = c.line.read (d);
            const double h = c.hissLp.process (c.hissHp.process (nz.next())) * 0.012 * par.hiss * par.hiss * hissK;
            return kMakeup * v / drive + h;
        };
        l = run (ch[0], l, noiseL);
        r = run (ch[1], r, noiseR);
    }

    double latencySamples() const { return kCentreMs * 0.001 * fs; }
    static constexpr double kCentreMs = 8.0;
    static constexpr double kMakeup = 1.23;   // +1.8 dB: a calibrated machine gives back what it takes on a full mix

private:
    struct Chan
    {
        tape::Delay line;
        tape::Oxide oxide;
        Biquad preEmph, deEmph, gap1, gap2, bump, lowLoss, biasShelf, syncMid, hissHp, hissLp;
        std::array<Biquad*, 10> filters() { return { &preEmph, &deEmph, &gap1, &gap2, &bump, &lowLoss, &biasShelf, &syncMid, &hissHp, &hissLp }; }
    } ch[2];

    // one capstan for both tracks: wow (0.55 Hz + slow eccentricity + drift) and flutter (scrape, 7.3 and 13 Hz)
    inline double transport()
    {
        ph1 += 0.55 / fs; if (ph1 >= 1.0) ph1 -= 1.0;
        ph2 += 7.3 / fs;  if (ph2 >= 1.0) ph2 -= 1.0;
        ph3 += 0.23 / fs; if (ph3 >= 1.0) ph3 -= 1.0;
        ph4 += 13.1 / fs; if (ph4 >= 1.0) ph4 -= 1.0;
        const double drift = driftLp.lowPass (rnd.next()) * 9.0;
        const double w = par.wow * wowScale, f = par.flutter * wowScale;
        const double wowMs  = w * (0.006 / (2.0 * kPi * 0.55)) * 1000.0;
        const double slowMs = w * (0.004 / (2.0 * kPi * 0.23)) * 1000.0;
        const double fltMs  = f * (0.004 / (2.0 * kPi * 7.3)) * 1000.0;
        const double flt2Ms = f * (0.002 / (2.0 * kPi * 13.1)) * 1000.0;
        return wowMs * std::sin (2.0 * kPi * ph1) + 0.5 * slowMs * std::sin (2.0 * kPi * ph3) + w * drift * 0.35
             + fltMs * std::sin (2.0 * kPi * ph2) + flt2Ms * std::sin (2.0 * kPi * ph4);
    }

    double fs = 48000.0, oxDrive = 1.0, hissK = 1.0, wowScale = 1.0;
    double ph1 = 0.13, ph2 = 0.71, ph3 = 0.4, ph4 = 0.2;
    Params par, applied;
    tape::Noise noiseL, noiseR, rnd;
    OnePole driftLp;
};

class Tk46Echo
{
public:
    enum Output { mono = 0, stereo, ping };
    struct Params
    {
        double timeMs = 375.0;   // left time (right = left x (1 + spread) in stereo)
        double feedback = 0.4;   // 0 .. 1.1
        double spread = 0.25;    // -0.5 .. 0.5
        double wear = 0.3;       // 0..1: loop saturation, wow and noise per pass
        double lowCut = 150.0, highCut = 4500.0;
        int output = stereo;
    };
    static constexpr double kMaxSeconds = 6.0;

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& c : ch)
        {
            c.line.prepare ((int) std::ceil (fs * (kMaxSeconds * 1.55 + 0.1)));
            c.oxide.prepare (fs);
            c.timeSm.setLowPass (fs, 1.2);     // the capstan settles on a new speed: a pitchy glide
            c.timeSm.y = par.timeMs;
        }
        transport.prepare (fs, 0xEC46u);
        set (par);
        reset();
    }
    void reset()
    {
        for (auto& c : ch) { c.line.reset(); c.oxide.reset(); c.lp1.reset(); c.lp2.reset(); c.hp.reset(); c.fb = 0.0; c.timeSm.y = par.timeMs; }
        transport.reset();
    }
    void set (const Params& p)
    {
        if (std::abs (p.lowCut - par.lowCut) > 0.5 || std::abs (p.highCut - par.highCut) > 1.0 || ! filtersSet)
        {
            const double hcut = std::min (p.highCut, 0.45 * fs);
            for (auto& c : ch)
            {
                c.hp.setHighPass (fs, p.lowCut, 0.6);
                c.lp1.setLowPass (fs, hcut, 0.6);
                c.lp2.setLowPass (fs, std::min (hcut * 1.6, 0.45 * fs), 0.7);
            }
            filtersSet = true;
        }
        par = p;
    }

    // stereo in, returns the wet signal only (the processor mixes)
    inline void process (double inL, double inR, double& wetL, double& wetR)
    {
        const double sp = par.output == stereo ? par.spread : (par.output == ping ? 0.0 : 0.0);
        const double tL = std::min (par.timeMs, kMaxSeconds * 1000.0);
        const double tR = std::clamp (tL * (1.0 + sp), 1.0, kMaxSeconds * 1550.0);
        const double wobble = transport.delayMs (0.15 + 0.85 * par.wear, 0.8);
        const double rL = ch[0].line.read ((ch[0].timeSm.lowPass (tL) + wobble) * 0.001 * fs);
        const double rR = ch[1].line.read ((ch[1].timeSm.lowPass (tR) + wobble * 0.9) * 0.001 * fs);
        const double g = std::clamp (par.feedback, 0.0, 1.1);
        const double sat = 1.0 + 2.2 * par.wear;
        double recL, recR;
        if (par.output == ping)
        {   // mono into the left track, each repeat crosses to the other side
            const double m = 0.5 * (inL + inR);
            recL = m + g * ch[1].fb;
            recR = g * ch[0].fb;
        }
        else if (par.output == mono)
        {
            const double m = 0.5 * (inL + inR);
            recL = m + g * ch[0].fb;
            recR = m + g * ch[1].fb;
        }
        else
        {
            recL = inL + g * ch[0].fb;
            recR = inR + g * ch[1].fb;
        }
        auto loop = [&] (Chan& c, double rec, double read, tape::Noise& nz)
        {
            rec = c.oxide.process (rec * sat) / sat;
            c.line.push (rec + par.wear * 0.0015 * nz.next());
            c.fb = c.hp.process (c.lp2.process (c.lp1.process (read)));
            return c.fb;
        };
        wetL = loop (ch[0], recL, rL, nL);
        wetR = loop (ch[1], recR, rR, nR);
        if (par.output == mono) { const double m = 0.5 * (wetL + wetR); wetL = wetR = m; }
    }

private:
    struct Chan
    {
        tape::Delay line;
        tape::Oxide oxide;
        Biquad lp1, lp2, hp;
        OnePole timeSm;
        double fb = 0.0;
    } ch[2];
    tape::Transport transport;
    tape::Noise nL { 0xA11CEu }, nR { 0xB0B0Bu };
    double fs = 48000.0;
    bool filtersSet = false;
    Params par;
};

} // namespace decade
