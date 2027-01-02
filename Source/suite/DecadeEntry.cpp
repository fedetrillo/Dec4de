#include "AmpDef.h"
#include "../dsp/DecadePreamp.h"
#include "../dsp/BigMuff.h"
#include "../dsp/Octaver.h"
#include "../dsp/Dynamics.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../decade/DecadeFace.h"
#include "../decade/DecadeParams.h"

namespace
{
using namespace decadekit;

// The whole DIC4DE: octaver ahead of the amp (or after it, in POST), fuzz, preamp and power amp; same handling
// as DecadeOctProcessor.
class DecadeVoice : public AmpVoice
{
public:
    DecadeVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int i = 0; for (auto* id : { "pre", "low", "mid", "high", "post" }) pKnob[i++] = P (id); }
        { int i = 0; for (auto* id : { "dry", "up", "down1", "down2" }) pOct[i++] = P (id); }
        pMode = P ("mode"); pVoicing = P ("voicing"); pPowerAmp = P ("poweramp");
        pOctOn = P ("octon"); pOctPos = P ("octpos"); pTrack = P ("track"); pOctTone = P ("octtone");
        pFzDrive = P ("fuzzdrive"); pFzTone = P ("fuzztone"); pFzGate = P ("fuzzgate"); pFzBlend = P ("fuzzblend"); pFzVol = P ("fuzzvol");
    }
    void prepare (const Spec& s) override
    {
        for (int q = 0; q < 2; ++q)
        {
            preamp[q].prepare (s.circuitRate[q]);
            fuzz[q].setParams (fuzzParams()); fuzz[q].prepare (s.circuitRate[q]);
        }
        octaver.prepare (s.sampleRate);
        envClean.prepare (s.sampleRate, 5.0, 150.0); envAmp.prepare (s.sampleRate, 5.0, 150.0);
        // POST octaves are not oversampled: they lead the amp by its HQ latency in the plugin, and so they do here
        for (auto* d : { &octDelay, &cleanDelay }) { d->prepare ({ s.sampleRate, 64, 1 }); d->setDelay ((float) juce::jmax (0, s.total - s.latency[1])); }
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        for (auto* k : { &sOct[0], &sOct[1], &sOct[2], &sOct[3], &sOctGain, &sFzBlend }) k->reset (s.sampleRate, 0.03);
        sFzLevel.reset (s.sampleRate, 0.05);
        matchGain = 0.0;
        snap();
    }
    void reset (int q) override
    {
        snap();
        preamp[q].setParams (preampParams ([this] (int k) { return sKnob[k].getCurrentValue(); })); preamp[q].reset();
        fuzz[q].setParams (fuzzParams()); fuzz[q].reset();
        octaver.reset(); envClean.reset(); envAmp.reset(); octDelay.reset(); cleanDelay.reset();
        matchGain = 0.0;
    }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < 5; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        for (int k = 0; k < 4; ++k) sOct[k].setTargetValue (pOct[k]->load());
        sOctGain.setTargetValue (pOctOn->load() > 0.5f ? 1.0f : 0.0f);
        sFzBlend.setTargetValue (pFzBlend->load());
        sFzLevel.setTargetValue (fuzzLevel());
        octaver.setTracking (pTrack->load());
        octaver.setTone (pOctTone->load());
        mode = (int) pMode->load();
        stock = (int) pVoicing->load() == voicingOriginal;
        octPost = pOctPos->load() > 0.5f;
        powerAmpOn = pPowerAmp->load() > 0.5f;
        fuzzNow = fuzzParams();
    }
    void beginChunk (int q, int, int n) override
    {
        preamp[q].setParams (preampParams ([&] (int k) { sKnob[k].skip (n - 1); return sKnob[k].getNextValue(); }));
        fuzz[q].setParams (fuzzNow);
        sFzBlend.skip (n - 1); sFzLevel.skip (n - 1);
        fzWet = sFzBlend.getNextValue(); fzLevel = sFzLevel.getNextValue();
    }
    void before (float* x, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const double clean = x[i], og = sOctGain.getNextValue();
            // the octaver only runs while it is switched on (or fading out)
            const auto v = (og > 0.0 || sOctGain.isSmoothing()) ? octaver.process (clean) : decade::Octaver::Voices {};
            const double oct = og * (sOct[1].getNextValue() * v.up + sOct[2].getNextValue() * v.down1 + sOct[3].getNextValue() * v.down2);
            const double dry = 1.0 - og * (1.0 - sOct[0].getNextValue());
            cleanDelay.pushSample (0, (float) clean); cleanBuf[i] = cleanDelay.popSample (0);
            octDelay.pushSample (0, octPost ? (float) oct : 0.0f); postOct[i] = octDelay.popSample (0);
            if (! octPost) x[i] = (float) (dry * clean + oct);
        }
    }
    void process (int q, const double* in, float* out, int n) override
    {
        const double inScale = kVoltsPerFS_in * (stock ? kStockInGain : 1.0);
        for (int i = 0; i < n; ++i)
        {
            double v = in[i] * inScale;
            if (mode == modeFuzz) v = (1.0 - fzWet) * v + fzWet * fzLevel * fuzz[q].process (v);   // BLEND clean / fuzz
            v = preamp[q].process (v);
            if (powerAmpOn) v = decade::solidStatePowerAmp (v, kPowerAmpClipV);
            out[i] = (float) (v / kVoltsPerFS_out);
        }
    }
    void after (float* x, int n) override
    {
        if (! octPost) return;
        // octaves added after the amp, level-matched to the amp's envelope
        const double dry = 1.0 - sOctGain.getCurrentValue() * (1.0 - sOct[0].getCurrentValue());
        for (int i = 0; i < n; ++i)
        {
            const double ec = envClean.process (cleanBuf[i]), ea = envAmp.process (x[i]);
            const double target = ec > 2e-3 ? juce::jlimit (0.0, 12.0, ea / ec) : matchGain;
            matchGain += 0.0002 * (target - matchGain);
            const double o = matchGain * postOct[i];
            x[i] = (float) (dry * x[i] + 0.6 * std::tanh (o / 0.6));
        }
    }
    int speaker (int own) const override { return (int) pVoicing->load() == voicingOriginal ? (int) decade::SpeakerBank::decade8stock : own; }
