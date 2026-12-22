#include "PedalDef.h"
#include "../dsp/RiffsHug.h"
#include "../dsp/Ng51Pre.h"
#include "../dsp/BigMuff.h"
#include "../dsp/Octaver.h"
#include "../decade/DecadeParams.h"

namespace
{
template <typename Self> struct Voice : PedalVoice
{
    std::unique_ptr<PedalVoice> clone() const override { return std::make_unique<Self> (static_cast<const Self&> (*this)); }
};

// levels as in its own plugin: 0 dBFS = 0.5 V in, VOL 10 / SUSTAIN 5 about -6 dBFS out
struct RiffsHugVoice : Voice<RiffsHugVoice>
{
    decade::RiffsHug c;
    static decade::RiffsHug::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.setParams (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.setParams (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (0.75 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; out so that VOLUME 5 on HIGH is a little above the bypassed level
struct Gold51Voice : Voice<Gold51Voice>
{   // one circuit per supply: VOLTS crosses from one to the other, since moving 200 V of supply in a live one is a thump
    decade::Ng51Pre c[2]; Controls now; double low = 0.0, step = 0.001;      // low: 0 on HIGH, 1 on LOW
    static decade::Ng51Pre::Params params (const Controls& k, int l) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, l == 1 }; }
    void prepare (double rate, const Controls& k) override { now = k; step = 1.0 / (0.03 * rate); c[0].set (params (k, 0)); c[0].prepare (rate); c[1] = c[0]; reset(); }
    void reset() override { low = now.sw[0] ? 0.0 : 1.0; for (int l = 0; l < 2; ++l) { c[l].set (params (now, l)); c[l].reset(); } }
    void set (const Controls& k) override
    {
        const bool was = now.sw[0]; now = k; const int to = k.sw[0] ? 0 : 1;
        if (was != k.sw[0] && low == 1.0 - to) { c[to].set (params (k, to)); c[to].reset(); }      // it was asleep
        for (int l = 0; l < 2; ++l) if (l == to || low != (double) to) c[l].set (params (k, l));
    }
    void process (float* x, int n) override
    {
        const double to = now.sw[0] ? 0.0 : 1.0;
        for (int i = 0; i < n; ++i)
        {
            const double v = 0.5 * x[i]; double y;
            if (low == to) y = c[(int) to].process (v);
            else { low = to > low ? std::min (1.0, low + step) : std::max (0.0, low - step); y = (1.0 - low) * c[0].process (v) + low * c[1].process (v); }
            x[i] = (float) (0.6 * y);
        }
    }
};

// the DIC4DE's octaver into its fuzz, each with its switch; tracking, octave tone and fuzz blend stay at the amp's defaults
struct OctaFuzzVoice : Voice<OctaFuzzVoice>
{
    decade::Octaver oct; decade::BigMuff fuzz; Controls now; double octMix = 0.0, fuzzMix = 0.0, step = 0.001;
    static decade::BigMuff::Params params (const Controls& k) { return { k.knob[4] / 10.0, k.knob[5] / 10.0, k.knob[6] / 10.0 }; }
    void prepare (double rate, const Controls& k) override
    {
        now = k; step = 1.0 / (0.015 * rate); oct.prepare (rate); oct.setTracking (450.0); oct.setTone (1800.0);
        fuzz.setParams (params (k)); fuzz.prepare (rate); reset();
    }
    void reset() override { oct.reset(); fuzz.reset(); octMix = now.sw[0] ? 1.0 : 0.0; fuzzMix = now.sw[1] ? 1.0 : 0.0; }
    void set (const Controls& k) override { now = k; fuzz.setParams (params (k)); }
    void process (float* x, int n) override
    {
        const double level = decadekit::muffMakeup (now.knob[4] / 10.0) * std::pow (10.0, (now.knob[7] - 6.0) * 3.0 / 20.0) * (now.knob[7] < 0.05f ? 0.0 : 1.0);
        for (int i = 0; i < n; ++i)
        {
            octMix = std::clamp (octMix + (now.sw[0] ? step : -step), 0.0, 1.0);
            fuzzMix = std::clamp (fuzzMix + (now.sw[1] ? step : -step), 0.0, 1.0);
            double v = x[i];
            if (octMix > 0.0)
            {
                const auto o = oct.process (v);
                v = (1.0 - octMix) * v + octMix * 0.1 * (now.knob[0] * v + now.knob[1] * o.up + now.knob[2] * o.down1 + now.knob[3] * o.down2);
            }
            if (fuzzMix > 0.0) v = (1.0 - fuzzMix) * v + fuzzMix * level * fuzz.process (v);
            x[i] = (float) v;
        }
    }
};

template <typename V> std::unique_ptr<PedalVoice> make() { return std::make_unique<V>(); }
}

const std::vector<PedalDef>& allPedals()
{
    static const std::vector<PedalDef> p {
        { "RIFF'S HUG", "Op-amp fuzz", { "VOL", "SUSTAIN", "TONE" }, { "TONE SWITCH" }, { { 6, 7, 5 }, { true } }, make<RiffsHugVoice>,
          { "riff_panel_jpg", "riff_panel_plain_jpg", { { 184, 120, "riff_knob_vol_jpg" }, { 376, 120, "riff_knob_sustain_jpg" }, { 280, 222.4f, "riff_knob_tone_jpg" } }, 121.6f, 96.0f,
            { { { 260, 302, 48, 34 }, "riff_toggle_off_jpg", false } }, { { 234, 300, 100, 38 } },
            { { 340, 462, 34, 34 }, "riff_led_on_jpg", true }, { 280, 478.4f } } },
        { "G0LD 51", "Valve echo preamp", { "VOLUME", "TONE", "BIAS" }, { "VOLTS" }, { { 6, 5, 10 }, { true } }, make<Gold51Voice>,
          { "gold_panel_jpg", "gold_panel_plain_jpg", { { 197, 138, "gold_knob_volume_jpg" }, { 363, 138, "gold_knob_tone_jpg" }, { 280, 266, "gold_knob_bias_jpg" } }, 121.6f, 92.0f,
            { { { 138, 252, 44, 56 }, "gold_volts_low_jpg", false } }, { { 132, 236, 56, 86 } },
            { { 376, 256, 48, 48 }, "gold_led_on_jpg", true }, { 280, 596 } } },
        { "0CT4FUZZ", "Octaver + fuzz", { "DRY", "UP", "-1 OCT", "-2 OCT", "SUSTAIN", "TONE", "GATE", "LEVEL" }, { "OCTAVE", "FUZZ" },
          { { 10, 0, 7, 0, 6, 5, 0, 6 }, { true, true } }, make<OctaFuzzVoice>,
          { "oct_panel_jpg", "oct_panel_plain_jpg", { { 157, 140, "oct_knob_blue_jpg" }, { 239, 140, "oct_knob_blue_jpg" }, { 321, 140, "oct_knob_blue_jpg" }, { 403, 140, "oct_knob_blue_jpg" },
                               { 157, 302, "oct_knob_white_jpg" }, { 239, 302, "oct_knob_white_jpg" }, { 321, 302, "oct_knob_white_jpg" }, { 403, 302, "oct_knob_white_jpg" } }, 86.0f, 72.0f,
            { { { 392, 45, 46, 38 }, "oct_octave_on_jpg", true }, { { 392, 207, 46, 38 }, "oct_fuzz_on_jpg", true } }, { { 390, 42, 50, 44 }, { 390, 204, 50, 44 } },
            { { 376, 584, 48, 48 }, "oct_led_on_jpg", true }, { 280, 608 } } },
    };
    return p;
}
