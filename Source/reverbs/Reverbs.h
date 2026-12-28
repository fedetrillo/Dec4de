#pragma once
// Reverbs.h - the reverbs of the suite, all behind one face. To add one that has springs:
//   1. its circuit in Source/dsp, shaped like BlendSprings.h: Params (with `double dry = 1.0`, how much of the straight sound gets out),
//      prepare, reset, set, process (volts in, volts out) and springs(), which gives its SpringTank
//   2. here: a class like SurfMachine, a line at the END of Model, modelNames(), modelNotes() and makeMachines() (sessions store the order), and kindOf()
//   3. ReverbSuiteProcessor.cpp: its parameters in addMachineParameters(), what they are at rest in neutral (model) and its presets
//   4. ReverbFaces.cpp: its front, a BoxFace of 1320 x 540 points (pictures at 2x), and its pictures in CMakeLists.txt (ReverbSuiteImg)
// PRE-DELAY, TENSION, DECAY, SEND, KICK, DRY, MONO / STEREO and WIDTH come with the suite. It is a stereo plugin: every preset is in STEREO.
// One without springs goes straight on Machine (as RoomMachine) and is of another Kind: the strip under its front has no SPRINGS.
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/BlendSprings.h"
#include "../dsp/RainbowSprings.h"
#include "../dsp/StageSprings.h"
#include "../dsp/SuitcaseReverb.h"
#include "../dsp/FarfisaSprings.h"
#include "../dsp/CeramicSprings.h"
#include "../dsp/SurfReverb.h"
#include "../dsp/SuproSprings.h"
#include "../dsp/PioneerSprings.h"
#include "../dsp/TailReverb.h"
#include "../dsp/ChipReverb.h"
#include "../dsp/FogReverb.h"
#include "../dsp/BucketReverb.h"
#include "../dsp/SlamReverb.h"
#include "../dsp/BrickReverb.h"
#include "../dsp/PlateReverb.h"
#include "../dsp/TiledChamber.h"
#include "../vintageroom/VrEngine.h"

