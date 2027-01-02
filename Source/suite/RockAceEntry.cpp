#include "AmpDef.h"
#include "../dsp/RockAcePreamp.h"
#include "../dsp/BbdChorus.h"
#include "../dsp/SpeakerBank.h"
#include "../rockace/RockAceFace.h"
#include "../rockace/RockAceParams.h"

namespace
{
class RockAceVoice : public AmpVoice      // same handling as RockAceProcessor: the board, the LM386 and its chorus
{
public:
    RockAceVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        pModel = P ("model"); pDist = P ("dist"); pHeavy = P ("heavy"); pVol = P ("volume"); pSustain = P ("sustain"); pTone = P ("tone"); pComp = P ("comp");
        pChOn = P ("chorus"); pChRate = P ("chrate"); pChDepth = P ("chdepth"); pChMix = P ("chmix"); pChStereo = P ("chstereo");
    }
    void prepare (const Spec& s) override
    {
        for (auto* v : { &sVol, &sChMix }) v->reset (s.sampleRate, 0.03);
        snap();
        for (int q = 0; q < 2; ++q) { preamp[q].prepare (s.circuitRate[q]); preamp[q].setParams (params()); power[q].prepare (s.circuitRate[q]); lm386Rate[q] = s.circuitRate[q]; }
        chorus.prepare (s.sampleRate);
    }
    void reset (int q) override { snap(); preamp[q].setParams (params()); preamp[q].reset(); power[q].prepare (lm386Rate[q]); chorus.reset(); }
    void beginBlock (const Transport&) override
    {
        sVol.setTargetValue (volume()); sChMix.setTargetValue (chorusMix());
        match = rockacekit::match ((int) pModel->load(), pDist->load() > 0.5f, pHeavy->load() > 0.5f, pTone->load() / 10.0);
        rate = pChRate->load(); depth = pChDepth->load(); wide = pChStereo->load() > 0.5f; chorusOn = pChOn->load() > 0.5f;
        newBlock = true;
        led = reduction = 0.0;
    }
    void beginChunk (int q, int, int n) override
    {
        if (newBlock) preamp[q].setParams (params());
        newBlock = false;
        sVol.skip (juce::jmax (0, n - 1)); sVol.getNextValue();
    }
    void process (int q, const double* in, float* out, int n) override
    {
        const double vol = sVol.getCurrentValue();
        const bool phones = preamp[q].hasHeadphoneAmp();
        for (int i = 0; i < n; ++i)
        {
            const double w = preamp[q].process (in[i] * rockacekit::kVoltsPerFS);
            out[i] = (float) (match.makeup * (phones ? power[q].process (w * vol * match.toneTrim) : w * vol));
        }
        reduction = juce::jmax (reduction, preamp[q].gainReductionDb()); gainReduction.store ((float) reduction);
        led = juce::jmax (led, (double) preamp[q].ledLevel()); drive.store ((float) led);
    }
    // the chorus: part of the circuit (the X100's sits before its outputs), so before the cab.
    // STEREO = dry left, dry + chorus right (the wide headphone sound); MONO = both sides mixed
    bool stereo() const override { return true; }
    void split (float* l, float* r, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double mix = sChMix.getNextValue(), x = l[i];
            if (mix <= 1.0e-4 && ! chorusOn) continue;
            const double wet = chorus.process (x, rate, depth);
            if (wide) r[i] = (float) (x * (1.0 - mix) + wet * mix * 2.4);
            else l[i] = r[i] = (float) (x * (1.0 - 0.5 * mix) + wet * mix * 1.2);
        }
    }
private:
    float volume() const { return (float) decade::RockAcePreamp::audioTaper (pVol->load() / 10.0f); }
    float chorusMix() const { return pChOn->load() > 0.5f ? pChMix->load() : 0.0f; }
    void snap() { sVol.setCurrentAndTargetValue (volume()); sChMix.setCurrentAndTargetValue (chorusMix()); }
    decade::RockAcePreamp::Params params() const
    {
        decade::RockAcePreamp::Params c;
        c.model = juce::jlimit (0, (int) decade::RockAcePreamp::kNumModels - 1, (int) pModel->load());
        c.dist = pDist->load() > 0.5f; c.heavy = pHeavy->load() > 0.5f; c.comp = pComp->load() > 0.5f;
        c.trim = pSustain->load() / 10.0f; c.tone = pTone->load() / 10.0f;
        return c;
    }
    decade::RockAcePreamp preamp[2];   // [quality]
    decade::Lm386 power[2];
    double lm386Rate[2] { 48000.0, 48000.0 };
    decade::BbdChorus chorus;
    juce::SmoothedValue<float> sVol, sChMix;
    rockacekit::Match match;
    double rate = 0.7, depth = 0.5, led = 0.0, reduction = 0.0;
    bool wide = true, chorusOn = false, newBlock = true;
    std::atomic<float> *pModel, *pDist, *pHeavy, *pVol, *pSustain, *pTone, *pComp, *pChOn, *pChRate, *pChDepth, *pChMix, *pChStereo;
};

