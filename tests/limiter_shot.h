// limiter_shot.h - the limiter waveform view of the ADVANCED drawer, on any plugin that has it:
// a pushed limiter in front of the open editor -> gui_limiter.png / gui_clipper.png, plus two checks:
// the view does not change the audio (bit-exact with it off) and its history matches what came out.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <cstdio>

template <class Proc>
int limiterShots (const juce::File& outDir, int inputs)
{
    const double fs = 48000; const int block = 256, blocks = (int) (4.0 * fs / block);
    auto set = [] (Proc& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    int bad = 0;
    for (int mode : { 0, 1 })
    {
        juce::AudioBuffer<float> outs[2];
        for (int view : { 1, 0 })
        {
            Proc proc;
            proc.setPlayConfigDetails (inputs, 2, fs, block); proc.setCurrentProgram (0); proc.prepareToPlay (fs, block);
            set (proc, "limiton", 1.0f); set (proc, "limmode", (float) mode); set (proc, "limgain", 12.0f); set (proc, "limceil", -1.0f);
            proc.apvts.state.setProperty ("advOpen", true, nullptr);
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            proc.adv.waveOn.store (view == 1);
            auto& out = outs[view]; out.setSize (2, blocks * block); out.clear();
            juce::MidiBuffer midi; juce::AudioBuffer<float> io (2, block);
            for (int k = 0; k < blocks; ++k)
            {
                for (int i = 0; i < block; ++i)
                {
                    // plucked notes, two a second, each softer or louder than the last
                    const double t = (k * block + i) / fs; const int n = (int) (t * 2.0); const double u = t - n * 0.5;
                    const double f = 82.4 * std::pow (2.0, (n * 5 % 12) / 12.0), a = 0.12 + 0.1 * (n % 3);
                    float s = 0.0f;
                    for (int h = 1; h <= 6; ++h) s += (float) (a / h * std::exp (-u * (3.0 + h)) * std::sin (juce::MathConstants<double>::twoPi * f * h * u));
                    io.setSample (0, i, s); io.setSample (1, i, s);
                }
                proc.processBlock (io, midi);
                for (int c = 0; c < 2; ++c) out.copyFrom (c, k * block, io, c, 0, block);
            }
            if (view == 0) continue;
            float maxPost = 0, maxPre = 0, maxGr = 0;
            for (int i = 0; i < decltype (proc.adv)::kWaveCols; ++i)
            {
                maxPre = std::max (maxPre, proc.adv.wave.pre[(size_t) i]); maxPost = std::max (maxPost, proc.adv.wave.post[(size_t) i]);
                maxGr = std::max (maxGr, proc.adv.wave.gr[(size_t) i]);
            }
            const float ceil = juce::Decibels::decibelsToGain (-1.0f);
            const bool ok = maxPost > 0.01f && maxPost <= ceil * 1.001f && maxPre > maxPost
                && 1.0f - maxGr > 0.5f * maxPost / maxPre;   // the GR shown is never far beyond what the peaks lost
            std::printf ("%s: in %.1f dB, out %.1f dB, GR %.1f dB  %s\n", mode ? "clipper" : "limiter", juce::Decibels::gainToDecibels (maxPre),
                         juce::Decibels::gainToDecibels (maxPost), -juce::Decibels::gainToDecibels (1.0f - std::min (maxGr, 0.99f)), ok ? "ok" : "FAIL");
            if (! ok) ++bad;
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
            auto file = outDir.getChildFile (mode ? "gui_clipper.png" : "gui_limiter.png"); file.deleteFile();
            juce::FileOutputStream os (file); juce::PNGImageFormat().writeImageToStream (img, os);
        }
        bool same = true;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < outs[0].getNumSamples(); ++i) same = same && outs[0].getSample (c, i) == outs[1].getSample (c, i);
        std::printf ("  audio with / without the view: %s\n", same ? "identical" : "DIFFERENT"); if (! same) ++bad;
    }
    return bad;
}