namespace reverbs
{
using State = juce::AudioProcessorValueTreeState;

enum Model
{
    room,
    surf,
    suitcase,
    kicker,
    faro,
    neptune,
    breaker,
    jolt,
    rainbow,
    fan,
    lizard,
    cathedral,
    fog,
    well,
    slam,
    abyss,
    sheet,
    baths,
    kModels
};
inline const juce::StringArray& modelNames()
{
    static const juce::StringArray n {
        "V1NT4GE R00M",
        "S0L1D SURF",
        "M4L3T4",
        "SPR1NG K1CK",
        "F4R0",
        "N3PTUN0",
        "R0MP30L4S",
        "CH1SP4",
        "4RC0 1R1S",
        "4B4N1C0",
        "L4G4RT1J4",
        "C4T3DR4L",
        "N13BL4",
        "P0Z0",
        "P0RT4Z0",
        "4B1SM0",
        "PL4NCH4",
        "B4LN34R10",
    };
    return n;
}
inline const juce::StringArray& modelNotes()
{
    static const juce::StringArray n {
        "a speaker in a room, two mics and a tape machine's preamp",
        "ten transistors that push a current into the springs",
        "two valves in a box with a handle",
        "a stage reverb from a magazine, to play and to hit",
        "the grey box of an Italian organ, germanium and a lever",
        "three valves, one knob, and springs held by ceramic",
        "the valve box of the surf records, between the guitar and the amplifier",
        "two valves of 1961 in grey cloth, and a pedal that lets the tail ring",
        "a hi-fi reverb in walnut, with a rainbow and a spring for each side",
        "a walnut box from Japan with a fan of light",
        "two echo chips, one knob, and a tail that goes on after you cut it",
        "a digital rack of one chip, with eight programs",
        "four echo chips that feed one another",
        "an analogue unit of the eighties: one chip, 3328 buckets and six ways out",
        "two valves in brown enamel, driven springs, and a gate that slams the door on them",
        "a sealed module of three echo chips, with a loop round it that need not end",
        "two square metres of steel hanging in a studio's cellar",
        "a tiled bathroom, an echo chamber and a swimming pool, with a loudspeaker and two microphones",
    };
    return n;
}

enum class Kind { rooms, valves, transistors, digital, plates, kKinds };
inline const char* kindName (Kind k) { static const char* n[] { "ROOMS", "SPRINGS, WITH VALVES", "SPRINGS, WITH TRANSISTORS", "CHIPS", "PLATES" }; return n[(int) k]; }
inline Kind kindOf (int m)
{
    static const Kind k[kModels] {
        Kind::rooms,
        Kind::transistors,
        Kind::valves,
        Kind::transistors,
        Kind::transistors,
        Kind::valves,
        Kind::valves,
        Kind::valves,
        Kind::transistors,
        Kind::transistors,
        Kind::digital,
        Kind::digital,
        Kind::digital,
        Kind::digital,
        Kind::valves,
        Kind::digital,
        Kind::plates,
        Kind::rooms,
    };
    return k[m];
}
inline bool hasSprings (int m) { return kindOf (m) == Kind::valves || kindOf (m) == Kind::transistors; }      // the suite's SPRINGS column
inline bool hasOutput (int m) { return m != room; }                                                           // the suite's DRY, STEREO and WIDTH; the room has its own
inline bool hasTail (int m) { return m == lizard; }                                                            // THE TAIL: what we added to the machine of echo chips
inline bool hasChip (int m) { return m == cathedral; }                                                         // THE CHIP: what we added to the digital rack
inline bool hasPlate (int m) { return m == sheet; }                                                             // THE PLATE: the wait before the coil, the second coil, and the knock
inline bool hasFog (int m) { return m == fog; }                                                                 // THE CHIPS: the wait before the four echo chips
inline bool hasBuckets (int m) { return m == well; }                                                           // THE BUCKETS: what we added to the bucket-brigade unit
inline bool hasModule (int m) { return m == abyss; }                                                            // THE MODULE: what we added round the sealed module
inline bool hasTiles (int m) { return m == baths; }                                                             // THE WATER AND THE WALLS: what we added to the tiled chamber
inline const std::vector<int>& menuOrder()
{
    static const std::vector<int> v = [] { std::vector<int> o; for (int k = 0; k < (int) Kind::kKinds; ++k) for (int m = 0; m < kModels; ++m) if ((int) kindOf (m) == k) o.push_back (m); return o; }();
    return v;
}

// what the machines with springs share, read every 32 samples
struct Common
{
    bool stereo = false, best = false;                  // stereo: two units side by side, whose tanks are not quite the same
    double original = 1.0;                              // the straight sound through the machine's own circuit
    double preDelay = 0.0, tension = 0.5, decay = 0.5;  // seconds; 0..1, the middle is the tank as it is
    double send = 1.0;                                  // what goes into the springs: 0 and only the tail is left
};

// TENSION and DECAY for a SpringTank: how long its springs are, and how much comes back
inline double slackOf (const Common& c) { return 1.25 - 0.4 * c.tension - 0.2 * c.tension * c.tension; }
inline double longer (const Common& c) { const double d = c.decay; return d < 0.5 ? 0.3 + 1.4 * d : 1.0 + 0.28 * (d - 0.5); }

// a parameter that glides to where it was put
struct Glide
{
    std::atomic<float>* p = nullptr; double top = 10.0, v = 0.0;
    void bind (State& s, const char* id, double full = 10.0) { p = s.getRawParameterValue (id); top = full; }
    double want() const { return p->load() / top; }
    double go (double c) { v += (want() - v) * c; return v; }     // c = 1: jump
};

class Machine
{
public:
    static constexpr int kChunk = 32;
    virtual ~Machine() = default;
    virtual void prepare (double fs, int maxBlock, const Common&) = 0;
    virtual void reset (const Common&) = 0;                       // quick enough for the audio thread
    virtual void process (float* left, float* right, int n, const Common&) = 0;      // in place, n up to kChunk; +-1 = full scale
    virtual int latency() const = 0;
    virtual double reduction() const { return 0.0; }              // dB its compressor is taking off, if it has one
    virtual void kick (double /*strength*/) {}
    virtual double swinging() const { return 0.0; }               // where the coils are, about -1..1; without coils, how loud the tail is, 0..1
    virtual double open() const { return 1.0; }                   // of a machine with a gate: 0 shut, 1 open
};

// a circuit with a spring tank at twice the sample rate, once or, in stereo, twice
template <class Circuit>
class SpringMachine : public Machine
{
public:
    void prepare (double fs, int, const Common& c) override
    {
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) 2, fs < 80000.0 ? 1 : 0, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        os->initProcessing ((size_t) kChunk);
        for (int k = 0; k < 2; ++k)
        {
            auto& e = unit[k]; aim (c, k); e.prepare (fs * (double) os->getOversamplingFactor()); e.springs().weight (kickWeight());
            if (k == 1) e.springs().twin();
            e.reset();
        }
    }
    void reset (const Common& c) override { os->reset(); for (int k = 0; k < 2; ++k) { aim (c, k); unit[k].reset(); } }
    void process (float* left, float* right, int n, const Common& c) override
    {
        for (int k = 0; k < (c.stereo ? 2 : 1); ++k) aim (c, k);
        if (! c.stereo) for (int i = 0; i < n; ++i) left[i] = right[i] = 0.5f * (left[i] + right[i]);
        float* x[2] { left, right }; juce::dsp::AudioBlock<float> block (x, 2, (size_t) n); auto up = os->processSamplesUp (block);
        float *a = up.getChannelPointer (0), *b = up.getChannelPointer (1); const int m = (int) up.getNumSamples(); const double out = makeUp();
        for (int i = 0; i < m; ++i) { a[i] = (float) (out * unit[0].process (0.5 * a[i])); b[i] = c.stereo ? (float) (out * unit[1].process (0.5 * b[i])) : a[i]; }      // 0 dBFS = 0.5 V
        os->processSamplesDown (block);
    }
    int latency() const override { return os ? (int) std::round (os->getLatencyInSamples()) : 0; }
    void kick (double strength) override { for (auto& e : unit) e.springs().kick (strength); }
    double swinging() const override { return const_cast<Circuit&> (unit[0]).springs().swinging(); }
protected:
    virtual typename Circuit::Params params (const Common&) const = 0;
    virtual double makeUp() const = 0;                            // about as loud as it went in
    virtual double kickWeight() const { return 1.0; }
    // where the springs are put: a slack one is long and slow. The second unit's are 3.5 % longer
    virtual void stretch (Circuit& e, const Common& c, double other)
    {
        e.springs().slack (other * slackOf (c)); e.springs().ring (longer (c));
    }
    Circuit unit[2];
private:
    void aim (const Common& c, int k)
    {
        auto& e = unit[k]; e.set (params (c)); stretch (e, c, k == 0 ? 1.0 : 1.035); e.springs().wait (c.preDelay); e.springs().feed (c.send);
    }
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
};

class RoomMachine : public Machine
{
public:
    RoomMachine (State& s) : engine (s, "vr_") {}
    void prepare (double fs, int maxBlock, const Common&) override { engine.prepare (fs, maxBlock); }
    void reset (const Common&) override { engine.reset(); }
    void process (float* left, float* right, int n, const Common& c) override { engine.process (left, right, n, c.best); }
    int latency() const override { return engine.latency(); }
    VrEngine engine;
};

