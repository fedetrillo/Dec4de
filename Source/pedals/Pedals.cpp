#include "PedalDef.h"
#include "../dsp/MicroSynth.h"
#include "../dsp/OilCan.h"
#include "../dsp/StageSprings.h"
#include "../dsp/OptoComp.h"
#include "../dsp/RandomFilter.h"
#include "../dsp/ThreeVolt.h"
#include "../dsp/SlapBack.h"
#include "../dsp/BuzzTone.h"
#include "../dsp/FuzzWahRepeat.h"
#include "../dsp/OctaveDivider.h"
#include "../dsp/SuperFuzz.h"
#include "../dsp/PikPercussion.h"
#include "../dsp/BulbVibe.h"
#include "../dsp/OctaveDivider.h"
#include "../dsp/RingMod.h"
#include "../dsp/BrassBass.h"
#include "../dsp/SlowSwell.h"
#include "../dsp/SuitcaseReverb.h"
#include "../dsp/BlendSprings.h"
#include "../dsp/Punkifier.h"
#include "../dsp/ChainSaw.h"
#include "../dsp/StarvedDrive.h"
#include "../dsp/MosDrive.h"
#include "../dsp/BlackSheep.h"
#include "../dsp/FrenchToast.h"
#include "../dsp/TeslaCoil.h"
#include "../dsp/RiffsHug.h"
#include "../dsp/Ng51Pre.h"
#include "../dsp/BigMuff.h"
#include "../dsp/BoxOfRock.h"
#include "../dsp/BucketFlanger.h"
#include "../dsp/BuzzCell.h"
#include "../dsp/FuzzFace.h"
#include "../dsp/ToneBender3.h"
#include "../dsp/Octaver.h"
#include "../dsp/Rat.h"
#include "../dsp/ReverseFuzz.h"
#include "../dsp/Sferasound.h"
#include "../dsp/SquareWave.h"
#include "../dsp/TubeScreamer.h"
#include "../dsp/WeatherPedal.h"
#include "../dsp/AcousticBox.h"
#include "../dsp/TwinChorus.h"
#include "../dsp/ZipFilter.h"
#include "../dsp/FootPhaser.h"
#include "../dsp/SixPhaser.h"
#include "../dsp/QuackFilter.h"
#include "../dsp/DoubleBeat.h"
#include "../dsp/TidePhaser.h"
#include "../dsp/ChampDelay.h"
#include "../dsp/FetSqueeze.h"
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
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.2 * c.process (0.5 * x[i])); }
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
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.2 * c.process (0.5 * x[i])); }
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

// 0 dBFS = 0.5 V in. 1 V out is 0.8: with the volumes a little past the middle it is as loud as what goes in
struct TromboneVoice : Voice<TromboneVoice>
{
    decade::BrassBass c;
    static decade::BrassBass::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.sw[0], k.sw[1], k.sw[2] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (0.8 * c.process (0.5 * x[i])); }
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

// 0 dBFS = 0.5 V in; the diodes hold it at 0.3 V at most, hence the gain behind it
struct BigFootVoice : Voice<BigFootVoice>
{
    decade::SuperFuzz c;
    static decade::SuperFuzz::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, ! k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.5 * c.process (0.5 * x[i])); }
};

struct PikVoice : Voice<PikVoice>
{
    decade::PikPercussion c;
    static decade::PikPercussion::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.sw[0], k.sw[1], k.sw[2], k.sw[3] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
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

// 0 dBFS = 0.5 V in; VOLUME in the middle is about the bypassed level
struct ClangerVoice : Voice<ClangerVoice>
{
    decade::RingMod c;
    static decade::RingMod::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.knob[4] / 10.0, k.sw[0], k.sw[1] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.2 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; a narrow band is all that comes out, hence the gain behind it
struct BingoVoice : Voice<BingoVoice>
{
    decade::RandomFilter c;
    static decade::RandomFilter::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.5 * c.process (0.5 * x[i])); }
    float turn() const override { return 0.888f * (float) c.opened(); }        // the lights: eight of its nine pictures, so that it never comes round
};

// 0 dBFS = 0.5 V in; a band is quieter than the whole guitar, hence the gain behind it
struct ZipVoice : Voice<ZipVoice>
{
    decade::ZipFilter c;
    static decade::ZipFilter::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.knob[4] / 10.0, k.knob[5] / 10.0, k.sw[0], k.sw[1], k.sw[2], k.sw[3] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (3.0 * c.process (0.5 * x[i])); }
    float turn() const override { return 0.888f * (float) c.opened(); }        // the SWEEP light: eight of its nine pictures, so that it never comes round
};

// 0 dBFS = 0.5 V in; between the notches it is as loud as the guitar, and the notches take some of it
struct BarefootVoice : Voice<BarefootVoice>
{
    decade::FootPhaser c;
    static decade::FootPhaser::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.8 * c.process (0.5 * x[i])); }
    float turn() const override { return 0.874f * (float) c.swing(); }        // the foot glows with the sweep: up to the last picture of eight
};

// 0 dBFS = 0.5 V in, and out: with both its switches out it is a wire
struct DoubleBeatVoice : Voice<DoubleBeatVoice>
{
    decade::DoubleBeat c;
    static decade::DoubleBeat::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.sw[0], k.sw[1], k.sw[2] ? decade::DoubleBeat::sine : k.sw[3] ? decade::DoubleBeat::spikes : decade::DoubleBeat::square }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
    float turn() const override { return (float) c.pushed(); }
};

