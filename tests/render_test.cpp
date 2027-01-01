// Offline render: synthesised plucked-string riff through the full plugin chain.
#include "../Source/PluginProcessor.h"
#include "../Source/ui/AdvancedPanel.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>

static juce::AudioBuffer<float> makeRiff (double fs)
{
    // Karplus-Strong "guitar": E2 A2 D3 G3 + a held A2 power chord, ~0.35 peak (DI-ish)
    struct Note { double f, t, len; };
    std::vector<Note> notes { {82.41,0.0,0.9},{110.0,0.9,0.9},{146.83,1.8,0.9},{196.0,2.7,0.9},{110.0,3.6,1.6},{164.81,3.6,1.6} };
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
            float y = line[(size_t) idx]; float nx = 0.996f * 0.5f * (y + prev); prev = y; line[(size_t) idx] = nx;
            idx = (idx + 1) % L;
            float fade = i > len - 200 ? (float) (len - i) / 200.f : 1.f;
            b.addSample (0, s0 + i, 0.3f * y * fade);
        }
    }
    return b;
}

static void setP (DecadeOctProcessor& p, const char* id, float v)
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
        { "01_normal",          { {"mode",0},{"pre",5},{"roomon",0},{"octon",0} } },
        { "02_saturation",      { {"mode",1},{"pre",7},{"roomon",0},{"octon",0} } },
        { "03_fuzz",            { {"mode",2},{"pre",4},{"fuzzdrive",0.8f},{"fuzzgate",0.2f},{"fuzzblend",0.8f},{"roomon",0},{"octon",0} } },
        { "04_fuzz_starved",    { {"mode",2},{"pre",4},{"fuzzdrive",1.0f},{"fuzzgate",0.9f},{"fuzztone",0.3f},{"roomon",0},{"octon",0} } },
        { "05_sat_oct_pre",     { {"mode",1},{"pre",6},{"octon",1},{"down1",0.8f},{"down2",0.5f},{"up",0.4f},{"octpos",0},{"roomon",0} } },
        { "06_fuzz_oct_post",   { {"mode",2},{"pre",5},{"octon",1},{"down1",0.6f},{"up",0.5f},{"octpos",1},{"roomon",0} } },
        { "07_room_cab15",      { {"mode",1},{"pre",6},{"roomon",1},{"roommix",0.45f},{"roomsize",0.5f},{"cabmodel",6},{"octon",0} } },
        { "08_gate_hard",       { {"mode",1},{"pre",8},{"gateon",1},{"gatethr",-30},{"roomon",0},{"octon",0} } },
        { "09_hq_fuzz",         { {"mode",2},{"hq",1},{"fuzzdrive",0.8f},{"roomon",0},{"octon",0} } },
        // new CAB (ORIG 8" is the default), LID, and the ADVANCED drawer
        { "10_sat_orig8",       { {"mode",1},{"pre",6.5f},{"roomon",0},{"octon",0},{"cabmodel",0} } },
        { "11_sat_10in_old",    { {"mode",1},{"pre",6.5f},{"roomon",0},{"octon",0},{"cabmodel",5} } },
        { "12_sat_2in_mini",    { {"mode",1},{"pre",6.5f},{"roomon",0},{"octon",0},{"cabmodel",1} } },
        { "13_sat_5in_pig",     { {"mode",1},{"pre",6.5f},{"roomon",0},{"octon",0},{"cabmodel",2} } },
        { "14_sat_orig_lid",    { {"mode",1},{"pre",6.5f},{"roomon",0},{"octon",0},{"cabmodel",0},{"lid",1} } },
        { "15_fuzz_eq",         { {"mode",2},{"pre",4},{"fuzzdrive",0.8f},{"roomon",0},{"octon",0},{"cabmodel",0},{"eqon",1},
                                  {"eq1gain",3},{"eq2gain",-4},{"eq3gain",4},{"eq3freq",800},{"eq5gain",-3},{"eq6gain",-5},{"eq6freq",7000},{"lowcut",80},{"lowslope",3} } },
        { "16_fuzz_clipper",    { {"mode",2},{"pre",4},{"fuzzdrive",0.8f},{"roomon",0},{"octon",0},{"cabmodel",0},{"limmode",1},{"limgain",6} } },
        { "17_fuzz_limiter",    { {"mode",2},{"pre",4},{"fuzzdrive",0.8f},{"roomon",0},{"octon",0},{"cabmodel",0},{"limmode",0},{"limgain",6} } },
    };

    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        DecadeOctProcessor proc;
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
    for (int shot = 0; shot < 3; ++shot)
    {   // GUI snapshots: closed, and with the ADVANCED drawer open while a fuzz riff plays, and with the guide behind the "?"
        const bool open = shot == 1;
        DecadeOctProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block);
        setP (proc, "mode", 2); setP (proc, "octon", open ? 0.0f : 1.0f);
        if (open)
        {
            for (auto [id, v] : std::vector<std::pair<const char*, float>> { {"eqon",1},{"eq1gain",3},{"eq2gain",-4},{"eq3gain",4},{"eq3freq",800},
                                                                          {"eq5gain",-3},{"eq6gain",-5},{"eq6freq",7000},{"lowcut",80},{"lowslope",3},{"highcut",11000},
                                                                          {"limmode",1},{"limgain",4} })
                setP (proc, id, v);
            proc.apvts.state.setProperty ("advOpen", true, nullptr);
        }
        proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi;
        for (int s = 0; s + block <= (int) (fs * 3.0); s += block)
        { juce::AudioBuffer<float> io (2, block); io.copyFrom (0, 0, riff, 0, s, block); io.clear (1, 0, block); proc.processBlock (io, midi); }
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        if (shot == 2)
            for (auto* c : ed->getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (c)) if (b->getButtonText() == "?") b->onClick();
        if (open)
            for (auto* c : ed->getChildren())
                if (auto* pnl = dynamic_cast<AdvancedPanel*> (c))
                    for (auto* a : pnl->getChildren())
                        if (auto* an = dynamic_cast<AdvancedAnalyzer*> (a)) { for (int k = 0; k < 40; ++k) an->updateSpectrum(); }
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile (shot == 2 ? "gui_guide.png" : open ? "gui_advanced.png" : "gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    return 0;
}