class SurfMachine : public SpringMachine<decade::BlendSprings>
{
public:
    explicit SurfMachine (State& s) { gain = s.getRawParameterValue ("sf_gain"); blend = s.getRawParameterValue ("sf_blend"); tone = s.getRawParameterValue ("sf_tone"); reverb = s.getRawParameterValue ("sf_reverb"); }
protected:
    decade::BlendSprings::Params params (const Common& c) const override { return { gain->load() * 0.1, blend->load() * 0.1, tone->load() * 0.1, reverb->load() < 0.5f, c.original }; }
    double makeUp() const override { return 2.0; }
    double kickWeight() const override { return 9.0; }
private:
    std::atomic<float> *gain, *blend, *tone, *reverb;
};

class SuitcaseMachine : public SpringMachine<decade::SuitcaseReverb>
{
public:
    explicit SuitcaseMachine (State& s) { normal = s.getRawParameterValue ("ma_normal"); intensity = s.getRawParameterValue ("ma_intensity"); dwell = s.getRawParameterValue ("ma_dwell"); reverb = s.getRawParameterValue ("ma_reverb"); mike = s.getRawParameterValue ("ma_mike"); }
protected:
    decade::SuitcaseReverb::Params params (const Common& c) const override { return { normal->load() * 0.1 * c.original, intensity->load() * 0.1, dwell->load() * 0.1, reverb->load() > 0.5f, mike->load() > 0.5f }; }
    double makeUp() const override { return 1.35; }
    double kickWeight() const override { return 270.0; }          // its tank gives some thirty times more signal
private:
    std::atomic<float> *normal, *intensity, *dwell, *reverb, *mike;
};

class KickerMachine : public SpringMachine<decade::StageSprings>
{
public:
    explicit KickerMachine (State& s) { direct = s.getRawParameterValue ("ki_direct"); reverb = s.getRawParameterValue ("ki_reverb"); dwell = s.getRawParameterValue ("ki_dwell"); old = s.getRawParameterValue ("ki_old"); kill = s.getRawParameterValue ("ki_kill"); }
protected:
    decade::StageSprings::Params params (const Common& c) const override { return { direct->load() * 0.1, reverb->load() * 0.1, dwell->load() * 0.1, c.tension, 0.0, old->load() > 0.5f, kill->load() > 0.5f, c.original }; }
    double makeUp() const override { return 2.0; }
    void stretch (decade::StageSprings& e, const Common& c, double other) override { e.other = other; e.longer = longer (c); }      // it has a TENSION of its own
private:
    std::atomic<float> *direct, *reverb, *dwell, *old, *kill;
};

class FaroMachine : public SpringMachine<decade::FarfisaSprings>
{
public:
    explicit FaroMachine (State& s) { volume = s.getRawParameterValue ("fa_volume"); bass = s.getRawParameterValue ("fa_bass"); treble = s.getRawParameterValue ("fa_treble"); reverb = s.getRawParameterValue ("fa_reverb"); lock = s.getRawParameterValue ("fa_lock"); }
protected:
    decade::FarfisaSprings::Params params (const Common& c) const override { return { volume->load() * 0.1, bass->load() * 0.1, treble->load() * 0.1, reverb->load() * 0.1, c.original, lock->load() > 0.5f, 0.5 }; }      // an organ gave it 60 mV: full scale is a quarter of a volt here
    double makeUp() const override { return 1.0; }
    double kickWeight() const override { return 15.0; }
    void stretch (decade::FarfisaSprings& e, const Common& c, double other) override { SpringMachine::stretch (e, c, other); if (lock->load() > 0.5f) e.springs().ring (0.3); }      // held springs do not ring
private:
    std::atomic<float> *volume, *bass, *treble, *reverb, *lock;
};

class NeptuneMachine : public SpringMachine<decade::CeramicSprings>
{
public:
    explicit NeptuneMachine (State& s) { reverb = s.getRawParameterValue ("ne_reverb"); strong = s.getRawParameterValue ("ne_strong"); foot = s.getRawParameterValue ("ne_foot"); }
protected:
    decade::CeramicSprings::Params params (const Common& c) const override { return { reverb->load() * 0.1, c.original, foot->load() > 0.5f, strong->load() > 0.5f }; }
    double makeUp() const override { return 1.7; }
    double kickWeight() const override { return 70.0; }           // what its far block hears is small
private:
    std::atomic<float> *reverb, *strong, *foot;
};

class BreakerMachine : public SpringMachine<decade::SurfReverb>
{
public:
    explicit BreakerMachine (State& s) { dwell = s.getRawParameterValue ("fu_dwell"); mixer = s.getRawParameterValue ("fu_mixer"); tone = s.getRawParameterValue ("fu_tone"); reverb = s.getRawParameterValue ("fu_reverb"); }
protected:
    decade::SurfReverb::Params params (const Common& c) const override { return { dwell->load() * 0.1, mixer->load() * 0.1, tone->load() * 0.1, c.original, reverb->load() < 0.5f }; }
    double makeUp() const override { return 2.0; }
    double kickWeight() const override { return 220.0; }         // its tank gives millivolts
private:
    std::atomic<float> *dwell, *mixer, *tone, *reverb;
};

class JoltMachine : public SpringMachine<decade::SuproSprings>
{
public:
    explicit JoltMachine (State& s) { intensity = s.getRawParameterValue ("sr_intensity"); range = s.getRawParameterValue ("sr_range"); reverb = s.getRawParameterValue ("sr_reverb"); }
protected:
    decade::SuproSprings::Params params (const Common& c) const override { return { intensity->load() * 0.1, c.original, (int) range->load(), reverb->load() > 0.5f }; }
    double makeUp() const override { return 2.6; }
    double kickWeight() const override { return 480.0; }
private:
    std::atomic<float> *intensity, *range, *reverb;
};

