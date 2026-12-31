// Advanced.h - the ADVANCED mode shared by the family (first in G2S7, then DIC4DE): the output
// LOW / HIGH CUT with a selectable slope, a six-band static EQ, the limiter / clipper with its
// controls, and the analyser taps (input and output ring buffers read by the editor).
//
// The plugin keeps its own "lowcut", "highcut" and "limiton" parameters (same ids in every
// plugin, they also live on the top bar); this adds the rest:
//   lowslope, highslope, eqon, limgain, limceil, limrel, limauto, limsoft, limmode, limsoftness,
//   eq<N>{on,type,freq,gain,q} for N = 1..6
//
// Audio thread, per block:  update();  per sample:  cut (x, ch) ... finish (l, r, limitOn, inTap);
// then endBlock().
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "../dsp/DynamicEq.h"
#include "../dsp/AdvLimiter.h"
#include "../dsp/BandSolo.h"

namespace decade
{

class Advanced
{
public:
    static constexpr int kScopeSize = 16384;
    struct Scope { std::array<float, kScopeSize> pre {}, post {}; std::atomic<int> write { 0 }; };
    // optional limiter waveform history (about 3 s): per column the peak into the limiter (after GAIN),
    // the peak out of it and the gain reduction (linear, 0 = none). Only filled while waveOn is set.
    static constexpr int kWaveCols = 480;
    struct Wave { std::array<float, kWaveCols> pre {}, post {}, gr {}; std::atomic<int> write { 0 }; };
    Wave wave;
    std::atomic<bool> waveOn { false };
    // the band heard by itself (0..5), or -1. Not a parameter: a session never comes back with it on
    std::atomic<int> soloBand { -1 };

    static juce::String bandId (int band, const char* what) { return "eq" + juce::String (band + 1) + what; }

