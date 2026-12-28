#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "../dsp/VintageRoom.h"
#include "../dsp/Tk46.h"
#include "../dsp/Filters.h"

// VrEngine: the whole sound of V1NT4GE R00M between the plugin's INPUT and OUTPUT, for that plugin and for the reverb suite.
// Its parameters go by the names of the plugin with a prefix of your choice.
//
//   in -> mono feed -> [FET COMP if it is in the ROOM FEED] -> SPEAKER -> ROOM + MICS (stereo) -> level normalisation
//      -> TK46 PREAMP and FET COMP (order selectable; preamp oversampled) -> GATE -> WIDTH -> WET / DRY (dry delayed to match)
class VrEngine
{
public:
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    static const std::vector<Preset>& presets();
    static const std::vector<const char*>& sectionIds();      // what a preset sets: these go to their defaults first
    static void addParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>&, const juce::String& prefix, const juce::String& named);

    VrEngine (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void prepare (double sampleRate, int samplesPerBlock);
    void reset();
    void process (float* left, float* right, int numSamples, bool bestQuality);     // in place
    int latency() const { return latMax; }

    // room drawing for the editor (written by the audio thread once per block)
    struct GeoSnap { std::atomic<float> Lx { 5.6f }, Ly { 4.1f }, Lz { 2.8f }, sx { 1.1f }, sy { 2.0f }, mx { 2.5f }, my0 { 1.4f }, my1 { 2.6f }, mz { 1.2f }; } geo;
    std::atomic<bool> gateOpenFlag { false };
    std::atomic<float> compGR { 0.0f }, wetLevel { 0.0f }, preLevel { 0.0f };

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
    bool best = false;

    juce::SmoothedValue<float> sMix, sDrive, sLevel, sWidth, sClose;
    juce::SmoothedValue<float> sChar, sSize, sDecay, sDist, sHeight, sSpread, sEarly;
    juce::SmoothedValue<float> sLoDec, sHiDec, sDiff, sModes, sSpkTone, sAim, sTone, sBias;

    void runPreamp (float* L, float* R, int numSamples, bool preOn);
    void runComp (float* L, float* R, int numSamples, bool compOn);

    void snap();
    std::atomic<float> *pMix, *pChar, *pDecay,
                       *pSpkOn, *pCab, *pPush, *pSpkTone, *pAim,
                       *pRoomOn, *pSize, *pEarly, *pDiff, *pPreDly, *pLoDec, *pHiDec, *pModes,
                       *pMicOn, *pMicType, *pDist, *pHeight, *pSpread, *pClose, *pMono,
                       *pPreOn, *pPreIn, *pDrive, *pTone, *pBias, *pLevel, *pOrder,
                       *pCompOn, *pRatio, *pCompIn, *pCompOut, *pAttack, *pRelease, *pKnee, *pGrit, *pCompMix, *pScHpf, *pCompPos, *pWidth,
                       *pGateOn, *pGKey, *pGThr, *pGHold, *pGRel, *pGRange;

    JUCE_DECLARE_NON_COPYABLE (VrEngine)
};
