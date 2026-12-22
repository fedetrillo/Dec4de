#include "PedalDef.h"
#include "../dsp/RiffsHug.h"
#include "../dsp/Ng51Pre.h"
#include "../dsp/BigMuff.h"
#include "../dsp/BoxOfRock.h"
#include "../dsp/BuzzCell.h"
#include "../dsp/FuzzFace.h"
#include "../dsp/ToneBender3.h"
#include "../dsp/Octaver.h"
#include "../dsp/Rat.h"
#include "../dsp/ReverseFuzz.h"
#include "../dsp/Sferasound.h"
#include "../dsp/SquareWave.h"
#include "../dsp/TubeScreamer.h"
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

// 0 dBFS = 0.5 V in; the pedal itself never gives more than about 0.1 V RMS, so out so that VOLUME 5 is a little above the bypassed level
struct ToneBenderVoice : Voice<ToneBenderVoice>
{
    decade::ToneBender3 c;
    static decade::ToneBender3::Params params (const Controls& k) { return { k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[0] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (3.0 * c.process (0.5 * x[i])); }
};

// the C1TY 120B's, levels as there. The diodes cross over in 10 ms, the new circuit starting from rest
struct RatVoice : Voice<RatVoice>
{
    decade::Rat c, old; Controls now; double rate = 48000.0, mix = 1.0;
    static decade::Rat::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0 }; }
    static int mode (const Controls& k) { return k.sw[1] ? decade::Rat::dirty : k.sw[0] ? decade::Rat::turbo : decade::Rat::rat2; }
    void prepare (double fs, const Controls& k) override { now = k; rate = fs; c.setParams (params (k)); c.prepare (fs); old = c; reset(); }
    void reset() override { c.reset(); old.reset(); c.setMode (mode (now)); c.setParams (params (now)); mix = 1.0; }
    void set (const Controls& k) override
    {
        const int was = mode (now); now = k;
        if (mode (k) != was) { std::swap (c, old); c.reset(); c.setMode (mode (k)); mix = 0.0; }
        c.setParams (params (k)); if (mix < 1.0) old.setParams (params (k));
    }
    void process (float* x, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            double y = c.process (x[i]);
            if (mix < 1.0) { y = mix * y + (1.0 - mix) * old.process (x[i]); mix = std::min (1.0, mix + 100.0 / rate); }
            x[i] = (float) y;
        }
    }
};

// 0 dBFS = 0.5 V in; LEVEL at noon is about the bypassed level
struct ScreamerVoice : Voice<ScreamerVoice>
{
    decade::TubeScreamer c;
    static decade::TubeScreamer::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (3.0 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in. VOLUME is the drawing's pot and a gain after it, which does the turning down; BIAS keeps the loudness, which
// would climb 15 dB towards 0. CHAOS crosses from one output to the other, two circuits, the idle one asleep
struct FuzzFaceVoice : Voice<FuzzFaceVoice>
{
    decade::FuzzFace c[2]; Controls now; double mix = 0.0, step = 0.001, gain = 0.0;      // mix: 0 proper, 1 chaos
    static decade::FuzzFace::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0 }; }
    static double level (const Controls& k) { return 2.6 * (std::pow (32.0, k.knob[0] / 10.0) - 1.0) / 31.0 * (2.0 + k.knob[2]) / 12.0; }
    void prepare (double rate, const Controls& k) override { now = k; step = 1.0 / (0.02 * rate); for (int m = 0; m < 2; ++m) { c[m].set (params (k)); c[m].prepare (rate, m == 0); } reset(); }
    void reset() override { mix = now.sw[0] ? 1.0 : 0.0; gain = level (now); for (auto& f : c) { f.set (params (now)); f.reset(); } }
    void set (const Controls& k) override
    {
        const int to = k.sw[0] ? 1 : 0; const bool turned = k.sw[0] != now.sw[0]; now = k;
        if (turned && mix == 1.0 - to) { c[to].set (params (k)); c[to].reset(); }                // it was asleep
        for (int m = 0; m < 2; ++m) if (m == to || mix != (double) to) c[m].set (params (k));
    }
    void process (float* x, int n) override
    {
        const double to = now.sw[0] ? 1.0 : 0.0, inc = (level (now) - gain) / n;
        for (int i = 0; i < n; ++i)
        {
            const double v = 0.5 * x[i]; double y;
            if (mix == to) y = c[(int) to].process (v);
            else { mix = to > mix ? std::min (1.0, mix + step) : std::max (0.0, mix - step); y = (1.0 - mix) * c[0].process (v) + mix * c[1].process (v); }
            x[i] = (float) ((gain += inc) * y);
        }
    }
};

