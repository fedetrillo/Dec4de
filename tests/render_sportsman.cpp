// Offline render (SP0RTSM4N): synthesised plucked-string riff through the full plugin chain.
#include "../Source/sportsman/SportsmanProcessor.h"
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

static void setP (SportsmanProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    if (std::getenv ("LIMITER")) return limiterShots<SportsmanProcessor> (outDir, 1);   // limiter view only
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
        { "01_std_crunch", { {"channel",0.0f}, {"stdvolume",7.0f}, {"stdtone",5.0f} } },
        { "02_std_flat_out", { {"channel",0.0f}, {"stdvolume",10.0f}, {"stdtone",5.0f} } },
        { "03_std_high", { {"channel",0.0f}, {"stdjack",0.0f}, {"stdvolume",7.0f} } },
        { "04_fx_dry", { {"reverb",0.0f} } },
        { "05_fx_reverb5", { {"reverb",5.0f} } },
        { "06_fx_reverb10", { {"reverb",10.0f} } },
        { "07_trem", { {"reverb",0.0f}, {"intensity",8.0f} } },
        { "08_trem_reverb", { {"reverb",5.0f}, {"intensity",10.0f}, {"speed",1.0f} } },
        { "09_both", { {"channel",2.0f}, {"stdvolume",5.0f}, {"phase",1.0f} } },
        { "10_both_real", { {"channel",2.0f}, {"stdvolume",5.0f}, {"phase",0.0f} } },
        { "11_fx_flat_out", { {"volume",10.0f} } },
        { "12_standby", { {"standby",1.0f} } },
        { "13_power_off", { {"power",0.0f} } },
    };

    if (std::getenv ("PRESETS"))      // the factory presets instead of the scenes
    {
        scenes.clear();
        for (int i = 0; i < SportsmanProcessor().getNumPrograms(); ++i) scenes.push_back ({ nullptr, {} });
    }
    int index = -1;
    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (sc.name != nullptr && juce::String (sc.name) != juce::String (only)) continue;
        SportsmanProcessor proc;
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
    // also the dry DI for reference
    { auto f = outDir.getChildFile ("00_DI.wav"); f.deleteFile(); juce::WavAudioFormat wav;
      std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 24, {}, 0));
      w->writeFromAudioSampleBuffer (riff, 0, riff.getNumSamples()); }
    {   // GUI snapshot
        SportsmanProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (0); proc.prepareToPlay (fs, block);
                std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // GUI snapshot with the ADVANCED drawer open
        SportsmanProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (0); proc.prepareToPlay (fs, block);
        proc.apvts.state.setProperty ("advOpen", true, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui_adv.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { SportsmanProcessor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
