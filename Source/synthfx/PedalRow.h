#pragma once
// PedalRow.h - the effects every Zurra synth shares: eight of our pedals in a row, each with its footswitch, in any order.
// A pedal with nothing going in, and nothing left to come out, stops working until something does.
// Mono in and out, run inside the synth's own oversampling. The window's half is PedalRowView.h.
//
//   static:       fx::PedalRow::addParameters (params);                 "s1on", "s1k1".. "s8on".., "echosync", "loversync", "tidesync"
//   constructor:  row.bind (apvts, *this);
//   prepare:      row.prepare (oversampled rate);
//   audio:        row.process (samples, count, bpm);
//   state, A/B:   row.orderText() / row.orderFrom (text)                 the order is not a parameter
//   presets:      row.apply ({ { fx::rat, { 5, 4, 3.5f } } }, {});       what is not named goes off, at its defaults
// CMake: ${SYNTH_FX_SOURCES} among the sources, and link SynthFxImg.
#include <juce_audio_processors/juce_audio_processors.h>
#include "../pedals/PedalDef.h"

namespace fx
{
constexpr int kPedals = 8;
enum Pedal { rat = 0, foot, saw, beat, lover, tide, champ, surf };      // sessions and parameters go by these places ("s1..." is the R4T); the order they sound in is apart
const std::vector<PedalDef>& pedals();
float echoKnob (double seconds);                                        // where the C4MP30N's TIME gives this, 0..10
float loverKnob (double seconds);                                       // where the L4 QU3R1D4's RATE goes there and back in this
float tideKnob (double seconds);                                        // and the M4R34's SPEED
const char* syncParam (int pedal);                                      // the three that can follow the tempo; nullptr for the rest

class PedalRow
{
public:
    using Order = std::array<int, kPedals>;
    struct On { int pedal; std::vector<float> knobs; std::vector<int> down {}; };      // down: its switches that are on

    PedalRow() { for (int i = 0; i < kPedals; ++i) { order[(size_t) i] = i; orderNow[(size_t) i] = i; } }
    static void addParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>&);
    void bind (juce::AudioProcessorValueTreeState&, juce::AudioProcessor&);
    void prepare (double rate);
    void process (float*, int n, double bpm);                           // up to kMost at a time
    static constexpr int kMost = 256;

    Order getOrder() const { Order o; for (size_t i = 0; i < o.size(); ++i) o[i] = order[i].load(); return o; }
    void setOrder (const Order&); void move (int from, int to);
    juce::String orderText() const; void orderFrom (const juce::String&);
    void apply (const std::vector<On>&, const std::vector<int>& newOrder);
    std::array<std::atomic<float>, kPedals> turn {};                    // PedalVoice::turn, for the window
private:
    void run (int pedal, float*, int n, float glide, double bpm);
    struct Slot { std::unique_ptr<PedalVoice> voice; PedalVoice::Controls now; float gain = 0.0f; std::atomic<float>* on = nullptr; std::vector<std::atomic<float>*> knob, sw;
                  double still = 0.0; float in = 0.0f, out = 0.0f; bool asleep = false; };     // samples since anything moved in it, and what went in and came out then
    std::array<Slot, kPedals> slots; std::array<std::atomic<int>, kPedals> order; Order orderNow {}; float orderFade = 1.0f; double rate = 96000.0;
    std::atomic<float> *echo = nullptr, *loverSync = nullptr, *tideSync = nullptr; juce::AudioProcessorValueTreeState* apvts = nullptr; juce::AudioProcessor* owner = nullptr;
};
}
