// Offline render (MINICH4NNEL): a WAV (argv[2], e.g. a DI guitar) or a synthesised riff + drum loop through the
// full plugin chain, one file per scene, plus GUI snapshots.  RenderMiniChannel <outDir> [input.wav]
#include "../Source/minich/MiniChannelProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
#include "tuner_shots.h"

static juce::AudioBuffer<float> makeSource (double fs)
{
    // Karplus-Strong chords over a kick / snare / hat loop, ~ -18 dBFS RMS
    const int N = (int) (fs * 8.0);
    juce::AudioBuffer<float> b (1, N); b.clear();
    std::mt19937 rng (1); std::uniform_real_distribution<float> d (-1.f, 1.f);
    auto pluck = [&] (double f, double t, double len, float amp)
    {
        int L = (int) std::round (fs / f); std::vector<float> line ((size_t) L);
        for (auto& s : line) s = d (rng);
        int s0 = (int) (t * fs), n = (int) (len * fs), idx = 0; float prev = 0;
        for (int i = 0; i < n && s0 + i < N; ++i)
        {
            float y = line[(size_t) idx]; line[(size_t) idx] = 0.997f * 0.5f * (y + prev); prev = y; idx = (idx + 1) % L;
            b.addSample (0, s0 + i, amp * y * (i > n - 300 ? (float) (n - i) / 300.f : 1.f));
        }
    };
    const double bar = 2.0;   // 120 bpm
    const double chords[4][3] { { 110.0, 164.8, 220.0 }, { 98.0, 146.8, 196.0 }, { 87.3, 130.8, 174.6 }, { 98.0, 146.8, 196.0 } };
    for (int k = 0; k < 4; ++k)
        for (int h = 0; h < 4; ++h)
            for (int v = 0; v < 3; ++v) pluck (chords[k][v], k * bar + h * 0.5 + v * 0.012, 0.48, 0.09f);
    for (int beat = 0; beat < 16; ++beat)
    {
        const int s0 = (int) (beat * 0.5 * fs);
        for (int i = 0; i < (int) (0.35 * fs) && s0 + i < N; ++i)
        {
            const double t = i / fs;
            if (beat % 2 == 0) b.addSample (0, s0 + i, (float) (0.5 * std::sin (2 * juce::MathConstants<double>::pi * (50 + 90 * std::exp (-t * 30)) * t) * std::exp (-t * 9)));
            else b.addSample (0, s0 + i, (float) (0.25 * d (rng) * std::exp (-t * 18) + 0.2 * std::sin (2 * juce::MathConstants<double>::pi * 190 * t) * std::exp (-t * 20)));
        }
        for (int hh = 0; hh < 2; ++hh)
        {
            const int h0 = s0 + (int) (hh * 0.25 * fs);
            for (int i = 0; i < (int) (0.05 * fs) && h0 + i < N; ++i)
                b.addSample (0, h0 + i, 0.06f * d (rng) * (float) std::exp (-i / fs * 80));
        }
    }
    return b;
}

static void setP (MiniChannelProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    juce::AudioBuffer<float> src;
    if (argc > 2)
    {
        juce::AudioFormatManager fm; fm.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (argv[2])));
        if (r == nullptr) { printf ("cannot read %s\n", argv[2]); return 1; }
        src.setSize (1, (int) r->lengthInSamples);
        r->read (&src, 0, (int) r->lengthInSamples, 0, true, false);
        if (const char* secs = std::getenv ("SECS")) src.setSize (1, juce::jmin (src.getNumSamples(), (int) (std::atof (secs) * fs)), true);
    }
    else src = makeSource (fs);

    struct Scene { const char* name; int program; std::vector<std::pair<const char*, float>> p; double stopAt = -1, playAt = -1; };
    std::vector<Scene> scenes {
        { "01_solo_canal", 11, {} },
        { "02_cinta_nueva", 0, {} },
        { "03_cinta_de_siempre", 1, {} },
        { "04_cinta_gastada", 2, {} },
        { "05_sin_dbx", 3, {} },
        { "06_cinta_saturada", 4, {} },
        { "07_previo_a_tope", 5, {} },
        { "08_lofi", 7, {} },
        { "09_pitch_abajo", 8, {} },
        { "10_pitch_arriba", 9, {} },
        { "11_cue_auriculares", 10, {} },
        { "12_stop_y_play", 1, {}, 3.0, 5.0 },
        { "13_eq_graves_agudos", 1, { {"low",6},{"high",5} } },
    };

    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        MiniChannelProcessor proc;
        proc.setPlayConfigDetails (1, 2, fs, block);
        proc.setCurrentProgram (sc.program);
        for (auto& kv : sc.p) setP (proc, kv.first, kv.second);
        proc.prepareToPlay (fs, block);
        const int lat = proc.getLatencySamples();
        juce::AudioBuffer<float> out (2, src.getNumSamples()); out.clear(); juce::MidiBuffer midi;
        double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int s = 0; s < src.getNumSamples() + lat; s += block)
        {
            const double t = s / fs;
            if (sc.stopAt >= 0) setP (proc, "transport", (t >= sc.stopAt && t < sc.playAt) ? 0.0f : 1.0f);
            juce::AudioBuffer<float> io (2, block); io.clear();
            const int n = juce::jlimit (0, block, src.getNumSamples() - s);
            if (n > 0) io.copyFrom (0, 0, src, 0, s, n);
            proc.processBlock (io, midi);
            // compensate the latency so the files line up with the dry source
            for (int i = 0; i < block; ++i)
            {
                const int o = s + i - lat;
                if (o >= 0 && o < out.getNumSamples()) { out.setSample (0, o, io.getSample (0, i)); out.setSample (1, o, io.getSample (1, i)); }
            }
        }
        double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) if (! std::isfinite (out.getSample (c, i))) finite = false;
        printf ("%-22s peak=%6.3f rms=%6.4f (%5.1f dBFS) finite=%d cpu=%.1f%% latency=%d\n", sc.name, out.getMagnitude (0, out.getNumSamples()),
                out.getRMSLevel (0, 0, out.getNumSamples()), juce::Decibels::gainToDecibels (out.getRMSLevel (0, 0, out.getNumSamples())),
                finite, 100.0 * ms / 1000.0 / (src.getNumSamples() / fs), lat);
        auto f = outDir.getChildFile (juce::String (sc.name) + ".wav"); f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, out.getNumSamples());
    }
    {   auto f = outDir.getChildFile ("00_seco.wav"); f.deleteFile(); juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 1, 24, {}, 0));
        w->writeFromAudioSampleBuffer (src, 0, src.getNumSamples()); }
    for (int adv = 0; adv < 2; ++adv)
    {   // GUI snapshots (closed / with the ADVANCED drawer open), with some signal on the VU
        MiniChannelProcessor proc; proc.setPlayConfigDetails (1, 2, fs, block); proc.setCurrentProgram (1); proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi;
        for (int s = 0; s < (int) fs && s + block < src.getNumSamples(); s += block)
        { juce::AudioBuffer<float> io (2, block); io.clear(); io.copyFrom (0, 0, src, 0, s, block); proc.processBlock (io, midi); }
        if (adv) proc.apvts.state.setProperty ("advOpen", true, nullptr);
        else { juce::AudioProcessor::TrackProperties tp; tp.name = "Voz Fede"; proc.updateTrackProperties (tp); }
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile (adv ? "gui_adv.png" : "gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { MiniChannelProcessor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
