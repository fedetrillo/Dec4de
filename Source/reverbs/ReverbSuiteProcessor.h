#pragma once
#include "Reverbs.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"

// ZURR4 R3V3RB: the reverbs in one plugin.
// in -> INPUT -> the machine chosen (the others rest and use no CPU) -> WIDTH -> DRY -> POWER -> ADVANCED -> OUTPUT
class ReverbSuiteProcessor : public juce::AudioProcessor
{
public:
    ReverbSuiteProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return program; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    int programModel (int) const;
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    int model() const { return juce::jlimit (0, (int) reverbs::kModels - 1, (int) pModel->load()); }
    void setParam (const juce::String& id, float value);      // message thread, as a gesture of the user
    void kickNow() { setParam ("kick", apvts.getRawParameterValue ("kick")->load() > 0.5f ? 0.0f : 1.0f); }
    VrEngine& roomEngine() { return static_cast<reverbs::RoomMachine&> (*machines[reverbs::room]).engine; }

    const reverbs::WellMachine& well() const { return static_cast<const reverbs::WellMachine&> (*machines[reverbs::well]); }

    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;
    std::atomic<float> inLevel { 0 }, outLevel { 0 }, limitGR { 0 }, swing { 0 }, squeeze { 0 }, gateOpen { 1 };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    reverbs::Common readCommon() const;

    std::array<std::unique_ptr<reverbs::Machine>, reverbs::kModels> machines;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 256 }, wetDelay { 256 };      // every machine comes out as late as the latest
    decade::OnePole dcBlock[2];
    juce::AudioBuffer<float> work, clean;            // through the machine; the input after its gain

    std::atomic<float> autoPeak { 0 }, autoResultDb { 0 };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<bool> autoReady { false };

    double sr = 48000.0;
    int program = 0, playing = 0, late = 0;          // changing the machine, or mono / stereo, fades out and in
    bool stereo = false, pad = false;
    float fade = 1.0f;
    juce::SmoothedValue<float> sInGain, sOutGain, sPower, sClean, sWidth;
    reverbs::Glide gTension, gDecay; double preamp = 1.0;

    std::atomic<float> *pModel, *pIn, *pOut, *pPower, *pDry, *pOutMode, *pWidth, *pPreDelay, *pSend, *pKick, *pKickAmt, *pLimit;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReverbSuiteProcessor)
};
