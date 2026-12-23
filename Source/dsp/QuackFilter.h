// QuackFilter.h - an envelope filter with a lamp and two photocells, after the Mu-Tron III of 1972 as drawn in the "Neutron" of R.G. Keen (geofex): three TL072s on +-9 V.
//
//   gain     inverting, 120k over 3k3 and the pot GAIN (1M reverse log): 0.12 to 36 times
//   filter   a summing amplifier (22k, 22k; 4k7 in, 12k and the pot PEAK, 150k log, from the band) and two integrators, 1n8 each (RANGE LOW: 2n2 beside it)
//            fed through 220k with a photocell across. Q 1.8 to 18, and the peak that much over the rest
//   control  a precise rectifier (1M over 22k; with DRIVE DOWN 12k beside it), 330R into 4u7, 47k from there to -9 V: up in 1.5 ms, down in a tenth of a second
//   lamp     an amplifier that holds that voltage (DOWN: 7.2 V less that voltage) over a resistor; the current goes through the LED
//   MODE     the low side, the band or the high side
//
// Not on the drawing: the photocells (30k at 1 mA, 1.5k at 10 mA, 2.5 ms up, 35 ms down to 100k, as a VTL5C3; the original pair is long gone) and the
// lamp's resistor, which it leaves to the ear, 560R to 4k7: here the trimmer SWEEP. Added: the trimmer LEVEL, because GAIN also makes it louder.
#pragma once
#include <algorithm>
#include <cmath>

namespace decade
{
class QuackFilter
{
public:
    enum Mode { low, band, high };
    struct Params { double peak = 0.5, gain = 0.5, sweep = 0.5, level = 0.5; int mode = band; bool highRange = false, down = false; };      // 0..1

    void prepare (double sampleRate)
    {
        rate = sampleRate; every = std::max (1, (int) std::lround (rate / 12000.0));
        const double step = every / rate; upLamp = 1.0 - std::exp (-step / 0.0025); change = 1.0 - std::exp (-step / 0.004);
        hpDetUp = 1.0 - std::exp (-1.0 / (2.2e-6 * 22e3 * rate)); hpDetDown = 1.0 - std::exp (-1.0 / (2.2e-6 * 7.765e3 * rate)); reset();
    }
    void reset()
    {
        now = want; h1 = hd = s1 = s2 = last = 0.0; env = kRest; count = 0;
        for (int m = 0; m < 3; ++m) share[m] = want.mode == m ? 1.0 : 0.0;
        cap = want.highRange ? 1.8e-9 : 4e-9; way = want.down ? 1.0 : 0.0; pots(); cell = lit(); alpha = to(); slope = 0.0;
    }
    // every 32 samples or so: the pots glide
    void set (const Params& p)
    {
        want = p; if (every == 0) return;
        const auto glide = [] (double& a, double b) { a = std::abs (b - a) < 1e-4 ? b : a + 0.2 * (b - a); };
        glide (now.peak, p.peak); glide (now.gain, p.gain); glide (now.sweep, p.sweep); glide (now.level, p.level); now.mode = p.mode; now.highRange = p.highRange; now.down = p.down; pots();
    }
    // guitar volts in, volts at the output jack
    double process (double x)
    {
        h1 += hpIn * (x - h1); const double a = rail (-gain * (x - h1));
        detect (a);
        if (--count <= 0) { count = every; control(); slope = (to() - alpha) / every; }
        alpha += slope;
        return level * filter (a);
    }
    double frequency() const { return alpha * rate / kPi; }      // where the filter is now
    double opened() const { return std::clamp (std::log2 (frequency() / 180.0) / 5.8, 0.0, 1.0); }      // the same, 0..1 by octaves
    double envelope() const { return env; }

private:
    static constexpr double kPi = 3.14159265358979, kRest = -0.063;      // the 47k pulls 0.19 mA through the 330R
    // a TL072 near its supplies
    static double rail (double v) { double d; return rail (v, d); }
    static double rail (double v, double& d) { const double m = std::abs (v); d = 1.0; if (m < 6.8) return v; const double t = std::tanh ((m - 6.8) / 0.7); d = 1.0 - t * t; return std::copysign (6.8 + 0.7 * t, v); }

