#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/ComboBoard.h"
#include "../steps/Player.h"
#include "../synthfx/PedalRow.h"
#include "../ui/Advanced.h"
#include "../ui/Compare.h"
#include "../shared/PluginBase.h"
#include "KeyRouter.h"

// CL4SSICB04RD: an organ of two manuals, each with the machine it wants of the sixties and seventies (an instrument: MIDI in, stereo out).
// MIDI -> KEYS (which manual hears what) -> ARP / STEPS, on the manual chosen -> the two manuals and their common effects -> pedals -> ADVANCED -> VOLUME
// The organ and the pedals run at twice the rate (at once above 80 kHz). The pedals are two rows with the same settings, one for each side.
class ClassicProcessor : public zurra::PluginBase, private classic::KeyRouter::Sink, private steps::Player::Out
{
public:
    ClassicProcessor();
    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override; bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "CL4SSICB04RD"; }
    bool acceptsMidi() const override { return true; } bool producesMidi() const override { return false; } bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override; int getCurrentProgram() override { return currentProgram; } void setCurrentProgram (int) override; const juce::String getProgramName (int) override; void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override; void setStateInformation (const void*, int) override;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String stopId (int manual, int machine, int stop);

    juce::AudioProcessorValueTreeState apvts; decade::Advanced adv; suite::Compare compare { apvts }; fx::PedalRow row; steps::Bank bank; juce::MidiKeyboardState keyboardState;      // the keys of the window feed this
    int chosen() const { return juce::jlimit (0, acid::kPatterns - 1, (int) pPattern->load()); }
    juce::File exportMidi (int i) const { return bank.exportMidi (i, "CL4SSICB04RD", steps::beatsOf ((int) pArpRate->load()), 0.01 * pArpGate->load()); }
    std::atomic<float> outLevel { 0.0f }, limitGR { 0.0f };
private:
    static constexpr int kChunk = 32, kGrain = 8, kEffects = 7;      // what comes in is heard every kGrain samples
    void keyOn (int manual, int key, float vel) override; void keyOff (int manual, int key) override; void stepsOn (int key, float vel) override { player.keyDown (key, vel); } void stepsOff (int key) override { player.keyUp (key); }
    void play (double note, float vel, bool accent, bool slides) override; void release() override; bool playing() const override { return stepNote >= 0; }
    void sound (int manual, int key, float gain, short& place); void handleMidi (const juce::MidiMessage&); void readControls(); float force (float vel, bool accent) const;

    decade::combo::Board board; decade::combo::Board::Params want; classic::KeyRouter router { *this }; steps::Player player { bank, *this };
    std::array<std::array<short, 128>, 2> played {}; std::array<short, 2> stepPlayed {}; int stepNote = -1, stepsNow = 0, modeNow = 0;      // the note each key started: OCTAVE may have moved since
    std::unique_ptr<juce::dsp::Oversampling<float>> over; fx::PedalRow right; juce::AudioBuffer<float> wide; std::array<std::array<float, 2 * kGrain>, 2> grain {}; int grainAt = 0;
    double sr = 48000.0, freeBeat = 0.0, bend = 0.0, wheel = 0.0, bendNow = 0.0, wheelNow = 0.0; float swell = 1.0f; juce::SmoothedValue<float> sVol, sSwell; int currentProgram = 0;

    std::atomic<float>* P (const juce::String& id) { return apvts.getRawParameterValue (id); }
    struct Side { std::atomic<float>*machine, *octave; std::array<std::array<std::atomic<float>*, decade::combo::kStops>, decade::combo::kMachines> stops {}; std::array<std::atomic<float>*, kEffects> fx {}; }; std::array<Side, 2> side;
    std::array<std::atomic<float>*, 2 * kEffects> pFx {}; std::atomic<float> *pVolume, *pBalance, *pTune, *pBend, *pVel, *pWidth, *pKeys, *pSplit, *pHold, *pChannels, *pStepsTo, *pSync, *pTempo, *pArpMode, *pArpRate, *pArpOct, *pArpGate, *pArpSwing, *pArpHold, *pPattern, *pLimit;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClassicProcessor)
};
