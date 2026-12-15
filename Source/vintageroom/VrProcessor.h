#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/VintageRoom.h"
#include "../dsp/Tk46.h"
#include "../dsp/Filters.h"
#include "../ui/Advanced.h"

// V1NT4GE R00M: an electro-acoustic room. The track goes out through a speaker into a room, two
// microphones pick it up, the Grundig TK46 microphone preamp (EF86 -> record level -> ECC81) and a
// FET compressor in the 1176 manner shape the return, which is mixed back with the dry signal.
//
//   in -> INPUT -> mono feed -> [FET COMP if POSITION = SALA] -> SPEAKER -> ROOM + MICS (stereo)
//      -> level normalisation -> TK46 PREAMP and FET COMP (order selectable; preamp oversampled)
//      -> WIDTH -> WET / DRY (dry delayed to match) -> OUTPUT -> ADVANCED (cuts, EQ, limiter)
class VrProcessor : public juce::AudioProcessor
{
public:
    VrProcessor();
    ~VrProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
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
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // room drawing for the editor (written by the audio thread once per block)
    struct GeoSnap { std::atomic<float> Lx { 5.6f }, Ly { 4.1f }, Lz { 2.8f }, sx { 1.1f }, sy { 2.0f }, mx { 2.5f }, my0 { 1.4f }, my1 { 2.6f }, mz { 1.2f }; } geo;
    std::atomic<bool> gateOpenFlag { false };
    std::atomic<float> inLevel { 0.0f }, outLevel { 0.0f }, limitGR { 0.0f }, compGR { 0.0f }, wetLevel { 0.0f }, preLevel { 0.0f };

    decade::Advanced adv;

    static constexpr double kMaxDistance = 9.0;   // the room clamps it (Lx - 0.8 m)

private:
    static constexpr int kChunk = 32;

    struct Amp { decade::Tk46Preamp ch[2]; void prepare (double fs) { for (auto& c : ch) c.prepare (fs); } void reset() { for (auto& c : ch) c.reset(); } } amp[2];
    decade::Tk46Tone tone[2];
    decade::vr::VrSpeaker speaker;
    decade::VrRoom room;
    decade::vr::VrMic closeMic;
    decade::vr::VrFetComp comp, roomComp;
    decade::vr::VrGate gate;
    float gateMix = 0.0f;
    decade::Biquad proxShelf;
    decade::OnePole dcBlock[2];
    int lastQ = -1, padSamples[2] { 0, 0 }, latMax = 0, lastMic = -1;
    float preGain = 0.0f, compGain = 0.0f, spkGain = 0.0f;
    double wetNorm = 1.0, wetNormT = 1.0;

    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> latPad { 256 }, dryPad { 256 };
    juce::dsp::Oversampling<float> os2 { 2, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };
    juce::dsp::Oversampling<float> os4 { 2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true };

    juce::AudioBuffer<float> work, dryBuf, preBuf;
    double sr = 48000.0;
    int currentProgram = 0;

    juce::SmoothedValue<float> sInGain, sOutGain, sMix, sDrive, sLevel, sWidth, sClose;
    juce::SmoothedValue<float> sChar, sSize, sDecay, sDist, sHeight, sSpread, sEarly;

    void runPreamp (float* L, float* R, int numSamples, bool preOn);
    void runComp (float* L, float* R, int numSamples, bool compOn);

    std::atomic<float>* P (const char* id) { return apvts.getRawParameterValue (id); }
    std::atomic<float> *pIn, *pOut, *pLimit, *pHQ, *pMix, *pChar, *pDecay,
                       *pSpkOn, *pCab, *pPush, *pSpkTone, *pAim,
                       *pRoomOn, *pSize, *pEarly, *pDiff, *pPreDly, *pLoDec, *pHiDec, *pModes,
                       *pMicOn, *pMicType, *pDist, *pHeight, *pSpread, *pClose, *pMono,
                       *pPreOn, *pPreIn, *pDrive, *pTone, *pBias, *pLevel, *pOrder,
                       *pCompOn, *pRatio, *pCompIn, *pCompOut, *pAttack, *pRelease, *pKnee, *pGrit, *pCompMix, *pScHpf, *pCompPos, *pWidth,
                       *pGateOn, *pGKey, *pGThr, *pGHold, *pGRel, *pGRange;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VrProcessor)
};
