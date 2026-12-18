// Offline render (2VC0): plays a MIDI phrase through every preset and writes WAVs (+ gui.png).
// RenderTwoVco outDir
#include "../Source/twovco/TwoVcoProcessor.h"
#include <juce_audio_formats/juce_audio_formats.h>

struct Ev { double t; int note; double len; float vel; };

// a plucked string (Karplus-Strong) phrase for the GUITAR input presets
static juce::AudioBuffer<float> pluckPhrase (double fs, bool bass)
{
    struct N { double f, t, len; };
    std::vector<N> notes = bass ? std::vector<N> { {41.2,0.0,0.45},{41.2,0.5,0.45},{55.0,1.0,0.9},{61.7,2.0,0.45},{65.4,2.5,0.45},{73.4,3.0,0.9},{55.0,4.0,0.45},{41.2,4.5,1.4} }
                                : std::vector<N> { {164.8,0.0,0.45},{196.0,0.5,0.45},{220.0,1.0,0.9},{246.9,2.0,0.45},{293.7,2.5,0.45},{329.6,3.0,1.4},{293.7,4.5,0.45},{246.9,5.0,1.4} };
    const int N = (int) (fs * 7.0);
    juce::AudioBuffer<float> b (1, N); b.clear();
    juce::Random rng (3);
    for (auto& n : notes)
    {
        const int L = (int) std::round (fs / n.f); std::vector<float> line ((size_t) L);
        for (auto& v : line) v = rng.nextFloat() * 2.0f - 1.0f;
        const int s0 = (int) (n.t * fs), len = (int) (n.len * fs); int idx = 0; float prev = 0;
        for (int i = 0; i < len && s0 + i < N; ++i)
        {
            const float y = line[(size_t) idx]; line[(size_t) idx] = 0.998f * 0.5f * (y + prev); prev = y; idx = (idx + 1) % L;
            const float fade = i > len - 400 ? (float) (len - i) / 400.f : 1.f;
            b.addSample (0, s0 + i, 0.3f * y * fade);
        }
    }
    return b;
}

static std::vector<Ev> phraseFor (const juce::String& name)
{
    std::vector<Ev> e;
    const double b = 0.5; // one beat at 120 bpm
    if (name.contains ("bajo") || name.contains ("bombo"))
    {
        const int line[] { 36, 36, 48, 36, 39, 36, 43, 41, 36, 36, 48, 36, 46, 43, 41, 39 };
        for (int i = 0; i < 16; ++i) e.push_back ({ i * b * 0.5, line[i], b * 0.42, (i % 4 == 0) ? 1.0f : 0.7f });
        if (name.contains ("acido")) for (int i = 0; i < 16; ++i) e.push_back ({ 4.0 + i * b * 0.5, line[(i * 3) % 16] + (i % 5 == 0 ? 12 : 0), b * (i % 3 == 0 ? 0.6 : 0.4), (i % 4 == 0) ? 1.0f : 0.6f });
        else for (int i = 0; i < 16; ++i) e.push_back ({ 4.0 + i * b * 0.5, line[i] - 2, b * 0.42, (i % 4 == 0) ? 1.0f : 0.7f });
    }
    else if (name.contains ("lead") || name.contains ("distorsion"))
    {
        const int mel[] { 60, 63, 65, 67, 70, 67, 72, 70, 67, 65, 63, 65, 67 };
        const double len[] { 1, 0.5, 0.5, 1, 0.5, 0.5, 2, 0.5, 0.5, 0.5, 0.5, 1, 2 };
        double t = 0; for (int i = 0; i < 13; ++i) { e.push_back ({ t, mel[i], len[i] * b * 0.98 + 0.01, 0.9f }); t += len[i] * b; }
    }
    else if (name.contains ("arpegio") || name.contains ("secuencia") || name.contains ("patron"))
    {
        // held chords: the ARP / SEQ does the rest
        e.push_back ({ 0.0, 48, 3.9, 0.9f }); e.push_back ({ 0.0, 51, 3.9, 0.9f }); e.push_back ({ 0.0, 55, 3.9, 0.9f });
        e.push_back ({ 4.0, 44, 3.9, 0.9f }); e.push_back ({ 4.0, 48, 3.9, 0.9f }); e.push_back ({ 4.0, 51, 3.9, 0.9f });
        if (name.contains ("secuencia") || name.contains ("patron")) { e.clear(); e.push_back ({ 0.0, 45, 3.95, 0.9f }); e.push_back ({ 4.0, 41, 3.95, 0.9f }); }
    }
    else if (name.contains ("percusion"))
    {
        e.push_back ({ 0.0, 60, 1.9, 0.9f }); e.push_back ({ 2.0, 67, 1.9, 0.9f }); e.push_back ({ 4.0, 55, 1.9, 0.9f }); e.push_back ({ 6.0, 48, 1.5, 0.9f });
    }
    else if (name.contains ("pad") || name.contains ("cuerdas"))
    {
        // monosynth: slow melody instead of chords
        const int mel[] { 55, 58, 62, 60 };
        for (int i = 0; i < 4; ++i) e.push_back ({ i * 2.0, mel[i], 1.95, 0.8f });
    }
    else if (name.contains ("campanas"))
    {
        const int mel[] { 72, 76, 79, 84, 79, 76, 72, 67 };
        for (int i = 0; i < 8; ++i) e.push_back ({ i * 0.75, mel[i], 0.3, 0.9f });
    }
    else if (name.contains ("viento") || name.contains ("drone") || name.contains ("sirena"))
    {
        e.push_back ({ 0.0, 48, 6.5, 0.9f });
    }
    else
    {
        const int mel[] { 48, 55, 60, 63, 62, 60, 55, 51 };
        for (int i = 0; i < 8; ++i) e.push_back ({ i * 0.5, mel[i], 0.45, 0.9f });
        for (int i = 0; i < 8; ++i) e.push_back ({ 4.0 + i * 0.5, mel[7 - i], 0.45, 0.9f });
    }
    return e;
}

