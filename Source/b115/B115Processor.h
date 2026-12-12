#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/B115Preamp.h"
#include "../dsp/BassTools.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../dsp/Limiter.h"
#include "../dsp/Room.h"
#include "../dsp/Compressor.h"
#include "../ui/Advanced.h"
#include "../ui/TunerKit.h"

// B1-15R: all-valve bass preamp (70s 1x15 combo front end + four-band active EQ).
// in -> INPUT -> gate -> COMPRESSOR -> 2x (V1b -> ULTRA LO -> GAIN -> V1a + ULTRA HI -> 4-band EQ around V2b -> VOLUME -> V2a)
//    -> BYPASS -> CAB (1x15 / 4x10 / 8x10 voicing or IR) -> LOW/HIGH CUT -> OUTPUT -> ADVANCED (EQ, limiter / clipper)
class B115Processor : public juce::AudioProcessor
{
public:
    static constexpr const char* kName = "B1-15R";

    B115Processor();
    ~B115Processor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return kName; }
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

    decade::Advanced adv;   // ADVANCED drawer: cut slopes, six-band EQ, limiter / clipper, analyser (ui/Advanced.h)
    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, drive { 0.0f }, compGR { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    static constexpr int kNumKnobs = 6;
    static constexpr const char* kKnobIds[kNumKnobs] { "gain", "bass", "lomid", "himid", "treble", "volume" };
    enum Cab { cab1x15 = 0, cab4x10, cab8x10, cabIR };

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    void updatePreamp (int q, int chunkLen);
    void updateComp();

    decade::B115Preamp pre[2];   // [quality]

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 }, dryDelay { 64 };
    decade::NoiseGate gate;
    decade::BassCabVoicing cab;
    decade::Compressor comp;
    decade::OnePole dcBlock;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf, inTap;
    juce::File irFile;
    bool irLoaded = false;
    juce::dsp::Oversampling<float> oversampler { 1, kOversampleOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sKnob[kNumKnobs], sInGain, sOutGain, sCabGain, sBypass;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float>* pKnob[kNumKnobs] {};
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pUltraLo, *pUltraHi, *pBypass,
                       *pCabOn, *pCabType, *pLimit,
                       *pCompOn, *pCompThr, *pCompRatio, *pCompAtt, *pCompRel, *pCompKnee, *pCompMakeup, *pCompMix,
                       *pCompHpf, *pCompDetect, *pCompAutoRel, *pCompAutoMk, *pHQ, *pLowCut, *pHighCut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (B115Processor)
};
