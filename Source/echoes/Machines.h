#pragma once
// Machines.h - the echoes of ZURR4 3CH0, all behind one face. To add one: a class here, its parameters in
// addMachineParameters(), its front in EchoFaces, its presets in EchoSuiteProcessor.cpp and a line at the END of
// the model list and of makeMachines() (the order is stored in sessions).
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/EchoMini.h"
#include "../dsp/EchoSuper.h"
#include "../dsp/EchoNg4.h"
#include "../dsp/EcoBaby.h"
#include "../dsp/OilCan.h"
#include "../dsp/SlapBack.h"
#include "../dsp/DiscEcho.h"
#include "../dsp/Meazzi.h"
#include "../dsp/SwissEcho.h"
#include "../dsp/Sireko.h"
#include "../echomini/EchoWidgets.h"

namespace echoes
{
using State = juce::AudioProcessorValueTreeState;

enum Model { mini, super62, ng4, baby, oilcan, slapback, disc, swiss, siren, milano, duette, kModels };
inline const juce::StringArray& modelNames() { static const juce::StringArray n { "3CH0 M1N1", "SUP3R 62", "NG4", "3C0 B4BY", "01L C4N", "SL4P B4CK", "G1R4 D1SC0", "4LP3N 3CH0", "S1R3N4", "M1L4N0", "DU3T0 II" }; return n; }
inline const juce::StringArray& modelNotes() { static const juce::StringArray n { "transistors, sliding record head", "valves, 3 + 2 heads, magic band", "gold valve echo, a level for each head", "Spanish valve echo, one head that moves", "a wet disc in a can of oil", "one echo out of a chip", "Italian valve echo on a magnetic disc", "Swiss valve echo, three heads write and two read", "four transistors and a box of loose tape", "Italian valve echo, six heads under four keys", "Californian valve echo, two wipers on a drum of oil" }; return n; }

// The menus go by kind of echo; the numbers above stay as they are, they are what sessions store.
enum class Kind { valveTape, transistorTape, disc, oil, chip };
inline const char* kindName (Kind k) { static const char* n[] { "TAPE, WITH VALVES", "TAPE, WITH TRANSISTORS", "MAGNETIC DISC", "OIL CAN", "CHIP" }; return n[(int) k]; }
inline Kind kindOf (int model) { return model == mini || model == siren ? Kind::transistorTape : model == disc ? Kind::disc : model == oilcan || model == duette ? Kind::oil : model == slapback ? Kind::chip : Kind::valveTape; }
inline const std::vector<int>& menuOrder()
{
    static const std::vector<int> v = [] { std::vector<int> o; for (int k = 0; k <= (int) Kind::chip; ++k) for (int m = 0; m < kModels; ++m) if ((int) kindOf (m) == k) o.push_back (m); return o; }();
    return v;
}

// what every machine shares, read once per block
struct Common
{
    bool motor = true, send = true, sync = false, longTape = false, power = true;
    int output = 0;                       // 0 mono, 1 stereo, 2 ping-pong (the Mini alone)
    double syncMs = 375.0;                // the division at the host's tempo
    double wow = 0.0, wear = 0.0, hiss = 0.0, original = 1.0; bool magnetic = false;     // magnetic: which model of the tape. original: through the machine's own preamp
};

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
    virtual ~Machine() = default;
    virtual void prepare (double fs, const Common&) = 0;
    virtual void reset (const Common&) = 0;                       // quick enough for the audio thread
    virtual void set (const Common&, double glide) = 0;           // every 32 samples
    virtual void process (const double (&a)[2], const double (&b)[2], double (&out)[2]) = 0;      // input I, input II; +-1 = full scale
    virtual double recordLevel() const = 0;                       // 1 = as much as the tape should get
    double times[6] {};                                           // ms of each head that sounds, 0 = not in use
};

