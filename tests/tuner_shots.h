// tuner_shots.h - GUI snapshots of the tuner for the offline renders: plays a 110.2 Hz tone
// (A2, +3 cents) into the processor, then saves the editor with the strip reading it
// (<prefix>_tuner.png) and with the big tuner open (<prefix>_tuner_big.png).
#pragma once
#include "../Source/ui/TunerKit.h"
#include <juce_audio_processors/juce_audio_processors.h>

template <class Proc>
void tunerShots (Proc& proc, double fs, int block, juce::File dir, const juce::String& prefix = "gui")
{
    proc.setPlayConfigDetails (2, 2, fs, block);
    proc.prepareToPlay (fs, block);
    juce::MidiBuffer midi; double ph = 0.0;
    for (int s = 0; s < (int) (fs * 0.6); s += block)
    {
        juce::AudioBuffer<float> io (2, block);
        for (int i = 0; i < block; ++i)
        {
            const float v = 0.3f * (float) (std::sin (ph) + 0.4 * std::sin (2 * ph) + 0.2 * std::sin (3 * ph));
            ph += 2.0 * juce::MathConstants<double>::pi * 110.2 / fs;
            io.setSample (0, i, v); io.setSample (1, i, v);
        }
        proc.processBlock (io, midi);
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    tuner::Estimator est;
    auto& f = proc.tunerFeed;
    const auto rd = tuner::toReading (est.estimate (f.ring, tuner::Feed::kLen, f.write.load(), f.rate()), 440.0);
    std::printf ("tuner reads %s%d %.1f Hz %+.1f ct\n", tuner::noteName (rd.note), rd.octave, rd.hz, rd.cents);
    auto save = [&] (const juce::String& name)
    {
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto file = dir.getChildFile (prefix + name + ".png"); file.deleteFile();
        juce::FileOutputStream os (file); juce::PNGImageFormat().writeImageToStream (img, os);
    };
    tuner::BigTuner* big = nullptr;
    for (auto* c : ed->getChildren())
    {
        if (auto* m = dynamic_cast<tuner::SlimTuner*> (c)) m->setReading (rd);
        if (auto* m = dynamic_cast<tuner::MiniTuner*> (c)) m->setReading (rd);
        if (auto* b = dynamic_cast<tuner::BigTuner*> (c)) big = b;
    }
    save ("_tuner");
    if (big != nullptr)
    {
        big->setVisible (true); big->toFront (false);
        for (int k = 0; k < 20; ++k) big->setReading (rd);
        save ("_tuner_big");
    }
}
