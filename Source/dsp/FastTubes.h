// FastTubes.h - the valve equations of MahaffayAmp.h / ThunderAmp.h (Koren triode, 6L6GC) read from tables:
// piecewise parabolas, continuous, within about 1e-5 of the originals, for a fraction of the time.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "ThunderAmp.h"

namespace decade
{
namespace fast
{
    // y = f (x) on [x0, x0 + N step], one parabola per cell through its two ends and its middle
    template <int N> struct Curve
    {
        double c[N][3];
        template <typename F> void fill (double x0, double step, F&& f)
        {
            for (int i = 0; i < N; ++i)
            {
                const double a = f (x0 + i * step), m = f (x0 + (i + 0.5) * step), b = f (x0 + (i + 1) * step);
                c[i][0] = a; c[i][1] = 4.0 * m - 3.0 * a - b; c[i][2] = 2.0 * (a + b - 2.0 * m);
            }
        }
        // t = (x - x0) / step, already inside [0, N)
        inline double at (double t) const { const int i = (int) t; const double u = t - i; return c[i][0] + u * (c[i][1] + u * c[i][2]); }
        inline double at (double t, double& slope) const
        {
            const int i = (int) t; const double u = t - i;
            slope = c[i][1] + 2.0 * u * c[i][2];
            return c[i][0] + u * (c[i][1] + u * c[i][2]);
        }
    };

    // x^p for normal x > 0: a table for the mantissa, another for the exponent
    struct Power
    {
        Curve<128> m; double e[2048];
        explicit Power (double p)
        {
            m.fill (1.0, 1.0 / 128.0, [p] (double x) { return std::pow (x, p); });
            for (int i = 0; i < 2048; ++i) e[i] = std::pow (2.0, p * (i - 1023));
        }
        inline double operator() (double x) const
        {
            std::uint64_t b; std::memcpy (&b, &x, 8);
            const int ex = (int) (b >> 52) & 2047;
            b = (b & 0x000FFFFFFFFFFFFFull) | 0x3FF0000000000000ull;
            double f; std::memcpy (&f, &b, 8);
            return m.at ((f - 1.0) * 128.0) * e[ex];
        }
    };

    struct Tables
    {
        static constexpr double kStep = 1.0 / 24.0;
        Curve<1440> soft;            // log (1 + e^a), a = -30 .. 30
        Curve<512> plate;            // atan (v / 12) against v / (v + 12)
        Power p40 { mahaffay::ECC83.ex - 1.0 }, p35 { 0.35 };
        Tables()
        {
            soft.fill (-30.0, kStep, [] (double a) { return std::log1p (std::exp (a)); });
            plate.fill (0.0, 1.0 / 512.0, [] (double w) { return w >= 1.0 ? 1.5707963267948966 : std::atan (w / (1.0 - w)); });
        }
        inline double softplus (double a, double& sig) const
        {
            if (a >= 30.0) { sig = 1.0; return a; }
            const double L = soft.at ((a + 30.0) * (1.0 / kStep), sig);
            sig *= 1.0 / kStep;
            return L;
        }
    };
    inline const Tables tables;

    // 12AX7: plate current and its partials
    inline double triode (double vgk, double vpk, double& dg, double& dp)
    {
        const auto& t = mahaffay::ECC83;
        dg = dp = 0.0;
        if (vpk <= 1.0e-6) return 0.0;
        const double is = 1.0 / std::sqrt (t.kvb + vpk * vpk);
        const double a = t.kp * (1.0 / t.mu + vgk * is);
        if (a < -30.0) return 0.0;
        double sig; const double L = tables.softplus (a, sig);
        const double e1 = vpk * L * (1.0 / t.kp), pw = tables.p40 (e1);
        const double dIde = 2.0 * t.ex / t.kg1 * pw;
        dg = dIde * vpk * sig * is;
        dp = dIde * (L * (1.0 / t.kp) - sig * vgk * vpk * vpk * is * is * is);
        return 2.0 / t.kg1 * pw * e1;
    }

    // 6L6GC, as thunder::sixL6
    inline thunder::Pent sixL6 (double vg, double vs, double vp)
    {
        static constexpr double mu = 8.7, ex = 1.35, kg1 = 1460.0, kg2 = 4500.0, kp = 48.0, kvb = 12.0, knee = 3.0;
        thunder::Pent r;
        if (vs < 1.0) return r;
        const double g = vg / vs, a = kp * (1.0 / mu + g);
        if (a < -30.0) return r;
        double sig; const double L = tables.softplus (a, sig);
        const double e1 = vs * L * (1.0 / kp), pw = tables.p35 (e1);
        const double sat = 2.0 / kg1 * pw * e1, dsat = 2.0 * ex / kg1 * pw;
        const double v = std::clamp (vp, 0.0, 5000.0), t = tables.plate.at (v / (v + kvb) * 512.0);
        r.ip = sat * t;
        r.dg = dsat * sig * t;
        r.ds = dsat * (L * (1.0 / kp) - sig * g) * t;
        r.dp = vp > -knee ? sat * kvb / (kvb * kvb + v * v) : 0.0;
        const double es = vs * (1.0 / mu) + vg;
        r.is = (es > 0.0 ? es * std::sqrt (es) * (1.0 / kg2) : 0.0) + 0.5 * sat * (1.5707963 - t);
        return r;
    }
}
}