class MiniMachine : public Machine
{
public:
    explicit MiniMachine (State& s)
    {
        vol1.bind (s, "mi_vol1"); vol2.bind (s, "mi_vol2"); tone.bind (s, "mi_tone"); strength.bind (s, "mi_strength"); duration.bind (s, "mi_duration"); echoTone.bind (s, "mi_echotone");
        time = s.getRawParameterValue ("mi_time");
    }
    void prepare (double fs, const Common& c) override { set (c, 1.0); e.prepare (fs); }
    void reset (const Common& c) override { set (c, 1.0); e.reset(); }
    void set (const Common& c, double g) override
    {
        decade::EchoMini::Params p;
        p.vol1 = vol1.go (g); p.vol2 = vol2.go (g); p.tone = tone.go (g); p.strength = strength.go (g); p.duration = duration.go (g); p.echoTone = echoTone.go (g);
        p.timeMs = c.sync ? c.syncMs : time->load() * (c.longTape ? echotime::kLong : 1.0f);
        p.motor = c.motor; p.hall = c.send; p.output = c.output; p.dry = c.original; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.magnetic = c.magnetic;
        times[0] = p.timeMs; e.set (p);
    }
    void process (const double (&a)[2], const double (&b)[2], double (&o)[2]) override
    {
        const double x[2] { a[0] * 0.5, a[1] * 0.5 }, y[2] { b[0] * 0.5, b[1] * 0.5 };        // 0 dBFS = 0.5 V, as in the 3CH0 M1N1
        e.process (x, y, o); o[0] *= 0.25; o[1] *= 0.25;
    }
    double recordLevel() const override { return e.recordLevel(); }
private:
    decade::EchoMini e;
    Glide vol1, vol2, tone, strength, duration, echoTone; std::atomic<float>* time;
};

class SuperMachine : public Machine
{
public:
    explicit SuperMachine (State& s)
    {
        vol1.bind (s, "su_vol1", 12.0); tone1.bind (s, "su_tone1", 12.0); vol2.bind (s, "su_vol2", 12.0); tone2.bind (s, "su_tone2", 12.0); original.bind (s, "su_original", 12.0);
        hall[0].bind (s, "su_rev12", 12.0); hall[1].bind (s, "su_rev34", 12.0); hall[2].bind (s, "su_rev56", 12.0);
        strength.bind (s, "su_strength"); duration.bind (s, "su_duration"); echoTone.bind (s, "su_echotone");
        for (int k = 0; k < 3; ++k) key[k] = s.getRawParameterValue ("su_echo" + juce::String (k + 1));
        reverb = s.getRawParameterValue ("su_reverb"); presto = s.getRawParameterValue ("su_speed");
    }
    void prepare (double fs, const Common& c) override { set (c, 1.0); e.prepare (fs); }
    void reset (const Common& c) override { set (c, 1.0); e.reset(); }
    void set (const Common& c, double g) override
    {
        using E = decade::EchoSuper; E::Params p;
        p.volume = vol1.go (g); p.tone = tone1.go (g); p.volume2 = vol2.go (g); if (p.volume2 < 1.0e-3) p.volume2 = 0.0; p.tone2 = tone2.go (g);
        p.strength = strength.go (g); p.duration = duration.go (g); p.echoTone = echoTone.go (g);
        for (int k = 0; k < 3; ++k) { p.head[k] = key[k]->load() > 0.5f; p.hall[k] = hall[k].go (g); }
        p.reverb = reverb->load() > 0.5f; p.presto = presto->load() > 0.5f;
        p.motor = c.motor; p.send = c.send; p.stereo = c.output > 0; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.magnetic = c.magnetic; p.dry = 2.0 * original.go (g) * c.original;    // 6 = the trimmer as it left the factory
        // SYNC moves the heads apart: the last echo of the keys that are down falls on the division
        int lastHead = 0; for (int k = 0; k < 3; ++k) if (p.head[k]) lastHead = k;
        const double cms = p.presto ? E::kFast : E::kSlow, longest = 1000.0 * ((p.reverb ? E::kPlayB : E::kPlayA) + E::kStep * (p.reverb ? 2 : lastHead)) / cms;
        p.stretch = c.sync ? c.syncMs / longest : c.longTape ? echotime::kLong : 1.0;
        for (int k = 0; k < 3; ++k) times[k] = p.reverb || p.head[k] ? E::echoMs (k, p.presto, p.stretch) : 0.0;
        if (p.reverb) { times[1] = 0.0; times[2] = longest * p.stretch; }
        e.set (p);
    }
    void process (const double (&a)[2], const double (&b)[2], double (&o)[2]) override
    {
        const double x[2] { a[0] * kIn, a[1] * kIn }, y[2] { b[0] * kIn, b[1] * kIn };
        e.process (x, y, o); o[0] *= kOut; o[1] *= kOut;
    }
    double recordLevel() const override { return e.recordLevel(); }
private:
    static constexpr double kIn = 0.12, kOut = 0.63;      // about as loud as it went in
    decade::EchoSuper e;
    Glide vol1, tone1, vol2, tone2, original, hall[3], strength, duration, echoTone;
    std::atomic<float> *key[3], *reverb, *presto;
};