// stereo as it was built: the straight sound of each side apart, one tank, and a spring for each side
class RainbowMachine : public Machine
{
public:
    explicit RainbowMachine (State& s) { time = s.getRawParameterValue ("ri_time"); mode = s.getRawParameterValue ("ri_mode"); tape = s.getRawParameterValue ("ri_tape"); }
    void prepare (double fs, int, const Common& c) override
    {
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) 2, fs < 80000.0 ? 1 : 0, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        os->initProcessing ((size_t) kChunk); const double rate = fs * (double) os->getOversamplingFactor(); turn = 1.0 - std::exp (-1.0 / (0.005 * rate));
        aim (c); unit.prepare (rate); for (int k = 0; k < 2; ++k) unit.springs (k).weight (kKick); reset (c);
    }
    void reset (const Common& c) override { os->reset(); aim (c); unit.reset(); straight = off() ? 1.0 : 0.0; }
    void process (float* left, float* right, int n, const Common& c) override
    {
        aim (c); const double to = off() ? 1.0 : 0.0;
        if (! c.stereo) for (int i = 0; i < n; ++i) left[i] = right[i] = 0.5f * (left[i] + right[i]);
        float* x[2] { left, right }; juce::dsp::AudioBlock<float> block (x, 2, (size_t) n); auto up = os->processSamplesUp (block);
        float *a = up.getChannelPointer (0), *b = up.getChannelPointer (1); const int m = (int) up.getNumSamples();
        for (int i = 0; i < m; ++i)
        {
            double l = a[i], r = b[i]; unit.process (l, r, ! c.stereo); straight += turn * (to - straight);      // 0 dBFS = 1 V: it is made for line levels
            a[i] = (float) (l * kMakeUp + straight * (c.original * a[i] - l * kMakeUp)); b[i] = (float) (r * kMakeUp + straight * (c.original * b[i] - r * kMakeUp));
        }
        os->processSamplesDown (block);
    }
    int latency() const override { return os ? (int) std::round (os->getLatencyInSamples()) : 0; }
    void kick (double strength) override { for (int k = 0; k < 2; ++k) unit.springs (k).kick (strength); }
    double swinging() const override { return const_cast<decade::RainbowSprings&> (unit).springs (0).swinging(); }
private:
    static constexpr double kMakeUp = 0.625, kKick = 6.0;
    bool off() const { return juce::roundToInt (mode->load()) == 1; }          // OFF: the input goes straight to the output
    void aim (const Common& c)
    {
        const bool record = juce::roundToInt (mode->load()) == 2;              // RECORD: only the springs
        unit.set ({ time->load() * 0.1, record ? 0.0 : c.original, (decade::RainbowSprings::Path) juce::jlimit (0, 4, juce::roundToInt (tape->load())) }); unit.ring (longer (c));
        for (int k = 0; k < 2; ++k) { auto& s = unit.springs (k); s.slack (slackOf (c)); s.wait (c.preDelay); s.feed (c.send); }
    }
    decade::RainbowSprings unit; std::atomic<float> *time, *mode, *tape; double straight = 0.0, turn = 0.01;
    std::unique_ptr<juce::dsp::Oversampling<float>> os;
};

class FanMachine : public SpringMachine<decade::PioneerSprings>
{
public:
    explicit FanMachine (State& s) { time = s.getRawParameterValue ("pi_time"); mode = s.getRawParameterValue ("pi_mode"); two = s.getRawParameterValue ("pi_two"); unit[1].share (&unit[0]); }
    void process (float* left, float* right, int n, const Common& c) override { unit[0].pair (c.stereo); SpringMachine::process (left, right, n, c); }
protected:
    decade::PioneerSprings::Params params (const Common& c) const override { return { time->load() * 0.1, mode->load() < 0.5f, two->load() < 0.5f, c.original }; }
    double makeUp() const override { return 1.16; }
    double kickWeight() const override { return 2.0; }
    void stretch (decade::PioneerSprings& e, const Common& c, double other) override { SpringMachine::stretch (e, c, 0.85 * other); }      // a shorter tank than the others'
private:
    std::atomic<float> *time, *mode, *two;
};

// two echo chips; no springs, so it shares only PRE-DELAY, DECAY and the outputs
class LizardMachine : public Machine
{
public:
    explicit LizardMachine (State& s) { mix.bind (s, "lt_mix"); size.bind (s, "lt_size"); tone.bind (s, "lt_tone"); wobble.bind (s, "lt_wobble"); foot = s.getRawParameterValue ("lt_foot"); }
    void prepare (double fs, int, const Common& c) override
    {
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) 2, fs < 80000.0 ? 1 : 0, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        os->initProcessing ((size_t) kChunk); unit[1].twin(); for (auto& u : unit) { u.set (params (c)); u.prepare (fs * (double) os->getOversamplingFactor()); }
    }
    void reset (const Common& c) override { os->reset(); for (auto& u : unit) { u.set (params (c)); u.reset(); } }
    void process (float* left, float* right, int n, const Common& c) override
    {
        for (int k = 0; k < (c.stereo ? 2 : 1); ++k) unit[k].set (params (c));
        if (! c.stereo) for (int i = 0; i < n; ++i) left[i] = right[i] = 0.5f * (left[i] + right[i]);
        float* x[2] { left, right }; juce::dsp::AudioBlock<float> block (x, 2, (size_t) n); auto up = os->processSamplesUp (block);
        float *a = up.getChannelPointer (0), *b = up.getChannelPointer (1); const int m = (int) up.getNumSamples();
        for (int i = 0; i < m; ++i) { a[i] = (float) (2.0 * unit[0].process (0.5 * a[i])); b[i] = c.stereo ? (float) (2.0 * unit[1].process (0.5 * b[i])) : a[i]; }      // 0 dBFS = 0.5 V
        os->processSamplesDown (block);
    }
    int latency() const override { return os ? (int) std::round (os->getLatencyInSamples()) : 0; }
    double swinging() const override { return juce::jlimit (0.0, 1.0, 1.0 + 0.5 * std::log10 (std::max (1.0e-6, unit[0].tail() / 0.35))); }      // the last 40 dB