    void pots()
    {
        const auto taper = [] (double r) { return (std::pow (10.0, 2.0 * std::clamp (r, 0.0, 1.0)) - 1.0) / 99.0; };
        const double in = 3.3e3 + 1e6 * taper (1.0 - now.gain); gain = 120e3 / in; hpIn = 1.0 - std::exp (-1.0 / (4.7e-6 * in * rate));
        const double gi = 1.0 / 4.7e3, gb = 1.0 / (12e3 + 150e3 * taper (now.peak)); fromIn = 2.0 * gi / (gi + gb); fromBand = 2.0 * gb / (gi + gb);
        lamp = 4.7e3 * std::pow (0.56 / 4.7, now.sweep); level = 4.0 * now.level * now.level;
    }
    void detect (double a)
    {
        hd += (now.down ? hpDetDown : hpDetUp) * (a - hd); const double v = a - hd, node = std::min ((now.down ? 128.8 : 45.45) * std::max (-v, 0.0), 6.9);      // the amplifier less a diode; never under 0
        double i = -(env + 9.0) / 47e3 - way * (env - 3.6) / 120e3; if (node > env) i += std::min ((node - env) / 330.0, 25e-3);      // it can give 25 mA
        else if (env < 0.0) i -= env / 330.0;
        env = std::max (env + i / (4.7e-6 * rate), -0.1);
    }
    double lit() const      // the photocell's conductance once settled
    {
        const double over = std::clamp ((1.0 - way) * env + way * (7.2 - env), 0.0, 5.7);      // the amplifier's 7.5 V less the LED
        return std::pow (1e3 * over / lamp, 1.3) / 30e3 + 1e-7;
    }
    double to() const { return (cell + 1.0 / 220e3) / (2.0 * cap * rate); }
    void control()
    {
        way += change * ((now.down ? 1.0 : 0.0) - way); cap += change * ((now.highRange ? 1.8e-9 : 4e-9) - cap);
        for (int m = 0; m < 3; ++m) share[m] += change * ((now.mode == m ? 1.0 : 0.0) - share[m]);
        const double g = lit(); cell += (g > cell ? upLamp : 1.0 - std::exp (-every / (rate * 0.006 * (1.0 + std::sqrt (1e-5 / cell))))) * (g - cell);      // slower and slower into the dark
    }
    double filter (double in)
    {
        const double base = fromIn * in; double u = last, y1 = 0, y2 = 0;
        for (int i = 0; i < 12; ++i)      // the slope is never under 1
        {
            double d0, d1, d2; y1 = rail (-alpha * u - s1, d1); y2 = rail (-alpha * y1 - s2, d2); const double r = rail (base + fromBand * y1 - y2, d0);
            const double e = (u - r) / (1.0 + d0 * d1 * alpha * (fromBand + d2 * alpha)); u -= e; if (std::abs (e) < 1e-7) break;
        }
        y1 = rail (-alpha * u - s1); y2 = rail (-alpha * y1 - s2); last = u;
        s1 = -y1 + alpha * u; s2 = -y2 + alpha * y1;      // what each capacitor holds, and half of what comes next
        return share[low] * y2 + share[band] * y1 + share[high] * u;
    }

    Params want, now; int every = 0, count = 0;
    double rate = 48000, upLamp = 0, change = 0, hpIn = 0, hpDetUp = 0, hpDetDown = 0, h1 = 0, hd = 0, s1 = 0, s2 = 0, last = 0, env = kRest, way = 0, cap = 4e-9, cell = 1e-7, alpha = 0, slope = 0;
    double gain = 1, fromIn = 1, fromBand = 1, lamp = 1.6e3, level = 1, share[3] { 0, 1, 0 };
};
} // namespace decade