class Ng4Machine : public Machine
{
public:
    explicit Ng4Machine (State& s)
    {
        for (int k = 0; k < 3; ++k) head[k].bind (s, k == 0 ? "ng_head1" : k == 1 ? "ng_head2" : "ng_head3");
        strength.bind (s, "ng_strength"); duration.bind (s, "ng_duration"); echoTone.bind (s, "ng_echotone"); speed = s.getRawParameterValue ("ng_speed");
    }
    void prepare (double fs, const Common& c) override { set (c, 1.0); e.prepare (fs); }
    void reset (const Common& c) override { set (c, 1.0); e.reset(); }
    void set (const Common& c, double g) override
    {
        using E = decade::EchoNg4; E::Params p;
        int lastHead = 0;
        for (int k = 0; k < 3; ++k) { p.head[k] = head[k].go (g) * (c.send ? 1.0 : 0.0); if (head[k].want() > 0.02) lastHead = k; }
        p.strength = strength.go (g); p.duration = duration.go (g); p.echoTone = echoTone.go (g);
        const int s = (int) speed->load(); p.echo = s > 0; p.fast = s != 1;
        p.motor = c.motor; p.stereo = c.output > 0; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.magnetic = c.magnetic; p.dry = c.original;
        p.stretch = c.sync ? c.syncMs / E::echoMs (lastHead, p.fast) : c.longTape ? echotime::kLong : 1.0;
        for (int k = 0; k < 3; ++k) times[k] = p.echo && head[k].want() > 0.02 ? E::echoMs (k, p.fast, p.stretch) : 0.0;
        e.set (p);
    }
    void process (const double (&a)[2], const double (&)[2], double (&o)[2]) override      // one input
    {
        const double x[2] { a[0] * kIn, a[1] * kIn };
        e.process (x, o); o[0] *= kOut; o[1] *= kOut;
    }
    double recordLevel() const override { return e.recordLevel(); }
private:
    static constexpr double kIn = 0.12, kOut = 0.4;
    decade::EchoNg4 e;
    Glide head[3], strength, duration, echoTone; std::atomic<float>* speed;
};

class BabyMachine : public Machine
{
public:
    explicit BabyMachine (State& s)
    {
        record.bind (s, "eb_record"); repeats.bind (s, "eb_repeats"); echo.bind (s, "eb_echo"); tone.bind (s, "eb_tone"); time = s.getRawParameterValue ("eb_time");
    }
    void prepare (double fs, const Common& c) override { set (c, 1.0); e.prepare (fs); }
    void reset (const Common& c) override { set (c, 1.0); e.reset(); }
    void set (const Common& c, double g) override
    {
        decade::EcoBaby::Params p;
        p.record = record.go (g); p.repeats = repeats.go (g); p.echo = echo.go (g); p.tone = tone.go (g);
        p.timeMs = c.sync ? c.syncMs : time->load() * (c.longTape ? echotime::kLong : 1.0f);
        p.motor = c.motor; p.pedal = c.send; p.stereo = c.output > 0; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.magnetic = c.magnetic; p.dry = c.original;
        times[0] = p.timeMs; e.set (p);
    }
    void process (const double (&a)[2], const double (&)[2], double (&o)[2]) override      // one input
    {
        const double x[2] { a[0] * kIn, a[1] * kIn };
        e.process (x, o); o[0] *= kOut; o[1] *= kOut;
    }
    double recordLevel() const override { return e.recordLevel(); }
private:
    static constexpr double kIn = 0.12, kOut = 0.14;
    decade::EcoBaby e;
    Glide record, repeats, echo, tone; std::atomic<float>* time;
};