private:
    decade::TailReverb::Params params (const Common& c) const
    {
        return { mix.want(), c.original, size.want(), c.decay, tone.want(), wobble.want(), c.preDelay, foot->load() > 0.5f && c.send > 0.5 };
    }
    Glide mix, size, tone, wobble; std::atomic<float>* foot; decade::TailReverb unit[2]; std::unique_ptr<juce::dsp::Oversampling<float>> os;
};

// what a rack would have patched into the return of the reverb: a low cut, a high cut and a compressor of one knob, the same for both sides
class Return
{
public:
    void bind (State& s, const char* lowId, const char* highId, const char* compId) { low = s.getRawParameterValue (lowId); high = s.getRawParameterValue (highId); comp.bind (s, compId); }
    void prepare (double rate) { fs = rate; attack = 1.0 - std::exp (-1.0 / (0.006 * fs)); release = 1.0 - std::exp (-1.0 / (0.22 * fs)); mean = 1.0 - std::exp (-1.0 / (0.004 * fs)); soft = 1.0 - std::exp (-1.0 / (0.02 * fs)); reset(); }
    void reset() { for (auto& f : side) f = {}; power = down = 0.0; lowHz = low->load(); highHz = high->load(); lowIn = lowHz > 20.5; highIn = highHz < 19500.0; comp.go (1.0); }
    void tune()      // once a block
    {
        const double k = 0.25; lowHz += k * (low->load() - lowHz); highHz += k * (high->load() - highHz); gl = std::tan (3.141592653589793 * lowHz / fs); gh = std::tan (3.141592653589793 * std::min (highHz, 0.45 * fs) / fs); toLow = low->load() > 20.5f; toHigh = high->load() < 19500.0f;
    }
    void process (double& l, double& r)
    {
        lowIn += soft * (toLow - lowIn); highIn += soft * (toHigh - highIn); double* x[] { &l, &r };
        for (int c = 0; c < 2; ++c)
        {
            Side& f = side[c]; if (lowIn > 1.0e-6) *x[c] += lowIn * (pass (f.low, gl, *x[c], true) - *x[c]);
            if (highIn > 1.0e-6) *x[c] += highIn * (pass (f.high, gh, *x[c], false) - *x[c]);
        }
        const double k = comp.go (soft); power += mean * (std::max (l * l, r * r) - power); if (k < 1.0e-4) { down = 0.0; return; }
        // the more of it, the lower the threshold and the harder the ratio; what it takes from a loud reverb it gives back to all of it
        const double over = 10.0 * std::log10 (power + 1.0e-12) - (-14.0 - 20.0 * k), slope = 1.0 - 1.0 / (2.0 + 3.0 * k), knee = 8.0, in = std::min (1.0, 10.0 * k);
        const double want = in * slope * (over <= -0.5 * knee ? 0.0 : over >= 0.5 * knee ? over : (over + 0.5 * knee) * (over + 0.5 * knee) / (2.0 * knee));
        down += (want > down ? attack : release) * (want - down); const double g = std::pow (10.0, 0.05 * (in * slope * 0.6 * 20.0 * k - down)); l *= g; r *= g;
    }
    double reduction() const { return down; }      // dB
private:
    struct Two { double a = 0, b = 0; }; struct Side { Two low, high; };
    static double pass (Two& s, double g, double x, bool above) { static constexpr double k = 1.4142135623730951; const double hp = (x - (g + k) * s.a - s.b) / (1.0 + g * (g + k)), bp = g * hp + s.a, lp = g * bp + s.b; s.a = g * hp + bp; s.b = g * bp + lp; return above ? hp : lp; }
    std::atomic<float> *low = nullptr, *high = nullptr; Glide comp; Side side[2]; double fs = 48000, attack = 1, release = 1, mean = 1, soft = 1, power = 0, down = 0, lowHz = 20, highHz = 20000, lowIn = 0, highIn = 0, toLow = 0, toHigh = 0, gl = 0, gh = 1;
};

// one chip with a converter for each side: it is stereo by itself. The straight sound goes round it
class CathedralMachine : public Machine
{
public:
    explicit CathedralMachine (State& s)
    {
        a.bind (s, "ca_a"); b.bind (s, "ca_b"); knobC.bind (s, "ca_c"); mix.bind (s, "ca_mix"); clock.bind (s, "ca_clock"); swirl.bind (s, "ca_swirl");
        program = s.getRawParameterValue ("ca_prog"); effect = s.getRawParameterValue ("ca_effect"); hold = s.getRawParameterValue ("ca_hold"); back.bind (s, "ca_low", "ca_high", "ca_comp");
    }
    void prepare (double fs, int, const Common& c) override { glide = 1.0 - std::exp (-1.0 / (0.02 * fs)); chip.set (params (c)); chip.prepare (fs); back.prepare (fs); reset (c); }
    void reset (const Common& c) override { chip.set (params (c)); chip.reset(); back.reset(); mix.go (1.0); through = c.original; }
    void process (float* left, float* right, int n, const Common& c) override
    {
        chip.set (params (c)); back.tune();
        for (int i = 0; i < n; ++i)
        {
            if (! c.stereo) left[i] = right[i] = 0.5f * (left[i] + right[i]);
            const double m = mix.go (glide), dry = std::min (1.0, 2.0 - 2.0 * m), wet = std::min (1.0, 2.0 * m); through += glide * (c.original - through);      // both whole in the middle
            double l = left[i], r = right[i]; chip.process (l, r); if (! c.stereo) l = r = 0.5 * (l + r); back.process (l, r);
            left[i] = (float) (through * dry * left[i] + wet * l); right[i] = (float) (through * dry * right[i] + wet * r);
        }
        clipping = chip.clipping();
    }
    int latency() const override { return 0; }
    double reduction() const override { return back.reduction(); }
    double swinging() const override { return clipping ? 1.0 : 0.0; }          // the CLIP lamp
private:
    decade::ChipReverb::Params params (const Common& c) const
    {
        return { juce::roundToInt (program->load()), a.want(), b.want(), knobC.want(), clock.want(), swirl.want(), c.preDelay, effect->load() > 0.5f, hold->load() > 0.5f };
    }
    Glide a, b, knobC, mix, clock, swirl; std::atomic<float> *program, *effect, *hold; decade::ChipReverb chip; Return back; double glide = 1.0, through = 1.0; bool clipping = false;
};