    using Layout = std::vector<std::unique_ptr<juce::RangedAudioParameter>>;
    static void addParameters (Layout& p)
    {
        using namespace juce;
        auto unit = [&] (const char* id, const char* name, float def)
        {
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
                AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
        };
        auto db = [&] (const String& id, const String& name, float lo, float hi, float def)
        {
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
                AudioParameterFloatAttributes().withLabel ("dB")
                    .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
        };
        const StringArray slopes { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct" };
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "lowslope", 1 }, "Low Cut Slope", slopes, 1));
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "highslope", 1 }, "High Cut Slope", slopes, 1));
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "eqon", 1 }, "EQ", false));
        db ("limgain", "Limiter Gain", 0.0f, 18.0f, 0.0f);
        db ("limceil", "Limiter Ceiling", -12.0f, 0.0f, -0.3f);
        {
            NormalisableRange<float> rr (5.0f, 1000.0f, 1.0f); rr.setSkewForCentre (100.0f);
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "limrel", 1 }, "Limiter Release", rr, 80.0f,
                AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
        }
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "limauto", 1 }, "Limiter Auto Release", false));
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "limsoft", 1 }, "Limiter Soft Clip", false));
        p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "limmode", 1 }, "Limiter Mode", StringArray { "Limiter", "Clipper" }, 0));
        unit ("limsoftness", "Clipper Softness", 0.5f);

        const float fDef[] { 90.0f, 250.0f, 600.0f, 1500.0f, 3500.0f, 9000.0f };
        const int tDef[] { 0, 1, 1, 1, 1, 2 };
        for (int b = 0; b < DynamicEq::kBands; ++b)
        {
            const String n = "EQ " + String (b + 1) + " ";
            p.push_back (std::make_unique<AudioParameterBool> (ParameterID { bandId (b, "on"), 1 }, n + "On", true));
            p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { bandId (b, "type"), 1 }, n + "Type", StringArray { "Low Shelf", "Peak", "High Shelf" }, tDef[b]));
            NormalisableRange<float> fr (20.0f, 20000.0f, 1.0f); fr.setSkewForCentre (630.0f);
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "freq"), 1 }, n + "Freq", fr, fDef[b],
                AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
                { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; })));
            db (bandId (b, "gain"), n + "Gain", -18.0f, 18.0f, 0.0f);
            NormalisableRange<float> qr (0.3f, 8.0f, 0.01f); qr.setSkewForCentre (1.0f);
            p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { bandId (b, "q"), 1 }, n + "Q", qr, 0.9f));
        }
    }

    // everything in the drawer, and what of it is also on the top bar (cuts, limiter)
    static const juce::StringArray& ids()
    {
        static const juce::StringArray all = []
        {
            juce::StringArray v { "lowcut", "highcut", "limiton" }; Layout own; addParameters (own);
            for (auto& p : own) v.add (p->paramID);
            return v;
        }();
        return all;
    }
    // back to flat and at rest (message thread): another amp or machine starts without the corrections made for the last one
    static void toRest (juce::AudioProcessorValueTreeState& s)
    {
        for (auto& id : ids())
            if (auto* p = s.getParameter (id); p != nullptr && std::abs (p->getValue() - p->getDefaultValue()) > 1.0e-6f)
            { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
    }

    void bind (juce::AudioProcessorValueTreeState& s)
    {
        apvts = &s;
        auto P = [&] (const juce::String& id) { auto* v = s.getRawParameterValue (id); jassert (v != nullptr); return v; };
        pLowCut = P ("lowcut"); pHighCut = P ("highcut"); pLowSlope = P ("lowslope"); pHighSlope = P ("highslope");
        pEqOn = P ("eqon"); pLimGain = P ("limgain"); pLimCeil = P ("limceil"); pLimRel = P ("limrel");
        pLimAuto = P ("limauto"); pLimSoft = P ("limsoft"); pLimMode = P ("limmode"); pLimSoftness = P ("limsoftness");
        for (int b = 0; b < DynamicEq::kBands; ++b)
            pBand[b] = { P (bandId (b, "on")), P (bandId (b, "type")), P (bandId (b, "freq")), P (bandId (b, "gain")), P (bandId (b, "q")) };
    }

    void prepare (double fs)
    {
        sampleRate = fs;
        cuts.prepare (fs);
        eq.prepare (fs);
        limiter.prepare (fs);
        solo.prepare (fs);
        waveSpan = std::max (1, (int) (fs * 3.0 / kWaveCols));
        update();
    }
    int latency() const { return limiter.latency(); }
    float gainReduction() const { return limiter.gainReduction(); }

    void update()
    {
        AdvLimiter::Params lp;
        lp.gainDb = pLimGain->load(); lp.ceilingDb = pLimCeil->load(); lp.releaseMs = pLimRel->load();
        limPre = (float) std::pow (10.0, lp.gainDb / 20.0);
        lp.autoRelease = pLimAuto->load() > 0.5f; lp.softClip = pLimSoft->load() > 0.5f;
        lp.clipper = pLimMode->load() > 0.5f; lp.softness = pLimSoftness->load();
        limiter.set (lp);
        cuts.set (pLowCut->load(), (int) pLowSlope->load(), pHighCut->load(), (int) pHighSlope->load());
        eq.setEnabled (pEqOn->load() > 0.5f);
        for (int b = 0; b < DynamicEq::kBands; ++b)
        {
            DynamicEq::Band bd;
            bd.on = pBand[b].on->load() > 0.5f; bd.type = (int) pBand[b].type->load(); bd.freq = pBand[b].freq->load();
            bd.gain = pBand[b].gain->load(); bd.q = pBand[b].q->load(); bd.range = 0.0;
            eq.setBand (b, bd);
        }
        const int alone = soloBand.load (std::memory_order_relaxed);
        if (alone >= 0 && alone < DynamicEq::kBands) solo.set (true, (int) pBand[alone].type->load(), pBand[alone].freq->load(), pBand[alone].q->load());
        else solo.off();
        sw = scope.write.load();
    }

    inline double cut (double x, int ch) { return cuts.process (x, ch); }

    // EQ -> limiter, then both analyser taps (inTap = the plugin's input after INPUT gain)
    inline void finish (float& l, float& r, bool limitOn, float inTap)
    {
        eq.process (l, r);
        if (solo.active()) solo.process (l, r);
        if (waveOn.load (std::memory_order_relaxed))
        {
            wPre = std::max (wPre, std::max (std::abs (l), std::abs (r)) * (limitOn ? limPre : 1.0f));
            limiter.process (l, r, limitOn);
            wPost = std::max (wPost, std::max (std::abs (l), std::abs (r)));
            wGr = std::max (wGr, limitOn ? limiter.gainReduction() : 0.0f);
            if (++wN >= waveSpan)
            {
                const int w = wave.write.load (std::memory_order_relaxed);
                wave.pre[(size_t) w] = wPre; wave.post[(size_t) w] = wPost; wave.gr[(size_t) w] = wGr;
                wave.write.store ((w + 1) % kWaveCols, std::memory_order_release);
                wPre = wPost = wGr = 0.0f; wN = 0;
            }
        }
        else limiter.process (l, r, limitOn);
        scope.pre[(size_t) sw] = inTap; scope.post[(size_t) sw] = 0.5f * (l + r);
        sw = (sw + 1) & (kScopeSize - 1);
    }
    void endBlock() { scope.write.store (sw); }

    DynamicEq eq;
    CutFilters cuts;
    AdvLimiter limiter;
    BandSolo solo;
    Scope scope;
    double sampleRate = 48000.0;
    juce::AudioProcessorValueTreeState* apvts = nullptr;

private:
    int sw = 0, wN = 0, waveSpan = 300;
    float wPre = 0.0f, wPost = 0.0f, wGr = 0.0f, limPre = 1.0f;
    std::atomic<float> *pLowCut = nullptr, *pHighCut = nullptr, *pLowSlope = nullptr, *pHighSlope = nullptr, *pEqOn = nullptr,
                       *pLimGain = nullptr, *pLimCeil = nullptr, *pLimRel = nullptr, *pLimAuto = nullptr, *pLimSoft = nullptr,
                       *pLimMode = nullptr, *pLimSoftness = nullptr;
    struct BandP { std::atomic<float> *on, *type, *freq, *gain, *q; } pBand[DynamicEq::kBands] {};
};

} // namespace decade