private:
    decade::BigMuff::Params fuzzParams() const { return { pFzDrive->load(), pFzTone->load(), pFzGate->load() }; }
    float fuzzLevel() const { return (float) (muffMakeup (pFzDrive->load()) * juce::Decibels::decibelsToGain (pFzVol->load())); }
    template <typename F> decade::DecadePreamp::Params preampParams (F&& v) const
    {
        decade::DecadePreamp::Params p;
        p.pre = v (0); p.low = v (1); p.mid = v (2); p.high = v (3); p.post = v (4);
        p.saturation = (int) pMode->load() == modeSaturation;
        return p;
    }
    void snap()
    {
        for (int k = 0; k < 5; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        for (int k = 0; k < 4; ++k) sOct[k].setCurrentAndTargetValue (pOct[k]->load());
        sOctGain.setCurrentAndTargetValue (pOctOn->load() > 0.5f ? 1.0f : 0.0f);
        sFzBlend.setCurrentAndTargetValue (pFzBlend->load());
        sFzLevel.setCurrentAndTargetValue (fuzzLevel());
    }
    static constexpr int kMaxChunk = 64;
    decade::DecadePreamp preamp[2];     // [quality]
    decade::BigMuff fuzz[2];
    decade::Octaver octaver;
    decade::EnvelopeFollower envClean, envAmp;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> octDelay { 64 }, cleanDelay { 64 };
    float cleanBuf[kMaxChunk] {}, postOct[kMaxChunk] {};
    double matchGain = 0.0, fzWet = 1.0, fzLevel = 1.0;
    int mode = modeSaturation;
    bool stock = false, octPost = false, powerAmpOn = true;
    decade::BigMuff::Params fuzzNow;
    juce::SmoothedValue<float> sKnob[5], sOct[4], sOctGain, sFzBlend, sFzLevel;
    std::atomic<float> *pKnob[5], *pOct[4], *pMode, *pVoicing, *pPowerAmp, *pOctOn, *pOctPos, *pTrack, *pOctTone,
                       *pFzDrive, *pFzTone, *pFzGate, *pFzBlend, *pFzVol;
};

// The plugin's front, scaled to the width of the suite, with POWER AMP, VOICING and POWER on a rail under it.
class DecadeSuiteFace : public AmpFace
{
public:
    DecadeSuiteFace (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : face (s, pre), voicing (s, pre + "voicing", { "MOD", "ORIGINAL" }), ampAtt (s, pre + "poweramp", ampToggle), powerAtt (s, "power", power)
    {
        face.setBounds (0, 0, DecadeFace::kWidth, DecadeFace::kHeight);
        face.setTransform (juce::AffineTransform::scale (kScale));
        ampToggle.setButtonText ("POWER AMP");
        ampToggle.setTooltip ("Solid-state power amp stage: clean until it hits its rails, then clips like the real head when cranked");
        power.setButtonText ("POWER");
        power.setTooltip ("Off = the dry guitar straight through");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &face, &voicing, &ampToggle, &power }) addAndMakeVisible (c);
        dark.setInterceptsMouseClicks (false, false);
        addChildComponent (dark);
    }
    int height() const override { return 250; }
    int pictureHeight() const override { return 189; }
    void tick() override { dark.setVisible (! power.getToggleState()); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (ui::textDim);
        drawTracked (g, "VOICING", juce::Rectangle<int> (222, kRail, 72, 28).toFloat(), ui::Fonts::get().interBold (11.0f), 0.16f, juce::Justification::centredLeft);
    }
    void resized() override
    {
        ampToggle.setBounds (40, kRail + 1, 132, 26);
        voicing.setBounds (300, kRail, 200, 28);
        power.setBounds (getWidth() - 140, kRail + 1, 100, 26);
        dark.setBounds ((face.lamp().toFloat() * kScale).expanded (9.0f).toNearestInt());
        tick();
    }
