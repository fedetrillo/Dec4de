// Offline render: synthesised bass line through the full B1-15R chain, plus a GUI snapshot.
#include "../Source/b115/B115Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
#include "tuner_shots.h"

static juce::AudioBuffer<float> makeBassLine (double fs)
{
    // Karplus-Strong bass, fingered: E1 E1 G1 A1 / A1 C2 D2 E2 and a held low E, about 0.4 V peak
    struct Note { double f, t, len; };
    std::vector<Note> notes { {41.2,0.0,0.45},{41.2,0.5,0.45},{49.0,1.0,0.45},{55.0,1.5,0.45},
                              {55.0,2.0,0.45},{65.4,2.5,0.45},{73.4,3.0,0.45},{82.4,3.5,0.45},{41.2,4.0,1.6} };
    const int N = (int) (fs * 5.8);
    juce::AudioBuffer<float> b (1, N); b.clear();
    std::mt19937 rng (7); std::uniform_real_distribution<float> d (-1.f, 1.f);
    for (auto& n : notes)
    {
        int L = (int) std::round (fs / n.f); std::vector<float> line ((size_t) L);
        float lp = 0;
        for (auto& s : line) { lp = 0.7f * lp + 0.3f * d (rng); s = lp * 2.2f; }   // softer pluck (finger)
        int s0 = (int) (n.t * fs), len = (int) (n.len * fs); int idx = 0; float prev = 0;
        for (int i = 0; i < len && s0 + i < N; ++i)
        {
            float y = line[(size_t) idx]; float nx = 0.9994f * 0.5f * (y + prev); prev = y; line[(size_t) idx] = nx;
            idx = (idx + 1) % L;
            float fade = i > len - 300 ? (float) (len - i) / 300.f : 1.f;
            b.addSample (0, s0 + i, 0.4f * y * fade);
        }
    }
    const float pk = b.getMagnitude (0, N);
    if (pk > 0) b.applyGain (0.4f / pk);
    return b;
}

static void setP (B115Processor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    auto riff = makeBassLine (fs);
    struct Scene { const char* name; std::vector<std::pair<const char*, float>> p; };
    std::vector<Scene> scenes {
        { "01_flat",          { } },
        { "02_ultra_lo",      { {"ultralo",1} } },
        { "03_ultra_hi",      { {"ultrahi",1},{"treble",6} } },
        { "04_motown",        { {"gain",4},{"bass",7},{"lomid",6},{"himid",3},{"treble",2},{"volume",6} } },
        { "05_growl",         { {"gain",8},{"lomid",7},{"himid",6},{"volume",4},{"cabtype",2} } },
        { "06_full_grind",    { {"gain",10},{"lomid",6},{"himid",7},{"treble",4},{"volume",7},{"ultralo",1},{"ultrahi",1},{"cabtype",2} } },
        { "07_line_out_dry",  { {"cabon",0} } },
        { "08_cut_everything",{ {"bass",0},{"lomid",0},{"himid",0},{"treble",0},{"volume",7} } },
        { "09_bypass",        { {"bypass",1} } },
        { "10_hq_grind",      { {"hq",1},{"gain",10},{"volume",8} } },
        { "11_comp_even",     { {"compon",1},{"compthr",-30},{"compratio",4},{"compatt",10},{"comprel",150},{"compmakeup",8} } },
        { "12_comp_squash",   { {"compon",1},{"compthr",-36},{"compratio",20},{"compatt",0.5f},{"comprel",80},{"compknee",0},{"compautomk",1},{"gain",7} } },
        { "13_comp_parallel", { {"compon",1},{"compthr",-40},{"compratio",10},{"compatt",1},{"comprel",60},{"compmakeup",14},{"compmix",0.5f},{"comphpf",100},{"compdetect",1} } },
    };

    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        B115Processor proc;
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
    { auto f = outDir.getChildFile ("00_DI.wav"); f.deleteFile(); juce::WavAudioFormat wav;
      std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 24, {}, 0));
      w->writeFromAudioSampleBuffer (riff, 0, riff.getNumSamples()); }
    {   // GUI snapshot
        B115Processor proc; proc.setPlayConfigDetails (1, 2, fs, block);
        if (std::getenv ("GUI_ULTRA")) { setP (proc, "ultralo", 1); }
        setP (proc, "compon", 1);
        proc.prepareToPlay (fs, block);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // the ADVANCED drawer open, after some audio for the analyser
        B115Processor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (1); proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi;
        for (int s = 0; s + block <= riff.getNumSamples(); s += block)
        {   juce::AudioBuffer<float> io (2, block); io.copyFrom (0, 0, riff, 0, s, block); io.clear (1, 0, block); proc.processBlock (io, midi); }
        proc.apvts.state.setProperty ("advOpen", true, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui_advanced.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { B115Processor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
