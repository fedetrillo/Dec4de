// Offline render (THUND3R): synthesised plucked-string riff through the full plugin chain.
#include "../Source/thunder/ThunderProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
#include "tuner_shots.h"
#include "limiter_shot.h"

static juce::AudioBuffer<float> makeRiff (double fs)
{
    // Karplus-Strong guitar: E2 A2 D3 G3 B3 + a held E4, ~0.25 peak
    struct Note { double f, t, len; };
    std::vector<Note> notes { {82.41,0.0,0.9},{110.0,0.9,0.9},{146.8,1.8,0.9},{196.0,2.7,0.9},{246.9,3.6,0.6},{329.6,4.2,1.4} };
    const int N = (int) (fs * 5.6);
    juce::AudioBuffer<float> b (1, N); b.clear();
    std::mt19937 rng (1); std::uniform_real_distribution<float> d (-1.f, 1.f);
    for (auto& n : notes)
    {
        int L = (int) std::round (fs / n.f); std::vector<float> line ((size_t) L);
        for (auto& s : line) s = d (rng);
        int s0 = (int) (n.t * fs), len = (int) (n.len * fs); int idx = 0; float prev = 0;
        for (int i = 0; i < len && s0 + i < N; ++i)
        {
            float y = line[(size_t) idx]; float nx = 0.9985f * 0.5f * (y + prev); prev = y; line[(size_t) idx] = nx;
            idx = (idx + 1) % L;
            float fade = i > len - 200 ? (float) (len - i) / 200.f : 1.f;
            b.addSample (0, s0 + i, 0.25f * y * fade);
        }
    }
    return b;
}

static void setP (ThunderProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    if (std::getenv ("LIMITER")) return limiterShots<ThunderProcessor> (outDir, 1);   // limiter view only
    auto riff = makeRiff (fs);
    if (const char* in = std::getenv ("DI"))   // a real mono 48 kHz DI instead of the synthesised riff
    {
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatReader> r (wav.createReaderFor (new juce::FileInputStream (juce::File (in)), true));
        if (r == nullptr) { printf ("cannot read %s\n", in); return 1; }
        riff.setSize (1, (int) r->lengthInSamples); r->read (&riff, 0, riff.getNumSamples(), 0, true, false);
    }
    struct Scene { const char* name; std::vector<std::pair<const char*, float>> p; };
    std::vector<Scene> scenes {
        { "01_crunch",       { {"volume",6},{"tone",7} } },
        { "02_edge",         { {"volume",4},{"tone",7.5f} } },
        { "03_flat_out",     { {"output",-8},{"volume",10},{"tone",7} } },
        { "04_tone_dark",    { {"volume",7},{"tone",3} } },
        { "05_tone_bright",  { {"volume",5},{"tone",10} } },
        { "06_lo_clean",     { {"volume",3.5f},{"tone",9.5f},{"jack",1} } },
        { "07_boosted",      { {"volume",8},{"tone",7.5f},{"boost",12} } },
        { "08_collapse",     { {"volume",10},{"tone",9},{"boost",20} } },
        { "09_12in",         { {"volume",6.5f},{"tone",7.5f},{"cabmodel",6} } },
        { "10_no_cab",       { {"volume",6},{"tone",7},{"cabon",0} } },
        { "12_1966_crunch",  { {"version",1},{"volume",6.5f},{"tone",7} } },
        { "13_1966_flat_out",{ {"output",-8},{"version",1},{"volume",10},{"tone",7} } },
        { "11_power_off",    { {"power",0} } },
    };

    if (std::getenv ("PRESETS"))      // the factory presets instead of the scenes
    {
        scenes.clear();
        for (int i = 0; i < ThunderProcessor().getNumPrograms(); ++i) scenes.push_back ({ nullptr, {} });
    }
    int index = -1;
    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (sc.name != nullptr && juce::String (sc.name) != juce::String (only)) continue;
        ThunderProcessor proc;
        ++index;
        const juce::String name = sc.name != nullptr ? juce::String (sc.name)
            : juce::String (index + 1).paddedLeft ('0', 2) + "_" + proc.getProgramName (index).toLowerCase().replaceCharacter (' ', '_').removeCharacters ("\"");
        if (sc.name == nullptr) proc.setCurrentProgram (index);
        proc.setPlayConfigDetails (1, 2, fs, block);
        for (auto& kv : sc.p) setP (proc, kv.first, kv.second);
        if (const char* hq = std::getenv ("HQ")) setP (proc, "hq", (float) std::atof (hq));
        proc.prepareToPlay (fs, block);
        juce::AudioBuffer<float> out (2, riff.getNumSamples()); juce::MidiBuffer midi;
        double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int s = 0; s < riff.getNumSamples(); s += block)
        {
            int n = juce::jmin (block, riff.getNumSamples() - s);
            juce::AudioBuffer<float> io (2, n);
            io.copyFrom (0, 0, riff, 0, s, n); io.clear (1, 0, n);
            proc.processBlock (io, midi);
            out.copyFrom (0, s, io, 0, 0, n); out.copyFrom (1, s, io, 1, 0, n);
        }
        double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) if (! std::isfinite (out.getSample (c, i))) finite = false;
        printf ("%-20s peak=%6.3f rms=%6.4f finite=%d cpu=%.1f%% latency=%d\n", name.toRawUTF8(), out.getMagnitude (0, out.getNumSamples()),
                out.getRMSLevel (0, 0, out.getNumSamples()), finite, 100.0 * ms / 1000.0 / (riff.getNumSamples() / fs), proc.getLatencySamples());
        auto f = outDir.getChildFile (name + ".wav"); f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    }
    {   // switching 1965 / 1966 while playing: no bursts, no NaNs
        ThunderProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi; float steady = 0.0f, step = 0.0f, last = 0.0f; bool finite = true;
        for (int b = 0; b < 600; ++b)
        {
            if (b % 60 == 59) setP (proc, "version", (float) ((b / 60) % 2 == 0));
            juce::AudioBuffer<float> io (2, block);
            for (int i = 0; i < block; ++i) { io.setSample (0, i, 0.1f * std::sin ((float) ((b * block + i) % 48000) * 0.0288f)); io.setSample (1, i, 0.0f); }
            proc.processBlock (io, midi);
            for (int i = 0; i < block; ++i)
            {
                const float y = io.getSample (0, i), d = std::abs (y - last); last = y;
                finite = finite && std::isfinite (y);
                if (b > 20 && b < 59) steady = juce::jmax (steady, d); else if (b >= 59) step = juce::jmax (step, d);
            }
        }
        printf ("version switch: largest step %.4f (steady tone %.4f) finite=%d %s\n", step, steady, finite, finite && step < 2.0f * steady ? "OK" : "FAILED");
    }
    // also the dry DI for reference
    { auto f = outDir.getChildFile ("00_DI.wav"); f.deleteFile(); juce::WavAudioFormat wav;
      std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 24, {}, 0));
      w->writeFromAudioSampleBuffer (riff, 0, riff.getNumSamples()); }
    {   // GUI snapshot
        ThunderProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (0); proc.prepareToPlay (fs, block);
                std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // GUI snapshot with the ADVANCED drawer open
        ThunderProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (0); proc.prepareToPlay (fs, block);
        proc.apvts.state.setProperty ("advOpen", true, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui_adv.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { ThunderProcessor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
