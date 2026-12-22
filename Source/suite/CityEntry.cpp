#include "AmpDef.h"
#include "../dsp/CityAmp.h"
#include "../dsp/Rat.h"
#include "../dsp/SpeakerBank.h"
#include "../city/CityFace.h"
#include "../city/CityParams.h"

namespace
{
class CityVoice : public AmpVoice      // same handling as CityProcessor: RAT -> preamp -> six EL34
{
public:
    CityVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        int k = 0;
        for (auto* id : { "normal", "brilliant", "bass", "middle", "treble", "presence", "ratdist", "ratfilter", "ratvol" }) pKnob[k++] = P (id);
        pJack = P ("jack"); pAtten = P ("atten"); pSag = P ("sag"); pRatOn = P ("raton"); pRatMode = P ("ratmode");
        supply = 450.0f;
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        sRat.reset (s.sampleRate, 0.02);
        snap();
        for (int q = 0; q < 2; ++q)
        {
            auto& a = amp[q];
            a.pre.prepare (s.circuitRate[q]); a.power.prepare (s.circuitRate[q]);
            a.rat.setParams (ratParams()); a.rat.setMode ((int) pRatMode->load()); a.rat.prepare (s.circuitRate[q]);
            rest[q] = a;
        }
    }
    void reset (int q) override
    {
        snap();
        amp[q] = rest[q];
        amp[q].rat.setMode ((int) pRatMode->load()); amp[q].rat.setParams (ratParams());
        setAmp (amp[q]);
    }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        sRat.setTargetValue (pRatOn->load() > 0.5f ? 1.0f : 0.0f);
        for (auto& a : amp) a.power.setSag (pSag->load());
    }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (n - 1); k.getNextValue(); }
        sRat.skip (n - 1); ratMix = sRat.getNextValue();
        ratActive = ratMix > 0.0f || sRat.isSmoothing();
        amp[q].rat.setMode ((int) pRatMode->load());
        if (ratActive) amp[q].rat.setParams (ratParams());
        setAmp (amp[q]);
    }
    void pedals (int q, double* v, int n) override
    {
        if (ratActive) for (int i = 0; i < n; ++i) v[i] = ratMix * amp[q].rat.process (v[i] * citykit::kVoltsPerFS) / citykit::kVoltsPerFS + (1.0 - ratMix) * v[i];
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (citykit::kSpeakerToFS * amp[q].power.process (amp[q].pre.process (in[i] * citykit::kVoltsPerFS)));
    }
private:
    static constexpr int kKnobs = 9;
    struct Chain { decade::Rat rat; decade::CityPreamp pre; decade::CityPowerAmp power; };
    decade::Rat::Params ratParams() const { return { sKnob[6].getCurrentValue(), sKnob[7].getCurrentValue(), sKnob[8].getCurrentValue() }; }
    void setAmp (Chain& a) const
    {
        const int jack = (int) pJack->load();
        decade::CityPreamp::Params p;
        p.normal = sKnob[0].getCurrentValue(); p.brilliant = sKnob[1].getCurrentValue();
        p.bass = sKnob[2].getCurrentValue(); p.middle = sKnob[3].getCurrentValue(); p.treble = sKnob[4].getCurrentValue();
        p.presence = sKnob[5].getCurrentValue();
        p.useNormal = jack != citykit::jackBrilliant; p.useBrilliant = jack != citykit::jackNormal; p.atten = pAtten->load() > 0.5f;
        a.pre.setParams (p); a.power.setPresence (p.presence);
    }
    void snap()
    {
        for (int k = 0; k < kKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        sRat.setCurrentAndTargetValue (pRatOn->load() > 0.5f ? 1.0f : 0.0f);
    }
    Chain amp[2], rest[2];       // [quality]; rest = just switched on
    juce::SmoothedValue<float> sKnob[kKnobs], sRat;
    std::atomic<float> *pKnob[kKnobs], *pJack, *pAtten, *pSag, *pRatOn, *pRatMode;
    float ratMix = 0.0f;
    bool ratActive = false;
};

class CityCards : public AmpCards
{
public:
    CityCards (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : ratAtt (s, pre + "raton", rat), mode (s, pre + "ratmode", { "RAT2", "TURBO", "DIRTY" }),
          dist (s, pre + "ratdist", "DISTORTION"), filter (s, pre + "ratfilter", "FILTER"), volume (s, pre + "ratvol", "VOLUME"), sag (s, pre + "sag", "SAG")
    {
        rat.setButtonText ("RAT");
        rat.setTooltip ("The distortion pedal in front of the amp, ahead of BOOST");
        sag.slider.setTooltip ("How much the supply droops when you dig in (the 450 V rail feeding six EL34s)");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &rat, &mode, &dist, &filter, &volume, &sag }) addAndMakeVisible (c);
        tick();
    }
    int width() const override { return kRat + 10 + kSag; }
    void tick() override { for (juce::Component* c : std::initializer_list<juce::Component*> { &mode, &dist, &filter, &volume }) c->setAlpha (rat.getToggleState() ? 1.0f : 0.45f); }
    void paint (juce::Graphics& g) override { paintCard (g, cRat, {}, true, false); paintCard (g, cSag, "SUPPLY", true, false); }
    void resized() override
    {
        auto r = getLocalBounds();
        cRat = r.removeFromLeft (kRat); r.removeFromLeft (10); cSag = r;
        layoutRow (layoutCardHeader (cRat, &rat, 84, &mode, 180), { &dist, &filter, &volume }, 84, 100);
        layoutRow (layoutCardHeader (cSag, nullptr, 0, nullptr, 0), { &sag }, 76, 100);
    }
private:
    static constexpr int kRat = 310, kSag = 110;
    juce::ToggleButton rat;
    juce::AudioProcessorValueTreeState::ButtonAttachment ratAtt;
    Segmented mode;
    MiniKnob dist, filter, volume, sag;
    juce::Rectangle<int> cRat, cSag;
};

// "cabtype" of the plugin -> "cabmodel" (its 4x12 V30 is the amp's own here), its room, and the RAT off unless the preset uses it
const std::vector<decade::FactoryPreset>& suitePresets()
{
    static const auto p = []
    {
        using Bank = decade::SpeakerBank;
        auto list = citykit::presets();
        for (auto& preset : list)
        {
            std::vector<std::pair<const char*, float>> v { { "roomon", 1.0f }, { "roommix", 0.12f }, { "roomsize", 0.35f }, { "sag", 0.3f }, { "raton", 0.0f } };
            for (auto& x : preset.values)
                if (juce::String (x.first) != "cabtype") v.push_back (x);
                else v.push_back ({ "cabmodel", x.second == 3.0f ? (float) Bank::own : x.second < 3.0f ? (float) Bank::open1x12 + x.second : (float) Bank::bass1x15 + x.second - 4.0f });
            preset.values = v;
        }
        return list;
    }();
    return p;
}

void addParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre, const juce::String& label)
{
    citykit::addAmpParameters (p, pre, label);
    citykit::addRatAndSag (p, pre, label);
}
}

AmpDef cityAmp()
{
    return { "ct_", "C1TY 120B", "70s British 120 W head with six EL34s, and a RAT in front. Bass too", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::closed4x12v30,
             { -2.5f, -11, 10.5f, -8.5f, -12, -8.5f, 3 },
             &suitePresets, &addParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<CityVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<FittedFace<CityFace>> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<CityCards> (s, p); },
             true };
}