[[maybe_unused]] static void setP (TwoVcoProcessor& p, const char* id, float v)
{
    auto* prm = p.apvts.getParameter (id); prm->setValueNotifyingHost (prm->convertTo0to1 (v));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const double fs = 48000; const int block = 256;
    juce::File outDir (argc > 1 ? argv[1] : ".");
    outDir.createDirectory();

    TwoVcoProcessor tmp;
    for (int prog = 0; prog < tmp.getNumPrograms(); ++prog)
    {
        const juce::String name = juce::String (prog).paddedLeft ('0', 2) + "_" + tmp.getProgramName (prog).toLowerCase().replaceCharacter (' ', '_');
        if (const char* only = std::getenv ("ONLY")) if (! name.contains (juce::String (only))) continue;
        TwoVcoProcessor proc;
        proc.setPlayConfigDetails (0, 2, fs, block);
        proc.setCurrentProgram (prog);
        proc.prepareToPlay (fs, block);
        auto ev = phraseFor (name);
        const bool guitar = name.contains ("guitarra") || name.contains ("seguidor");
        juce::AudioBuffer<float> gtr;
        if (guitar) { gtr = pluckPhrase (fs, name.contains ("bajo")); ev.clear(); proc.getBus (true, 0)->enable (true); proc.prepareToPlay (fs, block); }
        if (name.contains ("filtrada")) ev.push_back ({ 0.0, 52, 6.9, 0.9f });   // the keys only matter in Gate mode for the VCOs (silent here)
        double end = guitar ? 7.0 : 0.0; for (auto& x : ev) end = std::max (end, x.t + x.len);
        const int N = (int) ((end + 2.5) * fs);
        juce::AudioBuffer<float> out (2, N);
        // all events as absolute samples
        std::vector<std::pair<int, juce::MidiMessage>> all;
        for (auto& x : ev)
        {
            all.push_back ({ (int) (x.t * fs), juce::MidiMessage::noteOn (1, x.note, x.vel) });
            all.push_back ({ (int) ((x.t + x.len) * fs), juce::MidiMessage::noteOff (1, x.note) });
        }
        std::stable_sort (all.begin(), all.end(), [] (auto& a, auto& b2) { return a.first < b2.first; });
        double t0 = juce::Time::getMillisecondCounterHiRes();
        size_t k = 0;
        for (int s = 0; s < N; s += block)
        {
            const int n = juce::jmin (block, N - s);
            juce::AudioBuffer<float> io (2, n); io.clear();
            if (guitar) for (int c = 0; c < 2; ++c) for (int i = 0; i < n; ++i) io.setSample (c, i, s + i < gtr.getNumSamples() ? gtr.getSample (0, s + i) : 0.0f);
            juce::MidiBuffer midi;
            while (k < all.size() && all[k].first < s + n) { midi.addEvent (all[k].second, juce::jmax (0, all[k].first - s)); ++k; }
            proc.processBlock (io, midi);
            out.copyFrom (0, s, io, 0, 0, n); out.copyFrom (1, s, io, 1, 0, n);
        }
        double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        bool finite = true; for (int c = 0; c < 2; ++c) for (int i = 0; i < N; ++i) if (! std::isfinite (out.getSample (c, i))) finite = false;
        printf ("%-26s peak=%6.3f rms=%6.1f dB finite=%d cpu=%.1f%%\n", name.toRawUTF8(), out.getMagnitude (0, N),
                juce::Decibels::gainToDecibels (out.getRMSLevel (0, 0, N)), finite, 100.0 * ms / 1000.0 / (N / fs));
        auto f = outDir.getChildFile (name + ".wav"); f.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (out, 0, N);
    }
    if (std::getenv ("GUI"))
    {
        struct Shot { const char* file; bool keys, adv; int prog; bool arp = true, fx = true; };
        for (auto sh : { Shot { "gui.png", true, false, 12 }, Shot { "gui_sin_teclado.png", false, false, 13 }, Shot { "gui_adv.png", true, true, 7 }, Shot { "gui_compacto.png", true, false, 3, false, false } })
        {
            TwoVcoProcessor proc; proc.setPlayConfigDetails (0, 2, fs, block); proc.setCurrentProgram (sh.prog); proc.prepareToPlay (fs, block);
            proc.apvts.state.setProperty ("keysOpen", sh.keys, nullptr);
            proc.apvts.state.setProperty ("advOpen", sh.adv, nullptr);
            proc.apvts.state.setProperty ("arpOpen", sh.arp, nullptr);
            proc.apvts.state.setProperty ("fxOpen", sh.fx, nullptr);
            proc.apvts.state.setProperty ("uiScale", 1.0f, nullptr);
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
            if (sh.adv)
            {   // play the preset for 3 s with the limiter pushed, so the waveform view has something to show
                setP (proc, "limgain", 12.0f);
                juce::MidiBuffer mb; juce::AudioBuffer<float> io (2, block);
                for (int s = 0, k = 0; s < (int) (3.0 * fs); s += block, ++k)
                {
                    mb.clear(); io.clear();
                    if (k == 0) { mb.addEvent (juce::MidiMessage::noteOn (1, 45, 0.9f), 0); }
                    proc.processBlock (io, mb);
                }
                ed->repaint();
            }
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, std::getenv ("GUI2X") ? 2.0f : 1.0f);
            auto f = outDir.getChildFile (sh.file); f.deleteFile();
            juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os);
        }
    }
    return 0;
}
