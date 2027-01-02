#include "AmpDef.h"
#include "../dsp/Tube2Preamp.h"
#include "../dsp/SpeakerBank.h"
#include "../tube2/Tube2Face.h"
#include "../tube2/Tube2Params.h"

namespace
{
class Tube2Voice : public AmpVoice      // same handling as Tube2Processor: three channels, cross-faded
{
public:
    Tube2Voice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        for (int k = 0; k < kNumKnobs; ++k) pKnob[k] = s.getRawParameterValue (pre + tube2kit::kKnobIds[k]);
        pChannel = s.getRawParameterValue (pre + "channel");
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        fadeStep = (float) (1.0 / (0.025 * s.sampleRate));
        snap();
        for (int q = 0; q < 2; ++q)
            for (int ch = 0; ch < 3; ++ch) { amp[q][ch].prepare (s.circuitRate[q]); amp[q][ch].setParams (params (ch)); }
    }
    void reset (int q) override
    {
        snap();
        for (int ch = 0; ch < 3; ++ch) { amp[q][ch].setParams (params (ch)); amp[q][ch].reset(); }
    }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kNumKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        peak = 0.0f;
    }
    void beginChunk (int q, int, int n) override
    {
        if (const int want = channel(); want != active)      // the old channel fades out while the new one fades in
        {
            fadeFrom = active; active = want; fadePos = 0.0f;
            amp[q][active].reset();
        }
        for (auto& k : sKnob) { k.skip (juce::jmax (0, n - 1)); k.getNextValue(); }
        amp[q][active].setParams (params (active));
        if (fadeFrom >= 0) amp[q][fadeFrom].setParams (params (fadeFrom));
        chunk = n;
    }
    void process (int q, const double* in, float* out, int n) override
    {
        const float step = fadeStep * (float) chunk / (float) n;
        for (int i = 0; i < n; ++i)
        {
            const double v = in[i] * tube2kit::kVoltsPerFS;
            double y = amp[q][active].process (v);
            if (fadeFrom >= 0)
            {
                const double g = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::pi * fadePos);
                y = g * y + (1.0 - g) * amp[q][fadeFrom].process (v);
                fadePos += step;
                if (fadePos >= 1.0f) { fadePos = 1.0f; fadeFrom = -1; }
            }
            out[i] = (float) (tube2kit::kOutToFS * y);
            peak = juce::jmax (peak, std::abs (out[i]));
        }
        drive.store (peak);
    }
private:
    enum K { kVol1, kGain2, kVol2, kGain3, kVoice3, kVol3, kBass, kMid, kTreble, kMaster, kNumKnobs };
    int channel() const { return juce::jlimit (0, 2, (int) pChannel->load()); }
    decade::Tube2Preamp::Params params (int ch) const
    {
        auto v = [this] (K k) { return (double) sKnob[k].getCurrentValue(); };
        decade::Tube2Preamp::Params p;
        p.bass = v (kBass); p.mid = v (kMid); p.treble = v (kTreble); p.master = v (kMaster);
        if (ch == 0) p.volume = v (kVol1);
        if (ch == 1) { p.gain = v (kGain2); p.volume = v (kVol2); }
        if (ch == 2) { p.gain = v (kGain3); p.volume = v (kVol3); p.voicing = v (kVoice3); }
        return p;
    }
    void snap()
    {
        for (int k = 0; k < kNumKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        active = channel(); fadeFrom = -1; fadePos = 1.0f;
    }
    decade::Tube2Preamp amp[2][3] {       // [quality][channel]
        { decade::Tube2Preamp (0), decade::Tube2Preamp (1), decade::Tube2Preamp (2) },
        { decade::Tube2Preamp (0), decade::Tube2Preamp (1), decade::Tube2Preamp (2) } };
    juce::SmoothedValue<float> sKnob[kNumKnobs];
    int active = 1, fadeFrom = -1, chunk = 1;
    float fadePos = 1.0f, fadeStep = 0.01f, peak = 0.0f;
    std::atomic<float> *pKnob[kNumKnobs], *pChannel;
};
}

AmpDef tube2Amp()
{
    return { "t2_", "TUB3 II", "Three channel valve preamp: clean, crunch and lead", "Hughes & Kettner Tubeman", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::tube2sim,
             { 14, 5.5f, 2.5f, -3.5f, 2, 3.5f, 2.5f },
             &tube2kit::presets, &tube2kit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<Tube2Voice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<Tube2Face> (s, p); },
             nullptr, true };
}
