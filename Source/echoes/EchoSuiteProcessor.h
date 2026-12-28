#pragma once
#include <juce_dsp/juce_dsp.h>
#include "Machines.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../ui/Compare.h"
#include "../shared/PluginBase.h"

// ZURR4 3CH0: the German tape echoes in one plugin.
// in -> INPUT -> 2x (the machine chosen; the others rest and use no CPU) -> DRY -> POWER -> ADVANCED -> OUTPUT
class EchoSuiteProcessor : public zurra::PluginBase
{
public:
    EchoSuiteProcessor();

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "ZURR4 3CH0"; }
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
    int model() const { return (int) pModel->load(); }
    void setParam (const juce::String& id, float value);      // message thread, as a gesture of the user

    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;
    // OUTPUT makes up for the machine. The tail takes a while to build up: it listens later and longer than with the amps
    suite::LevelMatch match { *this, apvts, { [] { return juce::String ("output"); }, [this] { return juce::String (model()); }, 5, 8, 50 } };
    suite::Compare compare { apvts };
    // the user's hand on the picker or on the preset box: a different machine finds ADVANCED at rest and sounds as loud as the last
    void chooseModel (int m) { if (m != model()) match.change ([this, m] { decade::Advanced::toRest (apvts); setParam ("model", (float) m); }); }
    void choosePreset (int i)
    {
        if (programModel (i) == model()) { match.forget(); setCurrentProgram (i); }
        else match.change ([this, i] { decade::Advanced::toRest (apvts); setCurrentProgram (i); });
    }
    std::atomic<float> inLevel { 0 }, outLevel { 0 }, limitGR { 0 }, recLevel { 0 }, headMs[6] {};
    std::atomic<double> hostBpm { 120.0 };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kChunk = 32;
    echoes::Common readCommon() const;
    int wantedOutput (int m) const { return (int) (m == echoes::mini ? pOutMini : pOutMode)->load(); }

    std::array<std::unique_ptr<echoes::Machine>, echoes::kModels> machines;
    std::unique_ptr<juce::dsp::Oversampling<float>> upsampler, downsampler;      // 4 channels up (I and II), 2 down
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 64 };
    decade::OnePole dcBlock[2];
    juce::AudioBuffer<float> work, clean;            // I left, I right, II left, II right; INPUT I after the gain

    std::atomic<float> autoPeak { 0 }, autoResultDb { 0 };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<bool> autoReady { false };

    double sr = 48000.0;
    int program = 0, playing = 0, output = 0;        // the machine and output mode that sound; changing either fades out and in
    float fade = 1.0f;
    juce::SmoothedValue<float> sInGain, sOutGain, sPower, sClean;
    echoes::Glide gWow, gWear, gHiss; double preamp = 1.0;

    std::atomic<float> *pModel, *pIn, *pOut, *pLong, *pSync, *pDiv, *pTape, *pTapeModel, *pSend, *pPower, *pDry, *pOutMini, *pOutMode, *pIn2, *pLimit;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoSuiteProcessor)
};