// four echo chips for each side. The straight sound goes round them
class FogMachine : public Machine
{
public:
    explicit FogMachine (State& s)
    {
        size.bind (s, "ni_size"); time.bind (s, "ni_time"); tone.bind (s, "ni_tone"); speed.bind (s, "ni_speed"); depth.bind (s, "ni_depth"); mix.bind (s, "ni_mix"); bloom = s.getRawParameterValue ("ni_bloom"); sway = s.getRawParameterValue ("ni_sway"); foot = s.getRawParameterValue ("ni_foot");
    }
    void prepare (double fs, int, const Common& c) override
    {
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) 2, fs < 80000.0 ? 1 : 0, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true); os->initProcessing ((size_t) kChunk);
        rate = fs * (double) os->getOversamplingFactor(); glide = 1.0 - std::exp (-1.0 / (0.02 * rate)); unit[1].twin(); for (auto& u : unit) { u.set (params (c)); u.prepare (rate); } mix.go (1.0); through = c.original;
    }
    void reset (const Common& c) override { os->reset(); for (auto& u : unit) { u.set (params (c)); u.reset(); } mix.go (1.0); through = c.original; }
    void process (float* left, float* right, int n, const Common& c) override
    {
        for (int k = 0; k < (c.stereo ? 2 : 1); ++k) unit[k].set (params (c));
        if (! c.stereo) for (int i = 0; i < n; ++i) left[i] = right[i] = 0.5f * (left[i] + right[i]);
        float* x[2] { left, right }; juce::dsp::AudioBlock<float> block (x, 2, (size_t) n); auto up = os->processSamplesUp (block);
        float *a = up.getChannelPointer (0), *b = up.getChannelPointer (1); const int m = (int) up.getNumSamples();
        for (int i = 0; i < m; ++i)
        {
            const double k = mix.go (glide), dry = std::min (1.0, 2.0 - 2.0 * k), wet = 3.2 * std::min (1.0, 2.0 * k); through += glide * (c.original - through);      // both whole in the middle; 0 dBFS = 0.5 V
            a[i] = (float) (through * dry * a[i] + wet * unit[0].process (0.5 * a[i])); b[i] = c.stereo ? (float) (through * dry * b[i] + wet * unit[1].process (0.5 * b[i])) : a[i];
        }
        os->processSamplesDown (block);
    }
    int latency() const override { return os ? (int) std::round (os->getLatencyInSamples()) : 0; }
    double swinging() const override { return juce::jlimit (0.0, 1.0, 1.0 + 0.5 * std::log10 (std::max (1.0e-6, std::max (unit[0].tail(), unit[1].tail()) / 0.5))); }      // the last 40 dB
private:
    decade::FogReverb::Params params (const Common& c) const { return { size.want(), time.want(), tone.want(), speed.want(), sway->load() > 0.5f ? depth.want() : 0.0, c.preDelay, bloom->load() > 0.5f, foot->load() > 0.5f }; }
    Glide size, time, tone, speed, depth, mix; std::atomic<float> *bloom, *foot, *sway; decade::FogReverb unit[2]; std::unique_ptr<juce::dsp::Oversampling<float>> os; double rate = 96000, glide = 1.0, through = 1.0;
};

// one bucket-brigade chip with six outputs; no springs, so it shares only PRE-DELAY and the outputs
class WellMachine : public Machine
{
public:
    explicit WellMachine (State& s) { reverb.bind (s, "we_reverb"); feedback.bind (s, "we_decay"); delay.bind (s, "we_delay"); size.bind (s, "we_size"); tone.bind (s, "we_tone"); drift.bind (s, "we_drift"); hiss.bind (s, "we_hiss"); }
    void prepare (double fs, int, const Common& c) override
    {
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) 2, fs < 80000.0 ? 1 : 0, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        os->initProcessing ((size_t) kChunk); unit[1].twin(); for (auto& u : unit) { u.set (params (c)); u.prepare (fs * (double) os->getOversamplingFactor()); }
    }
    void reset (const Common& c) override { os->reset(); for (auto& u : unit) { u.set (params (c)); u.reset(); } }
    void process (float* left, float* right, int n, const Common& c) override
    {
        for (int k = 0; k < (c.stereo ? 2 : 1); ++k) unit[k].set (params (c));
        if (! c.stereo) for (int i = 0; i < n; ++i) left[i] = right[i] = 0.5f * (left[i] + right[i]);
        float* x[2] { left, right }; juce::dsp::AudioBlock<float> block (x, 2, (size_t) n); auto up = os->processSamplesUp (block);
        float *a = up.getChannelPointer (0), *b = up.getChannelPointer (1); const int m = (int) up.getNumSamples();
        for (int i = 0; i < m; ++i) { a[i] = (float) (2.0 * unit[0].process (0.5 * a[i])); b[i] = c.stereo ? (float) (2.0 * unit[1].process (0.5 * b[i])) : a[i]; }      // 0 dBFS = 0.5 V
        os->processSamplesDown (block);
        for (int t = 0; t < decade::BucketReverb::kTaps; ++t) { double v = unit[0].level (t); if (c.stereo) v = std::max (v, unit[1].level (t)); level[(size_t) t].store ((float) v); }
        clock.store ((float) unit[0].clockNow());
    }
    int latency() const override { return os ? (int) std::round (os->getLatencyInSamples()) : 0; }
    double swinging() const override { return juce::jmin (1.0, (double) level[5].load()); }
    std::array<std::atomic<float>, decade::BucketReverb::kTaps> level {}; std::atomic<float> clock { 0 };      // for its window: volts at the six outputs, Hz
