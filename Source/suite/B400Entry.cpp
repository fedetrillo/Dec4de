#include "AmpDef.h"
#include "../dsp/Bass400Preamp.h"
#include "../dsp/SpeakerBank.h"
#include "../b400/B400Face.h"
#include "../b400/B400Params.h"

namespace
{
class B400Voice : public AmpVoice      // same handling as B400Processor: one channel or both -> passive mix -> sag -> power amp
{
public:
    B400Voice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        int k = 0;
        for (auto* id : { "vol1", "harm", "level", "slope", "vol2", "middle", "bass", "treble" }) pKnob[k++] = s.getRawParameterValue (b400kit::ownId (pre, id));
        for (auto* id : b400kit::kBandIds) pKnob[k++] = s.getRawParameterValue (pre + id);
        pChannel = s.getRawParameterValue (pre + "channel"); pFoot = s.getRawParameterValue (pre + "harmon"); pJack = s.getRawParameterValue (pre + "injack");
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        for (auto& m : sMix) m.reset (s.sampleRate, 0.03);
        snap();
        for (int q = 0; q < 2; ++q)
        {
            ch1[q].setParams (params1()); ch1[q].prepare (s.circuitRate[q]);
            ch2[q].setParams (params2()); ch2[q].prepare (s.circuitRate[q]);
            sag[q].prepare (s.circuitRate[q]);
            rest1[q] = ch1[q]; rest2[q] = ch2[q];
        }
    }
    void reset (int q) override
    {
        snap();
        ch1[q] = rest1[q]; ch1[q].setParams (params1());      // not their reset(): that also takes the supply away, and it thumps coming back
        ch2[q] = rest2[q]; ch2[q].setParams (params2());
        sag[q].reset();
    }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        for (int c = 0; c < 2; ++c) sMix[c].setTargetValue (inUse (c));
    }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (n - 1); k.getNextValue(); }
        for (auto& m : sMix) { m.skip (n - 1); m.getNextValue(); }
        ch1[q].setParams (params1()); ch2[q].setParams (params2());
    }
    void process (int q, const double* in, float* out, int n) override
    {
        const double g1 = sMix[0].getCurrentValue(), g2 = sMix[1].getCurrentValue();
        for (int i = 0; i < n; ++i)
        {
            const double v = in[i] * b400kit::kVoltsPerFS;
            double y = 0.0;
            // only the channels in use are simulated; both outputs meet through 10k resistors
            if (g1 > 1.0e-4) y += g1 * ch1[q].process (v);
            if (g2 > 1.0e-4) y += g2 * ch2[q].process (v);
            out[i] = (float) (b400kit::kPowerToFS * decade::bass400PowerAmp (b400kit::kSagMakeup * sag[q].process (y * b400kit::kDrive)));
        }
    }
private:
    static constexpr int kKnobs = 14;
    float inUse (int channel) const { return (int) pChannel->load() != 1 - channel ? 1.0f : 0.0f; }      // 0 distortion, 1 normal, 2 both
    bool lowJack() const { return pJack->load() > 0.5f; }
    decade::Bass400Ch1::Params params1() const
    {
        decade::Bass400Ch1::Params p;
        p.volume = sKnob[0].getCurrentValue(); p.harmonics = sKnob[1].getCurrentValue(); p.level = sKnob[2].getCurrentValue(); p.slope = sKnob[3].getCurrentValue();
        p.harmOn = pFoot->load() > 0.5f; p.lowJack = lowJack();
        for (int k = 0; k < 6; ++k) p.band[(size_t) k] = sKnob[8 + k].getCurrentValue();
        return p;
    }
    decade::Bass400Ch2::Params params2() const
    {
        return { sKnob[4].getCurrentValue(), sKnob[5].getCurrentValue(), sKnob[6].getCurrentValue(), sKnob[7].getCurrentValue(), lowJack() };
    }
    void snap()
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        for (int c = 0; c < 2; ++c) sMix[c].setCurrentAndTargetValue (inUse (c));
    }
    decade::Bass400Ch1 ch1[2], rest1[2];      // [quality]; rest = just switched on
    decade::Bass400Ch2 ch2[2], rest2[2];
    decade::Bass400Sag sag[2];
    juce::SmoothedValue<float> sKnob[kKnobs], sMix[2];
    std::atomic<float> *pKnob[kKnobs], *pChannel, *pFoot, *pJack;
};

// "cabtype" of the plugin -> "cabmodel" (its 1x15 is the amp's own here); it has no room
const std::vector<decade::FactoryPreset>& suitePresets()
{
    static const auto p = []
    {
        using Bank = decade::SpeakerBank;
        auto list = b400kit::presets();
        for (auto& preset : list)
        {
            std::vector<std::pair<const char*, float>> v { { "roomon", 0.0f }, { "injack", 0.0f } };
            for (auto& x : preset.values)
                if (const juce::String id (x.first); id == "cabtype") v.push_back ({ "cabmodel", x.second == 0.0f ? (float) Bank::own : (float) Bank::bass1x15 + x.second });
                else v.push_back ({ id == "level" ? "levelknob" : x.first, x.second });
            preset.values = v;
        }
        return list;
    }();
    return p;
}

void addParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre, const juce::String& label)
{
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { pre + "injack", 1 }, label + "Input Jack", juce::StringArray { "High", "Low" }, 0));
    b400kit::addAmpParameters (p, pre, label);
}
}

AmpDef b400Amp()
{
    return { "b4_", "B4SS 400", "70s solid-state head, two channels and a six-band EQ", "Peavey Bass 400", tagClean | tagCrunch, decade::SpeakerBank::bass1x15,
             { -1.5f, -6, -1, 1, -7 },
             &suitePresets, &addParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<B400Voice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<FittedFace<B400Face>> (s, p); },
             nullptr, true };
}
