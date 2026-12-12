// Offline render for RIFF'S HUG: a DI (wav argument, or a synthesised riff) through the full plugin, several settings,
// plus a GUI snapshot.   RenderRiffsHug outDir [di.wav]
#include "../Source/riffshug/RiffsHugProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>

static juce::AudioBuffer<float> makeRiff (double fs)
{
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

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    juce::AudioBuffer<float> riff;
    if (argc > 2)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (juce::File (argv[2])));
        if (rd == nullptr) return 2;
        fs = rd->sampleRate; riff.setSize (1, (int) rd->lengthInSamples); rd->read (&riff, 0, riff.getNumSamples(), 0, true, false);
    }
    else riff = makeRiff (fs);
    struct Scene { const char* name; std::vector<std::pair<const char*, float>> p; int program = -1; };
    std::vector<Scene> scenes {
        { "01_classic_wall", {}, 0 },
        { "02_singing_lead", {}, 1 },
        { "03_doom_hug",     {}, 2 },
        { "04_mids_back",    {}, 3 },
        { "05_light_fuzz",   {}, 4 },
        { "06_tight_riffs",  {}, 5 },
        { "07_tone_dark",    { {"tone",0} }, 0 },
        { "08_tone_bright",  { {"tone",10} }, 0 },
        { "09_bypass",       { {"on",0} }, 0 },
        { "10_bass_hug",     {}, 6 },
    };
    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        RiffsHugProcessor proc;
        proc.setPlayConfigDetails (1, 2, fs, block);
        if (std::getenv ("REALTIME") == nullptr) proc.setNonRealtime (true);
        if (sc.program >= 0) proc.setCurrentProgram (sc.program);
        for (auto& kv : sc.p) if (auto* prm = proc.apvts.getParameter (kv.first)) prm->setValueNotifyingHost (prm->convertTo0to1 (kv.second));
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
        printf ("%-18s peak=%6.3f (%+5.1f dBFS) rms=%+5.1f dBFS finite=%d cpu=%.1f%% latency=%d\n", sc.name, out.getMagnitude (0, out.getNumSamples()),
                juce::Decibels::gainToDecibels (out.getMagnitude (0, out.getNumSamples())), juce::Decibels::gainToDecibels (out.getRMSLevel (0, 0, out.getNumSamples())),
                finite, 100.0 * ms / 1000.0 / (riff.getNumSamples() / fs), proc.getLatencySamples());
        auto f = outDir.getChildFile (juce::String (sc.name) + ".wav"); f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    }
    { auto f = outDir.getChildFile ("00_DI.wav"); f.deleteFile(); juce::WavAudioFormat wav;
      std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 24, {}, 0));
      w->writeFromAudioSampleBuffer (riff, 0, riff.getNumSamples()); }
    {   // GUI snapshot
        RiffsHugProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (0); proc.prepareToPlay (fs, block);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile ("gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    return 0;
}