private:
    decade::BucketReverb::Params params (const Common& c) const
    {
        return { reverb.want(), feedback.want(), delay.want(), c.original, size.want(), tone.want(), drift.want(), hiss.want(), c.preDelay };
    }
    Glide reverb, feedback, delay, size, tone, drift, hiss; decade::BucketReverb unit[2]; std::unique_ptr<juce::dsp::Oversampling<float>> os;
};

// two units side by side share the first one's gate, so the two sides are cut together
class SlamMachine : public SpringMachine<decade::SlamReverb>
{
public:
    explicit SlamMachine (State& s)
    {
        dwell = s.getRawParameterValue ("lm_dwell"); mix = s.getRawParameterValue ("lm_mix"); saturation = s.getRawParameterValue ("lm_sat"); gate = s.getRawParameterValue ("lm_gate");
        threshold = s.getRawParameterValue ("lm_thresh"); hold = s.getRawParameterValue ("lm_hold"); release = s.getRawParameterValue ("lm_release"); unit[1].follow (&unit[0]);
    }
    void kick (double strength) override { SpringMachine::kick (strength); unit[0].knockOpen(); }      // whoever hits the box wants to hear it
    double open() const override { return unit[0].open(); }
    static double thresholdDb (double v) { return -60.0 + 5.0 * v; }      // the knobs' marks: dBFS at the input, seconds, seconds
    static double holdTime (double v) { return 0.02 * std::pow (75.0, 0.1 * v); }
    static double releaseTime (double v) { return 0.004 * std::pow (200.0, 0.1 * v); }
protected:
    decade::SlamReverb::Params params (const Common& c) const override
    {
        return { dwell->load() * 0.1, mix->load() * 0.1, saturation->load() * 0.1, gate->load() > 0.5f, 0.5 * std::pow (10.0, 0.05 * thresholdDb (threshold->load())), holdTime (hold->load()), releaseTime (release->load()), c.original, false, c.preDelay + 0.033 * kShort * slackOf (c) };
    }
    double makeUp() const override { return 3.6; }
    double kickWeight() const override { return 170.0; }
    void stretch (decade::SlamReverb& e, const Common& c, double other) override { SpringMachine::stretch (e, c, kShort * other); }      // a nine-inch tank
private:
    static constexpr double kShort = 0.82; std::atomic<float> *dwell, *mix, *saturation, *gate, *threshold, *hold, *release;
};

// a sealed module of three echo chips for each side, with a loop round the outside. The straight sound goes through its MIX and VOLUME
class AbyssMachine : public Machine
{
public:
    explicit AbyssMachine (State& s)
    {
        mix.bind (s, "bk_mix"); damp.bind (s, "bk_damp"); loop.bind (s, "bk_decay"); volume.bind (s, "bk_volume"); size.bind (s, "bk_size"); drift.bind (s, "bk_drift"); lows.bind (s, "bk_lows");
        endless = s.getRawParameterValue ("bk_endless"); foot = s.getRawParameterValue ("bk_foot"); fall = s.getRawParameterValue ("bk_fall");
    }
    void prepare (double fs, int, const Common& c) override
    {
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) 2, fs < 80000.0 ? 1 : 0, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        os->initProcessing ((size_t) kChunk); unit[1].twin(); for (auto& u : unit) { u.set (params (c)); u.prepare (fs * (double) os->getOversamplingFactor()); }
    }
    void reset (const Common& c) override { os->reset(); for (auto& u : unit) { u.set (params (c)); u.reset(); } }
    void process (float* left, float* right, int n, const Common& c) override
    {
        for (int k = 0; k < (c.stereo ? 2 : 1); ++k) unit[k].set (params (c));
        if (! c.stereo) for (int i = 0; i < n; ++i) left[i] = right[i] = 0.5f * (left[i] + right[i]);
        float* x[2] { left, right }; juce::dsp::AudioBlock<float> block (x, 2, (size_t) n); auto up = os->processSamplesUp (block);
        float *a = up.getChannelPointer (0), *b = up.getChannelPointer (1); const int m = (int) up.getNumSamples();
        for (int i = 0; i < m; ++i) { a[i] = (float) (2.0 * unit[0].process (0.5 * a[i])); b[i] = c.stereo ? (float) (2.0 * unit[1].process (0.5 * b[i])) : a[i]; }      // 0 dBFS = 0.5 V
        os->processSamplesDown (block);
    }
    int latency() const override { return os ? (int) std::round (os->getLatencyInSamples()) : 0; }
    double swinging() const override { return juce::jlimit (0.0, 1.0, 1.0 + 0.5 * std::log10 (std::max (1.0e-6, unit[0].tail() / 0.35))); }      // the last 40 dB
private:
    decade::BrickReverb::Params params (const Common& c) const
    {
        return { mix.want(), volume.want(), damp.want(), loop.want(), c.original, size.want(), drift.want(), lows.want(), c.preDelay, endless->load() > 0.5f, foot->load() > 0.5f, fall->load() > 0.5f };
    }
    Glide mix, damp, loop, volume, size, drift, lows; std::atomic<float> *endless, *foot, *fall; decade::BrickReverb unit[2]; std::unique_ptr<juce::dsp::Oversampling<float>> os;
};

