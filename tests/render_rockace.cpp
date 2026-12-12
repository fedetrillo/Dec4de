// Offline render: synthesised plucked-string riff through the full plugin chain.
#include "../Source/rockace/RockAceProcessor.h"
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

static void setP (RockAceProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    auto riff = makeRiff (fs);
    if (const char* inw = std::getenv ("INWAV"))   // render a given file (mono, 48 kHz) instead of the riff
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File (inw)));
        if (rd) { riff.setSize (1, (int) rd->lengthInSamples); rd->read (&riff, 0, (int) rd->lengthInSamples, 0, true, false); }
    }
    if (const char* g = std::getenv ("RIFFGAIN")) riff.applyGain ((float) std::atof (g));   // e.g. 0.25 = a quieter DI
    struct Scene { const char* name; std::vector<std::pair<const char*, float>> p; };
    std::vector<Scene> scenes {
        { "01_ga_clean",        { {"model",0},{"dist",0},{"roomon",0} } },
        { "02_ga_semi",         { {"model",0},{"dist",1},{"heavy",0},{"roomon",0} } },
        { "03_ga_heavy",        { {"model",0},{"dist",1},{"heavy",1},{"roomon",0} } },
        { "04_ma_clean",        { {"model",1},{"dist",0},{"roomon",0} } },
        { "05_ma_semi",         { {"model",1},{"dist",1},{"heavy",0},{"roomon",0} } },
        { "06_ma_heavy",        { {"model",1},{"dist",1},{"heavy",1},{"roomon",0} } },
        { "07_ma_heavy_room",   { {"model",1},{"dist",1},{"heavy",1},{"roomon",1},{"roommix",0.2f} } },
        { "08_ga_clean_sus10",  { {"model",0},{"dist",0},{"sustain",10},{"roomon",0} } },
        { "09_ma_heavy_12in",   { {"model",1},{"dist",1},{"heavy",1},{"cabtype",6},{"roomon",0} } },
        { "10_ga_semi_pig",     { {"model",0},{"dist",1},{"heavy",0},{"cabtype",2},{"roomon",0} } },
        { "12_mock_classic",    { {"model",2},{"heavy",0},{"roomon",0} } },
        { "13_mock_modern",     { {"model",2},{"heavy",1},{"roomon",0} } },
        { "14_ma_heavy_tone10", { {"model",1},{"dist",1},{"heavy",1},{"tone",10},{"roomon",0} } },
        { "15_ma_heavy_tone6",  { {"model",1},{"dist",1},{"heavy",1},{"tone",6},{"roomon",0} } },
        { "16_ga_heavy_tone10", { {"model",0},{"dist",1},{"heavy",1},{"tone",10},{"roomon",0} } },
        { "17_ma_semi_tone10",  { {"model",1},{"dist",1},{"heavy",0},{"tone",10},{"roomon",0} } },
        { "18_ga_semi_tone10",  { {"model",0},{"dist",1},{"heavy",0},{"tone",10},{"roomon",0} } },
        { "19_ga_semi_tj1off",  { {"model",0},{"dist",1},{"heavy",0},{"comp",0},{"roomon",0} } },
        { "20_ga_clean_chorus", { {"model",0},{"dist",0},{"chorus",1},{"roomon",1} } },
        { "21_ga_semi_chorus",  { {"model",0},{"dist",1},{"heavy",0},{"chorus",1},{"roomon",1} } },
        { "22_fet_edge_fat",    { {"model",3},{"dist",0},{"heavy",0},{"roomon",0} } },
        { "23_fet_edge_tight",  { {"model",3},{"dist",0},{"heavy",1},{"roomon",0} } },
        { "24_fet_full_fat",    { {"model",3},{"dist",1},{"heavy",0},{"roomon",0} } },
        { "25_fet_full_tight",  { {"model",3},{"dist",1},{"heavy",1},{"roomon",0} } },
        { "26_x100_cln1",       { {"model",4},{"dist",0},{"heavy",0},{"roomon",0} } },
        { "27_x100_cln2",       { {"model",4},{"dist",0},{"heavy",1},{"roomon",0} } },
        { "28_x100_edge",       { {"model",4},{"dist",1},{"heavy",0},{"roomon",0} } },
        { "29_x100_dist",       { {"model",4},{"dist",1},{"heavy",1},{"roomon",0} } },
        { "30_x100_cln1_chorus",{ {"model",4},{"dist",0},{"heavy",0},{"chorus",1},{"roomon",1} } },
        { "31_x100_cln2_chorus_pig", { {"model",4},{"dist",0},{"heavy",1},{"chorus",1},{"cabtype",2},{"roomon",1} } },
        { "32_x100_dist_sus10", { {"model",4},{"dist",1},{"heavy",1},{"sustain",10},{"roomon",0} } },
        { "33_x100_cln1_sus10", { {"model",4},{"dist",0},{"heavy",0},{"sustain",10},{"roomon",0} } },
        { "34_ma_heavy_sus10",  { {"model",1},{"dist",1},{"heavy",1},{"sustain",10},{"roomon",0} } },
        { "35_mock_classic_12", { {"model",2},{"heavy",0},{"cabtype",6},{"roomon",0} } },
        { "11_vol10_ma_heavy",  { {"model",1},{"dist",1},{"heavy",1},{"volume",10},{"roomon",0} } },
    };

    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        RockAceProcessor proc;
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
        printf ("%-20s gr=%5.1fdB peak=%6.3f rms=%6.4f finite=%d cpu=%.1f%% latency=%d\n", sc.name, proc.compGR.load(), out.getMagnitude (0, out.getNumSamples()),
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
    for (auto [prog, name] : std::vector<std::pair<int, const char*>> { {5, "gui.png"}, {1, "gui_guitar.png"}, {7, "gui_mockman.png"}, {9, "gui_fetman.png"}, {13, "gui_x100.png"} })
    {   // GUI snapshots
        RockAceProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (prog); proc.prepareToPlay (fs, block);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile (name); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    {   // the ADVANCED drawer open
        RockAceProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (13); proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi;
        for (int s = 0; s + block <= riff.getNumSamples(); s += block)
        {   juce::AudioBuffer<float> io (2, block); io.copyFrom (0, 0, riff, 0, s, block); io.clear (1, 0, block); proc.processBlock (io, midi); }
        proc.apvts.state.setProperty ("advOpen", true, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui_advanced.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { RockAceProcessor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
