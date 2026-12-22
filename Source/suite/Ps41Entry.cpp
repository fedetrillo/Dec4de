#include "AmpDef.h"
#include "../dsp/Ps41Preamp.h"
#include "../dsp/SpeakerBank.h"
#include "../ps41/Ps41Face.h"
#include "../ps41/Ps41Params.h"

namespace
{
class Ps41Voice : public AmpVoice      // same handling as Ps41Processor
{
public:
    Ps41Voice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        for (int i = 0; i < ps41kit::kNumKnobs; ++i) pKnob[i] = s.getRawParameterValue (ps41kit::ownId (pre, ps41kit::kKnobIds[i]));
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { preamp[q].prepare (s.circuitRate[q]); preamp[q].setParams (params()); rest[q] = preamp[q]; }
    }
    void reset (int q) override { snap(); preamp[q] = rest[q]; preamp[q].setParams (params()); }
    void beginBlock (const Transport&) override
    {
        for (int i = 0; i < ps41kit::kNumKnobs; ++i) sKnob[i].setTargetValue (pKnob[i]->load() / 10.0f);
        clipPeak = 0.0f;
    }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (juce::jmax (0, n - 1)); k.getNextValue(); }
        preamp[q].setParams (params());
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double y = preamp[q].process (in[i] * ps41kit::kVoltsPerFS);
            clipPeak = juce::jmax (clipPeak, (float) std::abs (y));
            out[i] = (float) (kMakeup * ps41kit::kOutToFS * y);
        }
        drive.store (clipPeak / (float) ps41kit::kDriveSwing);
    }
private:
    static constexpr double kMakeup = 4.0;       // it comes out some 12 dB under the amps; this leaves LEVEL near its middle
    decade::Ps41Preamp::Params params() const
    {
        decade::Ps41Preamp::Params c;
        double* const v[ps41kit::kNumKnobs] { &c.preamp, &c.buzz, &c.punch, &c.crunch, &c.drive, &c.low, &c.high, &c.level };
        for (int i = 0; i < ps41kit::kNumKnobs; ++i) *v[i] = sKnob[i].getCurrentValue();
        c.mix = false;
        return c;
    }
    void snap() { for (int i = 0; i < ps41kit::kNumKnobs; ++i) sKnob[i].setCurrentAndTargetValue (pKnob[i]->load() / 10.0f); }
    decade::Ps41Preamp preamp[2], rest[2];       // [quality]; rest = just switched on
    juce::SmoothedValue<float> sKnob[ps41kit::kNumKnobs];
    std::atomic<float>* pKnob[ps41kit::kNumKnobs];
    float clipPeak = 0.0f;
};

// its LEVEL under the id it has here, and the room the plugin starts with
const std::vector<decade::FactoryPreset>& suitePresets()
{
    static const auto p = []
    {
        auto list = ps41kit::presets();
        for (auto& preset : list)
        {
            std::vector<std::pair<const char*, float>> v { { "roomon", 1.0f }, { "roommix", 0.15f }, { "roomsize", 0.3f } };
            for (auto& x : preset.values) v.push_back ({ juce::String (x.first) == "level" ? "levelknob" : x.first, x.second });
            preset.values = v;
        }
        return list;
    }();
    return p;
}
}

AmpDef ps41Amp()
{
    return { "ps_", "PS4-1", "Rack preamp with its own speaker voicing, straight to the desk. Bass too", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::direct,
             { 12.5f, 9.5f, 13, 7, 5, -1, 12, 11 },
             &suitePresets, &ps41kit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<Ps41Voice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<FittedFace<Ps41Face>> (s, p); },
             nullptr, true };
}
