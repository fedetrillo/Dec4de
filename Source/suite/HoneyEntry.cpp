#include "AmpDef.h"
#include "../dsp/HoneyPreamp.h"
#include "../dsp/SpeakerBank.h"
#include "../honey/HoneyFace.h"
#include "../honey/HoneyParams.h"

namespace
{
class HoneyVoice : public AmpVoice      // same handling as HoneyProcessor
{
public:
    HoneyVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        int i = 0;
        for (auto* id : { "drive", "tone", "volume", "battery" }) pKnob[i++] = s.getRawParameterValue (pre + id);
        supply = 9.2f;
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q)
        {
            preamp[q].setParams (params());
            preamp[q].prepare (s.circuitRate[q]);
            power[q].prepare (s.circuitRate[q]);
            power[q].setBattery (sKnob[3].getCurrentValue());
            restPreamp[q] = preamp[q]; restPower[q] = power[q];
        }
    }
    void reset (int q) override
    {
        snap();
        preamp[q] = restPreamp[q]; preamp[q].setParams (params());
        power[q] = restPower[q]; power[q].setBattery (sKnob[3].getCurrentValue());
    }
    void beginBlock (const Transport&) override { for (int k = 0; k < 4; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f); }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (juce::jmax (0, n - 1)); k.getNextValue(); }
        preamp[q].setParams (params());
        power[q].setBattery (sKnob[3].getCurrentValue());
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (honeykit::kSpeakerToFS * power[q].process (preamp[q].process (in[i] * honeykit::kVoltsPerFS)));
        supply.store ((float) (6.8 + 2.4 * sKnob[3].getCurrentValue() - power[q].sagVolts()));
    }
private:
    decade::HoneyPreamp::Params params() const { return { sKnob[0].getCurrentValue(), sKnob[1].getCurrentValue(), sKnob[2].getCurrentValue() }; }
    void snap() { for (int k = 0; k < 4; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f); }
    decade::HoneyPreamp preamp[2], restPreamp[2];       // [quality]; rest = just switched on, already settled
    decade::Tda7052 power[2], restPower[2];
    juce::SmoothedValue<float> sKnob[4];
    std::atomic<float>* pKnob[4];
};

// BATTERY, with the cell that shows its charge and how it sags
class HoneyCards : public AmpCards
{
public:
    HoneyCards (juce::AudioProcessorValueTreeState& s, const juce::String& pre) : battery (s, pre + "battery", "BATTERY")
    {
        battery.slider.setTooltip ("How charged the 9 V battery is: a tired one clips earlier and sags on loud notes");
        addAndMakeVisible (battery);
    }
    int width() const override { return 210; }
    void tick() override
    {
        if (supply == nullptr) return;
        const float v = supply->load();
        volts = v < volts ? v : volts + 0.15f * (v - volts);
        repaint (gauge.expanded (2, 20));
    }
    void paint (juce::Graphics& g) override
    {
        paintCard (g, getLocalBounds(), "POWER", true, false);
        paintBatteryGauge (g, gauge.toFloat(), volts);
    }
    void resized() override
    {
        auto r = getLocalBounds().reduced (10, 8).withTrimmedTop (26);
        battery.setBounds (r.removeFromLeft (80).withSizeKeepingCentre (80, 100));
        r.removeFromLeft (8);
        gauge = r.withSizeKeepingCentre (r.getWidth(), 34).translated (0, -8);
    }
private:
    MiniKnob battery;
    juce::Rectangle<int> gauge;
    float volts = 9.2f;
};

// the plugin has its own order of cabs ("cabtype": 2" mini, 5", 6", 8", 10", 12", IR)
const std::vector<decade::FactoryPreset>& suitePresets()
{
    static const auto p = []
    {
        auto list = honeykit::presets();
        for (auto& preset : list)
            for (auto& v : preset.values)
                if (juce::String (v.first) == "cabtype")
                    v = { "cabmodel", v.second < 0.5f ? (float) decade::SpeakerBank::own : (float) decade::SpeakerBank::pig5 + v.second - 1.0f };
        return list;
    }();
    return p;
}
}

AmpDef honeyAmp()
{
    return { "hy_", "HON3Y", "Matchbox practice amp on a 9 V battery, with a 2\" speaker", "Danelectro Honeytone N-10", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::mini2,
             { 17, -4.5f, -2.5f, -7, -9.5f, -5.5f },
             &suitePresets, &honeykit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<HoneyVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<FittedFace<HoneyFace>> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<HoneyCards> (s, p); },
             true };
}
