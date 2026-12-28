#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "PedalDef.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../ui/Compare.h"
#include "../shared/PluginBase.h"

// ZURR4 P3D4LS and the single pedals (PedalConfig says which): slots in series, each one holding any pedal of allPedals().
// in -> INPUT -> gate -> 2x / 4x (slot 1 -> ... -> slot 5) -> OUTPUT; with every pedal off, the untouched input.
// The parameters belong to the slots ("s1type", "s1on", "s1k1".."s1k12", "s1a", "s1b"), so a pedal can be on the board twice
// and moving one just moves its values. Only the pedals that are on cost CPU.
class PedalProcessor : public zurra::PluginBase
{
public:
    PedalProcessor();
    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return config.name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return config.fixed == 0 ? std::numeric_limits<double>::infinity() : 0.2; }      // the board must not be put to sleep in silence: the springs can be kicked
    int getNumPrograms() override { return (int) config.presets.size(); }
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override { return juce::isPositiveAndBelow (i, getNumPrograms()) ? juce::String (config.presets[(size_t) i].name) : juce::String(); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String id (int slot, const juce::String& what) { return slotParam (slot, what); }
    static juce::String sw (int k) { return switchParam (k); }      // a slot's switches: a, b, c...

    // message thread
    SlotSetting slot (int) const;
    void setSlot (int, const SlotSetting&);
    void putPedal (int slot, int type);          // with its default settings, switched on
    void choosePedal (int slot, int type);       // the user's hand on the menu: in place of another pedal, it sounds as loud as that one
    void setSlotPreset (int slot, int preset);   // of the pedal that is there; the rest of the board stays as it is
    int slotPreset (int slot) const;             // the one its knobs and switches are at, or -1
    void movePedal (int from, int to);           // the ones in between shift along
    int typeOf (int s) const { return config.fixed > 0 ? config.fixed : juce::jlimit (0, (int) allPedals().size(), (int) slots[(size_t) s].type->load()); }

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    const PedalConfig& config;
    juce::AudioProcessorValueTreeState apvts;
    suite::LevelMatch match { *this, apvts, { [] { return juce::String ("output"); }, [this] { return boardName(); } } };      // OUTPUT makes up for the pedal: the ones after it hear what they would
    suite::Compare compare { apvts };
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f };
    std::array<std::atomic<float>, 5> turn {};     // of each slot's pedal (PedalVoice::turn)

private:
    static constexpr int kChunk = 32, kOrders = 3, kFirstKnobs = 8;
    struct Slot
    {
        std::atomic<float> *type, *on, *knob[kKnobs], *sw[kSwitches];
        std::vector<std::unique_ptr<PedalVoice>> voice[2];      // [quality][pedal]
        PedalVoice::Controls now;                               // smoothed knobs
        std::unique_ptr<juce::dsp::Oversampling<float>> twice;  // for a pedal that clips hard, from the board's live rate to that of exports
        int loaded = 0; float gain = 0.0f;                      // the pedal in use, and how far its footswitch has faded it in
    };
    PedalVoice::Controls target (const Slot&) const;
    void runSlot (Slot&, int index, int quality, float*, int n, double rate, float glide);
    int voiceOf (const Slot& s, int quality) const { return quality == 1 || allPedals()[(size_t) s.loaded - 1].hard() ? 1 : 0; }
    juce::String boardName() const;             // which pedals are on
    int order (int quality) const { return quality + (sr < 80000.0 ? 1 : 0); }

    std::vector<Slot> slots;
    std::unique_ptr<juce::dsp::Oversampling<float>> over[2];
    int pad[2] {}, lastQ = -1, program = 0;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 256 }, padDelay { 256 };
    decade::NoiseGate gate;
    decade::OnePole dcBlock;
    juce::AudioBuffer<float> mono, dry;
    juce::SmoothedValue<float> sIn, sOut, sWet;
    double sr = 48000.0;
    std::atomic<float> autoPeak { 0.0f }, autoResultDb { 0.0f }; std::atomic<int> autoSamplesLeft { 0 }; std::atomic<bool> autoReady { false };
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PedalProcessor)
};
