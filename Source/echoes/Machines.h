#pragma once
// Machines.h - the tape echoes of ZURR4 3CH0, all behind one face. To add one: a class here, its parameters in
// addMachineParameters(), its front in EchoFaces, its presets in EchoSuiteProcessor.cpp and a line at the END of
// the model list and of makeMachines() (the order is stored in sessions).
#include <juce_audio_processors/juce_audio_processors.h>
#include "../dsp/EchoMini.h"
#include "../dsp/EchoSuper.h"
#include "../dsp/EchoNg4.h"
#include "../dsp/EcoBaby.h"
#include "../echomini/EchoWidgets.h"

namespace echoes
{
using State = juce::AudioProcessorValueTreeState;

enum Model { mini, super62, ng4, baby, kModels };
inline const juce::StringArray& modelNames() { static const juce::StringArray n { "3CH0 M1N1", "SUP3R 62", "NG4", "3C0 B4BY" }; return n; }
inline const juce::StringArray& modelNotes() { static const juce::StringArray n { "transistors, sliding record head", "valves, 3 + 2 heads, magic band", "gold valve echo, a level for each head", "Spanish valve echo, one head that moves" }; return n; }

// what every machine shares, read once per block
struct Common
{
    bool motor = true, send = true, sync = false, longTape = false, power = true;
    int output = 0;                       // 0 mono, 1 stereo, 2 ping-pong (the Mini alone)
    double syncMs = 375.0;                // the division at the host's tempo
    double wow = 0.0, wear = 0.0, hiss = 0.0, original = 1.0;     // original: through the machine's own preamp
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
    double times[3] {};                                           // ms of each head that sounds, 0 = not in use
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
        p.motor = c.motor; p.hall = c.send; p.output = c.output; p.dry = c.original; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss;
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
        p.motor = c.motor; p.send = c.send; p.stereo = c.output > 0; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.dry = 2.0 * original.go (g) * c.original;    // 6 = the trimmer as it left the factory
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
        p.motor = c.motor; p.stereo = c.output > 0; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.dry = c.original;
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
        p.motor = c.motor; p.pedal = c.send; p.stereo = c.output > 0; p.wow = c.wow; p.wear = c.wear; p.hiss = c.hiss; p.dry = c.original;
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

inline std::array<std::unique_ptr<Machine>, kModels> makeMachines (State& s)
{
    return { std::make_unique<MiniMachine> (s), std::make_unique<SuperMachine> (s), std::make_unique<Ng4Machine> (s), std::make_unique<BabyMachine> (s) };
}
void addMachineParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>&);
} // namespace echoes
