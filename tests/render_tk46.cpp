// Offline render for TK4G: a stereo 120 BPM loop (plucked chords + a synth drum kit) through the plugin.
#include "../Source/tk46/Tk46Processor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>
#include "tuner_shots.h"

static juce::AudioBuffer<float> makeLoop (double fs)
{
    const double beat = 0.5;                 // 120 BPM
    const int N = (int) (fs * beat * 16);    // four bars
    juce::AudioBuffer<float> b (2, N); b.clear();
    std::mt19937 rng (7); std::uniform_real_distribution<float> d (-1.f, 1.f);
    // Karplus-Strong chords, strummed, panned slightly left
    struct Chord { double t; std::vector<double> f; };
    std::vector<Chord> chords { {0.0,{82.41,123.5,164.8,207.7,246.9}}, {4*beat,{110.0,164.8,220.0,277.2,329.6}},
                                {8*beat,{73.42,110.0,146.8,185.0,220.0}}, {12*beat,{98.0,146.8,196.0,246.9,293.7}} };
    for (auto& c : chords)
        for (int hit = 0; hit < 4; ++hit)
            for (size_t k = 0; k < c.f.size(); ++k)
            {
                const double t0 = c.t + hit * beat + (hit == 3 ? beat * 0.5 : 0.0) + k * 0.012;
                const double len = hit == 3 ? beat * 0.5 : beat * (hit == 0 ? 1.0 : 0.9);
                int L = (int) std::round (fs / c.f[k]); std::vector<float> line ((size_t) L);
                for (auto& s : line) s = d (rng);
                int s0 = (int) (t0 * fs), n = (int) (len * fs), idx = 0; float prev = 0;
                for (int i = 0; i < n && s0 + i < N; ++i)
                {
                    float y = line[(size_t) idx]; line[(size_t) idx] = 0.996f * 0.5f * (y + prev); prev = y;
                    idx = (idx + 1) % L;
                    const float fade = i > n - 300 ? (float) (n - i) / 300.f : 1.f;
                    b.addSample (0, s0 + i, 0.10f * y * fade);
                    b.addSample (1, s0 + i, 0.07f * y * fade);
                }
            }
    // drums: kick on 1 and 3, snare on 2 and 4, eighth hats
    for (int bt = 0; bt < 16; ++bt)
    {
        const int s0 = (int) (bt * beat * fs);
        if (bt % 2 == 0)
            for (int i = 0; i < (int) (0.35 * fs) && s0 + i < N; ++i)
            {
                const double t = i / fs, f = 50.0 + 90.0 * std::exp (-t * 30.0);
                static double ph = 0; ph += f / fs;
                const float v = (float) (0.45 * std::sin (2 * juce::MathConstants<double>::pi * ph) * std::exp (-t * 9.0));
                b.addSample (0, s0 + i, v); b.addSample (1, s0 + i, v);
            }
        else
            for (int i = 0; i < (int) (0.22 * fs) && s0 + i < N; ++i)
            {
                const double t = i / fs;
                const float v = (float) (0.22 * d (rng) * std::exp (-t * 18.0) + 0.15 * std::sin (2 * juce::MathConstants<double>::pi * 190.0 * t) * std::exp (-t * 25.0));
                b.addSample (0, s0 + i, v); b.addSample (1, s0 + i, v);
            }
        for (int h = 0; h < 2; ++h)
        {
            const int hs = s0 + (int) (h * beat * 0.5 * fs);
            for (int i = 0; i < (int) (0.05 * fs) && hs + i < N; ++i)
            {
                const float v = 0.05f * d (rng) * std::exp (-(float) i / (float) fs * 80.0f);
                b.addSample (0, hs + i, 0.6f * v); b.addSample (1, hs + i, v);
            }
        }
    }
    return b;
}

