#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/TwoVco.h"
#include "../dsp/SynthFx.h"
#include "../dsp/PitchTrack.h"
#include "../synthfx/PedalRow.h"
#include "../acidbox/Sequencer.h"
#include "../ui/Advanced.h"
#include "../ui/Compare.h"
#include "../shared/PluginBase.h"

// 2VC0: two-VCO analog monosynth (an instrument: MIDI in, stereo out).
// MIDI -> ARP / STEPS -> voice (2x oversampled: VCO 1 + VCO 2 + noise -> SV-VCF -> VCA -> old DISTORTION -> the row of pedals)
//      -> old MOD -> old DELAY -> old REVERB -> ADVANCED (cuts, EQ, limiter) -> VOLUME
// The four old effects are those of the first version: its sessions and sounds go on using them, and sound as they did.
class TwoVcoProcessor : public zurra::PluginBase
{
public:
    static constexpr int kSteps = 16;             // of the first version's sequencer

    TwoVcoProcessor();
    ~TwoVcoProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "2VC0"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;
    suite::Compare compare { apvts };             // A / B
    fx::PedalRow row;                             // the pedals every synth shares

    // ---- the step patterns (any thread but the audio one). Notes count from the key that is held
    acid::Pattern stepPattern (int i) const { const juce::SpinLock::ScopedLockType l (bankLock); return bank[(size_t) i]; }
    void setStepPattern (int i, const acid::Pattern&);
    int chosen() const { return juce::jlimit (0, acid::kPatterns - 1, (int) pPattern->load()); }
    void randomise(); void mutate(); acid::Dice dice() const;
    juce::File exportMidi (int i) const;          // as a .mid in the temporary folder, to drag out
    std::atomic<int> bankVersion { 0 }, nowPattern { 0 };
    std::atomic<bool> running { false };
    void handWheel (float v) { handBend.store (v); handMoved.store (true); } float bendNow() const { return shownBend.load(); }      // the wheel of the window
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // the on-screen keyboard / ONE SHOT button feed this
    juce::MidiKeyboardState keyboardState;

    // meters for the GUI
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, envMeter { 0.0f }, lfoMeter { 0.0f }, cutoffMeter { 1000.0f };
    std::atomic<int> currentStep { -1 };

    // ---- MIDI patterns (ARP mode MIDI): a .mid file turned into a loop transposed by the held key
    struct Pattern
    {
        struct Ev { double start, len; int offset; float vel; };
        std::vector<Ev> events;
        double lengthBeats = 4.0;
        int lowest = 0, highest = 0;
        juce::String name;
        juce::MemoryBlock data;          // the original file, saved with the session
    };
    bool loadPattern (const juce::File&);                          // message thread
    bool loadPatternData (const juce::MemoryBlock&, const juce::String& name);
    juce::String patternName() const { const juce::SpinLock::ScopedLockType l (patLock); return pattern.name; }
    Pattern patternCopy() const { const juce::SpinLock::ScopedLockType l (patLock); return pattern; }
    std::atomic<int> patternVersion { 0 };
    std::atomic<float> patternPos { -1.0f };                       // beats, for the GUI playhead
    static juce::File patternFolder();
    static std::vector<std::pair<juce::String, juce::MemoryBlock>> factoryPatterns();                              // ~/Music/Zurra/2VC0/Patrones (factory ones written on first use)

private:
    static constexpr int kOversampleOrder = 1;   // 2x: oscillators, ZDF filter and the distortion
    static constexpr int kChunk = 32;

