#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/G257Amp.h"
#include "../dsp/Tape.h"
#include "../dsp/PignosePreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../dsp/Limiter.h"
#include "../dsp/Room.h"
#include "../dsp/MiniSpeaker.h"
#include "../dsp/DynamicEq.h"
#include "../dsp/AdvLimiter.h"
#include "../ui/TunerKit.h"
#include "../shared/PluginBase.h"

// G2S7: the Geloso G257 tube tape recorder played as a guitar amp (Micro jack, "Posizione Audio").
// in -> INPUT -> gate -> BOOST -> 2x / 4x [ 12AX7 -> VOLUME -> 12AX7 -> (TAPE: record, oxide, wow, hiss, playback) -> EL95 -> transformer ]
//    -> CAB (original EL712 in its case / 2" / 5" PIG / 6 / 8 / 10 / 12 / IR, LID) -> TAPE ECHO -> ROOM -> LOW/HIGH CUT -> OUTPUT -> limiter
class G257Processor : public zurra::PluginBase
{
public:
    G257Processor();
    ~G257Processor() override = default;

    void prepareDsp (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void render (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    void loadImpulseResponse (const juce::File& file);
    juce::String getIrName() const { return irFile.getFileNameWithoutExtension(); }
    enum Cab { cabOriginal = 0, cabMini, cabPig, cab6, cab8, cab10, cab12, cabIR };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // meters: eye = DM70 (EL95 grid swing, 0..1), tapeLevel = record level into the oxide (0 dB = 1)
    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, eye { 0.0f }, tapeLevel { 0.0f }, supply { 183.0f };

    // advanced mode: the six-band dynamic EQ (read by the editor for its curve) and the analyser taps
    decade::DynamicEq eq;
    decade::CutFilters cuts;
    static constexpr int kScopeSize = 16384;
    struct Scope { std::array<float, kScopeSize> pre {}, post {}; std::atomic<int> write { 0 }; } scope;
    static juce::String bandId (int band, const char* what) { return "eq" + juce::String (band + 1) + what; }

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kChunk = 32;

    struct Amp
    {
        decade::G257Preamp pre;
        decade::TapeMachine tape;
        decade::g257::PowerStage power;
        void prepare (double fs) { pre.prepare (fs); tape.prepare (fs); power.prepare (fs); }
        void reset() { pre.reset(); tape.reset(); power.reset(); }
    } amp[2];   // [quality]: 2x, 4x

    decade::G257Speaker speaker;
    decade::PignoseSpeaker pig;
    decade::PignoseLid lidFilter;
    decade::MiniSpeaker mini;
    decade::CabVoicing cab;
    decade::TapeEcho echo;
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf;
    juce::File irFile;
    bool irLoaded = false;
    float tapeGain = 0.0f;
    int lastQ = -1;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> latPad { 256 };
    decade::NoiseGate gate;
    decade::Room room;
    decade::AdvLimiter limiter;
    decade::PignoseBoost boost;
    bool boostWasOn = false;
    decade::OnePole dcBlock;
    int roomTail = 0, echoTail = 0, padSamples[2] { 0, 0 }, latMax = 0;
    juce::dsp::Oversampling<float> os2 { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Oversampling<float> os4 { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };

    juce::AudioBuffer<float> mono;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sBoost, sVolume, sInGain, sOutGain, sRoomMix, sRoomGain, sCabGain, sEchoMix;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pVolume, *pTape, *pTapeRec, *pTapeWow, *pTapeHiss, *pTapeModel,
                       *pEchoOn, *pEchoTime, *pEchoRep, *pEchoMix, *pLid, *pCabOn, *pCabType,
                       *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ, *pLowCut, *pHighCut, *pEqOn, *pLowSlope, *pHighSlope, *pBoost, *pLimGain, *pLimCeil, *pLimRel, *pLimAuto, *pLimSoft, *pLimMode, *pLimSoftness;
    struct BandP { std::atomic<float> *on, *type, *freq, *gain, *q; } pBand[decade::DynamicEq::kBands];
    juce::AudioBuffer<float> preBuf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (G257Processor)
};