// INSIDE (the trimmers on its board) and CHORUS
class RockAceCards : public AmpCards
{
public:
    RockAceCards (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : pModel (s.getRawParameterValue (pre + "model")), pDist (s.getRawParameterValue (pre + "dist")),
          sustain (s, pre + "sustain", "SUSTAIN"), tone (s, pre + "tone", "TONE"),
          rate (s, pre + "chrate", "RATE"), depth (s, pre + "chdepth", "DEPTH"), mix (s, pre + "chmix", "MIX"),
          compAtt (s, pre + "comp", comp), chorusAtt (s, pre + "chorus", chorus), stereoAtt (s, pre + "chstereo", wide)
    {
        comp.setButtonText ("COMP"); chorus.setButtonText ("CHORUS"); wide.setButtonText ("STEREO");
        sustain.slider.setTooltip ("Sustain trim: the internal TP1 trimmer, the compressor's detector gain. Up = it squeezes earlier and harder");
        tone.slider.setTooltip ("Tone (mod, not on the real units): 0 = stock. Up opens the filters after the diode clipper: more harmonics, more fuzz. Distortion modes only");
        comp.setTooltip ("TJ1: the jumper that connects the compressor's detector. Off = no compression, the first stage stays at full gain (the way some players run it)");
        chorus.setTooltip ("X100-style chorus: one bucket-brigade line with a slow triangle sweep");
        wide.setTooltip ("Stereo: dry on the left, chorus on the right (the wide headphone sound). Off: both mixed on both sides");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &sustain, &tone, &comp, &chorus, &wide, &rate, &depth, &mix }) addAndMakeVisible (c);
        tick();
    }
    int width() const override { return kInside + 10 + kChorus; }
    void tick() override
    {
        const int model = (int) pModel->load();
        sustain.setAlpha (comp.getToggleState() && (model < 2 || model == 4) ? 1.0f : 0.45f);
        tone.setAlpha (model >= 2 || pDist->load() < 0.5f ? 0.45f : 1.0f);
        comp.setAlpha (model == 2 ? 0.45f : 1.0f);
        for (auto* c : std::initializer_list<juce::Component*> { &rate, &depth, &mix, &wide }) c->setAlpha (chorus.getToggleState() ? 1.0f : 0.45f);
        if (gainReduction != nullptr) { shown = 0.4f * gainReduction->load() + 0.6f * shown; repaint (meter.expanded (4, 20)); }
    }
    void paint (juce::Graphics& g) override
    {
        paintCard (g, cInside, "INSIDE", true, false);
        paintCard (g, cChorus, {}, true, false);
        auto m = meter.toFloat();       // gain reduction of the JFET compressor, 0..36 dB
        g.setColour (juce::Colour (0xff26272a)); g.fillRoundedRectangle (m, 2.0f);
        g.setColour (ui::accent); g.fillRoundedRectangle (m.withWidth (juce::jlimit (0.0f, 1.0f, shown / 36.0f) * m.getWidth()), 2.0f);
        g.setColour (ui::textDim); g.setFont (ui::Fonts::get().interMed (11.0f));
        g.drawText ("-" + juce::String (juce::roundToInt (shown)) + " dB", m.translated (0, -18.0f).withHeight (14.0f), juce::Justification::centredLeft);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        cInside = r.removeFromLeft (kInside); r.removeFromLeft (10); cChorus = r;
        auto c = cInside.reduced (12, 10); c.removeFromTop (32);
        sustain.setBounds (c.removeFromLeft (72).withSizeKeepingCentre (70, 100));
        tone.setBounds (c.removeFromLeft (72).withSizeKeepingCentre (70, 100));
        c.removeFromLeft (6);
        comp.setBounds (c.removeFromTop (30).withSizeKeepingCentre (c.getWidth(), 24));
        meter = c.withSizeKeepingCentre (c.getWidth() - 6, 8).translated (0, 8);
        layoutRow (layoutCardHeader (cChorus, &chorus, 104, &wide, 98), { &rate, &depth, &mix }, 66, 100);
    }
private:
    static constexpr int kInside = 258, kChorus = 236;
    std::atomic<float> *pModel, *pDist;
    MiniKnob sustain, tone, rate, depth, mix;
    juce::ToggleButton comp, chorus, wide;
    juce::AudioProcessorValueTreeState::ButtonAttachment compAtt, chorusAtt, stereoAtt;
    juce::Rectangle<int> cInside, cChorus, meter;
    float shown = 0.0f;
};

// the first seven of the plugin's "cabtype" are the same as here; its ORIG is this amp's own (no speaker)
const std::vector<decade::FactoryPreset>& suitePresets()
{
    static const auto p = []
    {
        auto list = rockacekit::presets();
        for (auto& preset : list)
        {
            bool size = false;
            for (auto& v : preset.values)
            {
                if (juce::String (v.first) == "cabtype") v.first = "cabmodel";
                size = size || juce::String (v.first) == "roomsize";
            }
            if (! size) preset.values.push_back ({ "roomsize", 0.35f });    // where the plugin starts, a bit bigger than the suite
        }
        return list;
    }();
    return p;
}

void addParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre, const juce::String& label)
{
    rockacekit::addAmpParameters (p, pre, label);
    rockacekit::addChorusParameters (p, pre, label);
}
}

AmpDef rockAceAmp()
{
    return { "ra_", "R0CK 4CE", "Five 80s headphone amps, with their compressor and stereo chorus", "Rockman Ace and X100, Mockman 2.0", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::headphones,
             { -4.5f, -1.5f, 0.5f, -6.5f, -1.5f, -1.5f, -3.5f, -3.5f, -3, -3.5f, -2.5f, 1.5f, -3, -1, -2.5f },
             &suitePresets, &addParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<RockAceVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<RockAceFace> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<RockAceCards> (s, p); } };
}
