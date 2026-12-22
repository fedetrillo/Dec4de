// Offline render: synthesised plucked-string riff through the full plugin chain.
#include "../Source/honey/HoneyProcessor.h"
#include "../Source/ui/AdvancedPanel.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
#include "tuner_shots.h"

static juce::AudioBuffer<float> makeRiff (double fs)
{
    // Karplus-Strong "bass": B0 E1 A1 D2 G2 + a held E1 (5-string range), ~0.4 peak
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

static void setP (HoneyProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    auto riff = makeRiff (fs);
    struct Scene { const char* name; std::vector<std::pair<const char*, float>> p; };
    std::vector<Scene> scenes {
        { "01_default",         { } },
        { "02_clean",           { {"drive",0},{"volume",5} } },
        { "03_crunch",          { {"drive",6.5f},{"volume",6} } },
        { "04_full",            { {"drive",10},{"volume",8},{"tone",7} } },
        { "05_dying_battery",   { {"drive",7.5f},{"volume",8},{"battery",1} } },
        { "06_tone0",           { {"drive",6},{"tone",0} } },
        { "07_tone10",          { {"drive",6},{"tone",10} } },
        { "08_cab12_room",      { {"drive",6},{"cabtype",5},{"roommix",0.3f} } },
        { "09_cab5_pig",        { {"drive",6},{"cabtype",1},{"roommix",0.2f} } },
        { "09_nocab",           { {"drive",6},{"cabon",0},{"roomon",0} } },
        { "10_hq_full",         { {"hq",1},{"drive",10},{"volume",8} } },
    };

    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        HoneyProcessor proc;
        proc.setPlayConfigDetails (1, 2, fs, block);
        for (auto& kv : sc.p) setP (proc, kv.first, kv.second);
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
        printf ("%-20s peak=%6.3f rms=%6.4f finite=%d cpu=%.1f%% latency=%d\n", sc.name, out.getMagnitude (0, out.getNumSamples()),
                out.getRMSLevel (0, 0, out.getNumSamples()), finite, 100.0 * ms / 1000.0 / (riff.getNumSamples() / fs), proc.getLatencySamples());
        auto f = outDir.getChildFile (juce::String (sc.name) + ".wav"); f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    }
    // also the dry DI for reference
    { auto f = outDir.getChildFile ("00_DI.wav"); f.deleteFile(); juce::WavAudioFormat wav;
      std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 24, {}, 0));
      w->writeFromAudioSampleBuffer (riff, 0, riff.getNumSamples()); }
    {   // GUI snapshot
        HoneyProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.prepareToPlay (fs, block);
                std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // GUI snapshot with the ADVANCED drawer open while the riff plays (EQ, cut slopes, clipper)
        HoneyProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block);
        for (auto [id, v] : std::vector<std::pair<const char*, float>> { {"eqon",1},{"eq1gain",3},{"eq2gain",-4},{"eq3gain",4},{"eq3freq",800},
                                                                      {"eq5gain",-3},{"eq6gain",-5},{"eq6freq",7000},{"lowcut",40},{"lowslope",3},{"highcut",9000},
                                                                      {"limmode",1},{"limgain",4} })
            setP (proc, id, v);
        proc.apvts.state.setProperty ("advOpen", true, nullptr);
        proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi;
        for (int s = 0; s + block <= juce::jmin (riff.getNumSamples(), (int) (fs * 3.0)); s += block)
        { juce::AudioBuffer<float> io (2, block); io.copyFrom (0, 0, riff, 0, s, block); io.clear (1, 0, block); proc.processBlock (io, midi); }
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        for (auto* c : ed->getChildren())
            if (auto* pnl = dynamic_cast<AdvancedPanel*> (c))
                for (auto* a : pnl->getChildren())
                    if (auto* an = dynamic_cast<AdvancedAnalyzer*> (a)) { for (int k = 0; k < 40; ++k) an->updateSpectrum(); }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui_advanced.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { HoneyProcessor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
