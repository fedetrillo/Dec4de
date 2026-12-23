#include "PedalDef.h"
#include "../dsp/MicroSynth.h"
#include "../dsp/OilCan.h"
#include "../dsp/StageSprings.h"
#include "../dsp/OptoComp.h"
#include "../dsp/ThreeVolt.h"
#include "../dsp/SlapBack.h"
#include "../dsp/BuzzTone.h"
#include "../dsp/FuzzWahRepeat.h"
#include "../dsp/BulbVibe.h"
#include "../dsp/OctaveDivider.h"
#include "../dsp/TeslaCoil.h"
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

// 0 dBFS = 1 V in, as in its own plugin
struct SynthVoice : Voice<SynthVoice>
{
    decade::MicroSynth c;
    static decade::MicroSynth::Params params (const Controls& k)
    {
        auto v = [&] (int i) { return k.knob[i] / 10.0; }; decade::MicroSynth::Params p;
        p.bass = k.sw[0]; p.trigger = v (0); p.sub = v (1); p.guitar = v (2); p.octave = v (3); p.square = v (4); p.attackDelay = v (5);
        p.resonance = v (6); p.start = v (7); p.stop = v (8); p.rate = v (9); p.squelch = v (10); return p;
    }
    void prepare (double rate, const Controls& k) override { c.prepare (rate); c.setParams (params (k)); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.setParams (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (6.3 * c.process (x[i])); }
};

// 0 dBFS = 1 V in, the levels of the three coils and the air up to the microphone as in its own plugin. That one ends in a limiter;
// here the microphone gives in by itself, or a bang would go 12 dB over full scale
struct TeslaVoice : Voice<TeslaVoice>
{
    decade::TeslaCoil c; decade::OnePole air[2]; double fs = 96000.0, dist = -1.0, level = 0.0, wanted = 0.0, mix = 1.0, glide = 0.0;
    static double skewed (float knob, double lo, double hi, double mid) { return lo + (hi - lo) * std::pow (knob / 10.0, std::log ((mid - lo) / (hi - lo)) / std::log (0.5)); }
    void set (const Controls& k) override
    {
        decade::TeslaCoil::Params p; p.mode = k.sw[0] ? 1 : k.sw[1] ? 2 : 0; p.power = k.knob[0] / 10.0; p.arc = k.knob[1] / 10.0; mix = k.knob[3] / 10.0;
        p.onTimeUs = skewed (k.knob[4], 20, 400, 120); p.bpsMax = skewed (k.knob[5], 100, 2000, 600); p.track = k.knob[6] / 10.0; p.dyn = k.knob[7] / 10.0;
        p.bias = 0.05 + 0.6 * k.knob[8] / 10.0; p.gap = k.knob[9] / 10.0; p.mains60 = k.sw[2]; c.setParams (p);
        if (const double d = k.knob[2] / 10.0; std::abs (d - dist) > 1.0e-3) { dist = d; air[0].setLowPass (fs, 18000.0 * std::pow (0.25, d)); air[1].setLowPass (fs, 22000.0 * std::pow (7.0 / 18.0, d)); }
        static constexpr double gain[] { 7.0, 0.6, 12.0 }; wanted = 0.32 * gain[p.mode] / (0.6 + 0.8 * dist);
    }
    static double mic (double v) { const double a = std::abs (v); return a < 0.5 ? v : std::copysign (0.5 + 0.45 * std::tanh ((a - 0.5) / 0.45), v); }
    void prepare (double rate, const Controls& k) override { fs = rate; glide = 1.0 - std::exp (-1.0 / (0.01 * rate)); c.prepare (rate); dist = -1.0; set (k); reset(); }
    void reset() override { c.reset(); for (auto& a : air) a.reset(); level = wanted; }
    void process (float* x, int n) override
    {
        for (int i = 0; i < n; ++i) { level += glide * (wanted - level); const double dry = x[i], wet = mic (level * air[1].lowPass (air[0].lowPass (c.process (dry)))); x[i] = (float) (dry + mix * (wet - dry)); }
    }
    float turn() const override { return (float) std::min (1.0, c.sparkActivity()); }
};

// 0 dBFS = 0.5 V in, as a guitar into the valve
struct OilCanVoice : Voice<OilCanVoice>
{
    decade::OilCan c;
    static decade::OilCan::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.knob[4] / 10.0, { k.sw[0], k.sw[1] } }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.4 * c.process (0.5 * x[i])); }
    float turn() const override { return (float) c.phase(); }
};

