#include "AmpDef.h"
#include "../dsp/MahaffayAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../mahaffay/MahaffayFace.h"
#include "../mahaffay/MahaffayParams.h"

namespace
{
class MahaffayVoice : public AmpVoice      // same handling as MahaffayProcessor
{
public:
    MahaffayVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "gain", "volume", "tone" }) pKnob[i++] = P (id); }
        pPad = P ("gainmode"); pFoot = P ("foot"); pOutSel = P ("outsel");
        supply = 134.8f;
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        sLine.reset (s.sampleRate, 0.03);
        snap();
        for (int q = 0; q < 2; ++q) { amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < 3; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        sLine.setTargetValue (pOutSel->load() > 0.5f ? 1.0f : 0.0f);
        c.pad = pad();
        peak = 0.0;
    }
    void beginChunk (int q, int, int n) override
    {
        auto next = [n] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); };
        c.gain = next (sKnob[0]); c.volume = next (sKnob[1]); c.tone = next (sKnob[2]);
        amp[q].setParams (c);
        line = next (sLine);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double spk = amp[q].process (in[i] * mahaffaykit::kVoltsPerFS);
            out[i] = (float) ((1.0 - line) * spk * mahaffaykit::kSpeakerToFS + line * amp[q].lineOut() * mahaffaykit::kLineToFS);
            peak = juce::jmax (peak, std::abs (spk));
        }
        drive.store ((float) (peak / 1.2));
        supply.store ((float) amp[q].supplyA());
    }
private:
    int pad() const { return pFoot->load() > 0.5f ? juce::jlimit (0, 2, (int) pPad->load()) : (int) decade::MahaffayAmp::padNone; }
    void snap()
    {
        c.gain = pKnob[0]->load() / 10.0; c.volume = pKnob[1]->load() / 10.0; c.tone = pKnob[2]->load() / 10.0; c.pad = pad();
        for (int k = 0; k < 3; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        sLine.setCurrentAndTargetValue (pOutSel->load() > 0.5f ? 1.0f : 0.0f);
    }
    decade::MahaffayAmp amp[2];        // [quality]
    decade::MahaffayAmp::Params c;
    juce::SmoothedValue<float> sKnob[3], sLine;
    double line = 0.0, peak = 0.0;
    std::atomic<float> *pKnob[3], *pPad, *pFoot, *pOutSel;
};
}

AmpDef mahaffayAmp()
{
    return { "mh_", "M4H4FF4Y", "Quarter-watt valve plexi, 6.5\"", "Mahaffay Quarter Watt Plexi", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::mahaffay65,
             { -2.5f, 12.5f, -13.5f, -7.5f, 4, -14, -7.5f, 3.5f },
             &mahaffaykit::presets, &mahaffaykit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<MahaffayVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<MahaffayFace> (s, p, v); } };
}
