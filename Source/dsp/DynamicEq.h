// DynamicEq.h - six-band dynamic EQ for the final polish ("advanced mode"), stereo.
//
// Each band is an RBJ low shelf, peak or high shelf with a static GAIN. RANGE adds a dynamic part:
// the band's own region (band-passed at its frequency / Q) is followed by an envelope, and above
// THRESHOLD the band moves by up to RANGE dB (negative = tames that region when it gets loud,
// positive = lifts it), reaching the full RANGE 12 dB over the threshold. RANGE 0 = a plain EQ band.
// The detector is the L+R sum, so the stereo image stays put. Coefficients are refreshed every 16 samples.
#pragma once
#include "Filters.h"
#include <array>
#include <atomic>
#include <cmath>
#include <algorithm>

namespace decade
{

class DynamicEq
{
public:
    static constexpr int kBands = 6;
    enum Type { lowShelf = 0, peak, highShelf };
    struct Band
    {
        bool on = true;
        int type = peak;
        double freq = 1000.0, gain = 0.0, q = 0.9, thr = -30.0, range = 0.0;
    };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        for (auto& s : st) { for (auto& b : s.f) b.reset(); s.det.reset(); s.env = 0.0; s.dyn = 0.0; }
        att = std::exp (-1.0 / (0.005 * fs));
        rel = std::exp (-1.0 / (0.120 * fs));
        counter = 0;
        for (int i = 0; i < kBands; ++i) design (i, true);
    }

    void setBand (int i, const Band& b) { bands[(size_t) i] = b; }
    void setEnabled (bool e) { enabled = e; }

    inline void process (float& l, float& r)
    {
        if (! enabled) return;
        if (++counter >= 16)
        {
            counter = 0;
            for (int i = 0; i < kBands; ++i) design (i, false);
        }
        double xl = l, xr = r;
        for (int i = 0; i < kBands; ++i)
        {
            const auto& b = bands[(size_t) i];
            auto& s = st[(size_t) i];
            if (! b.on) continue;
            if (b.range != 0.0)
            {
                const double d = std::abs (s.det.process (0.5 * (xl + xr)));
                s.env = d > s.env ? d + att * (s.env - d) : d + rel * (s.env - d);
            }
            xl = s.f[0].process (xl);
            xr = s.f[1].process (xr);
        }
        l = (float) xl; r = (float) xr;
    }

    // current dynamic movement of band i in dB (for the display)
    double dynamicDb (int i) const { return st[(size_t) i].dyn; }

    // static + current dynamic response of the whole EQ at frequency f, in dB (for drawing)
    double responseDb (double f, bool withDynamics) const
    {
        double db = 0.0;
        for (int i = 0; i < kBands; ++i)
        {
            const auto& b = bands[(size_t) i];
            if (! b.on) continue;
            Biquad q; coeffs (q, b, b.gain + (withDynamics ? st[(size_t) i].dynShown.load() : 0.0));
            db += magDb (q, f);
        }
        return db;
    }

private:
    struct State
    {
        Biquad f[2], det;
        double env = 0.0, dyn = 0.0;
        std::atomic<double> dynShown { 0.0 };
    };

    void coeffs (Biquad& q, const Band& b, double g) const
    {
        const double f = std::clamp (b.freq, 20.0, 0.45 * fs);
        if (b.type == lowShelf) q.setLowShelf (fs, f, g, std::clamp (b.q, 0.3, 1.5));
        else if (b.type == highShelf) q.setHighShelf (fs, f, g, std::clamp (b.q, 0.3, 1.5));
        else q.setPeak (fs, f, b.q, g);
    }

    void design (int i, bool force)
    {
        const auto& b = bands[(size_t) i];
        auto& s = st[(size_t) i];
        double target = 0.0;
        if (b.range != 0.0)
        {
            const double envDb = 20.0 * std::log10 (s.env + 1e-9);
            target = b.range * std::clamp ((envDb - b.thr) / 12.0, 0.0, 1.0);
        }
        else s.env = 0.0;
        const double g = b.gain + target;
        if (! force && std::abs (target - s.dyn) < 0.05 && b.freq == s.lastF && b.gain == s.lastG && b.q == s.lastQ && b.type == s.lastT && b.on == s.lastOn)
            return;
        s.dyn = target; s.dynShown.store (target);
        s.lastF = b.freq; s.lastG = b.gain; s.lastQ = b.q; s.lastT = b.type; s.lastOn = b.on;
        Biquad q; coeffs (q, b, g);
        for (auto& f : s.f) { f.b0 = q.b0; f.b1 = q.b1; f.b2 = q.b2; f.a1 = q.a1; f.a2 = q.a2; }
        // detector: band-pass around the band (shelves listen an octave into their side)
        const double fd = b.type == lowShelf ? b.freq * 0.7 : b.type == highShelf ? b.freq * 1.4 : b.freq;
        // RBJ constant-peak band-pass
        const double w = 2.0 * kPi * std::clamp (fd, 20.0, 0.45 * fs) / fs, al = std::sin (w) / (2.0 * std::max (0.5, b.q));
        const double a0 = 1.0 + al;
        s.det.b0 = al / a0; s.det.b1 = 0.0; s.det.b2 = -al / a0; s.det.a1 = -2.0 * std::cos (w) / a0; s.det.a2 = (1.0 - al) / a0;
    }

    double magDb (const Biquad& q, double f) const
    {
        const double w = 2.0 * kPi * f / fs;
        const double c1 = std::cos (w), s1 = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = q.b0 + q.b1 * c1 + q.b2 * c2, ni = -(q.b1 * s1 + q.b2 * s2);
        const double dr = 1.0 + q.a1 * c1 + q.a2 * c2, di = -(q.a1 * s1 + q.a2 * s2);
        return 10.0 * std::log10 ((nr * nr + ni * ni) / std::max (1e-30, dr * dr + di * di));
    }

    double fs = 48000.0, att = 0.0, rel = 0.0;
    int counter = 0;
    bool enabled = false;
    std::array<Band, kBands> bands;
    struct StateEx : State { double lastF = -1, lastG = 1e9, lastQ = -1; int lastT = -1; bool lastOn = false; };
    std::array<StateEx, kBands> st;
};

} // namespace decade
