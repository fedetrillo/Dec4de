#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/EchoMini.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"
#include "../shared/PluginBase.h"

// 3CH0 M1N1: a small German transistor tape echo of the 70s, whole circuit and a moving tape.
// in -> INPUT -> 2x (two input amps, TONE, record amp, tape with the sliding head, playback, ECHO TONE, STRENGTH)
//    -> DRY (through the preamp / clean / off) -> POWER (off = dry input) -> ADVANCED -> OUTPUT
// INPUT II takes the same signal as INPUT I or the plugin's side-chain.
class EchoMiniProcessor : public zurra::PluginBase
{
public:
    EchoMiniProcessor();
    ~EchoMiniProcessor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "3CH0 M1N1"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    static constexpr float kMinMs = 60.0f, kMaxMs = 360.0f, kLong = 4.0f;   // the slider's travel; LONG = four times the tape
    static constexpr int kDivs = 9;
    static const juce::StringArray& divisionNames();
    static double divisionBeats (int i);
    static double syncedMs (int division, double bpm);

    juce::AudioProcessorValueTreeState apvts;
    decade::Advanced adv;   // ADVANCED drawer (ui/Advanced.h)
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, recLevel { 0.0f }, tapeSpeed { 1.0f }, timeMs { 210.0f };
    std::atomic<double> hostBpm { 120.0 };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kChunk = 32;
    double targetMs() const;

    decade::EchoMini echo;
    std::unique_ptr<juce::dsp::Oversampling<float>> upsampler, downsampler;   // 4 channels up (I and II), 2 down
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 64 };
    decade::OnePole dcBlock[2];
    juce::AudioBuffer<float> work;     // I left, I right, II left, II right
    juce::AudioBuffer<float> clean;    // INPUT I after the gain, in time with the echo

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    double sr = 48000.0;
    int currentProgram = 0, output = 0;
    float modeGain = 1.0f;

    juce::SmoothedValue<float> sVol1, sVol2, sTone, sStrength, sDuration, sEchoTone, sWow, sWear, sHiss, sInGain, sOutGain, sPower, sPre, sClean;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pVol1, *pVol2, *pTone, *pStrength, *pDuration, *pEchoTone, *pTime, *pLong, *pSync, *pDiv, *pTape, *pHall, *pPower,
                       *pWow, *pWear, *pHiss, *pDry, *pOutput, *pIn2, *pLimit;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoMiniProcessor)
};
