// Offline render: synthesised plucked-string riff through the full plugin chain.
#include "../Source/masters/MastersProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
#include "tuner_shots.h"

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

static void setP (MastersProcessor& p, const char* id, float v)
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
        { "01_crunch_blues",    { {"model",0},{"gain",4},{"bass",5},{"mid",6},{"treble",6},{"master",7},{"roomon",0} } },
        { "02_crunch_cranked",  { {"model",0},{"gain",7.5f},{"mid",7},{"treble",6.5f},{"master",7.5f},{"bright",1},{"roomon",0} } },
        { "03_crunch_clean",    { {"model",0},{"gain",2},{"master",10},{"bright",1},{"roomon",0} } },
        { "04_cream",           { {"model",1},{"gain",5},{"master",6},{"roomon",0} } },
        { "05_cream_full",      { {"model",1},{"gain",8},{"master",7},{"roomon",0} } },
        { "06_metal_rhythm",    { {"model",2},{"gain",7},{"mid",4},{"bass",6},{"treble",6},{"master",8},{"roomon",0} } },
        { "07_metal_lead",      { {"model",2},{"gain",9},{"mid",7},{"master",9},{"roomon",0} } },
        { "08_bass_post",       { {"model",3},{"gain",4},{"treble",5},{"master",6},{"post",1},{"roomon",0} } },
        { "09_bass_growl",      { {"model",3},{"gain",8},{"treble",6},{"midboost",1},{"post",1},{"roomon",0} } },
        { "10_bass_pre",        { {"model",3},{"gain",4},{"treble",5},{"post",0},{"roomon",0} } },
        { "11_crunch_direct",   { {"model",0},{"gain",4},{"mid",6},{"treble",6},{"master",6},{"cabon",0},{"roomon",0} } },
        { "12_cream_direct",    { {"model",1},{"gain",5},{"master",6},{"cabon",0},{"roomon",0} } },
        { "13_metal_direct",    { {"model",2},{"gain",7},{"master",8},{"cabon",0},{"roomon",0} } },
        { "14_crunch_12in",     { {"model",0},{"gain",6},{"mid",6},{"treble",6},{"master",7},{"cabtype",6},{"roomon",1},{"roommix",0.2f} } },
        { "15_bass_4x10",       { {"model",3},{"gain",6},{"treble",6},{"treboost",1},{"bcabtype",2},{"roomon",0} } },
        { "16_bass_cab_off",    { {"model",3},{"gain",4},{"treble",5},{"master",6},{"post",1},{"cabon",0},{"roomon",0} } },
    };

    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        MastersProcessor proc;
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
        printf ("%-20s drv=%5.2f peak=%6.3f rms=%6.4f finite=%d cpu=%.1f%% latency=%d\n", sc.name, proc.drive.load(), out.getMagnitude (0, out.getNumSamples()),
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
    for (auto [prog, name] : std::vector<std::pair<int, const char*>> { {0, "gui_crunch.png"}, {3, "gui_cream.png"}, {5, "gui_metal.png"}, {8, "gui_bass.png"} })
    {   // GUI snapshots
        MastersProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (prog); proc.prepareToPlay (fs, block);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile (name); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // advanced drawer open, after some audio so the analyser has something to show
        MastersProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (1);
        for (auto kv : std::vector<std::pair<const char*, float>> { {"eqon",1},{"eq1gain",2.5f},{"eq2gain",-3},{"eq3gain",-4},{"eq3q",1.6f},{"eq5gain",2},{"eq6gain",-4},{"lowcut",70},{"lowslope",2} })
            if (auto* prm = proc.apvts.getParameter (kv.first)) prm->setValueNotifyingHost (prm->convertTo0to1 (kv.second));
        proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi;
        for (int s = 0; s + block <= (int) (fs * 3.0); s += block)
        { juce::AudioBuffer<float> io (2, block); io.copyFrom (0, 0, riff, 0, s, block); io.clear (1, 0, block); proc.processBlock (io, midi); }
        proc.apvts.state.setProperty ("advOpen", true, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui_advanced.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { MastersProcessor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
