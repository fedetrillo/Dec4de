#include "AmpDef.h"
#include "../dsp/MvalveAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../mvalve/MvalveFace.h"
#include "../mvalve/MvalveParams.h"

namespace
{
class MvalveVoice : public AmpVoice
{
public:
    MvalveVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "drive", "master", "hi1", "mid1", "lo1", "vol", "hi2", "mid2", "lo2", "reverb" }) pKnob[i++] = P (id); }
        pTube = P ("tube"); pMix = P ("mix");
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        switches();
    }
    void beginChunk (int q, int, int n) override
    {
        setKnobs ([&] (int k) { auto& s = sKnob[k]; s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); });
        amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (amp[q].process (in[i]) * mvalvekit::kSpeakerToFS);
        supply.store ((float) amp[q].supply());
        drive.store ((float) amp[q].level());
    }
private:
    static constexpr int kKnobs = 10;
    template <typename F> void setKnobs (F&& v)
    {
        c.drive = v (0); c.master = v (1); c.hi1 = v (2); c.mid1 = v (3); c.lo1 = v (4);
        c.vol = v (5); c.hi2 = v (6); c.mid2 = v (7); c.lo2 = v (8); c.reverb = v (9);
    }
    void switches()
    {
        const bool t = pTube->load() > 0.5f, m = pMix->load() > 0.5f;
        c.tube = t || m; c.clean = ! t || m;
    }
    void snap()
    {
        switches();
        setKnobs ([this] (int k) { return pKnob[k]->load() / 10.0; });
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
    }
    decade::MvalveAmp amp[2];        // [quality]
    decade::MvalveAmp::Params c;
    juce::SmoothedValue<float> sKnob[kKnobs];
    std::atomic<float> *pKnob[kKnobs], *pTube, *pMix;
};
}

AmpDef mvalveAmp()
{
    return { "mv_", "MV4LV3", "100 W American hybrid of the nineties: a starved 12AX7 channel, a clean one, MOSFET output", "Tube Works 7100", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::open1x12,
             { 5.5f, 6, 4, -0.5f, 1, -3, 9, 6, -11, 3 },
             &mvalvekit::presets, &mvalvekit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<MvalveVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<MvalveFace> (s, p, v); } };
}