// a sheet of steel: one coil takes both sides, two pickups give two. The straight sound goes round it
class SheetMachine : public Machine
{
public:
    explicit SheetMachine (State& s)
    {
        time.bind (s, "pl_time"); mix.bind (s, "pl_mix"); bass = s.getRawParameterValue ("pl_bass"); hold = s.getRawParameterValue ("pl_comp"); coils = s.getRawParameterValue ("pl_coils");
    }
    void prepare (double fs, int, const Common& c) override { glide = 1.0 - std::exp (-1.0 / (0.02 * fs)); plate.set (params (c)); plate.prepare (fs); reset (c); }
    void reset (const Common& c) override { plate.set (params (c)); plate.reset(); mix.go (1.0); through = c.original; feed = c.send; }
    void process (float* left, float* right, int n, const Common& c) override
    {
        plate.set (params (c));
        for (int i = 0; i < n; ++i)
        {
            if (! c.stereo) left[i] = right[i] = 0.5f * (left[i] + right[i]);
            const double m = mix.go (glide), dry = std::min (1.0, 2.0 - 2.0 * m), wet = std::min (1.0, 2.0 * m); through += glide * (c.original - through); feed += glide * (c.send - feed);      // both whole in the middle
            double l = feed * left[i], r = feed * right[i]; plate.process (l, r); if (! c.stereo) l = r = 0.7071 * (l + r);
            left[i] = (float) (through * dry * left[i] + wet * l); right[i] = (float) (through * dry * right[i] + wet * r);
        }
    }
    int latency() const override { return 0; }
    void kick (double strength) override { plate.knock (strength); }
    double swinging() const override { return juce::jlimit (0.0, 1.0, 1.0 + 0.5 * std::log10 (std::max (1.0e-6, plate.tail() / 0.3))); }      // the last 40 dB
private:
    decade::PlateReverb::Params params (const Common& c) const { return { time.want(), juce::roundToInt (bass->load()), c.preDelay, coils->load() > 0.5f, hold->load() > 0.5f }; }
    Glide time, mix; std::atomic<float> *bass, *hold, *coils; decade::PlateReverb plate; double glide = 1.0, through = 1.0, feed = 1.0;
};

// a tiled room with two loudspeakers and two microphones: stereo by itself. The straight sound goes round it
class BathsMachine : public Machine
{
public:
    explicit BathsMachine (State& s)
    {
        room = s.getRawParameterValue ("az_room"); const char* ids[kKnobs] { "az_send", "az_bass", "az_top", "az_mics", "az_steam", "az_tiles", "az_ripple" }; for (int i = 0; i < kKnobs; ++i) knob[i].bind (s, ids[i]); mix.bind (s, "az_mix");
    }
    void prepare (double fs, int, const Common& c) override
    {
        os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) 2, fs < 80000.0 ? 1 : 0, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true); os->initProcessing ((size_t) kChunk);
        rate = fs * (double) os->getOversamplingFactor(); glide = 1.0 - std::exp (-1.0 / (0.02 * rate)); unit.set (params (c, 1.0)); unit.prepare (rate); mix.go (1.0); through = c.original;
    }
    void reset (const Common& c) override { os->reset(); unit.set (params (c, 1.0)); unit.reset(); mix.go (1.0); through = c.original; }
    void process (float* left, float* right, int n, const Common& c) override
    {
        if (! c.stereo) for (int i = 0; i < n; ++i) left[i] = right[i] = 0.5f * (left[i] + right[i]);
        float* x[2] { left, right }; juce::dsp::AudioBlock<float> block (x, 2, (size_t) n); auto up = os->processSamplesUp (block);
        float *a = up.getChannelPointer (0), *b = up.getChannelPointer (1), l[2 * kChunk], r[2 * kChunk]; const int m = (int) up.getNumSamples();
        unit.set (params (c, 1.0 - std::exp (-m / (0.04 * rate)))); std::copy_n (a, m, l); std::copy_n (b, m, r); unit.process (l, r, m);
        for (int i = 0; i < m; ++i)
        {
            const double k = mix.go (glide), dry = std::min (1.0, 2.0 - 2.0 * k), wet = std::min (1.0, 2.0 * k); through += glide * (c.original - through);      // both whole in the middle
            const float mono = 0.5f * (l[i] + r[i]); a[i] = (float) (through * dry * a[i] + wet * (c.stereo ? l[i] : mono)); b[i] = c.stereo ? (float) (through * dry * b[i] + wet * r[i]) : a[i];
        }
        os->processSamplesDown (block);
    }
    int latency() const override { return os ? (int) std::round (os->getLatencyInSamples()) : 0; }
    double swinging() const override { return juce::jlimit (0.0, 1.0, 1.0 + 0.5 * std::log10 (std::max (1.0e-6, unit.ringing() / 0.3))); }      // the last 40 dB
private:
    static constexpr int kKnobs = 7;
    decade::TiledChamber::Params params (const Common& c, double g)
    {
        double v[kKnobs]; for (int i = 0; i < kKnobs; ++i) { v[i] = knob[i].go (g); if (std::abs (v[i] - knob[i].want()) < 1.0e-4) v[i] = knob[i].v = knob[i].want(); }      // at rest nothing is worked out again
        return { juce::roundToInt (room->load()), v[0], v[1], v[2], v[3], v[5], v[4], v[6], c.decay, c.preDelay };
    }
    std::atomic<float>* room; Glide knob[kKnobs], mix; decade::TiledChamber unit; std::unique_ptr<juce::dsp::Oversampling<float>> os; double rate = 96000, glide = 1.0, through = 1.0;
};

inline std::array<std::unique_ptr<Machine>, kModels> makeMachines (State& s)
{
    return {
        std::make_unique<RoomMachine> (s),
        std::make_unique<SurfMachine> (s),
        std::make_unique<SuitcaseMachine> (s),
        std::make_unique<KickerMachine> (s),
        std::make_unique<FaroMachine> (s),
        std::make_unique<NeptuneMachine> (s),
        std::make_unique<BreakerMachine> (s),
        std::make_unique<JoltMachine> (s),
        std::make_unique<RainbowMachine> (s),
        std::make_unique<FanMachine> (s),
        std::make_unique<LizardMachine> (s),
        std::make_unique<CathedralMachine> (s),
        std::make_unique<FogMachine> (s),
        std::make_unique<WellMachine> (s),
        std::make_unique<SlamMachine> (s),
        std::make_unique<AbyssMachine> (s),
        std::make_unique<SheetMachine> (s),
        std::make_unique<BathsMachine> (s),
    };
}
void addMachineParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>&);
} // namespace reverbs
