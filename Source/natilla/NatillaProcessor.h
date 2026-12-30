#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/ToyTone.h"
#include "../dsp/ToyOut.h"
#include "../steps/Player.h"
#include "../steps/Beats.h"
#include "../synthfx/PedalRow.h"
#include "../ui/Advanced.h"
#include "../ui/Compare.h"
#include "../shared/PluginBase.h"

// CU4SIT0N3: the one bit pocket keyboard of 1981, in fluorescent yellow (an instrument: MIDI in, stereo out).
// MIDI or its keys -> ARP / STEPS / ONE KEY -> up to eight one bit voices \
//        the drum sequencer: its ten rhythms and six of yours -> eight drum sounds -> batteries -> speaker -> pedals -> ADVANCED -> VOLUME
// All of it at twice the rate and in mono, up to ADVANCED. The drums go through the pedals only if asked to. Channel 10 plays the drums.
// The keys and each drum can leave by an output of their own instead of the main one: same time, same VOLUME, without ADVANCED.
class NatillaProcessor : public zurra::PluginBase
{
public:
    static constexpr int kVoices = 8, kDigits = 8, kOuts = 1 + decade::toy::kDrums;
    NatillaProcessor();
    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CU4SIT0N3"; }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return false; } bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override; int getCurrentProgram() override { return currentProgram; } void setCurrentProgram (int) override; const juce::String getProgramName (int) override; void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override; void setStateInformation (const void*, int) override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts; decade::Advanced adv; suite::Compare compare { apvts }; fx::PedalRow row;
    steps::Bank bank; steps::BeatBank beats; juce::MidiKeyboardState keyboardState;      // the keys of the window feed this
    int chosen() const { return juce::jlimit (0, acid::kPatterns - 1, (int) pPattern->load()); } acid::Dice dice() const;
    juce::File exportMidi (int i) const { return bank.exportMidi (i, "CU4SIT0N3", steps::beatsOf ((int) pArpRate->load()), 0.01 * pArpGate->load()); }

    // the sound as eight digits, as its calculator had it: which one, attack, decay, level, time, release, vibrato, tremolo
    static const char* const kDigit[kDigits]; juce::String code() const; void setCode (const juce::String&); static const char* factoryCode (int wave);
    // RECORD: what is played goes into the pattern, a step for each key. The window collects it
    void record (bool); bool isRecording() const { return recording.load(); } void collect();
    bool rhythmGoes() const { return pRhythmOn->load() > 0.5f && ! waits.load(); } void pressStart();
    std::atomic<float> outLevel { 0.0f }, limitGR { 0.0f }; std::atomic<int> lastNote { -1 }, beatNow { -1 };
    std::atomic<bool> autoPlay { false }; void oneKey (bool down) { ++(down ? oneDown : oneUp); }      // AUTO PLAY: the pattern goes by itself, and the keys are free. The two keys of ONE KEY PLAY
    juce::File exportBeat (int i) const { return beats.exportMidi (i, "CU4SIT0N3", steps::beatsOf ((int) pDrumRate->load()), { 41, 45, 42, 36, 38, 46, 39, 47 }, 0.005 * pDrumSwing->load()); } int rhythm() const { return juce::jlimit (0, steps::kBeats - 1, (int) pRhythm->load()); } static steps::Beat factoryBeat (int); static BusesProperties outputs();
private:
    static constexpr int kChunk = 32;
    struct Arp : steps::Player::Out
    {
        explicit Arp (NatillaProcessor& p) : proc (p) {} NatillaProcessor& proc; int voice = -1; juce::uint32 mine = 0; bool ours() const;
        void play (double note, float vel, bool accent, bool slides) override; void release() override; bool playing() const override;
    };
    struct Key { int note; float vel; };
    int voiceOn (double note, float vel, bool accent, bool slides, int which = -1); void voiceOff (int note); void allOff();
    void handleMidi (const juce::MidiMessage&); void keyDown (int note, float vel); void keyUp (int note); void drum (int which, float vel); void drumStep (juce::int64 step, double gap);

    std::array<decade::toy::Voice, kVoices> voices; std::array<int, kVoices> keyOf {}; std::array<juce::uint32, kVoices> age {}; std::array<bool, kVoices> kept {}; juce::uint32 clock = 0; int count = 1;
    std::vector<Key> held; bool sustain = false; double fromNote = -1.0, bend = 0.0;
    std::array<decade::toy::Drummer, decade::toy::kDrums> drums; std::array<decade::toy::Kit, decade::toy::kDrums> kits; struct Again { int left = 0; double in = 0, gap = 0; float vel = 0; }; std::array<Again, decade::toy::kDrums> again; juce::Random dice10; decade::toy::Tone tone; decade::toy::Battery battery; decade::toy::Box box, drumBox; std::array<decade::toy::Box, decade::toy::kDrums> ownBox;
    Arp arp { *this }; steps::Player player { bank, arp };
    std::atomic<int> oneDown { 0 }, oneUp { 0 }; int oneDownSeen = 0, oneUpSeen = 0; bool wasAuto = false; double freeBeat = 0.0; juce::int64 lastTick = -1; bool wasOn = false, wasLocked = false; std::atomic<bool> waits { false };      // a session that comes back does not start by itself: it waits for the song
    std::atomic<bool> recording { false }; bool heardRecording = false; juce::AbstractFifo ring { 128 }; std::array<int, 128> notes {}; bool firstNote = false; int recordInto = 0;
    juce::dsp::Oversampling<float> oversampler { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::AudioBuffer<float> mono; std::array<float, 2 * kChunk> drumOut {}; juce::dsp::Oversampling<float> outSampler { (size_t) kOuts, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true }; juce::AudioBuffer<float> apart, late; int lateAt = 0; bool wereApart = false; double sr = 48000.0; int currentProgram = 0; float power = 0.0f; juce::SmoothedValue<float> sVol, sLevel, sTone, sDrum; std::array<juce::SmoothedValue<float>, decade::toy::kDrums> sLane;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::array<std::atomic<float>*, kDigits - 1> pDigit {}; std::array<std::atomic<float>*, decade::toy::kDrums> pLaneLevel {}, pLaneTune {}, pLaneLen {}, pLaneDrop {}; std::array<std::atomic<float>*, kOuts> pOut {};
    std::atomic<float> *pWave, *pOwnWave, *pOctave, *pTune, *pVolume, *pLevel, *pBalance, *pVoices, *pGlide, *pVel, *pBend, *pSmooth, *pTwin, *pInterval, *pDetune, *pSpeaker, *pBattery, *pRhythm, *pRhythmOn, *pDrumRate, *pDrumSwing, *pDrumMidi, *pDrumFx, *pSync, *pTempo,
        *pArpMode, *pArpRate, *pArpOct, *pArpGate, *pArpSwing, *pArpHold, *pPattern, *pScale, *pDensity, *pRndAcc, *pRndSlide, *pLimit;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (NatillaProcessor)
};
