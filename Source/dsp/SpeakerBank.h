// SpeakerBank.h - every speaker and cabinet of the family in one place, for the suites.
// The voicings are the ones of each plugin, unchanged; this only picks one and crossfades on a change.
#pragma once
#include <juce_dsp/juce_dsp.h>
#include "ThunderAmp.h"
#include "SportsmanAmp.h"
#include "SupremAmp.h"
#include "MahaffayAmp.h"
#include "PignosePreamp.h"
#include "DecadePreamp.h"
#include "Tube2Preamp.h"
#include "AmperAmp.h"
#include "G257Amp.h"
#include "CityAmp.h"
#include "BassTools.h"
#include "Dynamics.h"
#include "MiniSpeaker.h"
#include "SpeakerDrive.h"
#include "SpectraAmp.h"
#include "TriunfoAmp.h"

namespace decade
{

class SpeakerBank
{
public:
    // Saved in sessions and automation: only ever add at the end. 0 - 7 are the "cabmodel" of the plugins.
    enum Id { own = 0, mini2, pig5, in6, in8, in10, in12, ir,
              thunder15, sportsman2x12, suprem2x12, decade8, decade8stock, mahaffay65, g257oval, tube2sim, amper,
              open1x12, open2x12, closed4x12, closed4x12v30, bass1x15, bass2x10, bass4x10, bass8x10, earpiece,
              headphones,      // none at all: the headphone output of the R0CK 4CE, as it is (not in the menu, CAB off does the same)
              direct,          // the same, for the preamps that carry their own speaker voicing (PS4-1, S4NS CL4SSIC)
              spectra2x15,
              triunfo3x10,     // three 10 x 6" ellipticals
              kCount };

    static const char* name (int id)
    {
        static const char* n[kCount] { "Amp's own", "2\" HON3Y", "5\" P1GNO1SE", "6\"", "8\"", "10\"", "12\"", "Your IR",
            "15\" THUND3R", "2x12\" SP0RTSM4N", "2x12\" SUPR3M", "8\" DIC4DE", "8\" DIC4DE original", "6.5\" M4H4FF4Y", "Oval G2S7", "TUB3 II speaker sim", "4MPER phone",
            "1x12\"", "2x12\"", "4x12\"", "4x12\" V30", "Bass 1x15\"", "Bass 2x10\"", "Bass 4x10\"", "Bass 8x10\"", "4MPER earpiece", "headphone output", "line output", "2x15\" SP3CTR4", "3x10x6\" TR1UNF0" };
        return id >= 0 && id < kCount ? n[id] : "-";
    }

    static bool isSpeaker (int id) { return id != headphones && id != direct; }      // false: a plain output, with nothing to put a lid on

    // how each one takes SPEAKER DRIVE: where its cone resonates, and how hard it is pushed next to a lone 12"
    // (small cones give up sooner, cabs with several share the work). An IR is taken for a 12".
    static SpeakerDrive::Driver driver (int id)
    {
        switch (id)
        {
            case mini2: case amper: case earpiece: return { 260.0, 1.3 };
            case pig5: case in6: case mahaffay65: case g257oval: return { 130.0, 1.2 };
            case in8: case decade8: case decade8stock: return { 105.0, 1.15 };
            case in10: return { 95.0, 1.05 };
            case thunder15: return { 65.0, 1.0 };
            case spectra2x15: return { 55.0, 0.75 };
            case triunfo3x10: return { 100.0, 0.8 };
            case sportsman2x12: case suprem2x12: case open2x12: return { 85.0, 0.8 };
            case closed4x12: case closed4x12v30: return { 100.0, 0.65 };
            case bass1x15: return { 50.0, 0.9 };
            case bass2x10: return { 62.0, 0.8 };
            case bass4x10: return { 62.0, 0.65 };
            case bass8x10: return { 62.0, 0.5 };
            default: return { 85.0, 1.0 };
        }
    }

    struct Group { const char* title; std::vector<int> ids; };
    static const std::vector<Group>& groups()      // the order of the menu
    {
        static const std::vector<Group> g {
            { "ORIGINAL SPEAKERS", { thunder15, spectra2x15, sportsman2x12, suprem2x12, triunfo3x10, decade8, decade8stock, mahaffay65, pig5, g257oval, mini2, tube2sim, amper, earpiece } },
            { "GUITAR CABS",       { open1x12, open2x12, closed4x12, closed4x12v30 } },
            { "SINGLE SPEAKERS",   { in6, in8, in10, in12 } },
            { "BASS CABS",         { bass1x15, bass2x10, bass4x10, bass8x10 } } };
        return g;
    }

    void prepare (double sampleRate, int maxBlock)
    {
        fs = sampleRate;
        for (int i = 1; i < kCount; ++i) start (i);
        convolution.prepare ({ sampleRate, (juce::uint32) maxBlock, 1 });
        tmp.allocate ((size_t) maxBlock, true); size = maxBlock;
        current = -1; previous = -1; fade = 1.0f;
    }
    // back to silence, for a bank that has not been running
    void restart (int id) { current = id; previous = -1; fade = 1.0f; start (id); convolution.reset(); }