private:
    static constexpr float kScale = 1320.0f / (float) DecadeFace::kWidth;
    static constexpr int kRail = 206;
    struct Shade : juce::Component { void paint (juce::Graphics& g) override { g.setColour (juce::Colour (0xe0101010)); g.fillEllipse (getLocalBounds().toFloat().reduced (3.0f)); } } dark;   // the lamp, off
    DecadeFace face;
    Segmented voicing;
    juce::ToggleButton ampToggle, power;
    juce::AudioProcessorValueTreeState::ButtonAttachment ampAtt, powerAtt;
};

// OCTAVE and FUZZ, in the order the guitar goes through them.
class DecadeCards : public AmpCards
{
public:
    DecadeCards (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : pMode (s.getRawParameterValue (pre + "mode")), octAtt (s, pre + "octon", octToggle), octPos (s, pre + "octpos", { "PRE", "POST" }),
          down1 (s, pre + "down1", "-1"), up (s, pre + "up", "+1"), dry (s, pre + "dry", "DRY"),
          sustain (s, pre + "fuzzdrive", "SUSTAIN"), tone (s, pre + "fuzztone", "TONE"), gate (s, pre + "fuzzgate", "GATE"),
          blend (s, pre + "fuzzblend", "BLEND"), volume (s, pre + "fuzzvol", "VOLUME")
    {
        octToggle.setButtonText ("OCTAVE");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &octToggle, &octPos, &down1, &up, &dry, &sustain, &tone, &gate, &blend, &volume }) addAndMakeVisible (c);
        tick();
    }
    int width() const override { return kOct + 10 + kFuzz; }
    void tick() override
    {
        for (juce::Component* c : std::initializer_list<juce::Component*> { &octPos, &down1, &up, &dry }) c->setAlpha (octToggle.getToggleState() ? 1.0f : 0.45f);
        const bool on = (int) pMode->load() == modeFuzz;
        for (auto* c : { &sustain, &tone, &gate, &blend, &volume }) c->setAlpha (on ? 1.0f : 0.4f);
        if (on != fuzzOn) { fuzzOn = on; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        paintCard (g, cOct, {}, true, false);
        paintCard (g, cFuzz, "FUZZ", fuzzOn, fuzzOn);
        g.setColour (ui::textFaint); g.setFont (ui::Fonts::get().interMed (10.0f));
        g.drawText (fuzzOn ? "on - from panel" : "press FUZZ on the panel", cFuzz.reduced (14, 10).withHeight (26), juce::Justification::centredRight, false);
    }
    void resized() override
    {
        auto r = getLocalBounds();
        cOct = r.removeFromLeft (kOct); r.removeFromLeft (10); cFuzz = r;
        layoutRow (layoutCardHeader (cOct, &octToggle, 92, &octPos, 80), { &down1, &up, &dry }, 64, 100);
        layoutRow (layoutCardHeader (cFuzz, nullptr, 0, nullptr, 0), { &sustain, &tone, &gate, &blend, &volume }, 58, 100);
    }
private:
    static constexpr int kOct = 206, kFuzz = 292;
    std::atomic<float>* pMode;
    bool fuzzOn = false;
    juce::ToggleButton octToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment octAtt;
    Segmented octPos;
    MiniKnob down1, up, dry, sustain, tone, gate, blend, volume;
    juce::Rectangle<int> cOct, cFuzz;
};
}

AmpDef decadeAmp()
{
    return { "dc_", "DIC4DE", "10 W solid-state combo with octaver and fuzz, 8\"", "Peavey Decade", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::decade8,
             { -7, -3, -3.5f, -6.5f, -5 },
             &decadekit::presets, &decadekit::addAmpParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<DecadeVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<DecadeSuiteFace> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpCards> { return std::make_unique<DecadeCards> (s, p); },
             true, false };
}