// 0 dBFS = 0.5 V in
struct SpringVoice : Voice<SpringVoice>
{
    decade::StageSprings c; bool pad = false;
    static decade::StageSprings::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.knob[4] / 10.0, k.sw[0], k.sw[1] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); pad = k.sw[2]; }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); if (k.sw[2] != pad) { pad = k.sw[2]; c.kick(); } }       // each change of the pad is one kick
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
    // the pictures start with the springs at rest, go to one end of the swing, and come back round from the other
    float turn() const override { const float d = 0.4375f * (float) std::clamp (c.swinging(), -1.0, 1.0); return d < 0.0f ? 1.0f + d : d; }
};

// 0 dBFS = 0.5 V in
struct OptoVoice : Voice<OptoVoice>
{
    decade::OptoComp c;
    static decade::OptoComp::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
    float turn() const override { return 0.75f * (float) c.squeeze(); }         // the eye, dark to bright: the seventh picture of eight, so that it never comes round
};

// 0 dBFS = 0.5 V in; VOLUME 5 is about the bypassed level
struct ThreeVoltVoice : Voice<ThreeVoltVoice>
{
    decade::ThreeVolt c;
    static decade::ThreeVolt::Params params (const Controls& k) { return { k.knob[1] / 10.0, k.knob[0] / 10.0, k.knob[2] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; 1.9 makes BLEND in the middle as loud as the input. The switch closed is 45 ms; 100 is the reissue's
struct SlapBackVoice : Voice<SlapBackVoice>
{
    decade::SlapBack c;
    static decade::SlapBack::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.sw[0] ? 100.0 : k.sw[1] ? 45.0 : 65.0, k.sw[2] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.9 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in. The real one is very loud, over 1 V: here 1 V out is 0.7, so that VOLUME has some way to go
struct BuzzToneVoice : Voice<BuzzToneVoice>
{
    decade::BuzzTone c;
    static decade::BuzzTone::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (0.7 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in
struct BopWahVoice : Voice<BopWahVoice>
{
    decade::FuzzWahRepeat c;
    static decade::FuzzWahRepeat::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.sw[0], k.sw[1] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
    float turn() const override { return (float) c.pushed(); }
};

// 0 dBFS = 1.5 V in, as hot as a humbucker: the detector stumbles on weak notes
struct DiverVoice : Voice<DiverVoice>
{
    decade::OctaveDivider c;
    static decade::OctaveDivider::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (c.process (1.5 * x[i]) / 1.5); }
};

// 0 dBFS = 0.5 V in
struct ThrobVoice : Voice<ThrobVoice>
{
    decade::BulbVibe c;
    static decade::BulbVibe::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
    float turn() const override { return 0.875f * (float) c.glow(); }        // the bulb, up to the last picture of eight
};

template <typename V> std::unique_ptr<PedalVoice> make() { return std::make_unique<V>(); }
}

const char* kindName (PedalKind k)
{
    static const char* const names[kKinds] { "FUZZ", "DRIVE & PREAMP", "OCTAVE & SYNTH", "WAH & MODULATION", "ECHO & REVERB", "COMPRESSOR" }; return names[(int) k];
}

const std::vector<PedalDef>& allPedals()
{
    static const std::vector<PedalDef> p {
        { "RIFF'S HUG", "Op-amp fuzz", PedalKind::fuzz, { "VOL", "SUSTAIN", "TONE" }, { "TONE SWITCH" }, { { 6, 7, 5 }, { true } }, make<RiffsHugVoice>,
          { "riff_panel_jpg", "riff_panel_plain_jpg", { { 184, 120, "riff_knob_vol_jpg" }, { 376, 120, "riff_knob_sustain_jpg" }, { 280, 222.4f, "riff_knob_tone_jpg" } }, 121.6f, 96.0f,
            { { { 260, 302, 48, 34 }, "riff_toggle_off_jpg", false } }, { { 234, 300, 100, 38 } },
            { { 340, 462, 34, 34 }, "riff_led_on_jpg", true }, { 280, 478.4f } } },
        { "G0LD 51", "Valve echo preamp", PedalKind::drive, { "VOLUME", "TONE", "BIAS" }, { "VOLTS" }, { { 6, 5, 10 }, { true } }, make<Gold51Voice>,
          { "gold_panel_jpg", "gold_panel_plain_jpg", { { 197, 138, "gold_knob_volume_jpg" }, { 363, 138, "gold_knob_tone_jpg" }, { 280, 266, "gold_knob_bias_jpg" } }, 121.6f, 92.0f,
            { { { 138, 252, 44, 56 }, "gold_volts_low_jpg", false } }, { { 132, 236, 56, 86 } },
            { { 376, 256, 48, 48 }, "gold_led_on_jpg", true }, { 280, 596 } } },
        { "0CT4FUZZ", "Octaver + fuzz", PedalKind::octave, { "DRY", "UP", "-1 OCT", "-2 OCT", "SUSTAIN", "TONE", "GATE", "LEVEL" }, { "OCTAVE", "FUZZ" },
          { { 10, 0, 7, 0, 6, 5, 0, 6 }, { true, true } }, make<OctaFuzzVoice>,
          { "oct_panel_jpg", "oct_panel_plain_jpg", { { 157, 140, "oct_knob_blue_jpg" }, { 239, 140, "oct_knob_blue_jpg" }, { 321, 140, "oct_knob_blue_jpg" }, { 403, 140, "oct_knob_blue_jpg" },
                               { 157, 302, "oct_knob_white_jpg" }, { 239, 302, "oct_knob_white_jpg" }, { 321, 302, "oct_knob_white_jpg" }, { 403, 302, "oct_knob_white_jpg" } }, 86.0f, 72.0f,
            { { { 392, 45, 46, 38 }, "oct_octave_on_jpg", true }, { { 392, 207, 46, 38 }, "oct_fuzz_on_jpg", true } }, { { 390, 42, 50, 44 }, { 390, 204, 50, 44 } },
            { { 376, 584, 48, 48 }, "oct_led_on_jpg", true }, { 280, 608 } } },
        { "T0N3 B3ND3R", "Germanium fuzz", PedalKind::fuzz, { "SUSTAIN", "VOLUME", "TONE" }, {}, { { 7, 5, 5 }, {} }, make<ToneBenderVoice>,
          { "bender_panel_jpg", "bender_panel_jpg", { { 187, 180, "bender_knob_sustain_jpg" }, { 373, 180, "bender_knob_volume_jpg" }, { 280, 284, "bender_knob_tone_jpg" } }, 92.0f, 76.0f,
            {}, {}, { { 376, 584, 48, 48 }, "bender_led_on_jpg", true }, { 280, 608 } } },
        { "R4T", "Op-amp distortion", PedalKind::drive, { "DISTORTION", "FILTER", "VOLUME" }, { "TURBO: red LED clipping", "DIRTY: germanium clipping" }, { { 5, 4, 5 }, {} }, make<RatVoice>,
          { "rat_panel_jpg", "rat_panel_jpg", { { 172, 122, "rat_knob_distortion_jpg" }, { 280, 122, "rat_knob_filter_jpg" }, { 388, 122, "rat_knob_volume_jpg" } }, 80.0f, 76.0f,
            { { { 150, 198, 260, 76 }, "rat_turbo_on_jpg", true }, { { 150, 198, 260, 76 }, "rat_dirty_on_jpg", true } }, { { 240, 198, 80, 76 }, { 320, 228, 100, 46 } },
            { { 376, 584, 48, 48 }, "rat_led_on_jpg", true }, { 280, 608 }, { { 0, "RAT2: silicon clipping", { 140, 228, 100, 46 } } } } },
        { "SCR34M3R", "TS808 overdrive", PedalKind::drive, { "OVERDRIVE", "TONE", "LEVEL" }, {}, { { 5, 5, 5 }, {} }, make<ScreamerVoice>,
          { "scream_panel_jpg", "scream_panel_jpg", { { 168, 90, "scream_knob_drive_jpg" }, { 280, 168, "scream_knob_tone_jpg" }, { 392, 90, "scream_knob_level_jpg" } }, 86.0f, 78.0f,
            {}, {}, { { 256, 34, 48, 48 }, "scream_led_on_jpg", true }, { 280, 538 } } },
        { "SM1L3 FUZZ", "Germanium fuzz, round", PedalKind::fuzz, { "VOLUME", "FUZZ", "BIAS" }, { "CHAOS: no output cap, as Josh Scott draws it" }, { { 5, 10, 10 }, { true } }, make<FuzzFaceVoice>,
          { "face_panel_jpg", "face_panel_jpg", { { 174, 266, "face_knob_volume_jpg" }, { 386, 266, "face_knob_fuzz_jpg" }, { 280, 226, "face_knob_bias_jpg" } }, 80.0f, 70.0f,
            { { { 124, 330, 72, 84 }, "face_chaos_off_jpg", false } }, { { 124, 330, 72, 84 } },
            { { 376, 348, 48, 48 }, "face_led_on_jpg", true }, { 280, 436 }, {}, {}, { 70, 109, 420, 480 } } },
        { "R0CK ST4CK", "MOSFET drive + boost", PedalKind::drive, { "BOOST", "VOLUME", "TONE", "DRIVE" },
          { "HI GAIN: MID", "HI GAIN: HIGH", "SUB: FULL", "SUB: DEEP", "Which comes first", "Boost footswitch", "Rock footswitch" }, { { 3, 5, 5, 5 }, { true, false, false, false, false, false, true } }, make<RockStackVoice>,
          { "stack_panel_jpg", "stack_panel_jpg", { { 172, 86, "stack_knob_boost_jpg" }, { 388, 86, "stack_knob_level_jpg" }, { 172, 214, "stack_knob_tone_jpg" }, { 388, 214, "stack_knob_gain_jpg" } }, 84.0f, 78.0f,
            { { { 124, 382, 102, 78 }, "stack_gmid_jpg", true }, { { 124, 382, 102, 78 }, "stack_ghigh_jpg", true }, { { 228, 382, 102, 78 }, "stack_sfull_jpg", true }, { { 228, 382, 102, 78 }, "stack_sdeep_jpg", true },
              { { 332, 382, 106, 78 }, "stack_boostfirst_jpg", true }, { { 210, 496, 44, 44 }, "stack_booston_jpg", true }, { { 306, 496, 44, 44 }, "stack_driveon_jpg", true } },
            { { 124, 409, 102, 21 }, { 124, 382, 102, 27 }, { 228, 409, 102, 21 }, { 228, 382, 102, 27 }, { 332, 382, 106, 78 }, { 132, 526, 80, 80 }, { 348, 526, 80, 80 } },
            {}, {}, { { 0, "HI GAIN: LOW", { 124, 430, 102, 30 } }, { 2, "SUB: TIGHT", { 228, 430, 102, 30 } } } } },
        { "TR3NCH", "Seven-transistor fuzz", PedalKind::fuzz, { "FUZZ", "TONE", "VOLUME" }, {}, { { 7, 5, 5 }, {} }, make<TrenchVoice>,
          { "war_panel_jpg", "war_panel_jpg", { { 223.7f, 202, "war_knob_fuzz_jpg" }, { 496.5f, 202, "war_knob_tone_jpg" }, { 363, 94, "war_knob_volume_jpg" } }, 128.0f, 100.0f,
            {}, {}, { { 443, 524, 48, 48 }, "war_led_on_jpg", true }, { 363, 548 }, {}, {}, { 86, 0, 554, 700 } } },
        { "0RB1T4", "Rotating speaker", PedalKind::motion, { "SPEED", "DEPTH" }, { "SLOW / FAST" }, { { 4, 10 }, { false } }, make<OrbitVoice>,
          { "orbit_panel_jpg", "orbit_panel_jpg", { { 196, 172, "orbit_knob_speed_jpg" }, { 364, 172, "orbit_knob_depth_jpg" } }, 88.0f, 80.0f,
            { { { 296, 522, 44, 44 }, "orbit_fast_on_jpg", true } }, { { 342, 538, 80, 80 } },
            { { 220, 522, 44, 44 }, "orbit_led_on_jpg", true }, { 178, 578 }, {}, { { 228, 302, 104, 104 }, "orbit_ball_jpg", 16 } } },
        { "W4V3 CUTT3R", "One-741 distortion", PedalKind::drive, { "OUTPUT", "INTENSITY" }, {}, { { 5, 6 }, {} }, make<WaveCutterVoice>,
          { "wave_panel_jpg", "wave_panel_jpg", { { 219.5f, 150, "wave_knob_output_jpg" }, { 477.5f, 150, "wave_knob_intensity_jpg" } }, 150.0f, 110.0f,
            {}, {}, { { 324, 410, 48, 48 }, "wave_led_on_jpg", true }, { 348.5f, 524 }, {}, {}, { 86, 0, 525, 700 } } },
        { "W4SP", "1.5 volt fuzz", PedalKind::fuzz, { "GAIN", "EFFECT" }, {}, { { 7, 8 }, {} }, make<WaspVoice>,
          { "buzz_panel_jpg", "buzz_panel_jpg", { { 182, 266, "buzz_knob_gain_jpg" }, { 378, 266, "buzz_knob_effect_jpg" } }, 96.0f, 84.0f,
            {}, {}, { { 240, 66, 110, 108 }, "buzz_on_jpg", true }, { 280, 118 } } },
        { "S1NT3", "Analog guitar synthesizer", PedalKind::octave, { "TRIGGER", "SUB OCTAVE", "GUITAR", "OCTAVE", "SQUARE WAVE", "ATTACK DELAY", "RESONANCE", "START FREQ", "STOP FREQ", "RATE", "SQUELCH" }, { "GUITAR / BASS" },
          { { 6, 7, 0, 0, 6, 0, 5, 9, 2, 5, 3 }, { false } }, make<SynthVoice>,
          { "synth_panel_jpg", "synth_panel_jpg", { { 166, 268, "synth_cap_jpg", 280 }, { 258, 268, "synth_cap_jpg", 280 }, { 332, 268, "synth_cap_jpg", 280 }, { 406, 268, "synth_cap_jpg", 280 }, { 480, 268, "synth_cap_jpg", 280 },
                               { 572, 268, "synth_cap_jpg", 280 }, { 664, 268, "synth_cap_jpg", 280 }, { 728, 268, "synth_cap_jpg", 280 }, { 792, 268, "synth_cap_jpg", 280 }, { 856, 268, "synth_cap_jpg", 280 }, { 624, 564, "synth_knob_jpg" } }, 70.0f, 70.0f,
            { { { 484, 514, 72, 106 }, "synth_bass_jpg", true } }, { { 484, 514, 72, 106 } },
            { { 712, 550, 48, 48 }, "synth_led_on_jpg", true }, { 836, 574 }, {}, {}, { 86, 0, 840, 700 } } },
        { "T3SL4", "Singing Tesla coil", PedalKind::octave, { "POWER", "ARC", "DISTANCE", "MIX", "ON TIME: how long each burst lasts", "MAX RATE: of the bursts", "TRACK: up, only the fundamental fires", "DYNAMICS", "BIAS: the arc at rest", "GAP: wider, fewer and bigger bangs" },
          { "PLASMA: the arc is the loudspeaker", "SPARK GAP: your playing works the mains", "50 / 60 Hz" }, { { 6, 4, 3, 10, 4.7f, 6.2f, 7, 3, 4, 4 }, {} }, make<TeslaVoice>,
          { "tesla_panel_jpg", "tesla_panel_jpg", { { 160, 378, "tesla_knob_jpg" }, { 250, 378, "tesla_knob_jpg" }, { 542, 378, "tesla_knob_jpg" }, { 632, 378, "tesla_knob_jpg" },
                               { 162, 498, "tesla_knob_jpg" }, { 243, 498, "tesla_knob_jpg" }, { 324, 498, "tesla_knob_jpg" }, { 405, 498, "tesla_knob_jpg" }, { 493, 498, "tesla_knob_jpg" }, { 582, 498, "tesla_knob_jpg" } }, 66.0f, 66.0f,
            { { { 116, 426, 560, 138 }, "tesla_plasma_jpg", true }, { { 116, 426, 560, 138 }, "tesla_gap_jpg", true }, { { 622, 471, 42, 54 }, "tesla_60hz_jpg", true } }, { { 452, 430, 82, 32 }, { 540, 430, 132, 32 }, { 618, 464, 52, 74 } },
            { { 454, 588, 48, 48 }, "tesla_led_on_jpg", true }, { 396, 612 }, { { 0, "INTERRUPTER: a burst for every cycle of the note", { 120, 430, 326, 32 } } }, { { 118, 42, 556, 286 }, "tesla_lit_jpg", 1 },
            { 86, 0, 620, 700 }, { { 128, 52, 536, 266 }, { 396, 97 }, 72, 30, { { 190, 166 }, { 602, 166 } } } } },
        { "01L C4N", "Oil can echo", PedalKind::space, { "ECHO LEVEL", "REVERB LEVEL: the repeats, up to running away", "DIRECT", "TIME: the middle is the real one", "OIL: cold and dull to hot and swaying" }, { "LONG", "SHORT" },
          { { 7, 4, 6, 5, 4 }, { true, false } }, make<OilCanVoice>,
          { "oil_panel_jpg", "oil_panel_jpg", { { 176, 206, "oil_knob_jpg" }, { 286, 206, "oil_knob_jpg" }, { 508, 206, "oil_knob_jpg" }, { 176, 388, "oil_knob_aqua_jpg" }, { 286, 388, "oil_knob_aqua_jpg" } }, 84.0f, 84.0f,
            { { { 342, 154, 40, 80 }, "oil_long_jpg", true }, { { 412, 154, 40, 80 }, "oil_short_jpg", true } }, { { 338, 130, 48, 106 }, { 408, 130, 48, 106 } },
            { { 482, 554, 48, 48 }, "oil_led_on_jpg", true }, { 426, 578 }, {}, { { 542, 208, 184, 184 }, "oil_can_jpg", 16 }, { 86, 0, 680, 700 } } },
        { "SPR1NG K1CK", "Spring reverb to kick", PedalKind::space, { "DIRECT", "REVERB", "DWELL: how hard the springs are driven", "TENSION: slack and long to tight and short", "KICK: how hard the pad hits" }, { "1976 / 2017", "KILL: no springs", "KICK: every click is a kick" },
          { { 5.5f, 6, 5, 5, 6 }, {} }, make<SpringVoice>,
          { "spring_panel_jpg", "spring_panel_jpg", { { 170, 338, "spring_knob_jpg" }, { 283, 338, "spring_knob_jpg" }, { 396, 338, "spring_knob_jpg" }, { 509, 338, "spring_knob_jpg" }, { 622, 338, "spring_knob_jpg" } }, 78.0f, 78.0f,
            { { { 530, 530, 68, 126 }, "spring_1976_jpg", true }, { { 598, 530, 76, 126 }, "spring_kill_jpg", true } }, { { 532, 518, 60, 112 }, { 602, 518, 60, 112 }, { 314, 490, 164, 164 } },
            { { 162, 484, 48, 48 }, "spring_led_on_jpg", true }, { 186, 586 }, {}, { { 128, 52, 536, 190 }, "spring_window_jpg", 16 }, { 86, 0, 620, 700 } } },
        { "SQU33Z3", "Optical compressor", PedalKind::dynamics, { "SUSTAIN", "LEVEL", "BLEND: the straight sound beside it" }, { "FULL: all the bass, less gain" }, { { 6, 7.5f, 0 }, {} }, make<OptoVoice>,
          { "comp_panel_jpg", "comp_panel_jpg", { { 192, 122, "comp_knob_sustain_jpg" }, { 368, 122, "comp_knob_level_jpg" }, { 280, 190, "comp_knob_blend_jpg", 0.0f, 52.0f } }, 132.0f, 116.0f,
            { { { 130, 494, 76, 120 }, "comp_full_jpg", true } }, { { 128, 470, 72, 126 } },
            { { 372, 508, 48, 48 }, "comp_led_on_jpg", true }, { 280, 532 }, {}, { { 254, 60, 52, 52 }, "comp_eye_jpg", 8 } } },
        { "THR33 V0LT", "The first fuzz, three germaniums", PedalKind::fuzz, { "VOLUME", "ATTACK: how much fuzz, and how long it holds", "HEAT: germanium cold and sputtering to hot and smooth" }, {}, { { 6, 8, 5 }, {} }, make<ThreeVoltVoice>,
          { "three_panel_jpg", "three_panel_jpg", { { 188, 138, "three_knob_jpg" }, { 372, 138, "three_knob_jpg" }, { 280, 182, "three_knob_heat_jpg", 0.0f, 44.0f } }, 110.0f, 104.0f, {}, {},
            { { 360, 446, 48, 48 }, "three_led_on_jpg", true }, { 280, 470 } } },
        { "SL4P B4CK", "One echo out of a chip", PedalKind::space, { "GAIN: up to 20 dB more; 0 is the drawing", "BLEND: straight to echo", "REPEATS: 0 is the one echo of the drawing" }, { "TIME: 100 ms", "TIME: 45 ms", "FILTER: the dark echo of the drawing" }, { { 0, 5, 0 }, { false, false, true } }, make<SlapBackVoice>,
          { "slap_panel_jpg", "slap_panel_jpg", { { 172, 120, "slap_knob_small_jpg", 0.0f, 74.0f }, { 280, 128, "slap_knob_blend_jpg" }, { 388, 120, "slap_knob_small_jpg", 0.0f, 74.0f } }, 114.0f, 104.0f,
            { { { 384, 191, 42, 106 }, "slap_100_jpg", true }, { { 384, 191, 42, 106 }, "slap_45_jpg", true }, { { 136, 190, 42, 88 }, "slap_filter_jpg", true } }, { { 356, 199, 74, 34 }, { 356, 255, 74, 34 }, { 136, 190, 100, 88 } },
            { { 360, 514, 48, 48 }, "slap_led_on_jpg", true }, { 280, 538 }, { { 0, "TIME: 65 ms", { 356, 233, 74, 22 } } } } },
        { "H0RN3T", "Germanium buzz of 1966", PedalKind::fuzz, { "DEPTH: from a warm edge to all the buzz", "VOLUME" }, {}, { { 8, 5 }, {} }, make<BuzzToneVoice>,
          { "hornet_panel_jpg", "hornet_panel_jpg", { { 190, 128, "hornet_knob_depth_jpg" }, { 370, 128, "hornet_knob_volume_jpg" } }, 110.0f, 104.0f, {}, {},
            { { 360, 402, 48, 48 }, "hornet_led_on_jpg", true }, { 280, 426 } } },
        { "B0P W4H", "Fuzz, wah and chopper of 1968", PedalKind::motion, { "PEDAL: heel to toe", "BALANCE: the fuzz against the clean guitar", "SPEED: the original's in the middle, slower and faster past it", "TOUCH: your playing pushes the pedal down" }, { "FUZZ", "REPEAT" },
          { { 4, 2, 5, 0 }, { true, false } }, make<BopWahVoice>,
          { "bop_panel_jpg", "bop_panel_jpg", { { 280, 436, "bop_treadle_jpg", 0.0f, 0.0f, { 158, 176, 244, 520 } }, { 128, 504, "bop_knob_balance_jpg" }, { 432, 504, "bop_knob_speed_jpg" }, { 400, 136, "bop_knob_touch_jpg" } }, 64.0f, 58.0f,
            { { { 110, 562, 28, 28 }, "bop_fuzz_on_jpg", true }, { { 422, 562, 28, 28 }, "bop_repeat_on_jpg", true } }, { { 96, 560, 58, 106 }, { 406, 560, 58, 106 } },
            { { 138, 114, 44, 44 }, "bop_led_on_jpg", true }, { 280, 136 } } },
        { "SUBM4R1N0", "The octave below, by a divider", PedalKind::octave, { "DIRECT LEVEL: about 6 is as loud as the guitar", "OCTAVE LEVEL", "TRACK: how much treble the divider is spared; 0 is the drawing" }, { "POLARITY: B, the other side of the note is counted; try it if the octave stumbles" }, { { 5.5f, 8, 6 }, {} }, make<DiverVoice>,
          { "sub_panel_jpg", "sub_panel_jpg", { { 200, 214, "sub_knob_direct_jpg" }, { 360, 214, "sub_knob_effect_jpg" }, { 280, 286, "sub_knob_track_jpg", 0.0f, 44.0f } }, 110.0f, 100.0f,
            { { { 244, 92, 72, 40 }, "sub_b_jpg", true } }, { { 240, 88, 80, 66 } },
            { { 400, 350, 40, 40 }, "sub_led_on_jpg", true }, { 280, 512 } } },
        { "THR0B", "A bulb and four photocells, 1968", PedalKind::motion, { "VOLUME", "INTENSITY: how far the bulb swings", "SPEED: from one throb in three seconds to eight in one", "LAMP: how bright the bulb rests; dim is dark and slow to wake" }, { "CHORUS / VIBRATO" },
          { { 7, 7, 4, 5 }, { false } }, make<ThrobVoice>,
          { "throb_panel_jpg", "throb_panel_jpg", { { 132, 250, "throb_knob_jpg" }, { 432, 250, "throb_knob_jpg" }, { 432, 408, "throb_knob_jpg" }, { 590, 250, "throb_knob_lamp_jpg", 0.0f, 48.0f } }, 88.0f, 84.0f,
            { { { 240, 216, 84, 56 }, "throb_vibrato_jpg", true } }, { { 190, 216, 184, 94 } },
            { { 684, 228, 44, 44 }, "throb_led_on_jpg", true }, { 410, 562 }, {}, { { 534, 336, 212, 130 }, "throb_window_jpg", 8 }, { 0, 0, 820, 700 } } },
    };
    return p;
}