// 0 dBFS = 0.5 V in and the same out, so with both footswitches off it is a wire. The real one is very loud: VOLUME gets an audio taper
struct RockStackVoice : Voice<RockStackVoice>
{
    decade::BoxOfRock c;
    static decade::BoxOfRock::Params params (const Controls& k)
    {
        using B = decade::BoxOfRock;
        return { (std::pow (32.0, k.knob[1] / 10.0) - 1.0) / 31.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.knob[0] / 10.0, k.sw[1] ? B::high : k.sw[0] ? B::mid : B::low, k.sw[3] ? B::deep : k.sw[2] ? B::full : B::tight, k.sw[6], k.sw[5], k.sw[4] };
    }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }      // both off: as it came
};

// 0 dBFS = 0.5 V in; out so that VOLUME 5 is a little above the bypassed level
struct TrenchVoice : Voice<TrenchVoice>
{
    decade::ReverseFuzz c;
    static decade::ReverseFuzz::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (0.5 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.2 V at the board, twice what the amp feeds it at most. Its 3.4 dB of loss with the effect on are given back
struct OrbitVoice : Voice<OrbitVoice>
{
    decade::Sferasound c;
    static decade::Sferasound::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, true, k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.setParams (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.setParams (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.1 * c.process (0.2 * x[i])); }
    float turn() const override { return (float) c.phase(); }
};

// 0 dBFS = 0.5 V in; the germanium holds it at 0.24 V, so it goes back to full scale at 1.6 per volt
struct WaveCutterVoice : Voice<WaveCutterVoice>
{
    decade::SquareWave c;
    static decade::SquareWave::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.6 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; one and a half volts of cell leave 0.18 V RMS at most, hence the gain behind it
struct WaspVoice : Voice<WaspVoice>
{
    decade::BuzzCell c;
    static decade::BuzzCell::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (3.0 * c.process (0.5 * x[i])); }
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
        { "T0N3 B3ND3R", "Germanium fuzz", { "SUSTAIN", "VOLUME", "TONE" }, {}, { { 7, 5, 5 }, {} }, make<ToneBenderVoice>,
          { "bender_panel_jpg", "bender_panel_jpg", { { 187, 180, "bender_knob_sustain_jpg" }, { 373, 180, "bender_knob_volume_jpg" }, { 280, 284, "bender_knob_tone_jpg" } }, 92.0f, 76.0f,
            {}, {}, { { 376, 584, 48, 48 }, "bender_led_on_jpg", true }, { 280, 608 } } },
        { "R4T", "Op-amp distortion", { "DISTORTION", "FILTER", "VOLUME" }, { "TURBO: red LED clipping", "DIRTY: germanium clipping" }, { { 5, 4, 5 }, {} }, make<RatVoice>,
          { "rat_panel_jpg", "rat_panel_jpg", { { 172, 122, "rat_knob_distortion_jpg" }, { 280, 122, "rat_knob_filter_jpg" }, { 388, 122, "rat_knob_volume_jpg" } }, 80.0f, 76.0f,
            { { { 150, 198, 260, 76 }, "rat_turbo_on_jpg", true }, { { 150, 198, 260, 76 }, "rat_dirty_on_jpg", true } }, { { 240, 198, 80, 76 }, { 320, 228, 100, 46 } },
            { { 376, 584, 48, 48 }, "rat_led_on_jpg", true }, { 280, 608 }, { { 0, "RAT2: silicon clipping", { 140, 228, 100, 46 } } } } },
        { "SCR34M3R", "TS808 overdrive", { "OVERDRIVE", "TONE", "LEVEL" }, {}, { { 5, 5, 5 }, {} }, make<ScreamerVoice>,
          { "scream_panel_jpg", "scream_panel_jpg", { { 168, 90, "scream_knob_drive_jpg" }, { 280, 168, "scream_knob_tone_jpg" }, { 392, 90, "scream_knob_level_jpg" } }, 86.0f, 78.0f,
            {}, {}, { { 256, 34, 48, 48 }, "scream_led_on_jpg", true }, { 280, 538 } } },
        { "SM1L3 FUZZ", "Germanium fuzz, round", { "VOLUME", "FUZZ", "BIAS" }, { "CHAOS: no output cap, as Josh Scott draws it" }, { { 5, 10, 10 }, { true } }, make<FuzzFaceVoice>,
          { "face_panel_jpg", "face_panel_jpg", { { 174, 266, "face_knob_volume_jpg" }, { 386, 266, "face_knob_fuzz_jpg" }, { 280, 226, "face_knob_bias_jpg" } }, 80.0f, 70.0f,
            { { { 124, 330, 72, 84 }, "face_chaos_off_jpg", false } }, { { 124, 330, 72, 84 } },
            { { 376, 348, 48, 48 }, "face_led_on_jpg", true }, { 280, 436 } } },
        { "R0CK ST4CK", "MOSFET drive + boost", { "BOOST", "VOLUME", "TONE", "DRIVE" },
          { "HI GAIN: MID", "HI GAIN: HIGH", "SUB: FULL", "SUB: DEEP", "Which comes first", "Boost footswitch", "Rock footswitch" }, { { 3, 5, 5, 5 }, { true, false, false, false, false, false, true } }, make<RockStackVoice>,
          { "stack_panel_jpg", "stack_panel_jpg", { { 172, 86, "stack_knob_boost_jpg" }, { 388, 86, "stack_knob_level_jpg" }, { 172, 214, "stack_knob_tone_jpg" }, { 388, 214, "stack_knob_gain_jpg" } }, 84.0f, 78.0f,
            { { { 124, 382, 102, 78 }, "stack_gmid_jpg", true }, { { 124, 382, 102, 78 }, "stack_ghigh_jpg", true }, { { 228, 382, 102, 78 }, "stack_sfull_jpg", true }, { { 228, 382, 102, 78 }, "stack_sdeep_jpg", true },
              { { 332, 382, 106, 78 }, "stack_boostfirst_jpg", true }, { { 210, 496, 44, 44 }, "stack_booston_jpg", true }, { { 306, 496, 44, 44 }, "stack_driveon_jpg", true } },
            { { 124, 409, 102, 21 }, { 124, 382, 102, 27 }, { 228, 409, 102, 21 }, { 228, 382, 102, 27 }, { 332, 382, 106, 78 }, { 132, 526, 80, 80 }, { 348, 526, 80, 80 } },
            {}, {}, { { 0, "HI GAIN: LOW", { 124, 430, 102, 30 } }, { 2, "SUB: TIGHT", { 228, 430, 102, 30 } } } } },
        { "TR3NCH", "Seven-transistor fuzz", { "FUZZ", "TONE", "VOLUME" }, {}, { { 7, 5, 5 }, {} }, make<TrenchVoice>,
          { "war_panel_jpg", "war_panel_jpg", { { 186, 206, "war_knob_fuzz_jpg" }, { 374, 206, "war_knob_tone_jpg" }, { 280, 98, "war_knob_volume_jpg" } }, 108.0f, 84.0f,
            {}, {}, { { 340, 524, 48, 48 }, "war_led_on_jpg", true }, { 280, 548 } } },
        { "0RB1T4", "Rotating speaker", { "SPEED", "DEPTH" }, { "SLOW / FAST" }, { { 4, 10 }, { false } }, make<OrbitVoice>,
          { "orbit_panel_jpg", "orbit_panel_jpg", { { 196, 172, "orbit_knob_speed_jpg" }, { 364, 172, "orbit_knob_depth_jpg" } }, 88.0f, 80.0f,
            { { { 296, 522, 44, 44 }, "orbit_fast_on_jpg", true } }, { { 342, 538, 80, 80 } },
            { { 220, 522, 44, 44 }, "orbit_led_on_jpg", true }, { 178, 578 }, {}, { { 228, 302, 104, 104 }, "orbit_ball_jpg", 16 } } },
        { "W4V3 CUTT3R", "One-741 distortion", { "OUTPUT", "INTENSITY" }, {}, { { 5, 6 }, {} }, make<WaveCutterVoice>,
          { "wave_panel_jpg", "wave_panel_jpg", { { 188, 146, "wave_knob_output_jpg" }, { 372, 146, "wave_knob_intensity_jpg" } }, 124.0f, 92.0f,
            {}, {}, { { 256, 410, 48, 48 }, "wave_led_on_jpg", true }, { 280, 524 } } },
        { "W4SP", "1.5 volt fuzz", { "GAIN", "EFFECT" }, {}, { { 7, 8 }, {} }, make<WaspVoice>,
          { "buzz_panel_jpg", "buzz_panel_jpg", { { 182, 266, "buzz_knob_gain_jpg" }, { 378, 266, "buzz_knob_effect_jpg" } }, 96.0f, 84.0f,
            {}, {}, { { 240, 66, 110, 108 }, "buzz_on_jpg", true }, { 280, 118 } } },
    };
    return p;
}
