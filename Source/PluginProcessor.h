#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "dsp/DecadePreamp.h"
#include "dsp/BigMuff.h"
#include "dsp/Octaver.h"
#include "dsp/Room.h"
#include "dsp/Dynamics.h"
#include "dsp/PignosePreamp.h"
#include "dsp/MiniSpeaker.h"
#include "ui/Advanced.h"
#include "ui/TunerKit.h"

class DecadeOctProcessor : public juce::AudioProcessor
{
public:
    DecadeOctProcessor();
    ~DecadeOctProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "DIC4DE"; }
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

    enum Mode { modeNormal = 0, modeSaturation, modeFuzz };
    // VOICING: MOD = our own voicing (as before); ORIGINAL = matched to captures of a stock amp
    // (+0.6 dB into the circuit, the fitted ORIG 8" speaker)
    enum Voicing { voicingMod = 0, voicingOriginal };
    // CAB, by size: the combo's own 8", the 2" and 5" from P1GNO1SE, the generic 6..12", IR
    enum Cab { cabOriginal = 0, cabMini, cabPig, cab6, cab8, cab10, cab12, cabIR };

    // advanced mode (ui/Advanced.h): output filters with slopes, six-band EQ, limiter / clipper, analyser taps
    decade::Advanced adv;

    // metering for the UI (peak, linear)
    tuner::Feed tunerFeed;   // the tuner listens to the dry input; its big view can mute the output
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, gateOpen { 0.0f }, limitGR { 0.0f };

    // AUTO input: listen to the raw input for a few seconds, then set INPUT so
    // the loudest peak lands at -6 dBFS (a strong pickup level for the circuit).
    void startAutoInput() { autoPeak.store (0.0f); autoSamplesLeft.store ((int) (sr * 4.0)); }
    bool isAutoInputRunning() const { return autoSamplesLeft.load() > 0; }
    bool takeAutoResult (float& db) { if (! autoReady.exchange (false)) return false; db = autoResultDb.load(); return true; }

private:
    static constexpr int kOversampleOrder = 1; // 2x
    static constexpr int kChunk = 32;          // parameter update granularity

    // circuits at the plain sample rate [0] (ECO) and oversampled [1] (HQ / offline render)
    decade::DecadePreamp preamps[2];
    decade::BigMuff fuzzes[2];
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> ecoDelay { 64 };
    int lastQ = -1;
    decade::Octaver octaver;
    decade::Room room;
    decade::NoiseGate gate;
    decade::CabVoicing cab;
    decade::DecadeSpeaker speaker;
    decade::DecadeSpeakerStock stockSpeaker;   // ORIGINAL voicing
    decade::MiniSpeaker mini;
    decade::PignoseSpeaker pig;
    decade::PignoseLid lidFilter;
    std::atomic<float> autoPeak { 0.0f };
    std::atomic<int> autoSamplesLeft { 0 };
    std::atomic<float> autoResultDb { 0.0f };
    std::atomic<bool> autoReady { false };
    decade::EnvelopeFollower envClean, envAmp;
    juce::dsp::Oversampling<float> oversampler { 1, kOversampleOrder,
        juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Convolution convolution;
    juce::File irFile;
    bool irLoaded = false;

    juce::AudioBuffer<float> mono;
    juce::HeapBlock<float> postOct, cleanBuf, irBuf, inTap;
    double sr = 48000.0, matchGain = 0.0;
    int currentProgram = 0;
    int roomTail = 0;

    juce::SmoothedValue<float> sFzBlend, sFzLevel;
    juce::SmoothedValue<float> sPre, sLow, sMid, sHigh, sPost, sInGain, sOutGain, sDry, sUp, sD1, sD2,
                               sRoomMix, sOctGain, sRoomGain, sCabGain;

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pGateOn, *pGateThr, *pPre, *pMode, *pPost, *pLow, *pMid, *pHigh,
                       *pOctOn, *pOctPos, *pDry, *pUp, *pD1, *pD2, *pTrack, *pOctTone,
                       *pFzDrive, *pFzGate, *pFzTone, *pFzBlend, *pFzVol, *pRoomOn, *pRoomMix, *pRoomSize, *pCabOn, *pCabType, *pLid, *pLimit, *pPowerAmp, *pHQ, *pVoicing;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DecadeOctProcessor)
};
