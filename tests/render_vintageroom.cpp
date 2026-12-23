// Offline render for V1NT4GE R00M: a stereo 120 BPM loop (plucked chords + a synth drum kit) through the plugin.
#include "../Source/vintageroom/VrProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <random>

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

static void setP (VrProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

static void writeWav (const juce::File& f, const juce::AudioBuffer<float>& b, double fs)
{
    f.deleteFile(); juce::WavAudioFormat wav;
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, (unsigned) b.getNumChannels(), 24, {}, 0));
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static juce::AudioBuffer<float> run (VrProcessor& proc, const juce::AudioBuffer<float>& in, int tail, int block,
                                     std::function<void (VrProcessor&, int)> automate = {})
{
    const int N = in.getNumSamples() + tail;
    juce::AudioBuffer<float> out (2, N); juce::MidiBuffer midi;
    for (int s = 0; s < N; s += block)
    {
        if (automate) automate (proc, s);
        const int n = juce::jmin (block, N - s);
        juce::AudioBuffer<float> io (2, n); io.clear();
        for (int c = 0; c < 2; ++c) if (s < in.getNumSamples()) io.copyFrom (c, 0, in, c % in.getNumChannels(), s, juce::jmin (n, in.getNumSamples() - s));
        proc.processBlock (io, midi);
        for (int c = 0; c < 2; ++c) out.copyFrom (c, s, io, c, 0, n);
    }
    return out;
}

