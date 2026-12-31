#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Dsp.h"
#include <optional>

class MixerProcessor;

namespace mix
{
// What a bus shows the others. Never freed while the plug-in is loaded, so the audio thread can keep a pointer to it.
struct Slot
{
    Track track;
    std::atomic<bool> taken { false }, wanted { false }, silent { false };
    std::atomic<float> level[kBands] {}, usual[numChannels][kBands] {};       // for the window: now, and on average while it sounds
    std::atomic<double> heardAt { 0.0 };
};

struct Duck                                     // the settings of one arrow
{
    float amount = 4, low = 4.32f, high = 14.29f, attack = 4, release = 7.3f, side = 0;      // low, high: octaves over 1 Hz; attack, release: powers of 2, in ms
    bool hits = false, ms = false, freeze = false;
    std::array<float, 2 * kBands> held {};      // the frozen curve
    static Duck forHits (bool h) { Duck d; d.hits = h; if (h) { d.attack = 1; d.release = 6.3f; } return d; }
};
constexpr float kLow = 4.32f, kHigh = 14.29f;
float inside (const Duck&, float octave);       // 1 between the low and the high cut

// Everything the audio thread needs to know about the other buses.
struct Plan
{
    static constexpr int most = 24;
    struct Link { Slot* key = nullptr; Duck duck; };
    std::array<Link, most> links; int count = 0;
    bool halo = false, dryRoom = false; float haloX = 0, haloZ = 0;
    bool operator== (const Plan&) const;
};

enum class Listen { off, key, cut };

// What all the copies in the DAW share.
class Hub
{
public:
    static Hub& get();
    juce::CriticalSection lock;                 // for the list; the audio thread never takes it
    std::vector<MixerProcessor*> copies;        // in the order they were made
    Slot* take(); void giveBack (Slot*);
    void touch() { ++version; }
    std::atomic<int> version { 1 }, windows { 0 };
    std::atomic<bool> anySolo { false };
    std::atomic<Listen> listen { Listen::off };
    std::atomic<Slot*> ear { nullptr }, source { nullptr };      // the bus that lets you hear it, and the bus it plays
    std::atomic<float> earLow { kLow }, earHigh { kHigh };
    void stopListening() { listen = Listen::off; ear = nullptr; source = nullptr; }

    MixerProcessor* find (const juce::String& uid) const;
    // whole-room undo
    void save(); bool undo(); bool redo();
    juce::String style { "Rock" };
    int look = 0, width = 1360;
    void loadPrefs(); void savePrefs() const;
private:
    Hub() { loadPrefs(); }
    juce::String picture() const; void restore (const juce::String&);
    std::vector<juce::String> past, next;
    std::vector<std::unique_ptr<Slot>> slots;
};
}

class MixerProcessor : public juce::AudioProcessor, private juce::Timer, private juce::AudioProcessorValueTreeState::Listener
{
public:
    MixerProcessor(); ~MixerProcessor() override;
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock; using AudioProcessor::processBlockBypassed;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "L4 S4L4"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    void updateTrackProperties (const TrackProperties&) override;

    // ---- message thread: what the window and the other copies use
    juce::AudioProcessorValueTreeState state;
    mix::Slot* const slot;
    juce::String uid() const { return state.state["uid"].toString(); }
    float get (const char* id) const { return state.getRawParameterValue (id)->load(); }
    void set (const char* id, float v);                         // as a complete gesture
    void begin (const char* id); void end (const char* id); void move (const char* id, float v);

    juce::String busName() const;                               // typed by hand, or else the DAW's
    int kind() const;                                           // index into scene::kinds
    juce::String iconId() const { return state.state["icon"].toString(); }
    juce::Colour busColour() const;
    juce::Colour dawColour() const { return trackColour; }
    void note (const juce::Identifier&, const juce::var&);      // a property of the bus; empty removes it
    std::vector<MixerProcessor*> owners() const;                // the buses this reverb is the halo of
    mix::Place place() const;                                   // where it stands, halo included
    void setPlace (float x, float z);

    bool isLead() const { return get ("lead") > 0.5f; }
    juce::ValueTree linkTo (const juce::String& other) const;
    mix::Duck duckOf (const juce::ValueTree&) const;
    mix::Duck leadDuck() const;
    void setDuck (juce::ValueTree, const mix::Duck&);
    juce::ValueTree leadTree();
    juce::ValueTree makeLink (MixerProcessor& other, const mix::Duck&);
    void dropLink (const juce::String& other);
    void clearLinks();
    void applyKind();                                           // the usual place for what its name says

    juce::String picture(); void restore (const juce::String&);
    bool upToDate() const { return planned == mix::Hub::get().version.load(); }
    void plan();                                                // tells the audio thread what changed
    struct Shown { std::atomic<mix::Slot*> key { nullptr }; std::atomic<float> cut[mix::kBands] {}; };
    std::array<Shown, mix::Plan::most> shown;                   // what each arrow is taking away right now
    std::atomic<bool> running { false };

private:
    void timerCallback() override;
    void parameterChanged (const juce::String&, float) override { mix::Hub::get().touch(); }     // automation too; an atomic, so any thread will do
    void hop (std::int64_t contentPos) noexcept;
    juce::ValueTree linkList();
    void ensureUid(); void changed();
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();

    juce::String trackName; juce::Colour trackColour; bool fresh = true; int placedAs = -1;
    int planned = 0;
    juce::SpinLock planLock; mix::Plan nextPlan; std::atomic<bool> planReady { false };
    mutable juce::String kindFor; mutable int kindIs = -1;

    // ---- audio thread
    std::atomic<float> *pPan, *pDist, *pWidth, *pLimit, *pPunch, *pTrim, *pKeep, *pSum, *pMute, *pSolo, *pYield;
    double rate = 48000; int ahead = 0;
    mix::Plan now; mix::Ears ears; mix::Dips dipsLR, dipsMS; mix::Punch punch; mix::Room room;
    std::vector<float> line[2]; std::vector<std::int64_t> when; int at = 0;
    std::array<std::array<std::array<float, mix::kBands>, 2>, mix::Plan::most> depth {};
    std::array<mix::Slot*, mix::Plan::most> depthOf {};
    int outCount = 0, inCount = 0, usualCount = 0;
    struct Glide { float ll = 1, lr = 0, rl = 0, rr = 1, air = 1, wet = 0, on = 1; } g; bool gFresh = true;
    float airLp[2] {}, airK = 0, glideK = 0; double earState[2][4] {};

    JUCE_DECLARE_WEAK_REFERENCEABLE (MixerProcessor)
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MixerProcessor)
};

// names
int kindOf (const juce::String& name);
juce::String plainName (const juce::String& name);
bool isAir (int kind);                          // reverbs, delays and effects
bool isKit (int kind);
bool isHits (int kind);
const char* kindId (int kind);
void startRoom (const juce::String& style, bool everything);
