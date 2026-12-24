#pragma once
// TR31NT4: a rhythm programmer of 1991, an instrument (MIDI in, stereo out and eight more stereo outs).
//   twelve pads, two waves each (DrumVoice) -> their own out, or the mix; all of it, or the pads one chooses, through the row of pedals (oversampled; left and right once they differ) -> converter -> ADVANCED -> VOLUME
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/DrumVoice.h"
#include "../synthfx/PedalRow.h"
#include "Clips.h"
#include "../ui/Advanced.h"
#include "../ui/Compare.h"
#include "Pattern.h"
#include "Waves.h"

class DrumProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    static constexpr int kOuts = 8, kVoices = 16;
    DrumProcessor(); ~DrumProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "TR31NT4"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;                       // a kit: patterns stay as they are
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String padId (int pad, const juce::String& what) { return "p" + juce::String (pad + 1) + "_" + what; }      // "level", "a_cutoff", "b_cutoff"...
    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;
    suite::Compare compare { apvts };
    fx::PedalRow row; bool wholeKit() const { return pFxTo->load() < 0.5f; } void pedalsOnAll(); void pedalsOn (int pad);      // the whole kit, or a pad more, or less

    // ---- the sounds (message thread)
    drum::Library library;
    juce::String waveKey (int pad, int part) const { return keys[(size_t) pad][(size_t) part]; }
    drum::Wave::Ptr wave (int pad, int part) const { return waves[(size_t) pad][(size_t) part]; }
    bool isMissing (int pad, int part) const { return waveKey (pad, part).isNotEmpty() && wave (pad, part) == nullptr; }
    void setWave (int pad, int part, const juce::String& key);
    void setFolder (const juce::File&, bool keep = true);        // what was missing is looked for again
    void padToRest (int pad);
    bool kitFromFolder (const juce::String& part, bool any);     // false: nothing there it can tell
    juce::File kitFolder() const { return library.folder().getChildFile ("Kits"); } bool saveKit (const juce::File&); bool loadKit (const juce::File&);
    juce::String kitName() const { return ownKit.isNotEmpty() ? ownKit : const_cast<DrumProcessor*> (this)->getProgramName (program); }
    std::atomic<int> soundVersion { 0 };

    // ---- the pattern memory (message thread)
    drum::Pattern pattern (int i) const { const juce::SpinLock::ScopedLockType l (bankLock); return bank[(size_t) i]; }
    void setPattern (int i, const drum::Pattern&);
    bool pRecOn() const { return pRec->load() > 0.5f; } int chosen() const { return (int) apvts.getRawParameterValue ("pattern")->load(); }
    drum::Dice dice() const;
    std::atomic<int> bankVersion { 0 };
    juce::File exportMidi (int i) const; bool writeMidi (int i, const juce::File&) const;
    // a clip, heard with this kit instead of the pattern, in time with what plays or by itself; none: back to what there was
    void audition (const std::vector<drum::Pattern>&); bool isAuditioning() const { return trialCount.load() > 0; } std::vector<drum::Pattern> patternsOf (const drum::Clip&, double speed, int most) const;
    void flushAsync() { handleUpdateNowIfNeeded(); }

    // ---- for the window
    void tap (int pad, float velocity) { tapped[(size_t) pad].store (juce::jlimit (1, 127, juce::roundToInt (127 * velocity))); }
    std::atomic<int> pad { 0 };                                  // the chosen one: the wheel and the screen are about it
    std::atomic<bool> wheelHeld { false }, running { false }; std::atomic<int> nowStep { -1 }, nowPattern { 0 };
    std::array<std::atomic<int>, drum::kPads> strikes {};        // counts, so that its lamp blinks
    std::atomic<float> outLevel { 0.0f }, limitGR { 0.0f };