// RT60 per band from a wet-only impulse response (Schroeder backward integration, -5 .. -25 dB fit x3)
static void rt60 (const juce::AudioBuffer<float>& ir, double fs, double out[3])
{
    const double fc[3] { 150.0, 1000.0, 6000.0 };
    for (int b = 0; b < 3; ++b)
    {
        decade::Biquad f1, f2; f1.setPeak (fs, fc[b], 1.0, 0.0);
        decade::Biquad bp1, bp2; bp1.setHighPass (fs, fc[b] / 1.41, 0.7); bp2.setLowPass (fs, fc[b] * 1.41, 0.7);
        decade::Biquad bp3, bp4; bp3.setHighPass (fs, fc[b] / 1.41, 0.7); bp4.setLowPass (fs, fc[b] * 1.41, 0.7);
        std::vector<double> e ((size_t) ir.getNumSamples());
        for (int i = 0; i < ir.getNumSamples(); ++i)
        {
            const double x = bp4.process (bp3.process (bp2.process (bp1.process (ir.getSample (0, i)))));
            e[(size_t) i] = x * x;
        }
        for (int i = (int) e.size() - 2; i >= 0; --i) e[(size_t) i] += e[(size_t) i + 1];
        const double e0 = e[0] + 1e-30;
        int i5 = -1, i25 = -1;
        for (int i = 0; i < (int) e.size(); ++i)
        {
            const double db = 10.0 * std::log10 (e[(size_t) i] / e0 + 1e-30);
            if (i5 < 0 && db < -5.0) i5 = i;
            if (i25 < 0 && db < -25.0) { i25 = i; break; }
        }
        out[b] = (i5 >= 0 && i25 > i5) ? 3.0 * (i25 - i5) / fs : -1.0;
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    auto loop = makeLoop (fs);
    const int tail = (int) (fs * 2.5);
    struct Scene { const char* name; int preset; std::vector<std::pair<const char*, float>> p; };
    std::vector<Scene> scenes;
    for (int i = 0; i < 12; ++i) scenes.push_back ({ nullptr, i, {} });
    const char* names[] { "01_drum_small70s", "02_drum_medium", "03_drum_smash_all", "04_snare_ribbon", "05_guitar_amp_room", "06_guitar_ribbons",
                          "07_vocal_booth", "08_medium_wide", "09_mono_room_mic", "10_radio_corner", "11_gated_drum_room", "12_clean_room" };
    for (int i = 0; i < 12; ++i) scenes[(size_t) i].name = names[i];
    std::vector<Scene> extra {
        { "x_wet_small",        0, { {"mix",1} } },
        { "x_wet_medium",       0, { {"mix",1},{"character",1} } },
        { "x_wet_dyn",          1, { {"mix",1},{"mictype",0} } },
        { "x_wet_cond",         1, { {"mix",1},{"mictype",1} } },
        { "x_wet_rib121",       1, { {"mix",1},{"mictype",2} } },
        { "x_wet_rib4038",      1, { {"mix",1},{"mictype",3} } },
        { "x_wet_near",         0, { {"mix",1},{"distance",0.3f} } },
        { "x_wet_far",          0, { {"mix",1},{"distance",4.0f} } },
        { "x_wet_far_8m",       1, { {"mix",1},{"character",1},{"size",1},{"distance",8.0f},{"spread",1} } },
        { "x_wet_spread_0",     1, { {"mix",1},{"spread",0} } },
        { "x_wet_spread_1",     1, { {"mix",1},{"spread",1} } },
        { "x_comp_fast_sala",   0, { {"mix",1},{"attack",20},{"release",50},{"ratio",4},{"compin",24},{"comppos",0},{"grit",0.52f},{"knee",0.46f},{"schpf",3} } },
        { "x_comp_fast_ret",    0, { {"mix",1},{"attack",20},{"release",50},{"ratio",4},{"compin",24},{"comppos",1},{"grit",0.52f},{"knee",0.46f},{"schpf",3} } },
        { "x_gate_room_key",    1, { {"mix",1},{"gateon",1},{"gkey",1},{"gthresh",-6},{"ghold",60},{"grelease",80},{"grange",60} } },
        { "x_wet_decay4_lo2",   0, { {"mix",1},{"decay",4},{"lodecay",2},{"hidecay",2},{"size",1},{"character",1},{"diffusion",1} } },
        { "x_wet_noroom",       0, { {"mix",1},{"roomon",0} } },
        { "x_wet_comp_off",     0, { {"mix",1},{"compon",0},{"preon",0} } },
        { "x_wet_drive10",      0, { {"mix",1},{"drive",10},{"compon",0} } },
        { "x_hot_in",           2, { {"input",18} } },
    };
    for (auto& e : extra) scenes.push_back (e);
    printf ("%-22s %7s %7s %8s %6s %6s\n", "scene", "peak", "rms", "dB/in", "cpu%", "lat");
    for (auto& sc : scenes)
    {
        if (const char* only = std::getenv ("ONLY")) if (juce::String (sc.name) != juce::String (only)) continue;
        VrProcessor proc;
        proc.setPlayConfigDetails (2, 2, fs, block);
        proc.setCurrentProgram (sc.preset);
        for (auto& kv : sc.p) setP (proc, kv.first, kv.second);
        proc.prepareToPlay (fs, block);
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        auto out = run (proc, loop, tail, block);
        const int N = out.getNumSamples();
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        bool finite = true;
        for (int c = 0; c < 2; ++c) for (int i = 0; i < N; ++i) if (! std::isfinite (out.getSample (c, i))) finite = false;
        const float inRms = loop.getRMSLevel (0, 0, loop.getNumSamples());
        printf ("%-22s %7.3f %7.4f %+8.1f %6.1f %6d%s\n", sc.name, out.getMagnitude (0, N), out.getRMSLevel (0, 0, N),
                juce::Decibels::gainToDecibels (out.getRMSLevel (0, 0, loop.getNumSamples()) / inRms),
                100.0 * ms / 1000.0 / (N / fs), proc.getLatencySamples(), finite ? "" : "  NOT FINITE");
        writeWav (outDir.getChildFile (juce::String (sc.name) + ".wav"), out, fs);
    }
    writeWav (outDir.getChildFile ("00_DI.wav"), loop, fs);

    // ---- impulse responses (wet only, no preamp / comp): decay per band vs the controls
    if (std::getenv ("ONLY") == nullptr)
    {
        juce::AudioBuffer<float> imp (2, 1); imp.setSample (0, 0, 0.5f); imp.setSample (1, 0, 0.5f);
        struct IrCase { const char* name; std::vector<std::pair<const char*, float>> p; };
        std::vector<IrCase> irs {
            { "small d0.8",        { {"character",0},{"decay",0.8f} } },
            { "medium d0.8",       { {"character",1},{"decay",0.8f} } },
            { "small d0.8 lo2 hi2",{ {"character",0},{"decay",0.8f},{"lodecay",2},{"hidecay",2} } },
            { "medium d2.0",       { {"character",1},{"decay",2.0f} } },
            { "medium d4 max",     { {"character",1},{"decay",4.0f},{"lodecay",2},{"hidecay",2},{"size",1} } },
        };
        for (auto& c : irs)
        {
            VrProcessor proc; proc.setPlayConfigDetails (2, 2, fs, block);
            for (auto kv : std::vector<std::pair<const char*, float>> { {"mix",1},{"preon",0},{"compon",0},{"spkon",0},{"micon",0},{"limiton",0},{"modes",0} }) setP (proc, kv.first, kv.second);
            for (auto& kv : c.p) setP (proc, kv.first, kv.second);
            proc.prepareToPlay (fs, block);
            auto out = run (proc, imp, (int) (fs * 10.0), block);
            double rt[3]; rt60 (out, fs, rt);
            float last = out.getMagnitude (0, out.getNumSamples() - (int) fs, (int) fs);
            printf ("IR %-20s RT60 low %.2f  mid %.2f  high %.2f   last-second peak %.2e\n", c.name, rt[0], rt[1], rt[2], last);
            writeWav (outDir.getChildFile (juce::String ("ir_") + juce::String (c.name).replaceCharacter (' ', '_') + ".wav"), out, fs);
        }
        // fast automation of every room control: must stay clean (no NaN, no runaway)
        VrProcessor proc; proc.setPlayConfigDetails (2, 2, fs, block); proc.setCurrentProgram (0); setP (proc, "mix", 1.0f);
        proc.prepareToPlay (fs, block);
        auto out = run (proc, loop, tail, 64, [] (VrProcessor& p, int s)
        {
            const float t = (float) s / 48000.0f;
            setP (p, "character", 0.5f + 0.5f * std::sin (t * 3.1f));
            setP (p, "decay", 1.5f + 1.3f * std::sin (t * 1.7f));
            setP (p, "distance", 2.0f + 1.6f * std::sin (t * 2.3f));
            setP (p, "size", 0.5f + 0.5f * std::sin (t * 4.1f));
            setP (p, "mictype", (float) ((int) (t * 2.0f) % 4));
        });
        bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < out.getNumSamples(); ++i) if (! std::isfinite (out.getSample (c, i))) finite = false;
        printf ("automation sweep: peak %.3f finite=%d\n", out.getMagnitude (0, out.getNumSamples()), finite);
        writeWav (outDir.getChildFile ("x_automation.wav"), out, fs);
        // other sample rates
        for (double rate : { 44100.0, 96000.0 })
        {
            VrProcessor q; q.setPlayConfigDetails (2, 2, rate, block); q.setCurrentProgram (1); q.prepareToPlay (rate, block);
            juce::AudioBuffer<float> in (2, (int) (rate * 2)); in.clear();
            std::mt19937 rng (3); std::normal_distribution<float> nd (0.f, 0.1f);
            for (int i = 0; i < (int) (rate * 0.5); ++i) { const float v = nd (rng); in.setSample (0, i, v); in.setSample (1, i, v); }
            auto o = run (q, in, (int) rate * 4, block);
            bool fin = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < o.getNumSamples(); ++i) if (! std::isfinite (o.getSample (c, i))) fin = false;
            printf ("rate %.0f: peak %.3f finite=%d latency=%d\n", rate, o.getMagnitude (0, o.getNumSamples()), fin, q.getLatencySamples());
        }
    }

    if (std::getenv ("NOGUI") == nullptr)
    for (auto adv : { false, true })
    {
        VrProcessor proc; proc.setPlayConfigDetails (2, 2, fs, block); proc.setCurrentProgram (0);
        proc.prepareToPlay (fs, block);
        juce::MidiBuffer midi;
        for (int s = 0; s + block <= (int) (fs * 3.0); s += block)
        { juce::AudioBuffer<float> io (2, block); for (int c = 0; c < 2; ++c) io.copyFrom (c, 0, loop, c, s, block); proc.processBlock (io, midi); }
        proc.apvts.state.setProperty ("advOpen", adv, nullptr);
        proc.apvts.state.setProperty ("uiScale", 1.0f, nullptr);
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 2.0f);
        auto f = outDir.getChildFile (adv ? "gui_advanced.png" : "gui.png"); f.deleteFile();
        juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
    }
    // the room drawing at the extremes
    if (std::getenv ("NOGUI") == nullptr)
    {
        struct G { const char* file; std::vector<std::pair<const char*, float>> p; };
        const G gs[] { { "gui_max.png",   { {"character",1},{"size",1},{"distance",9},{"spread",1},{"gateon",1} } },
                       { "gui_min.png",   { {"character",0},{"size",0},{"distance",9},{"spread",1} } },
                       { "gui_mid.png",   { {"character",0.5f},{"size",0.5f},{"distance",3},{"spread",0.6f},{"mictype",2} } } };
        for (auto& gg : gs)
        {
            VrProcessor proc; proc.setPlayConfigDetails (2, 2, fs, block); proc.setCurrentProgram (0);
            for (auto& kv : gg.p) setP (proc, kv.first, kv.second);
            proc.prepareToPlay (fs, block);
            juce::MidiBuffer midi;
            for (int s = 0; s + block <= (int) (fs * 1.0); s += block)
            { juce::AudioBuffer<float> io (2, block); for (int c = 0; c < 2; ++c) io.copyFrom (c, 0, loop, c, s, block); proc.processBlock (io, midi); }
            const bool scaled = juce::String (gg.file) == "gui_mid.png";
            proc.apvts.state.setProperty ("uiScale", scaled ? 0.8f : 1.0f, nullptr);
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            printf ("%s editor %d x %d\n", gg.file, ed->getWidth(), ed->getHeight());
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile (gg.file); f.deleteFile();
            juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        }
    }
    return 0;
}
