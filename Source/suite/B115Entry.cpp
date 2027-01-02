#include "AmpDef.h"
#include "../dsp/B115Preamp.h"
#include "../dsp/Compressor.h"
#include "../dsp/SpeakerBank.h"
#include "../b115/B115Face.h"
#include "../b115/B115Params.h"

namespace
{
class B115Voice : public AmpVoice      // same handling as B115Processor: compressor -> three valves with the EQ between them
{
public:
    B115Voice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        for (int k = 0; k < b115kit::kNumKnobs; ++k) pKnob[k] = P (b115kit::kKnobIds[k]);
        pUltraLo = P ("ultralo"); pUltraHi = P ("ultrahi");
        pCompOn = P ("compon"); pThr = P ("compthr"); pRatio = P ("compratio"); pAtt = P ("compatt"); pRel = P ("comprel"); pKnee = P ("compknee");
        pMakeup = P ("compmakeup"); pMix = P ("compmix"); pHpf = P ("comphpf"); pDetect = P ("compdetect"); pAutoRel = P ("compautorel"); pAutoMk = P ("compautomk");
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        snap();
        for (int q = 0; q < 2; ++q) { preamp[q].prepare (s.circuitRate[q]); preamp[q].setParams (params()); }
        comp.prepare (s.sampleRate); setComp();
    }
    void reset (int q) override { snap(); preamp[q].setParams (params()); preamp[q].reset(); setComp(); comp.reset(); }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < b115kit::kNumKnobs; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        setComp();
        compOn = pCompOn->load() > 0.5f;
        if (! compOn) comp.reset();
        reduction = 0.0f; gainReduction.store (0.0f);
    }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (n - 1); k.getNextValue(); }
        preamp[q].setParams (params());
    }
    void before (float* x, int n) override
    {
        if (! compOn) return;
        for (int i = 0; i < n; ++i) { x[i] = (float) comp.process (x[i]); reduction = juce::jmax (reduction, (float) comp.gainReductionDb()); }
        gainReduction.store (reduction);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        for (int i = 0; i < n; ++i) out[i] = (float) (kMakeup * b115kit::kOutToFS * preamp[q].process (in[i] * b115kit::kVoltsPerFS));
    }
private:
    static constexpr double kMakeup = 4.0;       // its line output is quiet next to the other amps: +12 dB, so that LEVEL sits near the middle
    decade::B115Preamp::Params params() const
    {
        decade::B115Preamp::Params c;
        c.gain = sKnob[0].getCurrentValue(); c.bass = sKnob[1].getCurrentValue(); c.loMid = sKnob[2].getCurrentValue();
        c.hiMid = sKnob[3].getCurrentValue(); c.treble = sKnob[4].getCurrentValue(); c.volume = sKnob[5].getCurrentValue();
        c.ultraLo = pUltraLo->load() > 0.5f; c.ultraHi = pUltraHi->load() > 0.5f;
        return c;
    }
    void setComp()
    {
        decade::Compressor::Params c;
        c.thresholdDb = pThr->load(); c.ratio = pRatio->load(); c.kneeDb = pKnee->load();
        c.attackMs = pAtt->load(); c.releaseMs = pRel->load(); c.scHpfHz = pHpf->load();
        c.makeupDb = pMakeup->load(); c.mix = pMix->load();
        c.rms = pDetect->load() > 0.5f; c.autoRelease = pAutoRel->load() > 0.5f; c.autoMakeup = pAutoMk->load() > 0.5f;
        comp.setParams (c);
    }
    void snap() { for (int k = 0; k < b115kit::kNumKnobs; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f); }
    decade::B115Preamp preamp[2];      // [quality]
    decade::Compressor comp;
    juce::SmoothedValue<float> sKnob[b115kit::kNumKnobs];
    bool compOn = false;
    float reduction = 0.0f;
    std::atomic<float> *pKnob[b115kit::kNumKnobs], *pUltraLo, *pUltraHi, *pCompOn, *pThr, *pRatio, *pAtt, *pRel, *pKnee, *pMakeup, *pMix, *pHpf, *pDetect, *pAutoRel, *pAutoMk;
};