// the pedal of ZURR4 P3D4LS at full size: here its disc has the suite's SYNC, LENGTH, MOTOR, SEND, WOW, WEAR and HISS
class OilMachine : public Machine
{
public:
    explicit OilMachine (State& s)
    {
        echo = s.getRawParameterValue ("oc_echo"); reverb = s.getRawParameterValue ("oc_reverb"); direct = s.getRawParameterValue ("oc_direct"); time = s.getRawParameterValue ("oc_time"); oil = s.getRawParameterValue ("oc_oil");
        key[0] = s.getRawParameterValue ("oc_long"); key[1] = s.getRawParameterValue ("oc_short"); finger = s.getRawParameterValue ("oc_finger");
    }
    void prepare (double fs, const Common& c) override { set (c, 1.0); for (auto& e : can) e.prepare (fs, 30.0); }
    void reset (const Common& c) override { set (c, 1.0); for (auto& e : can) e.reset(); }
    void set (const Common& c, double) override            // its pots glide by themselves
    {
        using O = decade::OilCan; O::Params p; O::Extra x; const bool shut[2] { key[0]->load() > 0.5f, key[1]->load() > 0.5f };
        p.echo = echo->load() * 0.1; p.reverb = reverb->load() * 0.1; p.direct = direct->load() * 0.1; p.time = time->load() * 0.1; p.oil = oil->load() * 0.1; p.heads[0] = shut[0]; p.heads[1] = shut[1];
        const double shorter = O::kShortMs / O::kLongMs;
        x.ms = c.sync ? c.syncMs / (shut[0] || ! shut[1] ? 1.0 : shorter) : O::timeMs (p.time) * (c.longTape ? echotime::kLong : 1.0f);      // SYNC: the last echo falls on the division
        x.finger = finger->load() > 0.5f; x.motor = c.motor; x.send = c.send; x.sway = 5.0 * c.wow; x.wear = c.wear; x.hiss = c.hiss; x.dry = c.original;
        times[0] = shut[1] ? x.ms * shorter : 0.0; times[1] = shut[0] ? x.ms : 0.0; two = c.output > 0;
        for (auto& e : can) e.set (p, x);
    }
    void process (const double (&a)[2], const double (&)[2], double (&o)[2]) override
    {
        o[0] = 1.4 * can[0].process (0.5 * a[0]); o[1] = two ? 1.4 * can[1].process (0.5 * a[1]) : o[0];
    }
    double recordLevel() const override { return 0.0; }
private:
    decade::OilCan can[2]; bool two = false;
    std::atomic<float> *echo, *reverb, *direct, *time, *oil, *key[2], *finger;
};

class SlapMachine : public Machine
{
public:
    explicit SlapMachine (State& s)
    {
        gain = s.getRawParameterValue ("sl_gain"); blend = s.getRawParameterValue ("sl_blend"); repeats = s.getRawParameterValue ("sl_repeats"); time = s.getRawParameterValue ("sl_time"); filter = s.getRawParameterValue ("sl_filter");
    }
    static double timeMs (int place) { return place == 0 ? 100.0 : place == 1 ? 65.0 : 45.0; }
    void prepare (double fs, const Common& c) override { set (c, 1.0); for (auto& e : chip) e.prepare (fs); }
    void reset (const Common& c) override { set (c, 1.0); for (auto& e : chip) e.reset(); }
    void set (const Common& c, double) override
    {
        decade::SlapBack::Params p; decade::SlapBack::Extra x;
        p.gain = gain->load() * 0.1; p.blend = blend->load() * 0.1; p.repeats = repeats->load() * 0.1; p.filter = filter->load() > 0.5f;
        p.ms = c.sync ? c.syncMs : timeMs ((int) time->load()) * (c.longTape ? echotime::kLong : 1.0f);
        x.run = c.motor; x.send = c.send; x.sway = c.wow; x.wear = c.wear; x.hiss = c.hiss; x.dry = c.original;
        times[0] = p.ms; two = c.output > 0; for (auto& e : chip) e.set (p, x);
    }
    void process (const double (&a)[2], const double (&)[2], double (&o)[2]) override
    {
        o[0] = 1.9 * chip[0].process (0.5 * a[0]); o[1] = two ? 1.9 * chip[1].process (0.5 * a[1]) : o[0];      // BLEND in the middle: as loud as it came in
    }
    double recordLevel() const override { return 0.0; }
private:
    decade::SlapBack chip[2]; bool two = false;
    std::atomic<float> *gain, *blend, *repeats, *time, *filter;
};