    // ---- note handling (mono, last-note priority) and the ARP / SEQ
    struct Held { int note; float vel; };
    void handleMidi (const juce::MidiMessage&);
    void keyDown (int note, float vel);
    void keyUp (int note);
    void arpTick();                 // a step boundary
    void stepTick (); void stepHit(); void dress (bool accent, bool slides);
    juce::String bankText() const; void bankFrom (const juce::String&); void bankFromFirstVersion();
    // a session of the first version: pattern A1 is still read from its 32 parameters, until somebody edits it here
    std::atomic<bool> firstVersion { false };
    std::array<acid::Pattern, acid::kPatterns> bank, live; mutable juce::SpinLock bankLock; int liveVersion = -1, playingPattern = 0;
    acid::Step current; bool prevSlide = false, slidNow = false; int hitsLeft = 0; double hitIn = -1.0, hitGap = 0.0; juce::Random dieRoll;
    decade::TwoVco::Params base;    // the voice as the knobs have it; a step's accent and slide go on top
    std::atomic<float> handBend { 0.0f }, shownBend { 0.0f }; std::atomic<bool> handMoved { false };
    void patternAdvance (double beatsBefore, double beatsNow);
    void voiceOn (double note, float vel, bool legato);
    void trackEvent (const decade::PitchTrack::Event&);
    void voiceOff();
    int arpMode() const { return (int) pArpMode->load(); }

    std::vector<Held> held;         // keys physically down, in order pressed
    std::vector<Held> latched;      // the pattern's notes (== held unless LATCH)
    bool latchArmed = false;
    int arpIndex = 0, arpDir = 1, seqIndex = 0;
    double soundingNote = -1.0;
    int trackKey = -1;              // the key the guitar is holding down for the ARP (Nota mode)
    double stepPos = 0.0;           // samples into the current step (free-running clock)
    double stepLen = 12000.0, gateLen = 6000.0;
    int64_t lastStepCount = -1;
    double samplesToOff = -1.0;
    bool arpRunning = false;
    uint32_t rng = 0x1234567u;
    bool oneShotPrev = false;
    Pattern pattern;
    mutable juce::SpinLock patLock;
    double patFree = 0.0;           // free-running pattern clock (beats) when the host is stopped
    double patOffAt = -1.0;         // beats (pattern clock) when the sounding pattern note ends
    double lastPatBeat = -1.0, curBpm = 120.0;

    decade::TwoVco voice;
    decade::PitchTrack tracker;
    juce::AudioBuffer<float> inMono;
    decade::SynthDrive drive;
    decade::SynthMod mod;
    decade::SynthDelay delay;
    decade::SynthReverb reverb;
    juce::dsp::Oversampling<float> oversampler { 1, kOversampleOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    juce::AudioBuffer<float> mono;
    double sr = 48000.0;
    int currentProgram = 0;
    juce::SmoothedValue<float> sVol;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pV1Tune, *pV1Ar, *pV1Lfo, *pV2Tune, *pV2Fine, *pV2Wave, *pV2Pw, *pV2Pwm, *pV2Sync, *pV2Ar, *pV2Lfo,
        *pMix1, *pMix2, *pMixN, *pCut, *pQ, *pVcfMode, *pVcfAr, *pVcfLfo, *pInitial, *pVcaAr, *pVcaLfo, *pVolume,
        *pAttack, *pRelease, *pArAmt, *pArMode, *pRepeat, *pOneShot, *pLfoAmt, *pLfoFreq, *pLfoWave, *pLfoRange,
        *pGlide, *pKbd, *pVel, *pBendRange, *pDrift, *pOctave,
        *pArpMode, *pArpRate, *pArpOct, *pArpGate, *pArpSwing, *pArpLatch, *pSeqLen,
        *pDrvOn, *pDrive, *pDrvTone, *pDrvMix, *pModOn, *pModType, *pModRate, *pModDepth, *pModFb, *pModMix,
        *pDlyOn, *pDlySync, *pDlyTime, *pDlyDiv, *pDlyFb, *pDlyTone, *pDlyMix, *pDlyPP,
        *pRevOn, *pRevSize, *pRevDecay, *pRevDamp, *pRevMix, *pLimit,
        *pInGain, *pInThr, *pTrack, *pQuant, *pMixExt, *pAge, *pPattern, *pScale, *pDensity, *pRndAcc, *pRndSlide;
    std::array<std::atomic<float>*, kSteps> pSeq {}, pSeqOn {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TwoVcoProcessor)
};
