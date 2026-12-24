// Offline render (P1GNO1SE): synthesised plucked-string riff through the full plugin chain.
#include "../Source/pignose/PignoseProcessor.h"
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

static void setP (PignoseProcessor& p, const char* id, float v)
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
        { "01_ge_clean",       { {"version",0},{"volume",3.5f} } },
        { "02_ge_edge",        { {"version",0},{"volume",5.5f} } },
        { "03_ge_flat_out",    { {"version",0},{"volume",10} } },
        { "04_ge_dying_batt",  { {"version",0},{"volume",8},{"battery",2.5f} } },
        { "05_ge_lid_shut",    { {"version",0},{"volume",6},{"lid",1} } },
        { "06_si_bark",        { {"version",1},{"volume",4} } },
        { "07_si_flat_out",    { {"version",1},{"volume",10} } },
        { "08_ge_preamp_out",  { {"version",0},{"volume",9},{"battery",8},{"cabon",0} } },
        { "09_si_preamp_out",  { {"version",1},{"volume",7},{"battery",6},{"cabon",0} } },
        { "10_ge_cab_2in",     { {"version",0},{"volume",6},{"cabtype",1} } },
        { "15_ge_boost",       { {"version",0},{"volume",10},{"boost",18} } },
        { "16_si_boost",       { {"version",1},{"volume",7},{"boost",24} } },
        { "14_12in_lid_shut",  { {"version",0},{"volume",7},{"cabtype",5},{"lid",1} } },
        { "11_ge_cab_12in",    { {"version",0},{"volume",7},{"cabtype",5} } },
        { "12_ge_fuzz",        { {"version",0},{"volume",5},{"fuzzon",1},{"fuzzdrive",0.7f} } },
        { "13_si_fuzz_blend",  { {"version",1},{"volume",4},{"fuzzon",1},{"fuzzdrive",0.85f},{"fuzzblend",0.6f},{"fuzzgate",0.3f},{"eqon",1},{"eq3gain",-4} } },
    };
    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        PignoseProcessor proc;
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
        PignoseProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (1); proc.prepareToPlay (fs, block);
                std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // GUI snapshot with the ADVANCED drawer open
        PignoseProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (1); proc.prepareToPlay (fs, block);
        proc.apvts.state.setProperty ("advOpen", true, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui_adv.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { PignoseProcessor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