class DiscMachine : public Machine
{
public:
    explicit DiscMachine (State& s)
    {
        input.bind (s, "di_input"); length.bind (s, "di_length"); volume.bind (s, "di_volume"); treble.bind (s, "di_treble"); speed.bind (s, "di_speed");
        selector = s.getRawParameterValue ("di_selector"); finger = s.getRawParameterValue ("di_finger"); heads = s.getRawParameterValue ("di_switch");
    }
    void prepare (double fs, const Common& c) override { set (c, 1.0); e.prepare (fs); }
    void reset (const Common& c) override { set (c, 1.0); e.reset(); }
    void set (const Common& c, double g) override
    {
        using E = decade::DiscEcho; E::Params p; double longest = E::timeMs (0);
        p.input = input.go (g); p.length = length.go (g); p.volume = volume.go (g); p.treble = treble.go (g); p.selector = (int) selector->load(); p.heads = (int) heads->load(); p.finger = finger->load() > 0.5f;
        for (int k = 0; k < 4; ++k) if (E::heard (p.selector, p.heads, k)) longest = E::timeMs (k);
        const double way = std::pow (2.0, 1.0 - 2.0 * speed.go (g));
        p.stretch = c.sync ? c.syncMs / longest : way * (c.longTape ? echotime::kLong : 1.0f);      // SYNC: the last echo falls on the division
        p.motor = c.motor; p.send = c.send; p.stereo = c.output > 0; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.magnetic = c.magnetic; p.dry = c.original;
        for (int k = 0; k < 4; ++k) times[k] = E::heard (p.selector, p.heads, k) ? E::timeMs (k) * p.stretch : 0.0;
        e.set (p);
    }
    void process (const double (&a)[2], const double (&)[2], double (&o)[2]) override
    {
        const double x[2] { a[0] * kIn, a[1] * kIn }; e.process (x, o); o[0] *= kOut; o[1] *= kOut;
    }
    double recordLevel() const override { return e.recordLevel(); }
private:
    static constexpr double kIn = 0.1, kOut = 9.7;
    decade::DiscEcho e; Glide input, length, volume, treble, speed; std::atomic<float> *selector, *heads, *finger;
};

class SwissMachine : public Machine
{
public:
    explicit SwissMachine (State& s)
    {
        modulation.bind (s, "sw_modulation"); strength.bind (s, "sw_strength"); duration.bind (s, "sw_duration"); tone.bind (s, "sw_tone"); speed.bind (s, "sw_speed");
        static const char* ids[4] { "sw_echo1", "sw_echo2", "sw_echo3", "sw_headb" }; for (int k = 0; k < 4; ++k) key[k] = s.getRawParameterValue (ids[k]);
    }
    void prepare (double fs, const Common& c) override { set (c, 1.0); e.prepare (fs); }
    void reset (const Common& c) override { set (c, 1.0); e.reset(); }
    void set (const Common& c, double g) override
    {
        using E = decade::SwissEcho; E::Params p; double longest = 0.0; const bool b = p.playB = key[3]->load() > 0.5f;
        for (int k = 0; k < 3; ++k) if ((p.head[k] = key[k]->load() > 0.5f)) longest = E::timeMs (k, b);
        p.modulation = modulation.go (g); p.strength = strength.go (g); p.duration = duration.go (g); p.tone = tone.go (g);
        const double way = std::pow (2.0, 1.0 - 2.0 * speed.go (g));
        p.stretch = c.sync && longest > 0.0 ? c.syncMs / longest : way * (c.longTape ? echotime::kLong : 1.0f);      // SYNC: the last echo falls on the division
        p.motor = c.motor; p.pedal = c.send; p.stereo = c.output > 0; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.magnetic = c.magnetic; p.dry = c.original;
        for (int k = 0; k < 3; ++k) times[k] = p.head[k] ? E::timeMs (k, b) * p.stretch : 0.0;
        e.set (p);
    }
    void process (const double (&a)[2], const double (&)[2], double (&o)[2]) override
    {
        const double x[2] { a[0] * kIn, a[1] * kIn }; e.process (x, o); o[0] *= kOut; o[1] *= kOut;
    }
    double recordLevel() const override { return e.recordLevel(); }
private:
    static constexpr double kIn = 0.5, kOut = 2.45;
    decade::SwissEcho e; Glide modulation, strength, duration, tone, speed; std::atomic<float>* key[4];
};

