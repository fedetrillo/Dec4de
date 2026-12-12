#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/RockAcePreamp.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Filters.h"
#include "../dsp/Limiter.h"
#include "../dsp/Room.h"
#include "../dsp/MiniSpeaker.h"
#include "../dsp/BbdChorus.h"
#include "../dsp/PignosePreamp.h"
#include "../ui/Advanced.h"
#include "../ui/TunerKit.h"

// R0CK 4CE: the Rockman Ace headphone amps (Guitar Ace, Metal Ace) with a model selector.
// in -> INPUT -> gate -> 2x (treble pre-emphasis -> Sustainor JFET compressor -> CLN path or
//    SEMI / HVY filters -> diode clipper -> filters -> VOLUME -> LM386)
//    -> CAB (ORIG = the headphone out as it is, or the P1GNO1SE speakers: 5" pig box, 2", 6-12", IR) + LID -> ROOM -> LOW/HIGH CUT -> OUTPUT -> ADVANCED (EQ, limiter / clipper); the chorus sits before the CAB
class RockAceProcessor : public juce::AudioProcessor
{
public:
    RockAceProcessor();
    ~RockAceProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "R0CK 4CE"; }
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

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // compGR: compressor gain reduction in dB; led: U2a positive peaks (volts)
    decade::Advanced adv;   // ADVANCED drawer: cut slopes, six-band EQ, limiter / clipper, analyser (ui/Advanced.h)
    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, compGR { 0.0f }, led { 0.0f };

    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

    static const juce::StringArray& modelNames();
    enum Cab { cabOriginal = 0, cabMini, cabPig, cab6, cab8, cab10, cab12, cabIR };

    void loadImpulseResponse (const juce::File&);
    juce::String getIrName() const { return irFile.getFileNameWithoutExtension(); }

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;

    void updatePreamp (int q);

    decade::RockAcePreamp pre[2];   // [quality]
    decade::Lm386 amp[2];

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 };
    decade::NoiseGate gate;
    decade::Room room;
    decade::OnePole dcBlock;
    int roomTail = 0;
    // the chorus sits in the circuit, so the cab runs per side (the right one only when the chorus splits L / R)
    decade::PignoseSpeaker pigBox[2];
    decade::PignoseLid lidFilter[2];
    decade::BbdChorus chorus;
    decade::MiniSpeaker mini[2];
    decade::CabVoicing cab[2];
    juce::dsp::Convolution convolution;
    juce::HeapBlock<float> irBuf, rBuf, inTap;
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

    juce::SmoothedValue<float> sVol, sInGain, sOutGain, sRoomMix, sRoomGain, sChMix;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pModel, *pDist, *pHeavy, *pVol, *pSustain, *pTone, *pComp,
                       *pCabType, *pChOn, *pChRate, *pChDepth, *pChMix, *pChStereo, *pLid, *pRoomOn, *pRoomMix, *pRoomSize, *pLimit, *pHQ, *pLowCut, *pHighCut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RockAceProcessor)
};
