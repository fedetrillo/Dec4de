#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/HoneyPreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Limiter.h"
#include "../dsp/Room.h"

// The little 2" speaker in its plastic box: no lows, a honky upper-mid, a fizzy peak, then nothing.
namespace decade
{
class MiniSpeaker
{
public:
    void prepare (double fs)
    {
        f[0].setHighPass (fs, 260.0, 0.9);
        f[1].setPeak (fs, 420.0, 2.2, 4.0);     // box resonance
        f[2].setPeak (fs, 1250.0, 1.2, 5.0);    // cone break-up
        f[3].setPeak (fs, 3300.0, 2.0, 3.0);
        f[4].setLowPass (fs, 5200.0, 0.9);
        for (auto& b : f) b.reset();
    }
    inline double process (double x) { for (auto& b : f) x = b.process (x); return 0.55 * x; }
private:
    Biquad f[5];
};
}

// HON3Y: a 9 V battery practice amp.
// in -> INPUT -> gate -> 2x (TL072 OVERDRIVE -> diodes + TONE -> VOLUME -> TL072 -> TDA7052 on the battery)
//    -> CAB (2" mini / 6 / 8 / 10 / 12 / IR) -> ROOM -> LOW/HIGH CUT -> OUTPUT -> limiter
class HoneyProcessor : public juce::AudioProcessor
{
public:
    HoneyProcessor();
    ~HoneyProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "HON3Y"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void loadImpulseResponse (const juce::File& file);
    juce::String getIrName() const { return irFile.getFileNameWithoutExtension(); }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, batterySag { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    enum Cab { cabMini = 0, cab6, cab8, cab10, cab12, cabIR };

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    decade::HoneyPreamp preamps[2];
    decade::Tda7052 powers[2];
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 };
    decade::NoiseGate gate;
    decade::MiniSpeaker mini;
    decade::CabVoicing cab;
    decade::Room room;
    decade::OutputFilter outFilter;
    decade::Limiter limiter;
    decade::OnePole dcBlock;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf;
    juce::File irFile;
    bool irLoaded = false;
    int roomTail = 0;
    juce::dsp::Oversampling<float> oversampler { 1, kOversampleOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sDrive, sTone, sVol, sBatt, sInGain, sOutGain, sCabGain, sRoomMix, sRoomGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pDrive, *pTone, *pVol, *pBatt,
                       *pCabOn, *pCabType, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ, *pLowCut, *pHighCut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HoneyProcessor)
};
