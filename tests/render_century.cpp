// Offline render: synthesised plucked-string riff through the full plugin chain.
#include "../Source/century/CenturyProcessor.h"
#include "../Source/ui/AdvancedPanel.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
#include "tuner_shots.h"

static juce::AudioBuffer<float> makeRiff (double fs)
{
    // Karplus-Strong "bass": B0 E1 A1 D2 G2 + a held E1 (5-string range), ~0.4 peak
    struct Note { double f, t, len; };
    std::vector<Note> notes { {30.87,0.0,0.9},{41.2,0.9,0.9},{55.0,1.8,0.9},{73.42,2.7,0.9},{98.0,3.6,0.6},{41.2,4.2,1.4} };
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
            b.addSample (0, s0 + i, 0.4f * y * fade);
        }
    }
    return b;
}

static void setP (CenturyProcessor& p, const char* id, float v)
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
        { "01_clean",           { {"pre",4},{"sat",0},{"compon",0},{"blendon",0},{"octon",0} } },
        { "02_growl",           { {"pre",6},{"sat",4},{"compon",1},{"blendon",1},{"blend",0.35f},{"octon",0} } },
        { "03_full_sat",        { {"pre",8},{"sat",10},{"compon",1},{"blendon",1},{"blend",0.4f},{"octon",0} } },
        { "04_sub_pre",         { {"pre",6},{"sat",5},{"octon",1},{"down1",0.7f},{"octpos",0} } },
        { "05_up_post",         { {"pre",6},{"sat",6},{"octon",1},{"up",0.6f},{"down1",0.0f},{"octpos",1} } },
        { "06_eq_extremes",     { {"pre",5},{"sat",3},{"low",10},{"paramid",0},{"freq",3},{"high",10} } },
        { "07_hot_input",       { {"input",18},{"pre",10},{"sat",10},{"post",10},{"limiton",1} } },
        { "09_fuzz_series",     { {"fuzzon",1},{"fuzzroute",0},{"fuzzmix",0.7f},{"pre",5},{"sat",3} } },
        { "10_fuzz_parallel",   { {"fuzzon",1},{"fuzzroute",1},{"fuzzmix",0.5f},{"pre",5},{"sat",3} } },
        { "11_fuzz_par_full",   { {"fuzzon",1},{"fuzzroute",1},{"fuzzmix",1.0f},{"pre",5},{"sat",3} } },
        { "08_lowjack_nocab",   { {"injack",1},{"cabon",0},{"pre",6},{"sat",4} } },
        { "12_hq_fuzz_par",     { {"hq",1},{"fuzzon",1},{"fuzzroute",1},{"fuzzmix",0.5f} } },
    };

    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        CenturyProcessor proc;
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
        CenturyProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.prepareToPlay (fs, block);
        setP (proc, "octon", 1);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // GUI snapshot with the ADVANCED drawer open while the riff plays (EQ, cut slopes, clipper)
        CenturyProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block);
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
    { CenturyProcessor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
