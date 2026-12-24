// QuickMath.h - e^x, 2^x and tanh without library calls or branches: a loop of them goes two (or four) at a time, and one alone is still
// a few times quicker than the library's. Within about 1e-14 of it.
#pragma once
#include <cstdint>
#include <cstring>

namespace decade
{
namespace quick
{
// 2^k e^r, r between -0.35 and 0.35; n is k + 1.5 * 2^52, whose low bits are the whole number
inline double scaled (double r, double n)
{
    // the first twelve terms of the series, in pairs: they do not wait for each other
    const double r2 = r * r, r4 = r2 * r2, r8 = r4 * r4;
    const double q = (1.0 + r) + r2 * (0.5 + r * (1.0 / 6)) + r4 * ((1.0 / 24 + r * (1.0 / 120)) + r2 * (1.0 / 720 + r * (1.0 / 5040)))
                   + r8 * ((1.0 / 40320 + r * (1.0 / 362880)) + r2 * (1.0 / 3628800 + r * (1.0 / 39916800)));
    std::int64_t b; std::memcpy (&b, &n, 8); b = (std::int64_t) ((std::uint64_t) (b + 1023) << 52); double two; std::memcpy (&two, &b, 8);
    return q * two;
}
// |x| < 700
inline double exp (double x)
{
    const double shift = 6755399441055744.0, n = x * 1.4426950408889634 + shift, k = n - shift;
    return scaled ((x - k * 0.693147180369123816490) - k * 1.90821492927058770002e-10, n);
}
// |x| < 1000
inline double exp2 (double x) { const double shift = 6755399441055744.0, n = x + shift, k = n - shift; return scaled ((x - k) * 0.69314718055994530942, n); }
inline double tanh (double x) { x = x > 20.0 ? 20.0 : x < -20.0 ? -20.0 : x; return 1.0 - 2.0 / (exp (2.0 * x) + 1.0); }
}
} // namespace decade
