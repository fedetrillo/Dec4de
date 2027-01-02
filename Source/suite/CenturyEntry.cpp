#include "AmpDef.h"
#include "../dsp/CenturyPreamp.h"
#include "../dsp/BassTools.h"
#include "../dsp/Fuzz.h"
#include "../dsp/Octaver.h"
#include "../dsp/Dynamics.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/SpeakerBank.h"
#include "../century/CenturyFace.h"
#include "../century/CenturyParams.h"

namespace
{
using namespace centurykit;

// Same handling as CenturyProcessor: DI split -> comp -> octaver -> (fuzz) -> preamp -> EQ -> POST -> power amp. The DI BLEND
// and the fuzz in PARALLEL do not go through the speaker: they join after it, in direct().
class CenturyVoice : public AmpVoice
{
public:
    CenturyVoice (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
    {
        auto P = [&] (const char* id) { return s.getRawParameterValue (pre + id); };
        { int k = 0; for (auto* id : { "pre", "sat", "low", "paramid", "freq", "high", "post" }) pKnob[k++] = P (id); }
        { int k = 0; for (auto* id : { "dry", "up", "down1" }) pOct[k++] = P (id); }
        pJack = P ("injack"); pPowerAmp = P ("poweramp"); pCompOn = P ("compon"); pSqueeze = P ("squeeze"); pAttack = P ("attack");
        pOctOn = P ("octon"); pOctPos = P ("octpos");
        pFzOn = P ("fuzzon"); pFzRoute = P ("fuzzroute"); pFzDrive = P ("fuzzdrive"); pFzGate = P ("fuzzgate"); pFzStab = P ("fuzzstab"); pFzMix = P ("fuzzmix");
        pBlendOn = P ("blendon"); pBlend = P ("blend"); pDiCut = P ("dicut");
    }
    void prepare (const Spec& s) override
    {
        for (auto& k : sKnob) k.reset (s.sampleRate, 0.05);
        for (auto* k : { &sJack, &sOct[0], &sOct[1], &sOct[2], &sOctGain, &sFzOn, &sFzMix, &sBlend }) k->reset (s.sampleRate, 0.03);
        snap();
        for (int q = 0; q < 2; ++q)
        {
            amp[q].preamp.prepare (s.circuitRate[q]); amp[q].fuzz.prepare (s.circuitRate[q]); amp[q].eq.prepare (s.circuitRate[q]);
            rest[q] = amp[q];
        }
        comp.prepare (s.sampleRate); xover.prepare (s.sampleRate);
        octaver.prepare (s.sampleRate, 28.0); octaver.setTracking (260.0); octaver.setTone (900.0);
        envClean.prepare (s.sampleRate, 5.0, 150.0); envAmp.prepare (s.sampleRate, 5.0, 150.0);
        dcBlock.setLowPass (s.sampleRate, 12.0); dcBlock.reset();
        // the DI and the parallel fuzz arrive with the amp; POST octaves lead it by its HQ latency in the plugin, and so they do here
        const int late = juce::jmax (0, s.total - s.latency[1]);
        for (int q = 0; q < 2; ++q) fuzzPad[q] = (float) juce::jmax (0, s.total - s.latency[q]);
        diDelay.prepare ({ s.sampleRate, kMaxChunk, 1 }); diDelay.setDelay ((float) s.total);
        fuzzDelay.prepare ({ s.sampleRate, kMaxChunk, 1 });
        for (auto* d : { &octDelay, &cleanDelay }) { d->prepare ({ s.sampleRate, kMaxChunk, 1 }); d->setDelay ((float) late); }
        for (int q = 0; q < 2; ++q) ups[q] = juce::roundToInt (std::log2 (s.circuitRate[q] / s.sampleRate));
        for (auto& f : fuzzDown) { f.reset(); f.initProcessing (kMaxChunk); }
        matchGain = 0.0;
    }
    void reset (int q) override
    {
        snap();
        amp[q] = rest[q];
        comp.reset(); xover.reset(); octaver.reset(); envClean.reset(); envAmp.reset(); dcBlock.reset();
        diDelay.reset(); octDelay.reset(); cleanDelay.reset(); fuzzDelay.reset(); for (auto& f : fuzzDown) f.reset();
        matchGain = 0.0;
    }
    void beginBlock (const Transport&) override
    {
        for (int k = 0; k < 7; ++k) sKnob[k].setTargetValue (pKnob[k]->load() / 10.0f);
        for (int k = 0; k < 3; ++k) sOct[k].setTargetValue (pOct[k]->load());
        sJack.setTargetValue (jackGain()); sOctGain.setTargetValue (on (pOctOn)); sFzOn.setTargetValue (on (pFzOn)); sFzMix.setTargetValue (pFzMix->load()); sBlend.setTargetValue (blend());
        compOn = pCompOn->load() > 0.5f; comp.setSqueeze (pSqueeze->load()); comp.setAttackMs (pAttack->load());
        octPost = pOctPos->load() > 0.5f; parallel = pFzRoute->load() > 0.5f; powerAmpOn = pPowerAmp->load() > 0.5f;
        diFull = pDiCut->load() >= 19000.0f; if (! diFull) xover.setXover (pDiCut->load());
        for (auto& a : amp) a.fuzz.setParams ({ pFzDrive->load(), pFzGate->load(), pFzStab->load() });
        reduction = 0.0f; gainReduction.store (0.0f);
    }
    void beginChunk (int q, int, int n) override
    {
        for (auto& k : sKnob) { k.skip (n - 1); k.getNextValue(); }
        sFzOn.skip (n - 1); sFzMix.skip (n - 1);
        fuzzWet = sFzOn.getNextValue() * sFzMix.getNextValue();
        const double sat = sKnob[1].getCurrentValue();
        amp[q].preamp.setParams ({ sKnob[0].getCurrentValue(), sat });
        amp[q].eq.setParams ({ sKnob[2].getCurrentValue(), sKnob[3].getCurrentValue(), sKnob[4].getCurrentValue(), sKnob[5].getCurrentValue() });
        scale = ampScale (sat); post = postGain (sKnob[6].getCurrentValue());
    }
    void before (float* x, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            double clean = x[i] * sJack.getNextValue();
            diDelay.pushSample (0, (float) clean); di[i] = diDelay.popSample (0);      // split first: no comp, octaves, fuzz or amp
            if (compOn) { clean = comp.process (clean); reduction = juce::jmax (reduction, (float) comp.gainReductionDb()); }
            const double og = sOctGain.getNextValue();
            // the octaver only runs while it is switched on (or fading out)
            const auto v = (og > 0.0 || sOctGain.isSmoothing()) ? octaver.process (clean) : decade::Octaver::Voices {};
            const double oct = og * (sOct[1].getNextValue() * v.up + sOct[2].getNextValue() * v.down1);
            const double dry = 1.0 - og * (1.0 - sOct[0].getNextValue());
            cleanDelay.pushSample (0, (float) clean); cleanBuf[i] = cleanDelay.popSample (0);
            octDelay.pushSample (0, octPost ? (float) oct : 0.0f); postOct[i] = octDelay.popSample (0);
            x[i] = (float) (octPost ? clean : dry * clean + oct);
        }
        gainReduction.store (reduction);
    }
    void process (int q, const double* in, float* out, int n) override
    {
        auto& a = amp[q];
        auto head = [&] (double v)      // preamp volts -> EQ -> POST -> power amp
        {
            v = a.eq.process (scale * a.preamp.process (v)) * post;
            return powerAmpOn ? decade::solidStatePowerAmp (v, kPowerAmpClip) : v;
        };
        const bool fuzzActive = fuzzWet > 1.0e-4;
        const int up = ups[q], base = n >> up;
        juce::dsp::AudioBlock<float> block (&fuzzOut, 1, (size_t) base);
        if (up > 0) std::fill (fuzzOut, fuzzOut + base, 0.0f);
        float* fz = up > 0 ? fuzzDown[up - 1].processSamplesUp (block).getChannelPointer (0) : fuzzOut;
        for (int i = 0; i < n; ++i)
        {
            const double v = in[i] * kVoltsPerFS_in;
            fz[i] = 0.0f;
            if (! fuzzActive) { out[i] = (float) head (v); continue; }
            const double f = a.fuzz.process (v);
            if (parallel) { out[i] = (float) ((1.0 - fuzzWet) * head (v)); fz[i] = (float) (fuzzWet * kFuzzParallel * f); }
            else out[i] = (float) head ((1.0 - fuzzWet) * v + fuzzWet * kFuzzSeries * f);
        }
        if (up > 0) fuzzDown[up - 1].processSamplesDown (block);
        fuzzDelay.setDelay (fuzzPad[q]);
        for (int i = 0; i < base; ++i) { fuzzDelay.pushSample (0, fuzzOut[i]); fuzzOut[i] = fuzzDelay.popSample (0); }
    }
    void after (float* x, int n) override
    {
        const double dry = 1.0 - sOctGain.getCurrentValue() * (1.0 - sOct[0].getCurrentValue());
        for (int i = 0; i < n; ++i)
        {
            double y = x[i];
            if (octPost)
            {
                // octaves added after the amp, level-matched to its envelope
                const double ec = envClean.process (cleanBuf[i]), ea = envAmp.process (y);
                const double target = ec > 2e-3 ? juce::jlimit (0.0, 12.0, ea / ec) : matchGain;
                matchGain += 0.0002 * (target - matchGain);
                y = dry * y + 0.6 * std::tanh (matchGain * postOct[i] / 0.6);
            }
            x[i] = (float) dcBlock.highPass (y);
        }
    }
    bool hasDirect() const override { return true; }
    void direct (float* add, float* keep, int n) override
    {
        for (int i = 0; i < n; ++i)
        {
            const float b = sBlend.getNextValue();
            const double d = diFull ? di[i] : xover.process (di[i]);
            add[i] = (float) ((1.0f - b) * fuzzOut[i] + b * kDiGain * d);
            keep[i] = 1.0f - b;
        }
    }
private:
    static constexpr int kMaxChunk = 64;
    static float on (const std::atomic<float>* p) { return p->load() > 0.5f ? 1.0f : 0.0f; }
    float jackGain() const { return pJack->load() > 0.5f ? 0.5f : 1.0f; }       // LOW GAIN: -6 dB pad
    float blend() const { return on (pBlendOn) * pBlend->load(); }
    void snap()
    {
        for (int k = 0; k < 7; ++k) sKnob[k].setCurrentAndTargetValue (pKnob[k]->load() / 10.0f);
        for (int k = 0; k < 3; ++k) sOct[k].setCurrentAndTargetValue (pOct[k]->load());
        sJack.setCurrentAndTargetValue (jackGain()); sOctGain.setCurrentAndTargetValue (on (pOctOn)); sFzOn.setCurrentAndTargetValue (on (pFzOn));
        sFzMix.setCurrentAndTargetValue (pFzMix->load()); sBlend.setCurrentAndTargetValue (blend());
    }
    using Delay = juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None>;
    struct Chain { decade::CenturyPreamp preamp; decade::Fuzz fuzz; decade::CenturyEq eq; };
    Chain amp[2], rest[2];       // [quality]; rest = just switched on
    decade::BassCompressor comp;
    decade::DiCrossover xover;
    decade::Octaver octaver;
    decade::EnvelopeFollower envClean, envAmp;
    decade::OnePole dcBlock;
    Delay diDelay { 256 }, octDelay { 256 }, cleanDelay { 256 }, fuzzDelay { 256 };
    juce::dsp::Oversampling<float> fuzzDown[2] { { 1, 1, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true },
                                                 { 1, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true } };      // from 2x and from 4x: brings the parallel fuzz back to the base rate
    int ups[2] {};      // [quality]: how many times over the base rate the circuit runs, as a power of two
    float fuzzPad[2] {}, di[kMaxChunk] {}, cleanBuf[kMaxChunk] {}, postOct[kMaxChunk] {}, fuzzData[kMaxChunk] {};
    float* const fuzzOut = fuzzData;
    double scale = 1.0, post = 1.0, fuzzWet = 0.0, matchGain = 0.0;
    float reduction = 0.0f;
    bool compOn = true, octPost = false, parallel = true, powerAmpOn = true, diFull = true;
    juce::SmoothedValue<float> sKnob[7], sJack, sOct[3], sOctGain, sFzOn, sFzMix, sBlend;
    std::atomic<float> *pKnob[7], *pOct[3], *pJack, *pPowerAmp, *pCompOn, *pSqueeze, *pAttack, *pOctOn, *pOctPos,
                       *pFzOn, *pFzRoute, *pFzDrive, *pFzGate, *pFzStab, *pFzMix, *pBlendOn, *pBlend, *pDiCut;
};

// The plugin's front with its deck under it, in signal order: DI BLEND (the split), COMP, OCTAVE, FUZZ and the power amp.
class CenturySuiteFace : public AmpFace
{
public:
    CenturySuiteFace (juce::AudioProcessorValueTreeState& s, const juce::String& pre)
        : front (s, pre),
          blendAtt (s, pre + "blendon", blendOn), compAtt (s, pre + "compon", compOn), octAtt (s, pre + "octon", octOn), fuzzAtt (s, pre + "fuzzon", fuzzOn), ampAtt (s, pre + "poweramp", powerAmp),
          octPos (s, pre + "octpos", { "PRE", "POST" }), route (s, pre + "fuzzroute", { "SERIES", "PARALLEL" }),
          blend (s, pre + "blend", "BLEND"), cut (s, pre + "dicut", "HIGH CUT"), squeeze (s, pre + "squeeze", "SQUEEZE"), attack (s, pre + "attack", "ATTACK"),
          down1 (s, pre + "down1", "-1"), up (s, pre + "up", "+1"), dry (s, pre + "dry", "DRY"),
          drv (s, pre + "fuzzdrive", "DRIVE"), gate (s, pre + "fuzzgate", "GATE"), stab (s, pre + "fuzzstab", "STAB"), mix (s, pre + "fuzzmix", "MIX")
    {
        blendOn.setButtonText ("DI BLEND"); compOn.setButtonText ("COMP"); octOn.setButtonText ("OCTAVE"); fuzzOn.setButtonText ("FUZZ"); powerAmp.setButtonText ("POWER AMP");
        blendOn.setTooltip ("Mixes in the clean bass, taken before the compressor and the pedals. It does not go through the cab");
        fuzzOn.setTooltip ("SERIES: a pedal in front of the amp. PARALLEL: its own path straight to the output, without EQ or cab");
        powerAmp.setTooltip ("Solid-state power amp stage: clean until it hits its rails, then clips like the real head when cranked");
        for (juce::Component* c : std::initializer_list<juce::Component*> { &front, &blendOn, &compOn, &octOn, &fuzzOn, &powerAmp, &octPos, &route, &blend, &cut, &squeeze, &attack, &meter, &down1, &up, &dry, &drv, &gate, &stab, &mix })
            addAndMakeVisible (c);
    }
    int height() const override { return front.height() + kDeck; }
    int pictureHeight() const override { return front.height(); }
    void tick() override
    {
        front.tick();
        auto dim = [] (const juce::ToggleButton& t, std::initializer_list<juce::Component*> cs) { for (auto* c : cs) c->setAlpha (t.getToggleState() ? 1.0f : 0.45f); };
        dim (blendOn, { &blend, &cut }); dim (compOn, { &squeeze, &attack, &meter }); dim (octOn, { &octPos, &down1, &up, &dry }); dim (fuzzOn, { &route, &drv, &gate, &stab, &mix });
        shown = juce::jmax (gainReduction != nullptr ? gainReduction->load() : 0.0f, shown * 0.85f);
        meter.setDb (shown);
        if (fuzzOn.getToggleState() != fuzzLit) { fuzzLit = ! fuzzLit; repaint (cFuzz.expanded (2)); }
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (juce::Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (front.height()));
        for (auto r : { cBlend, cComp, cOct, cAmp }) paintCard (g, r, {}, true, false);
        paintCard (g, cFuzz, {}, true, fuzzLit);
    }
    void resized() override
    {
        front.setBounds (0, 0, getWidth(), front.height());
        auto s = getLocalBounds().withTop (front.height()).reduced (14, 0).withTrimmedTop (10);
        cBlend = s.removeFromLeft (200); s.removeFromLeft (10);
        cComp = s.removeFromLeft (264); s.removeFromLeft (10);
        cOct = s.removeFromLeft (264); s.removeFromLeft (10);
        cAmp = s.removeFromRight (156); s.removeFromRight (10);
        cFuzz = s;
        static constexpr int w = 66, h = 100;
        layoutRow (layoutCardHeader (cBlend, &blendOn, 108, nullptr, 0), { &blend, &cut }, w, h);
        auto body = layoutCardHeader (cComp, &compOn, 92, nullptr, 0);
        meter.setBounds (body.removeFromRight (70).withSizeKeepingCentre (70, h));
        layoutRow (body, { &squeeze, &attack }, w, h);
        layoutRow (layoutCardHeader (cOct, &octOn, 104, &octPos, 100), { &down1, &up, &dry }, w, h);
        layoutRow (layoutCardHeader (cFuzz, &fuzzOn, 84, &route, 170), { &drv, &gate, &stab, &mix }, w, h);
        layoutCardHeader (cAmp, &powerAmp, 128, nullptr, 0);
    }
private:
    static constexpr int kDeck = 162;
    FittedFace<CenturyFace> front;
    juce::ToggleButton blendOn, compOn, octOn, fuzzOn, powerAmp;
    juce::AudioProcessorValueTreeState::ButtonAttachment blendAtt, compAtt, octAtt, fuzzAtt, ampAtt;
    Segmented octPos, route;
    MiniKnob blend, cut, squeeze, attack, down1, up, dry, drv, gate, stab, mix;
    GrMeter meter;
    juce::Rectangle<int> cBlend, cComp, cOct, cFuzz, cAmp;
    float shown = 0.0f;
    bool fuzzLit = false;
};

// "cabtype" of the plugin -> "cabmodel" (its 4x10 is the amp's own here); it has no room
const std::vector<decade::FactoryPreset>& suitePresets()
{
    static const auto p = []
    {
        using Bank = decade::SpeakerBank;
        auto list = centurykit::presets();
        for (auto& preset : list)
        {
            std::vector<std::pair<const char*, float>> v { { "roomon", 0.0f }, { "injack", 0.0f } };
            for (auto& x : preset.values)
                if (juce::String (x.first) != "cabtype") v.push_back (x);
                else v.push_back ({ "cabmodel", x.second == 2.0f ? (float) Bank::own : (float) Bank::bass1x15 + x.second });
            preset.values = v;
        }
        return list;
    }();
    return p;
}

void addParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p, const juce::String& pre, const juce::String& label)
{
    p.push_back (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { pre + "injack", 1 }, label + "Input Jack", juce::StringArray { "High Gain", "Low Gain" }, 0));
    addAmpParameters (p, pre, label);
    p.push_back (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { pre + "poweramp", 1 }, label + "Power Amp", true));
    addDeckParameters (p, pre, label);
}
}

AmpDef centuryAmp()
{
    return { "cn_", "C3NTURY", "Bass head with compressor, octaver, fuzz and DI blend", "Peavey Century", tagClean | tagCrunch | tagHighGain, decade::SpeakerBank::bass4x10,
             { -2, 6, 1.5f, -5.5f, -4.5f, -6 },
             &suitePresets, &addParameters,
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p) -> std::unique_ptr<AmpVoice> { return std::make_unique<CenturyVoice> (s, p); },
             [] (juce::AudioProcessorValueTreeState& s, const juce::String& p, std::atomic<float>&) -> std::unique_ptr<AmpFace> { return std::make_unique<CenturySuiteFace> (s, p); },
             nullptr, true, false };
}
