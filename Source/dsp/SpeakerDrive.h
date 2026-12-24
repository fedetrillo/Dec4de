// SpeakerDrive.h - what a loudspeaker does when it is pushed, ahead of any cab voicing or IR.
//
// Those are linear: a picture of the speaker at one level. Here the moving part of a driver is solved sample by
// sample (cone mass on a suspension that stiffens, a coil that leaves the magnet's gap as it travels, and that
// heats up), and what comes out is the voltage that a perfectly linear driver would need to move the same way:
//     m x'' = Bl(x) i - R x' - K(x) x,   i = (u - Bl(x) x') / Re(T)
// So the cab or IR after it keeps its own tone, played quietly nothing changes, and it all fades to exactly the
// input as the drive goes to 0. Low notes bend and thicken, they pull the highs with them, and sustained loud
// playing loses a little level as the coil warms. No latency.
#pragma once
#include <algorithm>
#include <cmath>

namespace decade
{

class SpeakerDrive
{
public:
    // resonance: of the cone in its box, Hz. share: how much of the voltage each unit takes next to a lone 12"
    struct Driver { double resonance = 85.0, share = 1.0; };

    void prepare (double sampleRate) { dt = 1.0 / sampleRate; heat = 1.0 - std::exp (-dt / 1.2); reset(); }
    void reset() { x = v = temp = last = 0.0; }
    void setDriver (const Driver& d) { m = kStiff / std::pow (6.283185307179586 * d.resonance, 2.0); damp = std::sqrt (kStiff * m) / 7.0; share = d.share; }

    // drive 0..1: how many volts the amp puts on the speaker. Half way is what the valve amps of the family
    // really give (45 V at full scale); all the way is four times that, well past what a 12" is rated for.
    // `gain`: what the signal has been scaled by since it left the amp, so a level control does not change the drive
    void setDrive (double drive, double gain = 1.0)
    {
        volts = drive <= 0.0 ? 0.0 : kMaxVolts * share * drive * drive / std::max (0.01, gain);
    }

    inline double process (double in)
    {
        if (volts <= 1.0e-6) return in;
        const double u = in * volts;
        const double off = x + kOffset, r2 = off * off * (1.0 / (kGap * kGap));
        const double bl = kBl / (1.0 + r2 + 0.5 * r2 * r2) * kRest;                     // the coil leaves the gap
        const double s2 = x * x * (1.0 / (kSoft * kSoft)), stiff = kStiff * (s2 + 0.25 * s2 * s2);   // what K(x) adds
        const double rise = 0.0039 * temp * kHottest / (kHottest + temp);              // the magnet draws the heat away
        const double re = kRe * (1.0 + rise);
        const double i = (u - bl * v) / re, force = bl * i - stiff * x;
        const double equal = (force * kRe) / kBl + kBl * v;                            // volts a linear driver needs
        temp += heat * (kWarm * i * i * re - temp);
        v += dt * (force - damp * v - kStiff * x) / m;
        x += dt * v;
        // the cone carries the highs back and forth with it (Doppler), first order
        const double out = equal - x * (1.0 / 343.0) * (equal - last) / dt;
        last = equal;
        return out / volts * (1.0 + 0.5 * rise);       // half of the level lost to heat is given back
    }

    double excursion() const { return x; }        // metres
    double temperature() const { return temp; }   // K over the room

private:
    // a 12" guitar speaker: 6.5 ohm coil, 14 Tm, stiff short-throw suspension
    static constexpr double kRe = 6.5, kBl = 14.0, kStiff = 8600.0;
    static constexpr double kGap = 0.0022, kSoft = 0.0016, kOffset = 0.00025;          // where each gives up, and the coil's rest position
    static constexpr double kR0 = kOffset * kOffset / (kGap * kGap), kRest = 1.0 + kR0 + 0.5 * kR0 * kR0;
    static constexpr double kWarm = 2.0, kHottest = 110.0;                             // K per watt, K
    static constexpr double kMaxVolts = 180.0;
    double dt = 1.0 / 48000.0, heat = 0.0, m = 0.03, damp = 2.0, share = 1.0, volts = 0.0;
    double x = 0.0, v = 0.0, temp = 0.0, last = 0.0;
};

} // namespace decade