// The compressor of the plugin, whole
class B115Cards : public AmpCards
{
public:
    B115Cards (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : onAtt (s, pre + "compon", on), autoRelAtt (s, pre + "compautorel", autoRel), autoMkAtt (s, pre + "compautomk", autoMk), detect (s, pre + "compdetect", { "PEAK", "RMS" }),
          thr (s, pre + "compthr", "THRESH"), ratio (s, pre + "compratio", "RATIO"), att (s, pre + "compatt", "ATTACK"), rel (s, pre + "comprel", "RELEASE"),
          knee (s, pre + "compknee", "KNEE"), hpf (s, pre + "comphpf", "SC HPF"), makeup (s, pre + "compmakeup", "MAKEUP"), mix (s, pre + "compmix", "MIX")
    {
        on.setButtonText ("COMP"); autoRel.setButtonText ("AUTO REL"); autoMk.setButtonText ("AUTO GAIN");
        on.setTooltip ("Compressor at the very start of the chain, before the input valve");
        autoRel.setTooltip ("Program-dependent release: fast after short peaks, slower after long loud passages");
        autoMk.setTooltip ("Adds makeup gain from the threshold and ratio, on top of MAKEUP");
        hpf.slider.setTooltip ("Side-chain high-pass: the compressor stops reacting to the lowest notes");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &on, &autoRel, &autoMk, &detect, &thr, &ratio, &att, &rel, &knee, &hpf, &makeup, &mix }) addAndMakeVisible (c);
        tick();
    }
    int width() const override { return 520; }
    void tick() override
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &autoRel, &autoMk, &detect, &thr, &ratio, &att, &rel, &knee, &hpf, &makeup, &mix }) c->setAlpha (on.getToggleState() ? 1.0f : 0.45f);
        if (gainReduction != nullptr) { shown = juce::jmax (gainReduction->load(), shown * 0.85f); repaint (meter.expanded (2, 16)); }
    }
    void paint (juce::Graphics& g) override
    {
        paintCard (g, getLocalBounds(), {}, true, false);
        const auto m = meter.toFloat();       // gain reduction, 0..20 dB, from the right
        g.setColour (juce::Colour (0xff26272a)); g.fillRoundedRectangle (m, 1.5f);
        if (shown > 0.05f)
        {
            g.setColour (ui::led);
            g.fillRoundedRectangle (m.withLeft (m.getRight() - m.getWidth() * juce::jmin (1.0f, shown / 20.0f)), 1.5f);
        }
        g.setColour (ui::textFaint); g.setFont (ui::Fonts::get().interMed (10.0f));
        g.drawText ("GR " + juce::String (shown, 1), meter.withY (meter.getY() - 16).withHeight (14), juce::Justification::centredRight, false);
    }
    void resized() override
    {
        auto in = getLocalBounds().reduced (12, 10);
        auto head = in.removeFromTop (26);
        auto put = [&head] (juce::Component& c, int w, int h) { c.setBounds (head.removeFromLeft (w).withSizeKeepingCentre (w, h)); head.removeFromLeft (8); };
        put (on, 84, 24); put (detect, 100, 26); put (autoRel, 112, 24); put (autoMk, 118, 24);
        meter = head.withTrimmedLeft (2).withSizeKeepingCentre (head.getWidth() - 2, 4).translated (0, 6);
        in.removeFromTop (6);
        layoutRow (in, { &thr, &ratio, &att, &rel, &knee, &hpf, &makeup, &mix }, 62, 100);
    }
private:
    juce::ToggleButton on, autoRel, autoMk;
    juce::AudioProcessorValueTreeState::ButtonAttachment onAtt, autoRelAtt, autoMkAtt;
    Segmented detect;
    MiniKnob thr, ratio, att, rel, knee, hpf, makeup, mix;
    juce::Rectangle<int> meter;
    float shown = 0.0f;
};

// "cabtype" of the plugin (1x15, 4x10, 8x10) -> "cabmodel", its 1x15 being the amp's own; it has no room
const std::vector<decade::FactoryPreset>& suitePresets()
{
    static const auto p = []
    {
        using Bank = decade::SpeakerBank;
        auto list = b115kit::presets();
        for (auto& preset : list)
        {
            std::vector<std::pair<const char*, float>> v { { "roomon", 0.0f }, { "gateon", 0.0f } };
            for (auto& x : preset.values)
                if (juce::String (x.first) != "cabtype") v.push_back (x);
                else v.push_back ({ "cabmodel", (float) (x.second == 0.0f ? Bank::own : x.second == 1.0f ? Bank::bass4x10 : Bank::bass8x10) });
            preset.values = v;
        }
        return list;
    }();
    return p;
}

void addParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre, const juce::String& label)
{
    b115kit::addAmpParameters (p, pre, label);
    b115kit::addCompParameters (p, pre, label);
}
}

AmpDef b115Amp()
{
    return { "b1_", "B1-15R", "All-valve preamp of a 70s 1x15 combo, with a compressor", "Ampeg B-15R", tagClean | tagCrunch, decade::SpeakerBank::bass1x15,
             { 4, 3.5f, -3.5f, -5.5f, -8.5f, -16.5f, 3.5f },
             &suitePresets, &addParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<B115Voice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<B115Face> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<B115Cards> (s, p); },
             true };
}
