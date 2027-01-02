#include "AmpDef.h"
#include "../dsp/AmperAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../amper/AmperFace.h"
#include "../amper/AmperParams.h"

namespace
{
class AmperVoice : public AmpVoice      // same handling as AmperProcessor; its CON key is the suite's POWER
{
public:
    AmperVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "volume", "gain", "rate", "depth", "miclevel" }) pKnob[i++] = P (id); }
        pTrem = P ("trem"); pDes = P ("des"); pWear = P ("wear"); pOutSel = P ("outsel"); pMic = P ("micro");
        supply = 9.4f;
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        sBattery.reset (s.sampleRate, 0.05); sMic.reset (s.sampleRate, 0.03);
        snap();
        for (int q = 0; q < 2; ++q) { amp[q].setParams (c); amp[q].prepare (s.circuitRate[q]); trem[q].prepare (s.circuitRate[q]); }
    }
    void reset (int q) override { snap(); amp[q].setParams (c); amp[q].reset(); trem[q].reset(); }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < 5; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        sBattery.setTargetValue (battery()); sMic.setTargetValue (pMic->load() > 0.5f ? 1.0f : 0.0f);
        tremOn = pTrem->load() > 0.5f;
        peak = 0.0f;
    }
    void beginChunk (int q, int, int n) override
    {
        auto next = [n] (juce::SmoothedValue<float>& s) { s.skip (juce::jmax (0, n - 1)); return (double) s.getNextValue(); };
        c.volume = next (sKnob[0]); c.gain = next (sKnob[1]); rate = next (sKnob[2]); depth = next (sKnob[3]); c.level = next (sKnob[4]);
        c.battery = next (sBattery); c.mic = next (sMic);
        amp[q].setParams (c);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double tg = trem[q].next (rate, depth, tremOn);
            out[i] = (float) amp[q].process (in[i] * amperkit::kVoltsPerFS, tg);
            peak = juce::jmax (peak, std::abs (out[i]));
        }
        drive.store ((float) amp[q].drive (peak));
        supply.store ((float) amp[q].supply());
        lfo.store (tremOn ? (float) trem[q].lfo() : 0.5f);
    }
    int speaker (int own) const override { return pOutSel->load() > 0.5f ? (int) decade::SpeakerBank::earpiece : own; }
private:
    float battery() const { return pDes->load() > 0.5f ? 1.0f - 0.1f * pWear->load() : 1.0f; }
    void snap()
    {
        c.volume = pKnob[0]->load() / 10.0; c.gain = pKnob[1]->load() / 10.0; c.level = pKnob[4]->load() / 10.0;
        c.battery = battery(); c.mic = pMic->load() > 0.5f ? 1.0 : 0.0;
        for (int k = 0; k < 5; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        sBattery.setCurrentAndTargetValue (battery()); sMic.setCurrentAndTargetValue ((float) c.mic);
    }
    decade::AmperIntercom amp[2];       // [quality]
    decade::AmperTremolo trem[2];
    decade::AmperIntercom::Params c;
    juce::SmoothedValue<float> sKnob[5], sBattery, sMic;
    double rate = 0.4, depth = 0.6;
    float peak = 0.0f;
    bool tremOn = false;
    std::atomic<float> *pKnob[5], *pTrem, *pDes, *pWear, *pOutSel, *pMic;
};

class AmperCards : public AmpCards
{
public:
    AmperCards (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : pDes (s.getRawParameterValue (pre + "des")), wear (s, pre + "wear", "WEAR"), level (s, pre + "miclevel", "LEVEL"), micAtt (s, pre + "micro", mic)
    {
        mic.setButtonText ("MIC");
        mic.setTooltip ("The earpiece of the phone used as a microphone in front of the intercom, instead of the guitar straight in. It suits voices too");
        level.slider.setTooltip ("How loud the sound reaches the earpiece");
        wear.slider.setTooltip ("How worn the supply is with the DES key down: 0 = nearly healthy, 10 = about to die");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &wear, &mic, &level }) addAndMakeVisible (c);
        tick();
    }
    int width() const override { return 236; }
    void tick() override { wear.setAlpha (pDes->load() > 0.5f ? 1.0f : 0.45f); level.setAlpha (mic.getToggleState() ? 1.0f : 0.45f); }
    void paint (juce::Graphics& g) override { paintCard (g, cSupply, "SUPPLY", true, false); paintCard (g, cMic, {}, true, false); }
    void resized() override
    {
        auto r = getLocalBounds();
        cSupply = r.removeFromLeft (108); r.removeFromLeft (10); cMic = r;
        wear.setBounds (cSupply.reduced (10, 8).withTrimmedTop (26).withSizeKeepingCentre (80, 100));
        level.setBounds (layoutCardHeader (cMic, &mic, 84, nullptr, 0).withSizeKeepingCentre (80, 100));
    }
private:
    std::atomic<float>* pDes;
    MiniKnob wear, level;
    juce::ToggleButton mic;
    juce::AudioProcessorValueTreeState::ButtonAttachment micAtt;
    juce::Rectangle<int> cSupply, cMic;
};
}

AmpDef amperAmp()
{
    return { "am_", "4MPER", "A 70s intercom amp inside a telephone, with tremolo", "a 1970s office intercom amp", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::amper,
             { 5, -6, -12, 7, 1, -4, -4.5f, -1.5f, -14, -4, 13, -2 },
             &amperkit::suitePresets, &amperkit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<AmperVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>& v) -> std::unique_ptr<AmpFace> { return std::make_unique<AmperFace> (s, p, v); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<AmperCards> (s, p); } };
}