class SirenMachine : public Machine
{
public:
    explicit SirenMachine (State& s) { level.bind (s, "sk_level"); sustain.bind (s, "sk_sustain"); volume.bind (s, "sk_volume"); time = s.getRawParameterValue ("sk_time"); }
    void prepare (double fs, const Common& c) override { set (c, 1.0); e.prepare (fs); }
    void reset (const Common& c) override { set (c, 1.0); e.reset(); }
    void set (const Common& c, double g) override
    {
        decade::Sireko::Params p; p.level = level.go (g); p.sustain = sustain.go (g); p.volume = volume.go (g);
        p.timeMs = c.sync ? c.syncMs : time->load() * (c.longTape ? echotime::kLong : 1.0f);
        p.motor = c.motor; p.pedal = c.send; p.stereo = c.output > 0; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.magnetic = c.magnetic; p.dry = c.original;
        times[0] = p.timeMs; e.set (p);
    }
    void process (const double (&a)[2], const double (&)[2], double (&o)[2]) override
    {
        const double x[2] { a[0] * kIn, a[1] * kIn }; e.process (x, o); o[0] *= kOut; o[1] *= kOut;
    }
    double recordLevel() const override { return e.recordLevel(); }
private:
    static constexpr double kIn = 0.5, kOut = 0.85;
    decade::Sireko e; Glide level, sustain, volume; std::atomic<float>* time;
};

class MilanoMachine : public Machine
{
public:
    explicit MilanoMachine (State& s)
    {
        micro.bind (s, "mz_micro"); repeat.bind (s, "mz_repeat"); speed.bind (s, "mz_speed"); treble.bind (s, "mz_treble"); bass.bind (s, "mz_bass"); volume.bind (s, "mz_volume"); mix.bind (s, "mz_mix");
        static const char* ids[4] { "mz_kecho", "mz_khalo", "mz_kreverb", "mz_krepet" }; static const char* heads[4] { "mz_head1", "mz_head2", "mz_head3", "mz_head4" };
        for (int k = 0; k < 4; ++k) { key[k] = s.getRawParameterValue (ids[k]); head[k] = s.getRawParameterValue (heads[k]); }
        meter = s.getRawParameterValue ("mz_meter");
    }
    void prepare (double fs, const Common& c) override { set (c, 1.0); e.prepare (fs); }
    void reset (const Common& c) override { set (c, 1.0); e.reset(); }
    void set (const Common& c, double g) override
    {
        using E = decade::Meazzi; E::Params p; bool heard[E::kHeads] {}; double longest = 0.0;
        p.keyEcho = heard[5] = key[0]->load() > 0.5f; p.keyHalo = key[1]->load() > 0.5f; p.keyReverb = key[2]->load() > 0.5f; p.keyRepet = heard[4] = key[3]->load() > 0.5f;
        for (int k = 0; k < 4; ++k) { p.halo[k] = head[k]->load() > 0.5f; heard[k] = p.keyHalo && p.halo[k]; }
        for (int k = 0; k < E::kHeads; ++k) if (heard[k]) longest = E::kMs[k];
        p.micro = micro.go (g); p.repeat = repeat.go (g); p.treble = treble.go (g); p.bass = bass.go (g); p.volume = volume.go (g); p.echo = 1.0 - mix.go (g);
        const double way = std::pow (2.0, 1.0 - 2.0 * speed.go (g));
        p.stretch = c.sync && longest > 0.0 ? c.syncMs / longest : way * (c.longTape ? echotime::kLong : 1.0f);      // SYNC: the last echo falls on the division
        p.motor = c.motor; p.pedal = c.send; p.stereo = c.output > 0; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.magnetic = c.magnetic; p.dry = c.original;
        for (int k = 0; k < E::kHeads; ++k) times[k] = heard[k] ? E::kMs[k] * p.stretch : 0.0;
        e.set (p);
    }
    void process (const double (&a)[2], const double (&)[2], double (&o)[2]) override
    {
        const double x[2] { a[0] * kIn, a[1] * kIn }; e.process (x, o); o[0] *= kOut; o[1] *= kOut;
    }
    double recordLevel() const override { const int m = (int) meter->load(); return m == 0 ? e.recordLevel() : m == 1 ? e.echoLevel() : e.outputLevel() * kOut; }      // what the big meter reads
private:
    static constexpr double kIn = 0.5, kOut = 1.75;
    decade::Meazzi e; Glide micro, repeat, speed, treble, bass, volume, mix; std::atomic<float> *key[4], *head[4], *meter;
};