static void setP (Tk46Processor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    auto loop = makeLoop (fs);
    const int tail = (int) (fs * 2.0);
    struct Scene { const char* name; int preset; std::vector<std::pair<const char*, float>> p; };
    std::vector<Scene> scenes {
        { "01_warm_tracks",      0, {} },
        { "02_preamp_drive10",   0, { {"drive",10},{"tapeon",0} } },
        { "03_preamp_boost_hot", 5, {} },
        { "04_vocal_glue",       1, {} },
        { "05_drum_crush",       2, {} },
        { "06_tape_19",          3, {} },
        { "07_tape_4_75_sync",   4, {} },
        { "08_tape_underbias",   0, { {"preon",0},{"tapebias",0.0f},{"speed",1} } },
        { "09_tape_overbias",    0, { {"preon",0},{"tapebias",1.0f},{"speed",1} } },
        { "10_slap_1_8",         6, {} },
        { "11_dotted_stereo",    7, {} },
        { "12_pingpong_1_4",     8, {} },
        { "13_dub_throw_1_2",    9, {} },
        { "14_tired_reel_echo", 10, {} },
        { "x_none",              0, { {"preon",0},{"tapeon",0} } },
        { "x_pre_d0",            0, { {"drive",0},{"tapeon",0} } },
        { "x_pre_d5",            0, { {"tapeon",0} } },
        { "x_pre_d5_radio",      0, { {"tapeon",0},{"preinput",1} } },
        { "x_tape_only",         0, { {"preon",0} } },
        { "x_tape_only_4",       0, { {"preon",0},{"speed",0} } },
        { "x_tape_only_19",      0, { {"preon",0},{"speed",2} } },
        { "x_runaway",           7, { {"feedback",1.1f},{"echodiv",0},{"echomix",1.0f},{"wear",1.0f} } },
        { "x_ms_4000",           7, { {"echomode",1},{"echoms",4000},{"feedback",0.9f} } },
        { "15_echo_dark_loop",   7, { {"feedback",0.7f},{"echolow",400},{"echohigh",1500} } },
    };
    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        Tk46Processor proc;
        proc.setPlayConfigDetails (2, 2, fs, block);
        proc.setCurrentProgram (sc.preset);
        for (auto& kv : sc.p) setP (proc, kv.first, kv.second);
        proc.prepareToPlay (fs, block);
        const int N = loop.getNumSamples() + tail;
        juce::AudioBuffer<float> out (2, N); juce::MidiBuffer midi;
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int s = 0; s < N; s += block)
        {
            const int n = juce::jmin (block, N - s);
            juce::AudioBuffer<float> io (2, n); io.clear();
            for (int c = 0; c < 2; ++c) if (s < loop.getNumSamples()) io.copyFrom (c, 0, loop, c, s, juce::jmin (n, loop.getNumSamples() - s));
            proc.processBlock (io, midi);
            for (int c = 0; c < 2; ++c) out.copyFrom (c, s, io, c, 0, n);
        }
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        bool finite = true;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < N; ++i) if (! std::isfinite (out.getSample (c, i))) finite = false;
        const float inRms = loop.getRMSLevel (0, 0, loop.getNumSamples());
        printf ("%-22s peak=%6.3f rms=%6.4f (in %6.4f, %+5.1f dB) finite=%d cpu=%.1f%% latency=%d\n", sc.name, out.getMagnitude (0, N),
                out.getRMSLevel (0, 0, N), inRms, juce::Decibels::gainToDecibels (out.getRMSLevel (0, 0, loop.getNumSamples()) / inRms),
                finite, 100.0 * ms / 1000.0 / (N / fs), proc.getLatencySamples());
        auto f = outDir.getChildFile (juce::String (sc.name) + ".wav"); f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, N);
    }
    { auto f = outDir.getChildFile ("00_DI.wav"); f.deleteFile(); juce::WavAudioFormat wav;
      std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
      w->writeFromAudioSampleBuffer (loop, 0, loop.getNumSamples()); }

    for (auto adv : { false, true })
    {   // GUI snapshots after some audio, so the screens and the analyser have something to show
        Tk46Processor proc; proc.setPlayConfigDetails (2, 2, fs, block); proc.setCurrentProgram (7);
        if (adv) for (auto kv : std::vector<std::pair<const char*, float>> { {"eqon",1},{"eq1gain",2},{"eq3gain",-3},{"eq5gain",2},{"lowcut",60},{"highcut",14000} })
            setP (proc, kv.first, kv.second);
        proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi;
        for (int s = 0; s + block <= (int) (fs * 3.0); s += block)
        { juce::AudioBuffer<float> io (2, block); for (int c = 0; c < 2; ++c) io.copyFrom (c, 0, loop, c, s, block); proc.processBlock (io, midi); }
        proc.apvts.state.setProperty ("advOpen", adv, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile (adv ? "gui_advanced.png" : "gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    { Tk46Processor proc; tunerShots (proc, fs, block, outDir); }
    return 0;
}
