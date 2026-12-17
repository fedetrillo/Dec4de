#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/TwoVco.h"
#include "../dsp/SynthFx.h"
#include "../ui/Advanced.h"

// 2VC0: two-VCO analog monosynth (an instrument: MIDI in, stereo out).
// MIDI -> ARP / SEQ -> voice (2x oversampled: VCO 1 + VCO 2 + noise -> SV-VCF -> VCA -> DISTORTION)
//      -> MOD (flanger / phaser / chorus) -> DELAY -> REVERB -> ADVANCED (cuts, EQ, limiter) -> VOLUME
class TwoVcoProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kSteps = 16;

    TwoVcoProcessor();
    ~TwoVcoProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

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
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // the on-screen keyboard / ONE SHOT button feed this
    juce::MidiKeyboardState keyboardState;

    // meters for the GUI
    std::atomic<float> outLevel { 0.0f }, limitGR { 0.0f }, envMeter { 0.0f }, lfoMeter { 0.0f }, cutoffMeter { 1000.0f };
    std::atomic<int> currentStep { -1 };

private:
    static constexpr int kOversampleOrder = 1;   // 2x: oscillators, ZDF filter and the distortion
    static constexpr int kChunk = 32;

    // ---- note handling (mono, last-note priority) and the ARP / SEQ
    struct Held { int note; float vel; };
    void handleMidi (const juce::MidiMessage&);
    void keyDown (int note, float vel);
    void keyUp (int note);
    void arpTick();                 // a step boundary
    void voiceOn (int note, float vel, bool legato);
    void voiceOff();
    int arpMode() const { return (int) pArpMode->load(); }

    std::vector<Held> held;         // keys physically down, in order pressed
    std::vector<Held> latched;      // the pattern's notes (== held unless LATCH)
    bool latchArmed = false;
    int arpIndex = 0, arpDir = 1, seqIndex = 0, soundingNote = -1;
    double stepPos = 0.0;           // samples into the current step (free-running clock)
    double stepLen = 12000.0, gateLen = 6000.0;
    int64_t lastStepCount = -1;
    double samplesToOff = -1.0;
    bool arpRunning = false;
    uint32_t rng = 0x1234567u;
    bool oneShotPrev = false;

    decade::TwoVco voice;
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
        *pRevOn, *pRevSize, *pRevDecay, *pRevDamp, *pRevMix, *pLimit;
    std::array<std::atomic<float>*, kSteps> pSeq {}, pSeqOn {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TwoVcoProcessor)
};