// The same filter as it was in 1977: without valves, and with no more volume than the drawing gives
struct FlyVoice : Voice<FlyVoice>
{
    decade::ZipFilter c;
    static decade::ZipFilter::Params params (const Controls& k) { return { k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[0] / 10.0, 0.5, 0.0, 0.0, false, false, k.sw[0], k.sw[1] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (3.0 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; on average as loud as the guitar
struct TideVoice : Voice<TideVoice>
{
    decade::TidePhaser c;
    static decade::TidePhaser::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (-2.0 * c.process (0.5 * x[i])); }      // the original turns the sound over; mixed with a dry track that would be a nuisance
    float turn() const override { return 0.874f * (float) c.opened(); }        // the stripes light up with the sweep: up to the last picture of eight
};

// 0 dBFS = 0.5 V in; what the 20k and the 50k lose with the volume full on is given back. The selector is a knob with four places; on its way from one to another (the board glides every knob) the ones between do not count
struct TornadoVoice : Voice<TornadoVoice>
{
    decade::WeatherPedal c; float at = 0; int mode = 0;
    static decade::WeatherPedal::Params params (const Controls& k, int m) { return { k.knob[0] / 10.0, k.knob[3] / 10.0, k.knob[2] / 10.0, m, k.sw[0] }; }
    static int place (float v) { return juce::jlimit (0, 3, juce::roundToInt (0.3f * v)); }
    void prepare (double rate, const Controls& k) override { at = k.knob[1]; mode = place (at); c.set (params (k, mode)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { if (std::abs (k.knob[1] - at) < 0.05f) mode = place (at); at = k.knob[1]; c.set (params (k, mode)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.5 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; as loud as the guitar on the whole: three notches take their share
struct TriPhaseVoice : Voice<TriPhaseVoice>
{
    decade::SixPhaser c;
    static decade::SixPhaser::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.sw[0], k.sw[1] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (3.4 * c.process (0.5 * x[i])); }
    float turn() const override { return 47.0f / 48.0f * (float) std::clamp (std::log (c.corner() / 159.0) / std::log (13000.0 / 159.0), 0.0, 1.0); }      // the window: from the first of its 48 pictures to the last
};

// 0 dBFS = 0.5 V in
struct MistressVoice : Voice<MistressVoice>
{
    decade::BucketFlanger c;
    static decade::BucketFlanger::Params params (const Controls& k) { return { k.knob[2] / 10.0, k.knob[1] / 10.0, k.knob[0] / 10.0, k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
    float turn() const override { return 0.874f * (float) c.swing(); }        // the lamp is brightest where the delay is longest
};

// 0 dBFS = 0.5 V in; LEVEL at 4 to 6 is about the bypassed level, by how bright the pickup is. MODE is a knob with four places, as the tornado's selector
struct BonfireVoice : Voice<BonfireVoice>
{
    decade::AcousticBox c; float at = 0; int mode = 0;
    static decade::AcousticBox::Params params (const Controls& k, int m) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, m }; }
    void prepare (double rate, const Controls& k) override { at = k.knob[3]; mode = TornadoVoice::place (at); c.set (params (k, mode)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { if (std::abs (k.knob[3] - at) < 0.05f) mode = TornadoVoice::place (at); at = k.knob[3]; c.set (params (k, mode)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; at GAIN 7 and LEVEL 4 a pick peaks near full scale. Neither LP nor HP is BP
struct QuackVoice : Voice<QuackVoice>
{
    decade::QuackFilter c;
    static decade::QuackFilter::Params params (const Controls& k) { using Q = decade::QuackFilter; return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.sw[0] ? Q::low : k.sw[1] ? Q::high : Q::band, k.sw[2], k.sw[3] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) c.process (0.5 * x[i]); }
    float turn() const override { return 0.888f * (float) c.opened(); }        // the bill: eight of its nine pictures, so that it never comes round
};

// 0 dBFS = 0.5 V in; the guitar goes through as loud as it came and the chorus is added to it
struct TwinsVoice : Voice<TwinsVoice>
{
    decade::TwinChorus c;
    static decade::TwinChorus::Params params (const Controls& k)
    {
        using T = decade::TwinChorus; return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.knob[4] / 10.0, k.knob[5] / 10.0, k.sw[0] ? T::onlyA : k.sw[1] ? T::onlyB : T::turns, k.sw[2] };
    }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.7 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; what the FET and its 22k lose at rest is given back
struct NoPickVoice : Voice<NoPickVoice>
{
    decade::SlowSwell c;
    static decade::SlowSwell::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.2 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; NORM VOLUME 5 on INSTR is about the bypassed level
struct SuitcaseVoice : Voice<SuitcaseVoice>
{
    decade::SuitcaseReverb c;
    static decade::SuitcaseReverb::Params params (const Controls& k) { return { k.knob[1] / 10.0, k.knob[0] / 10.0, k.knob[2] / 10.0, k.sw[0], k.sw[1] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.35 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in
struct BlendVoice : Voice<BlendVoice>
{
    decade::BlendSprings c;
    static decade::BlendSprings::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, ! k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; the diodes hold it at 0.5 V before SPIKES
struct MohawkVoice : Voice<MohawkVoice>
{
    decade::Punkifier c;
    static decade::Punkifier::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; LEVEL 5 is a little above the bypassed level
struct ChainSawVoice : Voice<ChainSawVoice>
{
    decade::ChainSaw c;
    static decade::ChainSaw::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.5 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; OUT LEVEL 5 is about the bypassed level
struct ChauffeurVoice : Voice<ChauffeurVoice>
{
    decade::StarvedDrive c;
    static decade::StarvedDrive::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.5 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; a guitar with everything at 5 comes out near -18 dBFS RMS
struct MostoVoice : Voice<MostoVoice>
{
    decade::MosDrive c;
    static decade::MosDrive::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, k.knob[4] / 10.0 }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.2 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in and out: with LEVEL at 0 it is as loud as without it, and at 10 the echo is as loud as the guitar
struct ChampionVoice : Voice<ChampionVoice>
{
    decade::ChampDelay c;
    static decade::ChampDelay::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in and out, as loud as the original
struct BlackSheepVoice : Voice<BlackSheepVoice>
{
    decade::BlackSheep c;
    static decade::BlackSheep::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.knob[3] / 10.0, ! k.sw[1], k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in and out, as loud as the original
struct FrenchToastVoice : Voice<FrenchToastVoice>
{
    decade::FrenchToast c;
    static decade::FrenchToast::Params params (const Controls& k) { return { k.knob[0] / 10.0, k.knob[1] / 10.0, k.knob[2] / 10.0, k.sw[0] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (2.0 * c.process (0.5 * x[i])); }
};

// 0 dBFS = 0.5 V in; it holds the notes at 0.65 V before VOL
struct SermonVoice : Voice<SermonVoice>
{
    decade::FetSqueeze c;
    static decade::FetSqueeze::Params params (const Controls& k) { return { k.knob[1] / 10.0, k.knob[0] / 10.0, k.sw[0] ? 0 : k.sw[1] ? 2 : 1, k.sw[2] }; }
    void prepare (double rate, const Controls& k) override { c.set (params (k)); c.prepare (rate); }
    void reset() override { c.reset(); }
    void set (const Controls& k) override { c.set (params (k)); }
    void process (float* x, int n) override { for (int i = 0; i < n; ++i) x[i] = (float) (1.6 * c.process (0.5 * x[i])); }
};

template <typename V> std::unique_ptr<PedalVoice> make() { return std::make_unique<V>(); }
}

const char* kindName (PedalKind k)
{
    static const char* const names[kKinds] { "FUZZ", "DRIVE & PREAMP", "OCTAVE & SYNTH", "WAH & MODULATION", "ECHO & REVERB", "DYNAMICS" }; return names[(int) k];
}

const std::vector<PedalDef>& allPedals()
{
    static const std::vector<PedalDef> p {
        { "RIFF'S HUG", "Op-amp fuzz", "Electro-Harmonix Big Muff Pi, op-amp", PedalKind::fuzz, { "VOL", "SUSTAIN", "TONE" }, { "TONE SWITCH" }, { { 6, 7, 5 }, { true } }, make<RiffsHugVoice>,
          { "riff_panel_jpg", "riff_panel_plain_jpg", { { 184, 120, "riff_knob_vol_jpg" }, { 376, 120, "riff_knob_sustain_jpg" }, { 280, 222.4f, "riff_knob_tone_jpg" } }, 121.6f, 96.0f,
            { { { 260, 302, 48, 34 }, "riff_toggle_off_jpg", false } }, { { 234, 300, 100, 38 } },
            { { 340, 462, 34, 34 }, "riff_led_on_jpg", true }, { 280, 478.4f } } },
        { "G0LD 51", "Valve echo preamp", "Echolette NG 51 preamp", PedalKind::drive, { "VOLUME", "TONE", "BIAS" }, { "VOLTS" }, { { 6, 5, 10 }, { true } }, make<Gold51Voice>,
          { "gold_panel_jpg", "gold_panel_plain_jpg", { { 197, 138, "gold_knob_volume_jpg" }, { 363, 138, "gold_knob_tone_jpg" }, { 280, 266, "gold_knob_bias_jpg" } }, 121.6f, 92.0f,
            { { { 138, 252, 44, 56 }, "gold_volts_low_jpg", false } }, { { 132, 236, 56, 86 } },
            { { 376, 256, 48, 48 }, "gold_led_on_jpg", true }, { 280, 596 } } },
        { "0CT4FUZZ", "Octaver + fuzz", "Boss OC-2, Octavia and Big Muff", PedalKind::octave, { "DRY", "UP", "-1 OCT", "-2 OCT", "SUSTAIN", "TONE", "GATE", "LEVEL" }, { "OCTAVE", "FUZZ" },
          { { 10, 0, 7, 0, 6, 5, 0, 6 }, { true, true } }, make<OctaFuzzVoice>,
          { "oct_panel_jpg", "oct_panel_plain_jpg", { { 157, 140, "oct_knob_blue_jpg" }, { 239, 140, "oct_knob_blue_jpg" }, { 321, 140, "oct_knob_blue_jpg" }, { 403, 140, "oct_knob_blue_jpg" },
                               { 157, 302, "oct_knob_white_jpg" }, { 239, 302, "oct_knob_white_jpg" }, { 321, 302, "oct_knob_white_jpg" }, { 403, 302, "oct_knob_white_jpg" } }, 86.0f, 72.0f,
            { { { 392, 45, 46, 38 }, "oct_octave_on_jpg", true }, { { 392, 207, 46, 38 }, "oct_fuzz_on_jpg", true } }, { { 390, 42, 50, 44 }, { 390, 204, 50, 44 } },
            { { 376, 584, 48, 48 }, "oct_led_on_jpg", true }, { 280, 608 } }, true },
        { "T0N3 B3ND3R", "Germanium fuzz", "Colorsound Tone Bender", PedalKind::fuzz, { "SUSTAIN", "VOLUME", "TONE" }, {}, { { 7, 5, 5 }, {} }, make<ToneBenderVoice>,
          { "bender_panel_jpg", "bender_panel_jpg", { { 187, 180, "bender_knob_sustain_jpg" }, { 373, 180, "bender_knob_volume_jpg" }, { 280, 284, "bender_knob_tone_jpg" } }, 92.0f, 76.0f,
            {}, {}, { { 376, 584, 48, 48 }, "bender_led_on_jpg", true }, { 280, 608 } } },
        { "R4T", "Op-amp distortion", "ProCo RAT 2", PedalKind::drive, { "DISTORTION", "FILTER", "VOLUME" }, { "TURBO: red LED clipping", "DIRTY: germanium clipping" }, { { 5, 4, 5 }, {} }, make<RatVoice>,
          { "rat_panel_jpg", "rat_panel_jpg", { { 172, 122, "rat_knob_distortion_jpg" }, { 280, 122, "rat_knob_filter_jpg" }, { 388, 122, "rat_knob_volume_jpg" } }, 80.0f, 76.0f,
            { { { 150, 198, 260, 76 }, "rat_turbo_on_jpg", true }, { { 150, 198, 260, 76 }, "rat_dirty_on_jpg", true } }, { { 240, 198, 80, 76 }, { 320, 228, 100, 46 } },
            { { 376, 584, 48, 48 }, "rat_led_on_jpg", true }, { 280, 608 }, { { 0, "RAT2: silicon clipping", { 140, 228, 100, 46 } } } } },
        { "SCR34M3R", "TS808 overdrive", "Ibanez TS808 Tube Screamer", PedalKind::drive, { "OVERDRIVE", "TONE", "LEVEL" }, {}, { { 5, 5, 5 }, {} }, make<ScreamerVoice>,
          { "scream_panel_jpg", "scream_panel_jpg", { { 168, 90, "scream_knob_drive_jpg" }, { 280, 168, "scream_knob_tone_jpg" }, { 392, 90, "scream_knob_level_jpg" } }, 86.0f, 78.0f,
            {}, {}, { { 256, 34, 48, 48 }, "scream_led_on_jpg", true }, { 280, 538 }, {}, {}, { 86, 0, 388, 700 }, {}, { 196, 474, 168, 128 } } },
        { "SM1L3 FUZZ", "Germanium fuzz, round", "Dallas Arbiter Fuzz Face", PedalKind::fuzz, { "VOLUME", "FUZZ", "BIAS" }, { "CHAOS: no output cap, as Josh Scott draws it" }, { { 5, 10, 10 }, { true } }, make<FuzzFaceVoice>,
          { "face_panel_jpg", "face_panel_jpg", { { 174, 266, "face_knob_volume_jpg" }, { 386, 266, "face_knob_fuzz_jpg" }, { 280, 226, "face_knob_bias_jpg" } }, 80.0f, 70.0f,
            { { { 124, 330, 72, 84 }, "face_chaos_off_jpg", false } }, { { 124, 330, 72, 84 } },
            { { 376, 348, 48, 48 }, "face_led_on_jpg", true }, { 280, 436 }, {}, {}, { 70, 109, 420, 480 } } },
        { "R0CK ST4CK", "MOSFET drive + boost", "Z.Vex Box of Rock and Distortron", PedalKind::drive, { "BOOST", "VOLUME", "TONE", "DRIVE" },
          { "HI GAIN: MID", "HI GAIN: HIGH", "SUB: FULL", "SUB: DEEP", "Which comes first", "Boost footswitch", "Rock footswitch" }, { { 3, 5, 5, 5 }, { true, false, false, false, false, false, true } }, make<RockStackVoice>,
          { "stack_panel_jpg", "stack_panel_jpg", { { 172, 86, "stack_knob_boost_jpg" }, { 388, 86, "stack_knob_level_jpg" }, { 172, 214, "stack_knob_tone_jpg" }, { 388, 214, "stack_knob_gain_jpg" } }, 84.0f, 78.0f,
            { { { 124, 382, 102, 78 }, "stack_gmid_jpg", true }, { { 124, 382, 102, 78 }, "stack_ghigh_jpg", true }, { { 228, 382, 102, 78 }, "stack_sfull_jpg", true }, { { 228, 382, 102, 78 }, "stack_sdeep_jpg", true },
              { { 332, 382, 106, 78 }, "stack_boostfirst_jpg", true }, { { 210, 496, 44, 44 }, "stack_booston_jpg", true }, { { 306, 496, 44, 44 }, "stack_driveon_jpg", true } },
            { { 124, 409, 102, 21 }, { 124, 382, 102, 27 }, { 228, 409, 102, 21 }, { 228, 382, 102, 27 }, { 332, 382, 106, 78 }, { 132, 526, 80, 80 }, { 348, 526, 80, 80 } },
            {}, {}, { { 0, "HI GAIN: LOW", { 124, 430, 102, 30 } }, { 2, "SUB: TIGHT", { 228, 430, 102, 30 } } } } },
        { "TR3NCH", "Seven-transistor fuzz", "Death By Audio Fuzz War", PedalKind::fuzz, { "FUZZ", "TONE", "VOLUME" }, {}, { { 7, 5, 5 }, {} }, make<TrenchVoice>,
          { "war_panel_jpg", "war_panel_jpg", { { 223.7f, 202, "war_knob_fuzz_jpg" }, { 496.5f, 202, "war_knob_tone_jpg" }, { 363, 94, "war_knob_volume_jpg" } }, 128.0f, 100.0f,
            {}, {}, { { 443, 524, 48, 48 }, "war_led_on_jpg", true }, { 363, 548 }, {}, {}, { 86, 0, 554, 700 } } },
        { "0RB1T4", "Rotating speaker", "Farfisa Sferasound", PedalKind::motion, { "SPEED", "DEPTH" }, { "SLOW / FAST" }, { { 4, 10 }, { false } }, make<OrbitVoice>,
          { "orbit_panel_jpg", "orbit_panel_jpg", { { 196, 172, "orbit_knob_speed_jpg" }, { 364, 172, "orbit_knob_depth_jpg" } }, 88.0f, 80.0f,
            { { { 296, 522, 44, 44 }, "orbit_fast_on_jpg", true } }, { { 342, 538, 80, 80 } },
            { { 220, 522, 44, 44 }, "orbit_led_on_jpg", true }, { 178, 578 }, {}, { { 228, 302, 104, 104 }, "orbit_ball_jpg", 16 } } },
        { "W4V3 CUTT3R", "One-741 distortion", "DeArmond Square Wave", PedalKind::drive, { "OUTPUT", "INTENSITY" }, {}, { { 5, 6 }, {} }, make<WaveCutterVoice>,
          { "wave_panel_jpg", "wave_panel_jpg", { { 219.5f, 150, "wave_knob_output_jpg" }, { 477.5f, 150, "wave_knob_intensity_jpg" } }, 150.0f, 110.0f,
            {}, {}, { { 324, 410, 48, 48 }, "wave_led_on_jpg", true }, { 348.5f, 524 }, {}, {}, { 86, 0, 525, 700 } } },
        { "W4SP", "1.5 volt fuzz", "Sunn Buzz", PedalKind::fuzz, { "GAIN", "EFFECT" }, {}, { { 7, 8 }, {} }, make<WaspVoice>,
          { "buzz_panel_jpg", "buzz_panel_jpg", { { 182, 266, "buzz_knob_gain_jpg" }, { 378, 266, "buzz_knob_effect_jpg" } }, 96.0f, 84.0f,
            {}, {}, { { 240, 66, 110, 108 }, "buzz_on_jpg", true }, { 280, 118 } } },
        { "S1NT3", "Analog guitar synthesizer", "Electro-Harmonix Micro Synthesizer", PedalKind::octave, { "TRIGGER", "SUB OCTAVE", "GUITAR", "OCTAVE", "SQUARE WAVE", "ATTACK DELAY", "RESONANCE", "START FREQ", "STOP FREQ", "RATE", "SQUELCH" }, { "GUITAR / BASS" },
          { { 6, 7, 0, 0, 6, 0, 5, 9, 2, 5, 3 }, { false } }, make<SynthVoice>,
          { "synth_panel_jpg", "synth_panel_jpg", { { 166, 268, "synth_cap_jpg", 280 }, { 258, 268, "synth_cap_jpg", 280 }, { 332, 268, "synth_cap_jpg", 280 }, { 406, 268, "synth_cap_jpg", 280 }, { 480, 268, "synth_cap_jpg", 280 },
                               { 572, 268, "synth_cap_jpg", 280 }, { 664, 268, "synth_cap_jpg", 280 }, { 728, 268, "synth_cap_jpg", 280 }, { 792, 268, "synth_cap_jpg", 280 }, { 856, 268, "synth_cap_jpg", 280 }, { 624, 564, "synth_knob_jpg" } }, 70.0f, 70.0f,
            { { { 124, 514, 432, 106 }, "synth_bass_jpg", true } }, { { 484, 514, 72, 106 } },
            { { 712, 550, 48, 48 }, "synth_led_on_jpg", true }, { 836, 574 }, {}, {}, { 86, 0, 840, 700 }, {}, {}, {}, "synth_cap_bass_jpg" } },
        { "T3SL4", "Singing Tesla coil", "", PedalKind::octave, { "POWER", "ARC", "DISTANCE", "MIX", "ON TIME: how long each burst lasts", "MAX RATE: of the bursts", "TRACK: up, only the fundamental fires", "DYNAMICS", "BIAS: the arc at rest", "GAP: wider, fewer and bigger bangs" },
          { "PLASMA: the arc is the loudspeaker", "SPARK GAP: your playing works the mains", "50 / 60 Hz" }, { { 6, 4, 3, 10, 4.7f, 6.2f, 7, 3, 4, 4 }, {} }, make<TeslaVoice>,
          { "tesla_panel_jpg", "tesla_panel_jpg", { { 160, 378, "tesla_knob_jpg" }, { 250, 378, "tesla_knob_jpg" }, { 542, 378, "tesla_knob_jpg" }, { 632, 378, "tesla_knob_jpg" },
                               { 162, 498, "tesla_knob_jpg" }, { 243, 498, "tesla_knob_jpg" }, { 324, 498, "tesla_knob_jpg" }, { 405, 498, "tesla_knob_jpg" }, { 493, 498, "tesla_knob_jpg" }, { 582, 498, "tesla_knob_jpg" } }, 66.0f, 66.0f,
            { { { 116, 426, 560, 138 }, "tesla_plasma_jpg", true }, { { 116, 426, 560, 138 }, "tesla_gap_jpg", true }, { { 622, 471, 42, 54 }, "tesla_60hz_jpg", true } }, { { 452, 430, 82, 32 }, { 540, 430, 132, 32 }, { 618, 464, 52, 74 } },
            { { 454, 588, 48, 48 }, "tesla_led_on_jpg", true }, { 396, 612 }, { { 0, "INTERRUPTER: a burst for every cycle of the note", { 120, 430, 326, 32 } } }, { { 118, 42, 556, 286 }, "tesla_lit_jpg", 1 },
            { 86, 0, 620, 700 }, { { 128, 52, 536, 266 }, { 396, 97 }, 72, 30, { { 190, 166 }, { 602, 166 } } } } },
        { "01L C4N", "Oil can echo", "Tel-Ray Ad-N-Echo", PedalKind::space, { "ECHO LEVEL", "REVERB LEVEL: the repeats, up to running away", "DIRECT", "TIME: the middle is the real one", "OIL: cold and dull to hot and swaying" }, { "LONG", "SHORT" },
          { { 7, 4, 6, 5, 4 }, { true, false } }, make<OilCanVoice>,
          { "oil_panel_jpg", "oil_panel_jpg", { { 176, 206, "oil_knob_jpg" }, { 286, 206, "oil_knob_jpg" }, { 508, 206, "oil_knob_jpg" }, { 176, 388, "oil_knob_aqua_jpg" }, { 286, 388, "oil_knob_aqua_jpg" } }, 84.0f, 84.0f,
            { { { 342, 154, 40, 80 }, "oil_long_jpg", true }, { { 412, 154, 40, 80 }, "oil_short_jpg", true } }, { { 338, 130, 48, 106 }, { 408, 130, 48, 106 } },
            { { 482, 554, 48, 48 }, "oil_led_on_jpg", true }, { 426, 578 }, {}, { { 542, 208, 184, 184 }, "oil_can_jpg", 16 }, { 86, 0, 680, 700 } } },
        { "SPR1NG K1CK", "Spring reverb to kick", "Anderton Stage Center Reverb", PedalKind::space, { "DIRECT", "REVERB", "DWELL: how hard the springs are driven", "TENSION: slack and long to tight and short", "KICK: how hard the pad hits" }, { "1976 / 2017", "KILL: no springs", "KICK: every click is a kick" },
          { { 5.5f, 6, 5, 5, 6 }, {} }, make<SpringVoice>,
          { "spring_panel_jpg", "spring_panel_jpg", { { 170, 338, "spring_knob_jpg" }, { 283, 338, "spring_knob_jpg" }, { 396, 338, "spring_knob_jpg" }, { 509, 338, "spring_knob_jpg" }, { 622, 338, "spring_knob_jpg" } }, 78.0f, 78.0f,
            { { { 530, 530, 68, 126 }, "spring_1976_jpg", true }, { { 598, 530, 76, 126 }, "spring_kill_jpg", true } }, { { 532, 518, 60, 112 }, { 602, 518, 60, 112 }, { 314, 490, 164, 164 } },
            { { 162, 484, 48, 48 }, "spring_led_on_jpg", true }, { 186, 586 }, {}, { { 128, 52, 536, 190 }, "spring_window_jpg", 16 }, { 86, 0, 620, 700 } } },
        { "SQU33Z3", "Optical compressor", "Ibanez CP-830", PedalKind::dynamics, { "SUSTAIN", "LEVEL", "BLEND: the straight sound beside it" }, { "FULL: all the bass, less gain" }, { { 6, 7.5f, 0 }, {} }, make<OptoVoice>,
          { "comp_panel_jpg", "comp_panel_jpg", { { 192, 122, "comp_knob_sustain_jpg" }, { 368, 122, "comp_knob_level_jpg" }, { 280, 190, "comp_knob_blend_jpg", 0.0f, 52.0f } }, 132.0f, 116.0f,
            { { { 130, 494, 76, 120 }, "comp_full_jpg", true } }, { { 128, 470, 72, 126 } },
            { { 372, 508, 48, 48 }, "comp_led_on_jpg", true }, { 280, 532 }, {}, { { 254, 60, 52, 52 }, "comp_eye_jpg", 8 } } },
        { "THR33 V0LT", "The first fuzz, three germaniums", "Maestro FZ-1 Fuzz-Tone", PedalKind::fuzz, { "VOLUME", "ATTACK: how much fuzz, and how long it holds", "HEAT: germanium cold and sputtering to hot and smooth" }, {}, { { 6, 8, 5 }, {} }, make<ThreeVoltVoice>,
          { "three_panel_jpg", "three_panel_jpg", { { 188, 138, "three_knob_jpg" }, { 372, 138, "three_knob_jpg" }, { 280, 182, "three_knob_heat_jpg", 0.0f, 44.0f } }, 110.0f, 104.0f, {}, {},
            { { 360, 446, 48, 48 }, "three_led_on_jpg", true }, { 280, 470 } } },
        { "SL4P B4CK", "One echo out of a chip", "Electro-Harmonix Slap Back Echo", PedalKind::space, { "GAIN: up to 20 dB more; 0 is the drawing", "BLEND: straight to echo", "REPEATS: 0 is the one echo of the drawing" }, { "TIME: 100 ms", "TIME: 45 ms", "FILTER: the dark echo of the drawing" }, { { 0, 5, 0 }, { false, false, true } }, make<SlapBackVoice>,
          { "slap_panel_jpg", "slap_panel_jpg", { { 172, 120, "slap_knob_small_jpg", 0.0f, 74.0f }, { 280, 128, "slap_knob_blend_jpg" }, { 388, 120, "slap_knob_small_jpg", 0.0f, 74.0f } }, 114.0f, 104.0f,
            { { { 384, 191, 42, 106 }, "slap_100_jpg", true }, { { 384, 191, 42, 106 }, "slap_45_jpg", true }, { { 136, 190, 42, 88 }, "slap_filter_jpg", true } }, { { 356, 199, 74, 34 }, { 356, 255, 74, 34 }, { 136, 190, 100, 88 } },
            { { 360, 514, 48, 48 }, "slap_led_on_jpg", true }, { 280, 538 }, { { 0, "TIME: 65 ms", { 356, 233, 74, 22 } } } } },
        { "H0RN3T", "Germanium buzz of 1966", "Selmer Buzz Tone", PedalKind::fuzz, { "DEPTH: from a warm edge to all the buzz", "VOLUME" }, {}, { { 8, 5 }, {} }, make<BuzzToneVoice>,
          { "hornet_panel_jpg", "hornet_panel_jpg", { { 190, 128, "hornet_knob_depth_jpg" }, { 370, 128, "hornet_knob_volume_jpg" } }, 110.0f, 104.0f, {}, {},
            { { 360, 402, 48, 48 }, "hornet_led_on_jpg", true }, { 280, 426 } } },
        { "B0P W4H", "Fuzz, wah and chopper of 1968", "Selmer Fuzz-Wah-Repeat", PedalKind::motion, { "PEDAL: heel to toe", "BALANCE: the fuzz against the clean guitar", "SPEED: the original's in the middle, slower and faster past it", "TOUCH: your playing pushes the pedal down" }, { "FUZZ", "REPEAT" },
          { { 4, 2, 5, 0 }, { true, false } }, make<BopWahVoice>,
          { "bop_panel_jpg", "bop_panel_jpg", { { 280, 436, "bop_treadle_jpg", 0.0f, 0.0f, { 158, 176, 244, 520 } }, { 128, 504, "bop_knob_balance_jpg" }, { 432, 504, "bop_knob_speed_jpg" }, { 400, 136, "bop_knob_touch_jpg" } }, 64.0f, 58.0f,
            { { { 110, 562, 28, 28 }, "bop_fuzz_on_jpg", true }, { { 422, 562, 28, 28 }, "bop_repeat_on_jpg", true } }, { { 96, 560, 58, 106 }, { 406, 560, 58, 106 } },
            { { 138, 114, 44, 44 }, "bop_led_on_jpg", true }, { 280, 136 } }, true },
        { "SUBM4R1N0", "The octave below, by a divider", "Korg OCT-1", PedalKind::octave, { "DIRECT LEVEL: about 6 is as loud as the guitar", "OCTAVE LEVEL", "TRACK: how much treble the divider is spared; 0 is the drawing" }, { "POLARITY: B, the other side of the note is counted; try it if the octave stumbles" }, { { 5.5f, 8, 6 }, {} }, make<DiverVoice>,
          { "sub_panel_jpg", "sub_panel_jpg", { { 200, 214, "sub_knob_direct_jpg" }, { 360, 214, "sub_knob_effect_jpg" }, { 280, 286, "sub_knob_track_jpg", 0.0f, 44.0f } }, 110.0f, 100.0f,
            { { { 244, 92, 72, 40 }, "sub_b_jpg", true } }, { { 240, 88, 80, 66 } },
            { { 400, 350, 40, 40 }, "sub_led_on_jpg", true }, { 280, 512 }, {}, {}, { 86, 0, 388, 700 }, {}, { 199, 406, 162, 256 } } },
        { "B1G F00T", "Octave fuzz of 1968", "Univox Super-Fuzz", PedalKind::fuzz, { "BALANCE: how loud", "EXPANDER: how much fuzz", "OCTAVE: from none to the drawing's" }, { "TONE: full, or the middle scooped out" }, { { 6, 7, 10 }, {} }, make<BigFootVoice>,
          { "foot_panel_jpg", "foot_panel_jpg", { { 186, 110, "foot_knob_balance_jpg" }, { 374, 110, "foot_knob_expander_jpg" }, { 280, 212, "foot_knob_octave_jpg", 0.0f, 72.0f } }, 100.0f, 84.0f,
            { { { 246, 88, 70, 42 }, "foot_full_jpg", true } }, { { 240, 80, 80, 62 } },
            { { 368, 188, 48, 48 }, "foot_led_on_jpg", true }, { 280, 468 }, {}, {}, { 86, 0, 388, 700 }, {}, { 124, 272, 312, 392 } } },
        { "P1C4 H13L0", "Volume, swells and percussion", "Tel-Ray Pik Percussion", PedalKind::motion, { "PEDAL: heel to toe. Louder, faster, shorter", "SENSE: how soft a note still counts as picked", "DECAY: of the percussion; the original's in the middle" },
          { "VOLUME: a volume pedal; rules over the other three", "ATTACK: every note swells in", "PIK: every note is a short burst", "REPEAT: bursts by themselves, the pedal sets how fast" }, { { 5, 5, 5 }, { false, true, false, false } }, make<PikVoice>,
          { "pik_panel_jpg", "pik_panel_jpg", { { 280, 373, "pik_treadle_jpg", 0.0f, 0.0f, { 100, 74, 360, 598 } }, { 114, 504, "pik_knob_sense_jpg" }, { 446, 504, "pik_knob_decay_jpg" } }, 64.0f, 58.0f,
            { { { 98, 352, 28, 28 }, "pik_volume_on_jpg", true }, { { 434, 352, 28, 28 }, "pik_attack_on_jpg", true }, { { 98, 564, 28, 28 }, "pik_pik_on_jpg", true }, { { 434, 564, 28, 28 }, "pik_repeat_on_jpg", true } },
            { { 82, 350, 60, 100 }, { 418, 350, 60, 100 }, { 82, 562, 60, 100 }, { 418, 562, 60, 100 } }, {}, {}, {}, {}, { 60, 0, 440, 700 } } },
        { "THR0B", "A bulb and four photocells, 1968", "Shin-Ei Uni-Vibe", PedalKind::motion, { "VOLUME", "INTENSITY: how far the bulb swings", "SPEED: from one throb in three seconds to eight in one", "LAMP: how bright the bulb rests; dim is dark and slow to wake" }, { "CHORUS / VIBRATO" },
          { { 7, 7, 4, 5 }, { false } }, make<ThrobVoice>,
          { "throb_panel_jpg", "throb_panel_jpg", { { 132, 250, "throb_knob_jpg" }, { 432, 250, "throb_knob_jpg" }, { 432, 408, "throb_knob_jpg" }, { 590, 250, "throb_knob_lamp_jpg", 0.0f, 48.0f } }, 88.0f, 84.0f,
            { { { 240, 216, 84, 56 }, "throb_vibrato_jpg", true } }, { { 190, 216, 184, 94 } },
            { { 684, 228, 44, 44 }, "throb_led_on_jpg", true }, { 410, 562 }, {}, { { 534, 336, 212, 130 }, "throb_window_jpg", 8 }, { 0, 0, 820, 700 } } },
        { "CL4NG3R", "Ring modulator", "Maestro Ring Modulator", PedalKind::motion, { "VOLUME: also how hard it is driven", "PITCH: of the oscillator", "MODULATION: from your guitar to only what the ring makes of it", "SQUELCH: how loud you must play to open it", "TOUCH: your playing raises the pitch" },
          { "PITCH RANGE: up, 200 Hz to 2.5 kHz; down, 20 to 220 Hz", "MODULATE" }, { { 5, 5, 8, 3.5f, 0 }, { true, true } }, make<ClangerVoice>,
          { "clang_panel_jpg", "clang_panel_jpg", { { 218, 150, "clang_cap_jpg", 150, 0.0f, {}, true }, { 450, 150, "clang_cap_jpg", 150, 0.0f, {}, true }, { 682, 150, "clang_cap_jpg", 150, 0.0f, {}, true }, { 326, 542, "clang_knob_squelch_jpg" }, { 574, 542, "clang_knob_touch_jpg" } }, 64.0f, 58.0f,
            { { { 140, 490, 64, 112 }, "clang_low_jpg", false }, { { 696, 490, 64, 112 }, "clang_off_jpg", false } }, { { 140, 490, 120, 112 }, { 640, 490, 120, 112 } },
            { { 428, 476, 44, 44 }, "clang_led_on_jpg", true }, { 450, 570 }, {}, {}, { 70, 0, 760, 700 } } },
        { "B1NG0", "Filter that follows you, or chance", "Maestro FSH-1A Filter S/H", PedalKind::motion, { "FILTER RANGE: how far your playing opens it (FOLLOW)", "STEP SPEED: 1.7 to 12 a second (CHANCE)", "RANDOM: how far the steps jump; 0 leaves it still", "CENTER: where they jump around" }, { "CHANCE: a new place at every step, instead of following you" },
          { { 6, 6, 5, 3.5f }, { true } }, make<BingoVoice>,
          { "bingo_panel_jpg", "bingo_panel_jpg", { { 656, 164, "bingo_knob_jpg" }, { 656, 400, "bingo_knob_jpg" }, { 616, 518, "bingo_trim_jpg", 0.0f, 46.0f }, { 696, 518, "bingo_trim_jpg", 0.0f, 46.0f } }, 98.0f, 84.0f,
            { { { 622, 268, 80, 46 }, "bingo_hold_jpg", true } }, { { 580, 262, 152, 80 } },
            { { 323, 228, 48, 48 }, "bingo_led_on_jpg", true }, { 347, 376 }, {}, { { 388, 119, 162, 44 }, "bingo_eye_jpg", 9 }, { 86, 0, 700, 700 } } },
        { "TR0MB0N3", "Octave brass for bass, 1971", "Maestro BB-1 Bass Brassmaster", PedalKind::octave, { "BRASS VOL.: the fuzz with the octave", "SENSITIVITY: how soon the brass speaks, and how long", "BASS VOL.: the clean string under it" }, { "BRASS 2: thin and bright, and quieter; 1 honks in the middle", "HARMONIC 2: the whole octave beside the filter", "BODY: FULL keeps the lows that the original lets go" },
          { { 4, 6, 6 }, {} }, make<TromboneVoice>,
          { "tromb_panel_jpg", "tromb_panel_jpg", { { 674, 152, "tromb_knob_brass_jpg" }, { 674, 342, "tromb_knob_sens_jpg" }, { 674, 530, "tromb_knob_bass_jpg" } }, 104.0f, 94.0f,
            { { { 634, 230, 80, 38 }, "tromb_brass2_jpg", true }, { { 634, 419, 80, 38 }, "tromb_harmonic2_jpg", true }, { { 453, 533, 80, 38 }, "tromb_body_jpg", true } }, { { 634, 230, 80, 38 }, { 634, 419, 80, 38 }, { 453, 533, 80, 38 } },
            { { 298, 240, 48, 48 }, "tromb_led_on_jpg", true }, { 322, 362 }, {}, {}, { 40, 0, 750, 700 } }, true },
        { "N0 P1CK", "Every note fades in, no pick", "Boss SG-1 Slow Gear", PedalKind::dynamics, { "SENS: how softly you can play and still open it", "ATTACK: how slowly the note comes; past the middle, slower than the original", "TRIM: inside the original. Lower is later and darker, higher opens sooner and clean" }, {}, { { 8, 5, 6 }, {} }, make<NoPickVoice>,
          { "nopick_panel_jpg", "nopick_panel_jpg", { { 188, 118, "nopick_knob_jpg" }, { 372, 118, "nopick_knob_jpg" }, { 280, 176, "nopick_knob_trim_jpg", 0.0f, 48.0f } }, 108.0f, 96.0f, {}, {},
            { { 256, 54, 48, 48 }, "nopick_led_on_jpg", true }, { 280, 563 } } },
        { "M4L3T4", "Valve spring reverb in a box", "Premier 90 Reverb", PedalKind::space, { "REVERB INTENSITY", "NORM VOLUME: the straight sound, silent at 0", "DWELL: how hard the valve drives the springs; 10 is the original" }, { "REVERB: off, only the straight sound", "MIKE / INSTR: the MIKE jack is louder and dirtier" },
          { { 6, 5, 10 }, { true, false } }, make<SuitcaseVoice>,
          { "case_panel_jpg", "case_panel_jpg", { { 290, 318, "case_knob_intensity_jpg" }, { 436, 318, "case_knob_normal_jpg" }, { 290, 448, "case_knob_dwell_jpg", 0.0f, 60.0f } }, 96.0f, 84.0f,
            { { { 340, 574, 32, 32 }, "case_reverb_on_jpg", true }, { { 86, 260, 136, 212 }, "case_mike_jpg", true } }, { { 376, 550, 80, 80 }, { 134, 252, 72, 214 } },
            { { 410, 414, 52, 52 }, "case_led_on_jpg", true }, { 216, 590 }, {}, {}, { 86, 0, 460, 700 } } },
        { "S0L1D SURF", "Solid-state spring reverb", "Fender FR1000 Reverb", PedalKind::space, { "GAIN: of the springs", "BLEND: more of one is less of the other, and neither ever goes away", "TONE: of the springs" }, { "REVERB: off cuts the tail" }, { { 6, 5, 6 }, { true } }, make<BlendVoice>,
          { "blend_panel_jpg", "blend_panel_jpg", { { 188, 266, "blend_knob_gain_jpg" }, { 291, 266, "blend_knob_blend_jpg" }, { 394, 266, "blend_knob_tone_jpg" } }, 82.0f, 80.0f,
            { { { 212, 462, 48, 48 }, "blend_wet_on_jpg", true } }, { { 196, 526, 80, 80 } },
            { { 500, 320, 48, 48 }, "blend_led_on_jpg", true }, { 476, 566 }, {}, {}, { 86, 0, 540, 700 } } },
        { "M0H4WK", "Fuzz and distortion at once", "DOD FX76 Punkifier", PedalKind::fuzz, { "PUNK: from the fuzz (0) to the distortion (10)", "SLAM: how hard the distortion is driven", "SPIKES: treble, cut or up to ten times more", "MENACE: how loud" }, {}, { { 5, 6, 5, 6 }, {} }, make<MohawkVoice>,
          { "hawk_panel_jpg", "hawk_panel_jpg", { { 145, 98, "hawk_knob_punk_jpg" }, { 235, 98, "hawk_knob_slam_jpg" }, { 325, 98, "hawk_knob_spikes_jpg" }, { 415, 98, "hawk_knob_menace_jpg" } }, 88.0f, 74.0f,
            {}, {}, { { 256, 298, 48, 48 }, "hawk_led_on_jpg", true }, { 280, 574 }, {}, {}, { 86, 0, 388, 700 }, {}, { 104, 432, 352, 212 } } },
        { "M0T0S13RR4", "Two metal distortions, 1983 and 1993", "Boss HM-3 and HM-2", PedalKind::drive, { "LEVEL", "COLOR MIX LOW: cut to boost", "COLOR MIX HIGH: cut to boost", "DIST" }, { "1983: the older circuit, germanium and a nasal saw" }, { { 5, 6, 6, 7 }, { false } }, make<ChainSawVoice>,
          { "saw_panel_jpg", "saw_panel_jpg", { { 161, 132, "saw_knob_jpg" }, { 240, 132, "saw_knob_jpg" }, { 320, 132, "saw_knob_jpg" }, { 399, 132, "saw_knob_jpg" } }, 72.0f, 66.0f,
            { { { 244, 204, 72, 32 }, "saw_old_jpg", true } }, { { 210, 204, 140, 32 } },
            { { 260, 43, 40, 30 }, "saw_led_on_jpg", true }, { 280, 572 }, {}, {}, { 86, 0, 388, 700 }, {}, { 122, 494, 316, 160 } } },
        { "CH0F3R", "Real valve overdrive on 28 volts", "Chandler Tube Driver", PedalKind::drive, { "OUT LEVEL", "HI", "LO", "VALVE DRIVE: first the op-amp pushes the valve, past the middle both give in" }, {}, { { 6, 5, 6, 5 }, {} }, make<ChauffeurVoice>,
          { "chofer_panel_jpg", "chofer_panel_jpg", { { 148, 220, "chofer_knob_jpg" }, { 236, 220, "chofer_knob_jpg" }, { 324, 220, "chofer_knob_jpg" }, { 412, 220, "chofer_knob_jpg" } }, 72.0f, 66.0f, {}, {},
            { { 356, 154, 24, 24 }, "chofer_led_on_jpg", true }, { 280, 514 } } },
        { "M0ST0", "MOSFET distortion, three-band EQ", "Ibanez MT10 Mostortion", PedalKind::drive, { "DISTORTION", "BASS", "MIDDLE", "TREBLE", "LEVEL" }, {}, { { 5, 5, 6, 5, 5 }, {} }, make<MostoVoice>,
          { "mos_panel_jpg", "mos_panel_jpg", { { 180, 120, "mos_knob_jpg" }, { 180, 220, "mos_knob_jpg" }, { 280, 220, "mos_knob_jpg" }, { 380, 220, "mos_knob_jpg" }, { 380, 120, "mos_knob_jpg" } }, 72.0f, 66.0f,
            {}, {}, { { 258, 39, 44, 44 }, "mos_led_on_jpg", true }, { 330, 522 }, {}, {}, { 86, 0, 388, 700 }, {}, { 204, 364, 252, 316 } } },
        { "CR3M4LL3R4", "Filter that opens as you play, with valves", "Electro-Harmonix Tube Zipper", PedalKind::motion, { "RESONANCE", "FREQUENCY: the trimmer inside the original", "SENSITIVITY: how far your playing opens it", "MASTER VOL.", "DRIVE: a valve after the filter; at 0 it is not there", "INPUT GAIN: a valve before the filter; at 0 it is not there" },
          { "ENV: DOWN, it starts open and your playing closes it", "MODE: TRILL, the sweep trembles", "ATTACK: 2, only the pick opens it, and at once", "PASS: LOW keeps everything under the peak; BAND only what is around it" }, { { 6, 7, 6, 4.1f, 2, 2 }, {} }, make<ZipVoice>,
          { "zip_panel_jpg", "zip_panel_jpg", { { 174, 118, "zip_knob_jpg" }, { 280, 118, "zip_knob_jpg" }, { 386, 118, "zip_knob_jpg" }, { 174, 224, "zip_knob_jpg" }, { 280, 224, "zip_knob_jpg" }, { 386, 224, "zip_knob_jpg" } }, 80.0f, 72.0f,
            { { { 110, 490, 32, 50 }, "zip_down_jpg", true }, { { 166, 490, 32, 50 }, "zip_trill_jpg", true }, { { 222, 490, 32, 50 }, "zip_quick_jpg", true }, { { 278, 490, 32, 50 }, "zip_low_jpg", true } },
            { { 100, 468, 52, 94 }, { 156, 468, 52, 94 }, { 212, 468, 52, 94 }, { 268, 468, 52, 94 } },
            { { 72, 322, 416, 114 }, "zip_valves_on_jpg", true }, { 372, 610 }, {}, { { 336, 492, 116, 46 }, "zip_lights_jpg", 9 }, { 66, 0, 428, 700 } } },
        { "BR4GU3T4", "Envelope follower of 1977", "Electro-Harmonix Zipper", PedalKind::motion, { "RANGE: how far your playing opens it", "Q: how sharp the peak is", "TRIM: inside the original; where it rests and how high it goes" },
          { "ATTACK: 2, only the pick opens it, and at once", "LP keeps everything under the peak; BP only what is around it" }, { { 7, 7, 5 }, {} }, make<FlyVoice>,
          { "fly_panel_jpg", "fly_panel_jpg", { { 148, 156, "fly_knob_jpg" }, { 412, 156, "fly_knob_jpg" }, { 432, 508, "fly_trim_jpg", 0.0f, 44.0f } }, 98.0f, 88.0f,
            { { { 236, 128, 88, 56 }, "fly_quick_jpg", true }, { { 248, 72, 64, 28 }, "fly_low_jpg", true } }, { { 216, 110, 128, 92 }, { 216, 66, 128, 40 } },
            { { 258, 398, 44, 44 }, "fly_led_on_jpg", true }, { 280, 508 }, {}, {}, { 44, 0, 472, 700 } } },
        { "D3SC4LZ0", "Phaser with one knob and a bare foot", "Univox Micro Fazer", PedalKind::motion, { "RATE: from one sweep in five seconds to seven in one", "BIAS: the trimmer inside the original. Low, the sweep stays dark and rests; high, it stays bright" }, {}, { { 3, 5 }, {} }, make<BarefootVoice>,
          { "sole_panel_jpg", "sole_panel_jpg", { { 442, 212, "sole_rate_jpg", 0.0f, 0.0f, { 412, 160, 60, 104 } }, { 374, 612, "sole_trim_jpg" } }, 44.0f, 44.0f, {}, {},
            {}, { 262, 528 }, {}, { { 116, 340, 214, 306 }, "sole_glow_jpg", 8 }, { 80, 0, 408, 700 } } },
        { "T0RN4D0", "Volume, surf, tornado, wah and siren", "Shin-Ei ME-7", PedalKind::motion, { "PEDAL: heel to toe. Toe down is loudest, and for the wah and the tornado the low end", "SELECTOR: volume, surf, tornado, wah", "SIREN: how loud", "SURF - TORNADO: how loud" }, { "SIREN: a click winds it up, another lets it die away" },
          { { 5, 10, 3, 6 }, {} }, make<TornadoVoice>,
          { "weather_panel_jpg", "weather_panel_jpg", { { 231, 383, "weather_treadle_jpg", 0.0f, 0.0f, { 112, 122, 238, 522 } }, { 407, 210, "weather_knob_mode_jpg" }, { 407, 346, "weather_knob_siren_jpg" }, { 407, 466, "weather_knob_noise_jpg" } }, 64.0f, 58.0f,
            { { { 254, 34, 60, 60 }, "weather_siren_on_jpg", true } }, { { 244, 24, 80, 90 } },
            { { 384, 38, 52, 52 }, "weather_led_on_jpg", true }, { 150, 64 }, {}, {}, { 70, 0, 428, 700 } } },
        { "0V3J4 N3GR4", "Two-voice fuzz and treble booster", "Roland AF-100 Bee Baa", PedalKind::fuzz, { "SUSTAIN: how much fuzz; even at 0 there is some", "TONE", "VOLUME: of the fuzz; it also holds the booster back a little", "LEVEL: of the treble booster" },
          { "TONE SELECT: SCOOP, the middle taken out; FULL has it all", "TREBLE BOOSTER: instead of the fuzz" }, { { 7, 6, 5.8f, 5 }, {} }, make<BlackSheepVoice>,
          { "sheep_panel_jpg", "sheep_panel_jpg", { { 98, 146, "sheep_knob_jpg" }, { 218, 146, "sheep_knob_jpg" }, { 338, 146, "sheep_knob_jpg" }, { 462, 146, "sheep_knob_jpg" } }, 108.0f, 104.0f,
            { { { 155, 450, 30, 30 }, "sheep_scoop_jpg", true }, { { 331, 457, 30, 30 }, "sheep_booster_jpg", true } }, { { 70, 350, 92, 128 }, { 230, 350, 100, 144 } },
            { { 369, 348, 30, 30 }, "sheep_on_jpg", true }, { 446, 413 }, {}, {}, { 0, 0, 560, 700 } } },
        { "TR3S F4S3S", "Phaser with three keys and three deep notches", "Maestro PS-1 Phase Shifter", PedalKind::motion, { "VARIABLE SPEED: at 0 the keys alone say how fast; at 10 it is as fast as FAST", "DEPTH: a trimmer inside the original, how far the notches travel; at 0 they stand still", "BIAS: the other trimmer, where they travel, low or high" },
          { "MEDIUM PHASE: one sweep a second. The speed glides there", "FAST PHASE: six and a half a second, and shallower" }, { { 0, 5, 5 }, {} }, make<TriPhaseVoice>,
          { "phase_panel_jpg", "phase_panel_jpg", { { 142, 162, "phase_speed_jpg", 0.0f, 88.0f }, { 106, 316, "phase_trim_jpg", 0.0f, 44.0f }, { 178, 316, "phase_trim_jpg", 0.0f, 44.0f } }, 88.0f, 76.0f,
            { { { 336, 128, 104, 216 }, "phase_medium_jpg", true }, { { 454, 128, 104, 216 }, "phase_fast_jpg", true } }, { { 344, 136, 88, 200 }, { 462, 136, 88, 200 } },
            { { 218, 128, 104, 216 }, "phase_slow_jpg", true }, { 270, 236 }, {}, { { 89, 445, 462, 56 }, "phase_window_jpg", 48 }, { 30, 0, 580, 700 }, {}, { 226, 136, 88, 200 } } },
        { "T0RR1J4", "Fuzz with the octave above", "Danelectro French Toast", PedalKind::fuzz, { "LEVEL", "DIST: how much fuzz; even at 0 there is some", "EQ: dark to bright, with the middle taken out half way" },
          { "OCTAVE: up, the note an octave higher; clearest with one note at a time, past the 7th fret" }, { { 6.6f, 7, 5 }, { true } }, make<FrenchToastVoice>,
          { "toast_panel_jpg", "toast_panel_jpg", { { 196, 88, "toast_knob_jpg" }, { 257, 118, "toast_knob_jpg" }, { 374, 90, "toast_knob_jpg" } }, 72.0f, 60.0f,
            { { { 290, 86, 76, 84 }, "toast_octave_jpg", true } }, { { 296, 86, 46, 80 } },
            { { 250, 190, 60, 64 }, "toast_on_jpg", true }, { 280, 520 }, {}, {}, { 50, 0, 460, 700 } } },
        { "L4 QU3R1D4", "Flanger, and a comb that stands still", "EHX Deluxe Electric Mistress", PedalKind::motion, { "COLOR: how much of it goes round again; at 10 it is just short of a howl", "RANGE: how far the sweep goes. With FILTER MATRIX, the place where the comb stays", "RATE: from one sweep in 22 seconds to eleven in one" },
          { "FILTER MATRIX: the sweep stops and you place the comb with RANGE" }, { { 5, 7, 3 }, {} }, make<MistressVoice>,
          { "lover_panel_jpg", "lover_panel_jpg", { { 518, 246, "lover_color_jpg" }, { 518, 372, "lover_range_jpg" }, { 518, 498, "lover_rate_jpg" } }, 92.0f, 84.0f,
            { { { 474, 122, 90, 36 }, "lover_matrix_jpg", true } }, { { 470, 116, 98, 48 } },
            {}, { 118, 528 }, {}, { { 266, 488, 80, 80 }, "lover_glow_jpg", 8 }, { 12, 0, 616, 700 } } },
        { "H0GU3R4", "An electric guitar turned acoustic", "Boss AC-2 Acoustic Simulator", PedalKind::dynamics, { "LEVEL", "BODY: the wood, three resonances of the box", "TOP: the strings. More air is less pick", "MODE: standard, jumbo, enhance, piezo" }, {}, { { 3.9f, 5, 5, 0 }, {} }, make<BonfireVoice>,
          { "fire_panel_jpg", "fire_panel_jpg", { { 161, 142, "fire_knob_jpg" }, { 240, 142, "fire_knob_jpg" }, { 320, 142, "fire_knob_jpg" }, { 399, 142, "fire_knob_mode_jpg" } }, 72.0f, 66.0f, {}, {},
            { { 260, 46, 40, 34 }, "fire_led_on_jpg", true }, { 280, 572 }, {}, {}, { 86, 0, 388, 700 }, {}, { 122, 494, 316, 160 } } },
        { "CU4C", "Envelope filter with a lamp, 1972", "Mu-Tron III", PedalKind::motion, { "PEAK: how sharp it is", "GAIN: how far your playing opens it, and how loud", "SWEEP: the lamp, inside the original; how high it goes", "LEVEL: the original has none" },
          { "MODE: LP, everything under the peak", "MODE: HP, everything over the peak", "RANGE: HIGH", "DRIVE: DOWN, it starts open and your playing closes it" }, { { 6, 7, 3, 3.6f }, {} }, make<QuackVoice>,
          { "quack_panel_jpg", "quack_panel_jpg", { { 186, 220, "quack_knob_jpg" }, { 186, 338, "quack_knob_jpg" }, { 140, 546, "quack_trim_jpg", 0.0f, 44.0f }, { 420, 546, "quack_trim_jpg", 0.0f, 44.0f } }, 86.0f, 84.0f,
            { { { 140, 62, 92, 90 }, "quack_lp_jpg", true }, { { 140, 62, 92, 90 }, "quack_hp_jpg", true }, { { 326, 176, 90, 42 }, "quack_high_jpg", true }, { { 326, 250, 90, 42 }, "quack_down_jpg", true } },
            { { 134, 44, 34, 108 }, { 204, 44, 34, 108 }, { 280, 176, 182, 42 }, { 266, 250, 196, 42 } }, { { 326, 324, 90, 42 }, "quack_on_jpg", true }, { 280, 576 }, { { 0, "MODE: BP, only what is around the peak", { 168, 44, 36, 108 } } },
            { { 340, 40, 108, 92 }, "quack_bill_jpg", 9 }, { 66, 0, 428, 700 } } },
        { "Z4P4T34D0", "Fuzz and wah of the seventies", "Roland AD-50 Double Beat", PedalKind::fuzz, { "PEDAL: heel to toe", "SUSTAIN: from fuzzy to very fuzzy", "OUT LEVEL: of the fuzz; 10 is the drawing, and very loud", "TOUCH: your playing pushes the pedal down" },
          { "FUZZ: out, the guitar goes by it", "WAH: the original's is under the toe of the treadle", "TONE: round, hardly an edge", "TONE: only the edges" }, { { 4, 7, 5, 0 }, { true, true, false, false } }, make<DoubleBeatVoice>,
          { "beat_panel_jpg", "beat_panel_jpg", { { 199, 322, "beat_treadle_jpg", 0.0f, 0.0f, { 56, 6, 286, 632 } }, { 419, 164, "beat_knob_jpg" }, { 419, 263, "beat_knob_jpg" }, { 391, 474, "beat_touch_jpg", 0.0f, 36.0f } }, 74.0f, 70.0f,
            { { { 441, 538, 28, 28 }, "beat_fuzz_on_jpg", true }, { { 435, 428, 28, 28 }, "beat_wah_on_jpg", true }, { { 383, 345, 72, 62 }, "beat_sine_jpg", true }, { { 383, 345, 72, 62 }, "beat_spikes_jpg", true } },
            { { 372, 526, 100, 98 }, { 424, 426, 50, 80 }, { 368, 324, 34, 82 }, { 436, 324, 34, 82 } }, {}, {}, { { 2, "TONE: everything the fuzz makes", { 402, 324, 34, 82 } } }, {}, { 40, 0, 482, 700 } } },
        { "M4R34", "Phaser that comes and goes like the tide", "Korg PHS-1", PedalKind::motion, { "INTENSITY: how far the sweep goes; at 0 it stands still", "SPEED: from one sweep in eight seconds to ten in one", "TRIM: the trimmer inside the original, where the sweep rests: low is dark, high is bright" }, {}, { { 7, 3.5f, 5 }, {} }, make<TideVoice>,
          { "tide_panel_jpg", "tide_panel_jpg", { { 197, 170, "tide_main_jpg" }, { 363, 170, "tide_speed_jpg" }, { 280, 282, "tide_trim_jpg", 0.0f, 44.0f } }, 110.0f, 100.0f, {}, {},
            { { 400, 350, 40, 40 }, "tide_led_on_jpg", true }, { 280, 512 }, {}, { { 116, 426, 328, 192 }, "tide_glow_jpg", 8 }, { 86, 0, 388, 700 }, {}, { 199, 406, 162, 256 } } },
        { "G3M3L0S", "Two choruses that take turns, one is a flanger", "Ibanez PC10 Dual Chorus", PedalKind::motion, { "A SPEED", "A WIDTH", "B SPEED: from half a minute a sweep to one in under a second", "B WIDTH: at 10 it sweeps all there is and D-TIME does nothing", "B FLANGE: how much goes round again", "B D-TIME: from one thousandth of a second to fifteen" },
          { "A: chorus", "B: the slow one, with FLANGE and D-TIME", "A/B: the pedal goes from one to the other" }, { { 4, 6, 5, 6, 3, 5 }, { true } }, make<TwinsVoice>,
          { "twin_panel_jpg", "twin_panel_jpg", { { 159, 122, "twin_knob_jpg" }, { 159, 222, "twin_knob_jpg" }, { 280, 122, "twin_knob_jpg" }, { 280, 222, "twin_knob_jpg" }, { 401, 122, "twin_knob_jpg" }, { 401, 222, "twin_knob_jpg" } }, 72.0f, 66.0f,
            { { { 242, 36, 76, 26 }, "twin_slide_a_jpg", true }, { { 242, 36, 76, 26 }, "twin_slide_b_jpg", true } }, { { 228, 32, 40, 32 }, { 292, 32, 40, 32 }, { 204, 364, 252, 316 } },
            { { 192, 28, 40, 40 }, "twin_lamp_a_jpg", true }, { 330, 522 }, { { 0, "A/B: the pedal goes from one to the other", { 268, 32, 24, 32 } } }, {}, { 86, 0, 388, 700 }, {}, { 204, 364, 252, 316 }, { 2, { 328, 28, 40, 40 }, "twin_lamp_b_jpg" } } },
        { "C4MP30N", "Dark echo out of a chip, 20 to 300 ms", "Ibanez CD10 Delay Champ", PedalKind::space, { "TIME: 20 to 300 ms", "REPEAT: from about 9 on it runs away by itself", "LEVEL: how loud the echo" }, { "DRY OUT: a lead in this jack takes the straight sound away, only the echo is left" }, { { 6, 4.5f, 6 }, {} }, make<ChampionVoice>,
          { "champ_panel_jpg", "champ_panel_jpg", { { 166, 140, "champ_knob_jpg" }, { 280, 140, "champ_knob_jpg" }, { 394, 140, "champ_knob_jpg" } }, 80.0f, 74.0f,
            { { { 258, 0, 44, 26 }, "champ_plug_jpg", true } }, { { 238, 0, 84, 46 } }, { { 258, 46, 44, 44 }, "champ_led_on_jpg", true }, { 330, 522 }, {}, {}, { 86, 0, 388, 700 }, {}, { 204, 364, 252, 316 } } },
        { "S3RM0N", "Compressor that holds every note", "Electro-Harmonix Soul Preacher", PedalKind::dynamics, { "VOL", "SUSTAIN: how soft a note is still brought up" }, { "ATTACK: FAST, squashes it all and roughens it", "ATTACK: SLOW, the pick gets through and the note breathes", "TIGHT: half the bass" },
          { { 4.2f, 5 }, {} }, make<SermonVoice>,
          { "sermon_panel_jpg", "sermon_panel_jpg", { { 200, 146, "sermon_knob_jpg" }, { 360, 146, "sermon_knob_jpg" } }, 120.0f, 104.0f,
            { { { 244, 226, 92, 100 }, "sermon_fast_jpg", true }, { { 244, 226, 92, 100 }, "sermon_slow_jpg", true }, { { 330, 454, 92, 110 }, "sermon_tight_jpg", true } }, { { 256, 226, 112, 32 }, { 256, 278, 112, 32 }, { 338, 438, 72, 132 } },
            { { 162, 480, 48, 48 }, "sermon_led_on_jpg", true }, { 280, 504 }, { { 0, "ATTACK: MED, the drawing's", { 256, 258, 112, 20 } } } } },
    };
    return p;
}
