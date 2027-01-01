#include "Waves.h"
#include "Settings.h"
#include <cmath>
#include <set>

using namespace juce;

namespace drum
{
namespace
{
constexpr double kRate = 48000.0, kTwoPi = MathConstants<double>::twoPi;

// a small drum workshop: tones that fall, struck modes, metal, noise through a filter, and a room
struct Shop
{
    std::vector<double> x; Random rng; explicit Shop (double seconds, int seed) : x ((size_t) (seconds * kRate), 0.0), rng (seed) {}
    double white() { return rng.nextDouble() * 2.0 - 1.0; }
    static double fall (double t, double tau) { return std::exp (-t / tau); }
    // from f0 to f1 with time bend, lasting decay; drive rounds it
    Shop& tone (double f0, double f1, double bend, double decay, double amp, double drive = 0.0, double attack = 0.0005, double from = 0.0)
    {
        double ph = 0; for (size_t i = (size_t) (from * kRate); i < x.size(); ++i) { const double t = (double) i / kRate - from; ph += (f1 + (f0 - f1) * fall (t, bend)) / kRate; double v = std::sin (kTwoPi * ph) * fall (t, decay) * jmin (1.0, t / attack); if (drive > 0) v = std::tanh (v * (1 + drive)) / std::tanh (1 + drive); x[i] += amp * v; } return *this;
    }
    Shop& modes (std::initializer_list<std::array<double, 3>> list, double amp) { for (auto& m : list) tone (m[0] * 1.02, m[0], 0.01, m[1], amp * m[2]); return *this; }
    // noise between two frequencies
    Shop& noise (double lo, double hi, double decay, double amp, double attack = 0.0004, double from = 0.0, double body = 1.0)
    {
        double l1 = 0, l2 = 0, h1 = 0, h2 = 0; const double a = 1 - std::exp (-kTwoPi * jmin (hi, 20000.0) / kRate), b = 1 - std::exp (-kTwoPi * lo / kRate);
        for (size_t i = (size_t) (from * kRate); i < x.size(); ++i)
        {
            const double t = (double) i / kRate - from; l1 += a * (white() - l1); l2 += a * (l1 - l2); h1 += b * (l2 - h1); const double q = l2 - h1; h2 += b * (q - h2);
            x[i] += amp * (q - h2) * (body * fall (t, decay) + (1 - body) * fall (t, decay * 0.15)) * jmin (1.0, t / attack);
        }
        return *this;
    }
    // six squares that do not agree, as the cymbals of the first machines; ring: they also beat against each other
    Shop& metal (double f, double lo, double decay, double amp, double ring = 0.0, double attack = 0.0004, double body = 1.0)
    {
        static constexpr double r[] { 1.0, 1.4471, 1.6170, 1.9265, 2.5028, 2.6637 }; double ph[6] {}, h1 = 0, h2 = 0, h3 = 0; const double b = 1 - std::exp (-kTwoPi * lo / kRate);
        for (size_t i = 0; i < x.size(); ++i)
        {
            const double t = (double) i / kRate; double s = 0, p = 1; for (int k = 0; k < 6; ++k) { ph[k] += f * r[k] / kRate; ph[k] -= std::floor (ph[k]); const double q = std::tanh (6 * std::sin (kTwoPi * ph[k])); s += q; if (k < 3) p *= q; }
            double v = s / 6 + ring * p; h1 += b * (v - h1); v -= h1; h2 += b * (v - h2); v -= h2; h3 += b * (v - h3); v -= h3;
            x[i] += amp * v * (body * fall (t, decay) + (1 - body) * fall (t, decay * 0.12)) * jmin (1.0, t / attack);
        }
        return *this;
    }
    Shop& click (double amp, double ms = 1.5) { const int n = (int) (ms * 0.001 * kRate); for (int i = 0; i < n && i < (int) x.size(); ++i) x[(size_t) i] += amp * white() * (1.0 - (double) i / n); return *this; }
    Shop& drive (double g) { for (auto& v : x) v = std::tanh (g * v) / std::tanh (g); return *this; }
    // a room of eight walls; gate: seconds until it is shut, 0 for none
    Shop& room (double seconds, double wet, double bright, double gate = 0.0)
    {
        static constexpr int len[] { 887, 1129, 1303, 1523, 1777, 1999, 2221, 2503 }; std::array<std::vector<double>, 8> line; std::array<double, 8> low {}; for (int k = 0; k < 8; ++k) line[(size_t) k].assign ((size_t) len[k], 0.0);
        const double a = 1 - std::exp (-kTwoPi * bright / kRate);
        for (size_t i = 0; i < x.size(); ++i)
        {
            std::array<double, 8> o {}; double sum = 0, out = 0; for (size_t k = 0; k < 8; ++k) { auto& l = line[k]; const double v = l[i % l.size()]; low[k] += a * (v - low[k]); o[k] = low[k] * std::pow (10.0, -3.0 * len[k] / (seconds * kRate)); sum += o[k]; out += (k & 1 ? -1 : 1) * o[k]; }
            for (size_t k = 0; k < 8; ++k) { auto& l = line[k]; l[i % l.size()] = x[i] * 0.5 + o[k] - 0.25 * sum; }
            const double t = (double) i / kRate, g = gate <= 0 ? 1.0 : t < gate ? 1.0 : std::exp (-(t - gate) / 0.012); x[i] = (x[i] + wet * out) * (gate > 0 ? g : 1.0);
        }
        return *this;
    }
    Wave::Ptr done()
    {
        const int n = (int) x.size(); double top = 1.0e-9; for (double v : x) top = jmax (top, std::abs (v)); Wave::Ptr w = new Wave(); w->rate = kRate; w->data.setSize (1, n);
        for (int i = 0; i < n; ++i) { const int left = n - 1 - i; w->data.setSample (0, i, (float) (0.9 / top * x[(size_t) i] * jmin (1.0, left / 480.0))); } return w;
    }
};
// one turn of each, with the harmonics that fit when it is played three octaves up
Wave::Ptr turn (std::function<double (int)> sine, std::function<double (int)> cosine = {})
{
    static constexpr int n = 2048; Wave::Ptr w = new Wave(); w->loops = true; w->rate = n * 130.8128; w->data.setSize (1, n); double top = 1.0e-9; std::vector<double> v ((size_t) n);
    for (int i = 0; i < n; ++i) { double s = 0; for (int k = 1; k <= 40; ++k) { const double a = sine (k), b = cosine ? cosine (k) : 0.0; if (a != 0) s += a * std::sin (kTwoPi * k * i / n); if (b != 0) s += b * std::cos (kTwoPi * k * i / n); } v[(size_t) i] = s; top = jmax (top, std::abs (s)); }
    for (int i = 0; i < n; ++i) w->data.setSample (0, i, (float) (0.7 * v[(size_t) i] / top)); return w;
}

struct Recipe { Builtin what; std::function<Wave::Ptr()> make; };
const std::vector<Recipe>& recipes()
{
    static const std::vector<Recipe> r {
        { { "Kick Dry", "Kicks" }, [] { return Shop (0.45, 1).tone (150, 56, 0.018, 0.085, 1.0, 0.8).tone (320, 180, 0.006, 0.012, 0.35).noise (1800, 6500, 0.006, 0.5).drive (1.2).done(); } },
        { { "Kick Room", "Kicks" }, [] { return Shop (0.9, 2).tone (170, 60, 0.02, 0.11, 1.0, 0.8).noise (1500, 7000, 0.008, 0.5).room (0.7, 0.30, 4200).drive (1.3).done(); } },
        { { "Kick Gate", "Kicks" }, [] { return Shop (0.45, 3).tone (190, 58, 0.022, 0.14, 1.0, 1.2).noise (1200, 7500, 0.010, 0.7).room (1.6, 0.55, 6000, 0.21).drive (1.7).done(); } },
        { { "Kick Power", "Kicks" }, [] { return Shop (0.6, 4).tone (240, 52, 0.026, 0.15, 1.0, 2.0).noise (2500, 9000, 0.005, 0.8).tone (900, 300, 0.004, 0.006, 0.5).drive (2.0).done(); } },
        { { "Kick Deep", "Kicks" }, [] { return Shop (1.6, 5).tone (130, 46, 0.012, 0.42, 1.0).click (0.10, 1.0).done(); } },
        { { "Kick Hard", "Kicks" }, [] { return Shop (0.8, 6).tone (420, 50, 0.030, 0.19, 1.0, 1.5).click (0.45, 3.0).noise (300, 3000, 0.010, 0.25).drive (1.8).done(); } },
        { { "Kick Click", "Kicks" }, [] { return Shop (0.25, 7).tone (1400, 62, 0.007, 0.05, 1.0, 0.4).click (0.5, 1.0).done(); } },
        { { "Kick Iron", "Kicks" }, [] { return Shop (0.6, 8).tone (180, 55, 0.02, 0.11, 1.0, 1.0).modes ({ { 412, 0.05, 1.0 }, { 733, 0.04, 0.7 }, { 1287, 0.03, 0.6 } }, 0.25).room (0.4, 0.25, 7000).drive (1.8).done(); } },
        { { "Snare Dry", "Snares" }, [] { return Shop (0.4, 11).modes ({ { 186, 0.075, 1.0 }, { 331, 0.045, 0.6 }, { 512, 0.03, 0.3 } }, 0.8).noise (900, 9500, 0.075, 1.6, 0.0004, 0, 0.6).click (0.3, 1.0).drive (1.4).done(); } },
        { { "Snare Tight", "Snares" }, [] { return Shop (0.25, 12).modes ({ { 262, 0.05, 1.0 }, { 455, 0.03, 0.7 }, { 730, 0.02, 0.4 } }, 0.8).noise (1800, 13000, 0.045, 1.7).click (0.4, 0.8).drive (1.3).done(); } },
        { { "Snare Room", "Snares" }, [] { return Shop (1.0, 13).modes ({ { 178, 0.09, 1.0 }, { 325, 0.05, 0.6 } }, 0.8).noise (800, 9000, 0.08, 1.6, 0.0004, 0, 0.6).room (0.9, 0.42, 5200).drive (1.3).done(); } },
        { { "Snare Gate", "Snares" }, [] { return Shop (0.5, 14).modes ({ { 172, 0.10, 1.0 }, { 318, 0.06, 0.6 } }, 0.9).noise (600, 9500, 0.10, 1.6).room (2.2, 0.75, 7500, 0.26).drive (1.9).done(); } },
        { { "Snare Fat", "Snares" }, [] { return Shop (0.5, 15).tone (240, 142, 0.014, 0.12, 1.0, 1.0).noise (500, 6000, 0.12, 1.5).drive (1.9).done(); } },
        { { "Snare Wire", "Snares" }, [] { return Shop (0.45, 16).tone (260, 184, 0.01, 0.09, 0.7).tone (430, 330, 0.01, 0.05, 0.4).noise (1000, 12000, 0.13, 1.4).done(); } },
        { { "Snare Crack", "Snares" }, [] { return Shop (0.4, 17).tone (520, 205, 0.007, 0.07, 1.0, 1.0).noise (2500, 14000, 0.09, 1.8).click (0.7, 1.5).drive (1.8).done(); } },
        { { "Rim", "Snares" }, [] { return Shop (0.12, 18).modes ({ { 495, 0.012, 0.8 }, { 1745, 0.009, 1.0 }, { 2610, 0.006, 0.5 } }, 0.9).click (0.4, 0.5).done(); } },
        { { "Clap", "Snares" }, [] { Shop s (0.6, 19); for (double at : { 0.0, 0.011, 0.021 }) s.noise (700, 4200, 0.006, 1.5, 0.0004, at); return s.noise (700, 3800, 0.085, 1.5, 0.0004, 0.031).room (0.35, 0.22, 5000).drive (1.4).done(); } },
        { { "Clap Hall", "Snares" }, [] { Shop s (1.3, 20); for (double at : { 0.0, 0.009, 0.023 }) s.noise (800, 5200, 0.008, 1.4, 0.0004, at); return s.noise (700, 4500, 0.09, 1.4, 0.0004, 0.034).room (1.5, 0.42, 5600).drive (1.3).done(); } },
        { { "Snap", "Snares" }, [] { return Shop (0.3, 21).modes ({ { 1420, 0.012, 1.0 }, { 2350, 0.010, 0.8 } }, 0.7).noise (1500, 8000, 0.010, 1.0).noise (1500, 6000, 0.05, 0.25, 0.001, 0.012).done(); } },
        { { "Hat Closed", "Hats" }, [] { return Shop (0.14, 31).metal (412, 7200, 0.022, 1.0, 0.8).noise (7000, 18000, 0.020, 1.2).done(); } },
        { { "Hat Pedal", "Hats" }, [] { return Shop (0.2, 32).metal (365, 5200, 0.035, 1.0, 0.8, 0.003).noise (4500, 14000, 0.026, 0.8, 0.002).done(); } },
        { { "Hat Half", "Hats" }, [] { return Shop (0.45, 33).metal (398, 6200, 0.10, 1.0, 0.8).noise (6000, 17000, 0.09, 0.9).done(); } },
        { { "Hat Open", "Hats" }, [] { return Shop (1.0, 34).metal (405, 6000, 0.24, 1.0, 0.8, 0.0004, 0.8).noise (6000, 17000, 0.22, 0.9).done(); } },
        { { "Hat Tin", "Hats" }, [] { return Shop (0.1, 35).metal (540, 8500, 0.014, 1.0, 0.0).done(); } },
        { { "Hat Tin Open", "Hats" }, [] { return Shop (0.8, 36).metal (540, 7600, 0.19, 1.0, 0.0).done(); } },
        { { "Crash", "Cymbals" }, [] { return Shop (2.8, 41).metal (311, 3600, 0.75, 1.0, 1.0, 0.0008, 0.65).noise (3500, 16000, 0.65, 1.2, 0.001, 0, 0.6).done(); } },
        { { "Ride", "Cymbals" }, [] { return Shop (2.0, 42).metal (523, 5200, 0.55, 0.6, 0.9, 0.0004, 0.5).modes ({ { 3120, 0.35, 0.6 }, { 4410, 0.28, 0.5 }, { 6230, 0.2, 0.4 } }, 0.35).noise (6000, 16000, 0.3, 0.25).done(); } },
        { { "Ride Bell", "Cymbals" }, [] { return Shop (1.6, 43).modes ({ { 1015, 0.35, 0.8 }, { 1534, 0.4, 1.0 }, { 2689, 0.3, 0.8 }, { 4120, 0.22, 0.5 }, { 5870, 0.15, 0.4 } }, 0.5).metal (610, 6500, 0.3, 0.2, 0.5).done(); } },
        { { "China", "Cymbals" }, [] { return Shop (1.8, 44).metal (233, 1900, 0.38, 1.0, 1.4, 0.0008, 0.7).noise (2000, 12000, 0.35, 1.2).drive (2.0).done(); } },
        { { "Splash", "Cymbals" }, [] { return Shop (1.1, 45).metal (447, 4300, 0.22, 1.0, 1.0).noise (4500, 17000, 0.2, 1.2).done(); } },
        { { "Tom Dry", "Toms" }, [] { return Shop (0.9, 51).tone (185, 118, 0.045, 0.17, 1.0, 0.5).tone (300, 205, 0.02, 0.07, 0.3).noise (900, 5000, 0.008, 0.6).done(); } },
        { { "Tom Room", "Toms" }, [] { return Shop (1.3, 52).tone (190, 118, 0.05, 0.2, 1.0, 0.6).tone (310, 205, 0.02, 0.08, 0.3).noise (900, 6000, 0.012, 0.7).room (1.0, 0.32, 4500).drive (1.3).done(); } },
        { { "Tom Gate", "Toms" }, [] { return Shop (0.7, 53).tone (210, 116, 0.06, 0.25, 1.0, 1.0).noise (700, 7000, 0.02, 0.9).room (2.0, 0.6, 6500, 0.36).drive (1.8).done(); } },
        { { "Tom Synth", "Toms" }, [] { return Shop (1.1, 54).tone (420, 95, 0.13, 0.26, 1.0, 0.3).noise (400, 5000, 0.07, 0.35).done(); } },
        { { "Conga Open", "Percussion" }, [] { return Shop (0.7, 61).tone (232, 219, 0.02, 0.15, 1.0).tone (560, 540, 0.01, 0.035, 0.35).noise (1200, 5000, 0.005, 0.5).done(); } },
        { { "Conga Mute", "Percussion" }, [] { return Shop (0.2, 62).tone (300, 262, 0.01, 0.03, 1.0).noise (800, 4000, 0.008, 0.9).done(); } },
        { { "Conga Slap", "Percussion" }, [] { return Shop (0.3, 63).tone (420, 345, 0.008, 0.035, 0.8).modes ({ { 930, 0.03, 1.0 }, { 1670, 0.02, 0.8 } }, 0.5).noise (1500, 9000, 0.014, 1.3).drive (1.4).done(); } },
        { { "Bongo", "Percussion" }, [] { return Shop (0.35, 64).tone (440, 408, 0.01, 0.06, 1.0).tone (1010, 980, 0.01, 0.02, 0.4).noise (2000, 9000, 0.004, 0.5).done(); } },
        { { "Timbale", "Percussion" }, [] { return Shop (0.8, 65).modes ({ { 402, 0.14, 1.0 }, { 633, 0.12, 0.7 }, { 905, 0.09, 0.6 }, { 1490, 0.05, 0.5 }, { 2380, 0.03, 0.4 } }, 0.6).noise (2500, 11000, 0.01, 0.8).done(); } },
        { { "Cowbell", "Percussion" }, [] { Shop s (0.5, 66); double a = 0, b = 0; for (size_t i = 0; i < s.x.size(); ++i) { const double t = (double) i / kRate; a += 562 / kRate; b += 845 / kRate; s.x[i] = (std::tanh (4 * std::sin (kTwoPi * a)) + std::tanh (4 * std::sin (kTwoPi * b))) * (0.55 * Shop::fall (t, 0.016) + 0.45 * Shop::fall (t, 0.12)); } double lo = 0, hi = 0; for (auto& v : s.x) { lo += 0.32 * (v - lo); hi += 0.055 * (lo - hi); v = lo - hi; } return s.done(); } },
        { { "Agogo", "Percussion" }, [] { return Shop (0.7, 67).modes ({ { 921, 0.14, 1.0 }, { 1433, 0.10, 0.5 }, { 2547, 0.09, 0.7 }, { 4210, 0.05, 0.3 } }, 0.7).click (0.2, 0.6).done(); } },
        { { "Claves", "Percussion" }, [] { return Shop (0.2, 68).modes ({ { 2480, 0.024, 1.0 }, { 5130, 0.008, 0.2 } }, 1.0).done(); } },
        { { "Wood Block", "Percussion" }, [] { return Shop (0.2, 69).modes ({ { 812, 0.022, 1.0 }, { 1375, 0.016, 0.6 }, { 2230, 0.008, 0.4 } }, 0.9).click (0.2, 0.5).done(); } },
        { { "Shaker", "Percussion" }, [] { return Shop (0.2, 70).noise (4500, 13000, 0.035, 1.0, 0.018).done(); } },
        { { "Cabasa", "Percussion" }, [] { Shop s (0.3, 71); for (int i = 0; i < 9; ++i) s.noise (5000, 16000, 0.004, 0.4 + 0.07 * i, 0.0006, 0.011 * i); return s.noise (5000, 15000, 0.025, 1.0, 0.0006, 0.1).done(); } },
        { { "Tambourine", "Percussion" }, [] { return Shop (0.5, 72).metal (870, 6500, 0.09, 0.6, 1.2, 0.002, 0.6).noise (6500, 18000, 0.05, 0.9, 0.002).noise (6500, 18000, 0.03, 0.6, 0.002, 0.045).done(); } },
        { { "Triangle", "Percussion" }, [] { return Shop (1.6, 73).modes ({ { 4020, 0.5, 1.0 }, { 5210, 0.35, 0.5 }, { 8890, 0.4, 0.6 }, { 12310, 0.25, 0.3 } }, 0.6).done(); } },
        { { "Whistle", "Percussion" }, [] { Shop s (0.4, 74); double p = 0; for (size_t i = 0; i < s.x.size(); ++i) { const double t = (double) i / kRate, m = std::sin (kTwoPi * 38 * t); p += (2380 + 90 * m) / kRate; s.x[i] = (std::sin (kTwoPi * p) + 0.12 * s.white()) * (0.7 + 0.3 * m) * jmin (1.0, t / 0.006) * jmin (1.0, (0.34 - t) / 0.03) * (t < 0.34); } return s.done(); } },
        { { "Zap", "Effects" }, [] { return Shop (0.5, 81).tone (5200, 60, 0.045, 0.11, 1.0, 1.0).done(); } },
        { { "Spark", "Effects" }, [] { return Shop (0.3, 82).tone (9000, 900, 0.02, 0.035, 0.8).noise (3000, 15000, 0.03, 0.8).drive (2.2).done(); } },
        { { "Scratch", "Effects" }, [] { Shop s (0.28, 83); double a = 0, b = 0, p = 0; for (size_t i = 0; i < s.x.size(); ++i) { const double t = (double) i / kRate, sp = std::abs (std::sin (kTwoPi * 3.6 * t)), c = 0.02 + 0.32 * sp; a += c * (s.white() - a); b += 0.4 * c * (a - b); p += (120 + 900 * sp) / kRate; s.x[i] = ((a - b) * 2.2 + 0.35 * std::tanh (3 * std::sin (kTwoPi * p))) * sp; } return s.drive (1.6).done(); } },
        { { "Pipe", "Effects" }, [] { return Shop (1.4, 84).modes ({ { 287, 0.35, 1.0 }, { 791, 0.28, 0.8 }, { 1551, 0.2, 0.7 }, { 2563, 0.14, 0.6 }, { 3829, 0.1, 0.5 } }, 0.5).click (0.5, 1.5).room (1.2, 0.3, 6000).done(); } },
        { { "Anvil", "Effects" }, [] { return Shop (1.0, 85).modes ({ { 1123, 0.2, 0.7 }, { 1777, 0.24, 1.0 }, { 2911, 0.18, 0.9 }, { 4373, 0.14, 0.8 }, { 6571, 0.08, 0.6 } }, 0.5).noise (3000, 16000, 0.008, 1.2).drive (1.8).done(); } },
        { { "Steam", "Effects" }, [] { return Shop (0.9, 86).noise (1800, 15000, 0.22, 1.0, 0.03).done(); } },
        { { "Thunder Box", "Effects" }, [] { return Shop (1.8, 87).noise (30, 420, 0.4, 2.5, 0.002).tone (70, 34, 0.2, 0.4, 0.8).room (1.4, 0.4, 2200).drive (2.6).done(); } },
        { { "Orchestra", "Effects" }, [] { Shop s (0.9, 88); for (double f : { 130.8, 196.0, 261.6, 311.1, 392.0, 523.3 }) for (double d : { 0.994, 1.0, 1.007 }) { double p = s.rng.nextDouble(); for (size_t i = 0; i < s.x.size(); ++i) { const double t = (double) i / kRate; p += f * d / kRate; p -= std::floor (p); s.x[i] += (2 * p - 1) * Shop::fall (t, 0.16) * jmin (1.0, t / 0.004); } } double l = 0; for (size_t i = 0; i < s.x.size(); ++i) { l += (0.08 + 0.4 * Shop::fall ((double) i / kRate, 0.06)) * (s.x[i] / 8 - l); s.x[i] = l; } return s.noise (400, 7000, 0.03, 0.5).room (1.1, 0.35, 5000).drive (1.6).done(); } },
        { { "Sine", "Synth" }, [] { return turn ([] (int k) { return k == 1 ? 1.0 : 0.0; }); } },
        { { "Triangle Wave", "Synth" }, [] { return turn ([] (int k) { return k % 2 ? ((k / 2) % 2 ? -1.0 : 1.0) / (k * k) : 0.0; }); } },
        { { "Saw", "Synth" }, [] { return turn ([] (int k) { return 1.0 / k; }); } },
        { { "Square", "Synth" }, [] { return turn ([] (int k) { return k % 2 ? 1.0 / k : 0.0; }); } },
        { { "Pulse", "Synth" }, [] { return turn ([] (int) { return 0.0; }, [] (int k) { return std::sin (0.15 * MathConstants<double>::pi * k) / k; }); } },
        { { "Glass", "Synth" }, [] { return turn ([] (int k) { return k == 1 ? 1.0 : k == 5 ? 0.6 : k == 7 ? 0.45 : k == 11 ? 0.4 : k == 16 ? 0.3 : k == 23 ? 0.2 : 0.0; }); } },
    };
    return r;
}
}

const std::vector<Builtin>& builtins() { static const std::vector<Builtin> v = [] { std::vector<Builtin> b; for (auto& r : recipes()) b.push_back (r.what); return b; }(); return v; }
Wave::Ptr makeBuiltin (const String& name)
{
    static std::map<String, Wave::Ptr> made; static CriticalSection lock; const ScopedLock l (lock);      // every instance shares them
    if (auto it = made.find (name); it != made.end()) return it->second;
    for (auto& r : recipes()) if (name == r.what.name) { auto w = r.make(); w->name = name; w->key = "@" + name; return made[name] = w; }
    return nullptr;
}

// ------------------------------------------------------------------ SYNTH
const std::vector<Model>& models()
{
    using R = decade::DrumRecipe; auto m = [] (const char* n, const char* g, std::array<int, R::kKnobs> v) { R r; r.v = v; return Model { n, g, r }; };
    //                                   shape    tone drop fall body drive fm ratio noise colour tail click
    static const std::vector<Model> all {
        m ("Kick Sub", "Kicks",        { R::sine,     31, 26, 42, 82,  8,  0, 1,  0, 30, 20, 25 }), m ("Kick Punch", "Kicks",    { R::sine,     34, 38, 36, 62, 30,  0, 1,  3, 35, 18, 60 }),
        m ("Kick Dirt", "Kicks",       { R::triangle, 32, 40, 38, 66, 85,  0, 1,  6, 30, 25, 50 }), m ("Kick Rubber", "Kicks",   { R::sine,     36, 19, 66, 70, 15, 22, 1,  0, 30, 20, 15 }),
        m ("Snare Twin", "Snares",     { R::twin,     54, 12, 30, 48, 12,  0, 1, 42, 62, 52, 30 }), m ("Snare Dust", "Snares",   { R::triangle, 57, 14, 26, 38,  0,  0, 1, 62, 74, 46, 20 }),
        m ("Snare Iron", "Snares",     { R::sine,     56, 10, 30, 50, 45, 48, 4, 38, 58, 56, 40 }), m ("Tom Round", "Toms",      { R::sine,     45, 11, 58, 68,  8,  0, 1,  3, 30, 30, 25 }),
        m ("Tom Zap", "Toms",          { R::triangle, 43, 36, 56, 64, 20,  0, 1,  0, 50, 20,  0 }), m ("Hat Tin Can", "Metal",   { R::metal,    91,  0,  0, 34,  0,  0, 1, 45, 96, 34, 10 }),
        m ("Hat Long", "Metal",        { R::metal,    91,  0,  0, 66,  0,  0, 1, 45, 96, 64, 10 }), m ("Cowbell", "Metal",       { R::square,   73,  0,  0, 54, 10, 30, 2,  0, 50, 20, 20 }),
        m ("Bell", "Metal",            { R::sine,     76,  0,  0, 78,  0, 46, 6,  0, 50, 20,  5 }), m ("Block", "Percussion",    { R::sine,     84,  5, 14, 30,  0, 20, 4,  0, 50, 10, 35 }),
        m ("Conga", "Percussion",      { R::sine,     58,  4, 34, 54,  6, 12, 1,  5, 40, 16, 40 }), m ("Shaker", "Percussion",   { R::sine,     60,  0,  0, 10,  0,  0, 1,100, 90, 36,  0 }),
        m ("Laser", "Effects",         { R::saw,      40, 60, 70, 72, 10,  0, 1,  0, 50, 20,  0 }), m ("Robot", "Effects",       { R::square,   48,-24, 62, 62, 35, 60, 6,  0, 50, 20, 10 }),
        m ("Storm", "Effects",         { R::sine,     30,  0,  0, 80, 60, 70, 9, 70, 30, 88,  0 }),
    };
    return all;
}
decade::DrumRecipe recipeOf (const String& key)
{
    decade::DrumRecipe r; if (auto* m = modelOf (key)) r = m->recipe; const auto t = StringArray::fromTokens (key.fromFirstOccurrenceOf (":", false, false), ",", "");
    for (int i = 0; i < jmin (t.size(), (int) r.kKnobs); ++i) if (t[i].isNotEmpty()) r.v[(size_t) i] = jlimit (r.least (i), r.most (i), t[i].getIntValue()); return r;
}
String synthKey (const String& name, const decade::DrumRecipe& r) { StringArray t; for (int v : r.v) t.add (String (v)); return "~" + name + ":" + t.joinIntoString (","); }
const Model* modelOf (const String& key) { const auto n = Library::nameOf (key); for (auto& m : models()) if (n == m.name) return &m; return nullptr; }

// ------------------------------------------------------------------ the folder
Library::Library()
{
    formats.registerBasicFormats(); const auto was = kept ("folder"); root = was.isNotEmpty() && File::isAbsolutePath (was) ? File (was) : File::getSpecialLocation (File::userMusicDirectory).getChildFile ("TR31NT4"); scan();
}
void Library::setFolder (const File& f, bool keep) { root = f; if (keep) drum::keep ("folder", f.getFullPathName()); scan(); }
void Library::scan()
{
    found.clear(); labels.clear(); if (! root.isDirectory()) return;
    for (const auto& e : RangedDirectoryIterator (root, true, "*", File::findFiles | File::ignoreHiddenFiles)) { const auto f = e.getFile(); if (! isAudio (f) || f.getFileName().startsWith ("._")) continue; found.push_back ({ f, f.getRelativePathFrom (root).replaceCharacter ('\\', '/') }); if ((int) found.size() >= kMostFiles) break; }
    std::set<File> seen; for (auto& e : found) if (const auto dir = e.file.getParentDirectory(); seen.insert (dir).second)
    {
        const auto at = e.path.upToLastOccurrenceOf ("/", true, false); for (auto& [file, name] : namesIn (dir)) labels[at + file] = name;
    }
    std::sort (found.begin(), found.end(), [] (const Entry& a, const Entry& b) { return a.path.compareNatural (b.path) < 0; });
}
// the .aif of Ableton's packs: a compression of its own, "able", that no one else should open
bool Library::isLocked (const File& f)
{
    if (! f.hasFileExtension ("aif;aiff")) return false; FileInputStream in (f); char id[4] {}; auto read = [&] { return in.read (id, 4) == 4; }; if (in.failedToOpen() || ! read() || std::memcmp (id, "FORM", 4) != 0) return false; in.readIntBigEndian(); if (! read() || std::memcmp (id, "AIFC", 4) != 0) return false;
    for (int i = 0; i < 64 && read(); ++i) { const int64 size = (uint32) in.readIntBigEndian(), at = in.getPosition(); if (std::memcmp (id, "COMM", 4) == 0) return size >= 22 && in.setPosition (at + 18) && read() && std::memcmp (id, "able", 4) == 0; if (! in.setPosition (at + size + (size & 1))) break; } return false;
}
double Library::secondsOf (const File& f)
{
    static CriticalSection lock; static std::map<String, double> known; const auto id = f.getFullPathName() + "|" + String (f.getLastModificationTime().toMilliseconds()); { const ScopedLock l (lock); if (const auto it = known.find (id); it != known.end()) return it->second; }
    double s = 0; if (! isLocked (f)) if (std::unique_ptr<AudioFormatReader> r (formats.createReaderFor (f)); r != nullptr && r->sampleRate >= 1000 && r->numChannels > 0) s = (double) r->lengthInSamples / r->sampleRate; const ScopedLock l (lock); return known[id] = s;
}
String Library::nameOf (const String& key) { return isSynth (key) ? key.substring (1).upToFirstOccurrenceOf (":", false, false) : key.startsWithChar ('@') ? key.substring (1) : key.fromLastOccurrenceOf ("/", false, false).upToLastOccurrenceOf (".", false, false); }
std::map<String, String> Library::namesIn (const File& dir)
{
    std::map<String, String> m; const auto list = dir.getChildFile ("names.txt"); if (list.getSize() <= 0 || list.getSize() > 200000) return m; StringArray lines; list.readLines (lines);
    for (auto& l : lines) if (l.containsChar ('=')) m[l.upToFirstOccurrenceOf ("=", false, false).trim()] = l.fromFirstOccurrenceOf ("=", false, false).trim().substring (0, 40); return m;
}
String Library::labelOf (const String& key) const { const auto it = labels.find (key); return it != labels.end() && it->second.isNotEmpty() ? it->second : nameOf (key); }
String Library::keyFor (const File& f) const { return f.isAChildOf (root) ? f.getRelativePathFrom (root).replaceCharacter ('\\', '/') : f.getFullPathName().replaceCharacter ('\\', '/'); }
File Library::fileFor (const String& key) const
{
    if (key.isEmpty() || key.startsWithChar ('@') || isSynth (key)) return {};
    const auto f = File::isAbsolutePath (key) ? File (key) : root.getChildFile (key); if (f.existsAsFile()) return f;
    const auto name = key.fromLastOccurrenceOf ("/", false, false); for (auto& e : found) if (e.file.getFileName().equalsIgnoreCase (name)) return e.file;
    return {};
}
Wave::Ptr Library::load (const String& key)
{
    if (key.isEmpty()) return nullptr; if (key.startsWithChar ('@')) return makeBuiltin (key.substring (1));
    if (isSynth (key)) { Wave::Ptr w = new Wave(); w->key = key; w->name = nameOf (key); w->synth = true; w->recipe = recipeOf (key); w->rate = 24000; w->data.setSize (1, 12000); decade::DrumSynth s; s.start (w->recipe, w->rate, 0.79, 1); double x[100]; for (int i = 0; i < 12000; i += 100) { s.process (x, 100, 0); for (int j = 0; j < 100; ++j) w->data.setSample (0, i + j, (float) x[j]); } return w; }
    const auto file = fileFor (key); if (file == File()) return nullptr; const auto id = file.getFullPathName() + String (file.getLastModificationTime().toMilliseconds()); if (auto it = cache.find (id); it != cache.end()) return it->second;
    if (isLocked (file)) return nullptr; std::unique_ptr<AudioFormatReader> r (formats.createReaderFor (file)); if (r == nullptr || r->lengthInSamples < 1 || r->numChannels < 1 || r->sampleRate < 1000) return nullptr;
    Wave::Ptr w = new Wave(); w->key = key; w->name = labelOf (key); w->rate = r->sampleRate; const int n = (int) jmin (r->lengthInSamples, (int64) (kMostSeconds * r->sampleRate)); w->data.setSize ((int) jmin (2u, r->numChannels), n); if (! r->read (&w->data, 0, n, 0, true, true)) return nullptr;
    for (int c = 0; c < w->channels(); ++c) for (int i = 0; i < n; ++i) if (! std::isfinite (w->data.getSample (c, i))) w->data.setSample (c, i, 0.0f);
    return cache[id] = w;
}
void Library::tidy() { for (auto it = cache.begin(); it != cache.end();) if (it->second->getReferenceCount() == 1) it = cache.erase (it); else ++it; }

// kick, rim, snare, clap, second snare, low tom, closed hat, mid tom, ride, high tom, open hat, crash
int Library::roleOf (const String& text)
{
    const auto t = " " + text.toLowerCase().replaceCharacters ("_-.()[]/", "        ") + " "; auto has = [&t] (std::initializer_list<const char*> l) { for (auto* w : l) if (t.contains (w)) return true; return false; };
    if (has ({ "loop", " bpm", "pattern" })) return -1;
    if (has ({ "rim", "side stick", "sidestick", "xstick" })) return 1; if (has ({ "clap", " clp", " cp " })) return 3;
    if (has ({ "open hat", "openhat", "open hh", "hh open", "hat open", "hihat open", "hi hat open", "hho", " oh", "ohh", "hhop" })) return 10;
    if (has ({ "hihat", "hi hat", "hat", " hh", " ch ", "chh" })) return 6;
    if (has ({ "kick", " bd", "bass drum", "bassdrum", " bass d", " kik" })) return 0; if (has ({ "snare", " sd", " sn ", " snr" })) return 2;
    if (has ({ "ride" })) return 8; if (has ({ "crash", "cymbal", " cym", "splash", "china" })) return 11;
    if (has ({ "tom" })) return has ({ " lo", " fl", "tom l", "tom 3", "tom3", "tom 4" }) ? 5 : has ({ " hi", "tom h", "tom 1", "tom1" }) ? 9 : 7;
    return -1;
}
std::array<String, 12> Library::kitFrom (const String& part, Random* any) const
{
    std::array<std::vector<String>, 12> heap; for (auto& e : found) if (part.isEmpty() || e.path.startsWith (part)) { int r = roleOf (labelOf (e.path)); if (r < 0) r = roleOf (e.path.upToLastOccurrenceOf ("/", false, false).fromLastOccurrenceOf ("/", false, false)); if (r >= 0) heap[(size_t) r].push_back (e.path); }
    std::array<String, 12> kit; auto take = [&] (int pad, int role, size_t which) { auto& h = heap[(size_t) role]; if (! h.empty() && kit[(size_t) pad].isEmpty()) kit[(size_t) pad] = h[any != nullptr ? (size_t) any->nextInt ((int) h.size()) : jmin (which, h.size() - 1)]; };
    for (int p : { 0, 1, 2, 3, 5, 6, 7, 8, 9, 10, 11 }) take (p, p, 0);
    take (4, 2, 1); for (int p : { 5, 7, 9 }) for (int r : { 5, 7, 9 }) take (p, r, (size_t) (p == 5 ? 0 : p == 7 ? 1 : 2)); take (10, 6, 1); take (8, 11, 1);
    return kit;
}
}