private:
    static constexpr int kPatternKeys = 12, kChunk = 32, kOrder = 1;
    static BusesProperties buses(); void handleAsyncUpdate() override; juce::String keysText() const; void keysFrom (const juce::String&); void publish(); juce::String bankText() const; void bankFrom (const juce::String&); void put (const juce::String& id, float value);
    static int padOfKey (int note);

    // ---- audio thread
    struct Event { int at, pad; float vel; drum::Hit hit; bool byHand; };
    void handle (const juce::MidiMessage&, int at); void gather (double from, double to, int at, int n); void strike (const Event&, double step); void locate (juce::int64 count, int& pat, int& index); int chainLength (int first) const;
    void write (int pat, int step, int pad, const drum::Hit&); void readPads(); bool wheelTouches (int p) const { return pAll->load() > 0.5f || pad.load() == p; }

    struct PadParams
    {
        struct Part { std::atomic<float> *level, *pan, *tune, *decay, *filter, *cutoff, *reso, *env, *rate, *reverse; } part[2];
        std::atomic<float> *level, *pitchEnv, *pitchRate, *toLevel, *toPitch, *toDecay, *toCutoff, *poly, *group, *out, *fx, *mute, *solo;
    };
    std::array<PadParams, drum::kPads> pp {}; struct PadNow { decade::DrumVoice::Params voice; bool poly = true, silent = false; int group = 0, out = 0; float fx = 0; }; std::array<PadNow, drum::kPads> now;
    struct Voice { decade::DrumVoice v; int pad = -1; drum::Hit hit; std::array<drum::Wave::Ptr, 2> w; }; std::array<Voice, kVoices> voices;
    std::array<double, drum::kBends> wheelNow {}; float midiWheel = 0.0f;

    std::array<std::array<juce::String, 2>, drum::kPads> keys; std::array<std::array<drum::Wave::Ptr, 2>, drum::kPads> waves, shared, live; std::vector<drum::Wave::Ptr> kept; mutable juce::SpinLock waveLock; std::atomic<int> waveVersion { 0 }; int liveWaves = -1;
    static constexpr int kTrials = 4; std::array<drum::Pattern, drum::kPatterns + kTrials> bank, liveBank; std::atomic<int> trialCount { 0 }; int trialVersion = 0, liveTrial = 0, liveTrialVersion = 0;      // the last ones: what is only being heard
    mutable juce::SpinLock bankLock; int liveVersion = -1;
    struct Written { int pat, step, pad; drum::Hit hit; }; std::array<Written, 1024> written; juce::AbstractFifo writtenFifo { 1024 };

    std::unique_ptr<juce::dsp::Oversampling<float>> os; juce::AudioBuffer<float> fxBuf, scratch, dry, aux; int dryAt = 0, osDelay = 0, auxDelay = 0; decade::OldConverter converter; float converterMix = 0.0f; juce::SmoothedValue<float> sVol; std::array<float, drum::kPads> fxNow {}; int fxRest = 0; bool fxWide = false, resting = false; float fxSide = 0.0f, fxLoud = 0.0f; fx::PedalRow right;      // the same pedals for the other side
    std::vector<Event> events; std::array<std::atomic<int>, drum::kPads> tapped {}; double sr = 48000.0, freeBeat = 0.0, doneTo = 0.0; bool wasRunning = false, hostWas = false; juce::int64 cycleStart = 0; int playing = 0, latched = -1, wanted = 0, lastPattern = -1; std::array<juce::int64, drum::kPads> skip {}; juce::uint32 seed = 1;
    std::atomic<int> askedByKey { -1 }; std::atomic<bool> stopRun { false }, runHeld { false }; int program = 0; juce::String ownKit;

    std::atomic<float>* P (const juce::String& id) { auto* v = apvts.getRawParameterValue (id); jassert (v != nullptr); return v; }
    std::atomic<float> *pVol, *pRun, *pSync, *pTempo, *pRate, *pSwing, *pPattern, *pChain, *pRec, *pQuant, *pWheel, *pTarget, *pRange, *pAll, *pConv, *pLimit, *pFeel, *pFxTo; std::array<std::atomic<float>*, fx::kPedals> pPedalOn;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DrumProcessor)
};