// the other circuit of OilCan.h: two instruments, one selector for the wipers, and an echo pot that pushes the direct sound aside
class DuetteMachine : public Machine
{
public:
    explicit DuetteMachine (State& s)
    {
        echo = s.getRawParameterValue ("du_echo"); reverb = s.getRawParameterValue ("du_reverb"); delay = s.getRawParameterValue ("du_delay"); direct = s.getRawParameterValue ("du_direct"); speed = s.getRawParameterValue ("du_speed"); oil = s.getRawParameterValue ("du_oil"); finger = s.getRawParameterValue ("du_finger");
    }
    void prepare (double fs, const Common& c) override { set (c, 1.0); for (auto& e : can) e.prepare (fs, 30.0); }
    void reset (const Common& c) override { set (c, 1.0); for (auto& e : can) e.reset(); }
    void set (const Common& c, double) override            // its pots glide by themselves
    {
        using O = decade::OilCan; O::Params p; O::Extra x; const int place = (int) delay->load();
        p.echo = echo->load() * 0.1; p.reverb = reverb->load() * 0.1; p.direct = direct->load() * 0.1; p.time = 0.5; p.oil = oil->load() * 0.1; p.heads[0] = place > 0; p.heads[1] = place != 1;
        const double shorter = O::kShortMs / O::kLongMs, way = std::pow (2.0, 1.0 - 0.2 * speed->load());
        x.ms = c.sync ? c.syncMs / (place > 0 ? 1.0 : shorter) : O::kLongMs * way * (c.longTape ? echotime::kLong : 1.0f);      // SYNC: the last echo falls on the division
        x.finger = finger->load() > 0.5f; x.motor = c.motor; x.send = c.send; x.sway = 5.0 * c.wow; x.wear = c.wear; x.hiss = c.hiss; x.dry = c.original;
        times[0] = p.heads[1] ? x.ms * shorter : 0.0; times[1] = p.heads[0] ? x.ms : 0.0; two = c.output > 0;
        for (auto& e : can) e.set (p, x);
    }
    void process (const double (&a)[2], const double (&b)[2], double (&o)[2]) override
    {
        o[0] = kOut * can[0].process (0.5 * kIn * (a[0] + b[0])); o[1] = two ? kOut * can[1].process (0.5 * kIn * (a[1] + b[1])) : o[0];      // 47k from each jack to the grid
    }
    double recordLevel() const override { return 0.0; }
private:
    static constexpr double kIn = 0.5, kOut = 1.6;
    decade::OilCan can[2] { decade::OilCan (decade::OilCan::duetteII()), decade::OilCan (decade::OilCan::duetteII()) }; bool two = false;
    std::atomic<float> *echo, *reverb, *delay, *direct, *speed, *oil, *finger;
};

inline std::array<std::unique_ptr<Machine>, kModels> makeMachines (State& s)
{
    return { std::make_unique<MiniMachine> (s), std::make_unique<SuperMachine> (s), std::make_unique<Ng4Machine> (s), std::make_unique<BabyMachine> (s), std::make_unique<OilMachine> (s), std::make_unique<SlapMachine> (s), std::make_unique<DiscMachine> (s), std::make_unique<SwissMachine> (s), std::make_unique<SirenMachine> (s), std::make_unique<MilanoMachine> (s), std::make_unique<DuetteMachine> (s) };
}
void addMachineParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>&);
} // namespace echoes