    // wet = speaker `id` (never `own`: the caller knows whose turn it is) playing `in`
    void process (int id, const float* in, float* wet, int n)
    {
        if (n > size) { tmp.allocate ((size_t) n, true); size = n; }
        if (current < 0) current = id;
        if (id != current && previous < 0) { previous = current; current = id; fade = 0.0f; start (id); }
        run (current, in, wet, n);
        if (previous < 0) return;
        run (previous, in, tmp.get(), n);
        const float step = 1.0f / (0.02f * (float) fs);
        for (int i = 0; i < n; ++i) { fade = juce::jmin (1.0f, fade + step); wet[i] = fade * wet[i] + (1.0f - fade) * tmp[i]; }
        if (fade >= 1.0f) previous = -1;
    }

    juce::dsp::Convolution convolution;      // YOUR IR (ui/IrLoader.h fills it)

private:
    void start (int id)     // from silence
    {
        switch (id)
        {
            case mini2: mini.prepare (fs); break;
            case pig5: pig.prepare (fs); break;
            case in6: case in8: case in10: case in12: plain[id - in6].prepare (fs); plain[id - in6].setSize (id - in6); break;
            case ir: break;      // the convolution keeps running on from wherever it was; the crossfade covers it
            case thunder15: thunder.prepare (fs); break;
            case spectra2x15: spectra.prepare (fs); break;
            case triunfo3x10: triunfo.prepare (fs); break;
            case sportsman2x12: sportsman.prepare (fs); break;
            case suprem2x12: suprem.prepare (fs); break;
            case decade8: dic.prepare (fs); break;
            case decade8stock: dicStock.prepare (fs); break;
            case mahaffay65: mahaffay.prepare (fs); break;
            case g257oval: g257.prepare (fs); break;
            case tube2sim: tube2.prepare (fs); break;
            case amper: phone.prepare (fs); break;
            case earpiece: ear.prepare (fs); break;
            case open1x12: case open2x12: case closed4x12: case closed4x12v30: twelve[id - open1x12].prepare (fs); twelve[id - open1x12].setSize (id - open1x12); break;
            case bass1x15: case bass2x10: case bass4x10: case bass8x10: bass[id - bass1x15].prepare (fs); bass[id - bass1x15].setSize (id - bass1x15); break;
            default: break;
        }
    }
    template <typename S> static void each (S& s, const float* in, float* out, int n) { for (int i = 0; i < n; ++i) out[i] = (float) s.process (in[i]); }
    void run (int id, const float* in, float* out, int n)
    {
        switch (id)
        {
            case mini2: each (mini, in, out, n); break;
            case pig5: each (pig, in, out, n); break;
            case in6: case in8: case in10: case in12: each (plain[id - in6], in, out, n); break;
            case thunder15: each (thunder, in, out, n); break;
            case spectra2x15: each (spectra, in, out, n); break;
            case triunfo3x10: each (triunfo, in, out, n); break;
            case sportsman2x12: each (sportsman, in, out, n); break;
            case suprem2x12: each (suprem, in, out, n); break;
            case decade8: each (dic, in, out, n); break;
            case decade8stock: each (dicStock, in, out, n); break;
            case mahaffay65: each (mahaffay, in, out, n); break;
            case g257oval: each (g257, in, out, n); break;
            case tube2sim: each (tube2, in, out, n); break;
            case amper: each (phone, in, out, n); break;
            case earpiece: each (ear, in, out, n); break;
            case open1x12: case open2x12: case closed4x12: case closed4x12v30: each (twelve[id - open1x12], in, out, n); break;
            case bass1x15: case bass2x10: case bass4x10: case bass8x10: each (bass[id - bass1x15], in, out, n); break;
            default:
                std::copy (in, in + n, out);
                if (id == ir)
                {
                    float* chans[] = { out };
                    juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
                    convolution.process (juce::dsp::ProcessContextReplacing<float> (block));
                }
        }
    }

    double fs = 48000.0;
    int current = -1, previous = -1, size = 0;
    float fade = 1.0f;
    juce::HeapBlock<float> tmp;
    MiniSpeaker mini; PignoseSpeaker pig; CabVoicing plain[4];
    ThunderSpeaker thunder; SpectraSpeaker spectra; TriunfoSpeaker triunfo; SportsmanSpeaker sportsman; SupremSpeaker suprem;
    DecadeSpeaker dic; DecadeSpeakerStock dicStock; MahaffaySpeaker mahaffay; G257Speaker g257;
    Tube2SpeakerSim tube2; AmperSpeaker phone; AmperEarpiece ear;
    GuitarCab12 twelve[4]; BassCabVoicing bass[4];
};

} // namespace decade
