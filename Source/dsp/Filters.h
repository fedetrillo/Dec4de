// Filters.h - small allocation-free filters used by the octaver, speaker and room.
#pragma once
#include <cmath>
#include <algorithm>

namespace decade
{

constexpr double kPi = 3.14159265358979323846;

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }

    inline double process (double x)
    {
        double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    // RBJ cookbook designs
    void setLowPass (double fs, double f, double q)
    {
        double w = 2 * kPi * std::clamp (f, 10.0, 0.45 * fs) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setHighPass (double fs, double f, double q)
    {
        double w = 2 * kPi * std::clamp (f, 10.0, 0.45 * fs) / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setPeak (double fs, double f, double q, double dB)
    {
        double A = std::pow (10.0, dB / 40), w = 2 * kPi * std::clamp (f, 10.0, 0.45 * fs) / fs;
        double c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }

    // shelves with slope S = 1 (RBJ)
    void setLowShelf (double fs, double f, double dB, double S = 1.0)
    {
        double A = std::pow (10.0, dB / 40), w = 2 * kPi * std::clamp (f, 10.0, 0.45 * fs) / fs, c = std::cos (w);
        double al = std::sin (w) / 2 * std::sqrt ((A + 1 / A) * (1 / S - 1) + 2), sq = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq),
             (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
    }
    void setHighShelf (double fs, double f, double dB, double S = 1.0)
    {
        double A = std::pow (10.0, dB / 40), w = 2 * kPi * std::clamp (f, 10.0, 0.45 * fs) / fs, c = std::cos (w);
        double al = std::sin (w) / 2 * std::sqrt ((A + 1 / A) * (1 / S - 1) + 2), sq = 2 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
             (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
    }

    // |H(e^jw)| in dB at frequency f (for drawing response curves)
    double magnitudeDb (double f, double fs) const
    {
        const double w = 2 * kPi * f / fs, c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = b0 + b1 * c1 + b2 * c2, ni = -(b1 * s1 + b2 * s2);
        const double dr = 1 + a1 * c1 + a2 * c2, di = -(a1 * s1 + a2 * s2);
        return 10 * std::log10 ((nr * nr + ni * ni) / (dr * dr + di * di) + 1e-30);
    }

private:
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }
};

struct OnePole
{
    double a = 0, y = 0;
    void setLowPass (double fs, double f) { a = std::exp (-2 * kPi * std::clamp (f, 1.0, 0.45 * fs) / fs); }
    void reset() { y = 0; }
    inline double lowPass (double x) { y = x + a * (y - x); return y; }
    inline double highPass (double x) { return x - lowPass (x); }
};

struct EnvelopeFollower
{
    double att = 0, rel = 0, env = 0;
    void prepare (double fs, double attackMs, double releaseMs)
    {
        att = std::exp (-1.0 / (0.001 * attackMs * fs));
        rel = std::exp (-1.0 / (0.001 * releaseMs * fs));
    }
    void reset() { env = 0; }
    inline double process (double x)
    {
        double a = std::abs (x);
        env = a > env ? a + att * (env - a) : a + rel * (env - a);
        return env;
    }
};

} // namespace decade
