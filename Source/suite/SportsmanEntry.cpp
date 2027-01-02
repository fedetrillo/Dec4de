#include "AmpDef.h"
#include "../dsp/SportsmanAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../sportsman/SportsmanFace.h"
#include "../sportsman/SportsmanParams.h"

namespace
{
class SportsmanVoice : public AmpVoice      // same handling as SportsmanProcessor
{
public:
    SportsmanVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "stdvolume", "stdtone", "volume", "tone", "speed", "intensity", "reverb" }) pKnob[i++] = P (id); }
        pChannel = P ("channel"); pStdJack = P ("stdjack"); pFxJack = P ("fxjack"); pPhase = P ("phase");
        pTremSw = P ("tremsw"); pRevSw = P ("revsw"); pStandby = P ("standby");
    }
    void prepare (const Spec& s) override
    {
        const double sampleRate = s.sampleRate;
        for (auto& k : sKnob) k.reset (sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < 7; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        switches();
    }
    void beginChunk (int q, int, int n) override
    {
        setKnobs ([&] (int k) { auto& s = sKnob[k]; s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); });
        amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * sportsmankit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
    }
private:
    template <typename F> void setKnobs (F&& v)
    {
        c.stdVolume = v (0); c.stdTone = v (1); c.volume = v (2); c.tone = v (3); c.speed = v (4); c.intensity = v (5); c.reverb = v (6);
    }
    void switches()
    {
        const int ch = (int) pChannel->load();
        c.stdIn = ch != 1; c.fxIn = ch != 0;
        c.stdHigh = pStdJack->load() < 0.5f; c.fxHigh = pFxJack->load() < 0.5f;
        c.flip = ch == 2 && pPhase->load() > 0.5f;
        c.tremOn = pTremSw->load() > 0.5f; c.reverbOn = pRevSw->load() > 0.5f;
        c.standby = pStandby->load() > 0.5f;
    }
    void snap()
    {
        switches();
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < 7; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    decade::SportsmanAmp amp[2];        // [quality]
    decade::SportsmanAmp::Params c;
    juce::SmoothedValue<float> sKnob[7];
    std::atomic<float> *pKnob[7], *pChannel, *pStdJack, *pFxJack, *pPhase, *pTremSw, *pRevSw, *pStandby;
};
}

AmpDef sportsmanAmp()
{
    return { "sp_", "SP0RTSM4N", "Two channels, tremolo and spring reverb, 2x12\"", "Supro Sportsman S6698", tagClean | tagCrunch, decade::SpeakerBank::sportsman2x12,
             { 1, 1.5f, 0.5f, 1.5f, 3.5f, -3, -9, -10.5f, -3.5f, 2, 0 },
             &sportsmankit::presets, &sportsmankit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<SportsmanVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<SportsmanFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<SwitchCard> (s, p + "channel", "INPUT", juce::StringArray { "STANDARD", "TREM-REV", "BOTH" }, 270); } };
}
