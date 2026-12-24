// Offline render (2VC0): plays a MIDI phrase through every preset and writes WAVs (+ gui.png).
// RenderTwoVco outDir      ONLY=text: only those; STATES=dir: loads "<n>.state" of the first version instead of choosing the sound
//                          CHECK=1: the patterns, the state and A / B; GUI=1: the window
#include "../Source/twovco/TwoVcoProcessor.h"
#include "../Source/twovco/TwoVcoEditor.h"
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

// the first 21 keep the phrases, and the names of the files, of the first version
static juce::String slug (int i, const juce::String& name)
{
    static const char* old[] { "init", "bajo_gordo", "bajo_acido", "lead_sync", "lead_cuadrado", "pad_analogico", "cuerdas_fasing", "percusion_repeat", "bombo_y_ruido", "viento", "sirena_espacial", "arpegio_brillante", "secuencia_berlin", "patron_midi",
        "guitarra_sinte", "guitarra_filtrada", "bajo_seguidor", "trastero", "distorsion_rota", "campanas_sync", "drone_sovietico", "bajo_red_square", "secuencia_five_year", "secuencia_tram", "pad_orbital", "lead_cosmonaut", "bajo_tractor", "lead_chainsaw", "guitarra_filtrada_orbit" };
    return juce::isPositiveAndBelow (i, (int) std::size (old)) ? juce::String (old[i]) : name;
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
        const juce::String name = juce::String (prog).paddedLeft ('0', 2) + "_" + slug (prog, tmp.getProgramName (prog));
        if (const char* only = std::getenv ("ONLY")) if (! name.contains (juce::String (only))) continue;
        TwoVcoProcessor proc;
        proc.setPlayConfigDetails (0, 2, fs, block);
        proc.setCurrentProgram (prog);
        if (const char* st = std::getenv ("STATES"))
        {
            juce::MemoryBlock mb; if (! juce::File (st).getChildFile (juce::String (prog) + ".state").loadFileAsData (mb)) continue;
            proc.setCurrentProgram (22); proc.setStateInformation (mb.getData(), (int) mb.getSize());
        }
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
    int bad = 0; auto check = [&bad] (bool ok, const char* what) { printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++bad; };
    auto play = [&] (TwoVcoProcessor& p, int blocks, int note, bool on) { juce::AudioBuffer<float> io (2, block); float peak = 0; for (int k = 0; k < blocks; ++k) { juce::MidiBuffer mb; io.clear(); if (k == 0) mb.addEvent (on ? juce::MidiMessage::noteOn (1, note, 0.9f) : juce::MidiMessage::noteOff (1, note), 0); p.processBlock (io, mb); peak = juce::jmax (peak, io.getMagnitude (0, block)); } return peak; };
    if (std::getenv ("CHECK"))
    {
        TwoVcoProcessor a; a.setPlayConfigDetails (0, 2, fs, block); a.setCurrentProgram (22); a.prepareToPlay (fs, block);
        auto p = a.stepPattern (1); p.steps[0].octave = -2; p.steps[1].octave = 2; p.steps[2].hits = 3; p.steps[3].slide = true; p.steps[4].accent = true; a.setStepPattern (1, p); a.row.move (0, 3);
        juce::MemoryBlock mb; a.getStateInformation (mb); TwoVcoProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize());
        check (b.stepPattern (1).steps == p.steps && b.stepPattern (1).length == p.length, "patterns come back with the session, two octaves away too"); check (b.row.orderText() == a.row.orderText(), "and the order of the pedals"); check (b.chosen() == 1 && b.getCurrentProgram() == 22, "and what was chosen");
        check (play (a, 400, 45, true) > 0.02f && a.running.load() && a.currentStep.load() >= 0, "the pattern plays while a key is down"); play (a, 200, 45, false); check (! a.running.load(), "and stops with it");
        a.compare.toggle(); a.randomise(); a.setCurrentProgram (3); const auto other = a.stepPattern (1); a.compare.toggle(); check (a.stepPattern (1).steps == p.steps && a.getCurrentProgram() == 22, "A keeps its pattern and its sound"); a.compare.toggle(); check (a.stepPattern (1).steps == other.steps && a.getCurrentProgram() == 3, "and B its own");
        for (int n = 0; n < 60; ++n) { if (n % 2) a.randomise(); else a.mutate(); } check (a.stepPattern (1).length >= 1, "RANDOM and MUTATE");
        a.setCurrentProgram (22); auto t = acid::Pattern::parse ("C ~ ~ C'/ G! . C . "); t.steps[6].hits = 4; a.setStepPattern (1, t); a.prepareToPlay (fs, block); check (play (a, 800, 45, true) > 0.02f, "ties, slides, accents and repeats");
        const auto file = a.exportMidi (1); juce::MidiFile f; juce::FileInputStream in (file); check (in.openedOk() && f.readFrom (in) && f.getTrack (0)->getNumEvents() == 2 * 7 + 1, "the pattern as MIDI");
        for (int prog = 0; prog < a.getNumPrograms(); ++prog) { a.setCurrentProgram (prog); if (! std::isfinite (play (a, 20, 50, true))) check (false, "finite"); }
        printf (bad ? "%d failed\n" : "all of it passes\n", bad);
    }
    if (std::getenv ("GUI"))
    {
        {   // ---- the window with a pretend mouse: every key of the front, a slider, a knob, the drawers and the grid
            TwoVcoProcessor p; p.setPlayConfigDetails (0, 2, fs, block); p.prepareToPlay (fs, block); std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& v = static_cast<TwoVcoEditor&> (*ed).view;
            auto mouse = [] (juce::Component& c, juce::Point<float> at, juce::Point<float> from, bool moved) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), at, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, juce::Time::getCurrentTime(), from, juce::Time::getCurrentTime(), 1, moved); };
            auto drag = [&] (int x, int y, int dx, int dy) { auto* c = v.getComponentAt (x, y); if (c == nullptr) return; if (auto* sl = dynamic_cast<juce::Slider*> (c)) sl->setPopupDisplayEnabled (false, false, nullptr); /* there is no screen here */ const auto a = c->getLocalPoint (&v, juce::Point<int> (x, y)).toFloat(), b = a + juce::Point<int> (dx, dy).toFloat(); const bool moved = dx != 0 || dy != 0; c->mouseDown (mouse (*c, a, a, false)); if (moved) c->mouseDrag (mouse (*c, b, a, true)); c->mouseUp (mouse (*c, b, a, moved)); };
            auto at = [&p] (const char* id) { return p.apvts.getRawParameterValue (id)->load(); }; const int hy = 50;
            struct K { int x, y; const char* id; }; int dead = 0;
            for (auto k : { K { 281, 290, "v1ar" }, K { 339, 290, "v1lfo" }, K { 540, 236, "v2sync" }, K { 592, 236, "v2pwm" }, K { 426, 290, "v2ar" }, K { 484, 290, "v2lfo" }, K { 875, 290, "vcfar" }, K { 933, 290, "vcflfo" }, K { 1108, 290, "arrepeat" }, K { 1294, 290, "vcaar" }, K { 1352, 290, "vcalfo" }, K { 508, 463, "quant" } })
            { const float was = at (k.id); drag (k.x, k.y + hy, 0, 0); if (at (k.id) == was) { ++dead; printf ("dead: %s\n", k.id); } drag (k.x, k.y + hy, 0, 0); if (at (k.id) != was) ++dead; }
            struct O { int x, y; const char* id; float v; };
            for (auto k : { O { 72, 236, "lfowave", 0 }, O { 118, 236, "lfowave", 1 }, O { 163, 236, "lfowave", 2 }, O { 209, 236, "lfowave", 3 }, O { 118, 290, "lforange", 0 }, O { 164, 290, "lforange", 1 }, O { 484, 236, "v2wave", 1 }, O { 426, 236, "v2wave", 0 }, O { 1032, 236, "vcfmode", 1 }, O { 988, 236, "vcfmode", 0 }, O { 1166, 236, "armode", 1 }, O { 1108, 236, "armode", 0 }, O { 546, 413, "track", 1 }, O { 584, 413, "track", 2 }, O { 508, 413, "track", 0 }, O { 794, 440, "octave", -2 }, O { 894, 440, "octave", 2 }, O { 844, 440, "octave", 0 } })
            { drag (k.x, k.y + hy, 0, 0); if (at (k.id) != k.v) { ++dead; printf ("dead: %s %g\n", k.id, k.v); } }
            check (dead == 0, "every key of the front does its own");
            { int stuck = 0; struct S { int x, y, d; const char* id; }; for (auto k : { S { 92, 74, 104, "lfoamount" }, S { 152, 74, 104, "lfofreq" }, S { 540, 74, 104, "v2fine" }, S { 592, 74, 104, "v2pw" }, S { 653, 74, 216, "mix1" }, S { 701, 74, 216, "mix2" }, S { 749, 74, 216, "mixnoise" }, S { 797, 74, 216, "mixext" }, S { 1082, 74, 104, "attack" }, S { 1138, 74, 104, "release" }, S { 1194, 74, 104, "aramount" }, S { 1292, 74, 104, "initial" }, S { 1354, 74, 104, "volume" }, S { 406, 402, 56, "ingain" }, S { 460, 402, 56, "inthr" }, S { 632, 402, 56, "glide" }, S { 672, 402, 56, "kbdtrack" }, S { 712, 402, 56, "velocity" }, S { 752, 402, 56, "bendrange" } })
              { auto& r = p.apvts.getParameter (k.id)->getNormalisableRange(); drag (k.x, k.y + hy + k.d - 1, 0, -k.d - 9); const bool top = std::abs (at (k.id) - r.end) < 0.01f * (r.end - r.start); drag (k.x, k.y + hy + 1, 0, k.d + 9); const bool low = std::abs (at (k.id) - r.start) < 0.01f * (r.end - r.start); if (! top || ! low) { ++stuck; printf ("stuck: %s %g\n", k.id, at (k.id)); } } check (stuck == 0, "every slider goes from end to end"); }
            { int stuck = 0; struct S { int x, y; const char* id; }; for (auto k : { S { 310, 128, "v1tune" }, S { 455, 128, "v2tune" }, S { 904, 140, "cutoff" }, S { 1012, 128, "q" }, S { 1006, 438, "age" } }) { const float was = at (k.id); drag (k.x, k.y + hy, 0, -60); if (at (k.id) <= was) { ++stuck; printf ("stuck: %s\n", k.id); } } check (stuck == 0, "and every knob turns"); }
            auto box = [&v] { return v.getHeight(); }; const int shut = box(); for (int x : { 1090, 1165, 1240, 1320 }) { const int was = box(); drag (x, 25, 0, 0); const bool changed = box() != was; drag (x, 25, 0, 0); if (! changed || box() != was) check (false, "a drawer"); } check (box() == shut, "the drawers open and close");
            drag (1240, 25, 0, 0); drag (1090, 25, 0, 0); v.refresh(); drag (640, hy + 520 + 25, 0, 0); check (at ("arpmode") == 6, "STEPS"); v.refresh(); const auto was = p.stepPattern (p.chosen()); drag (490, hy + 520 + 48 + 180, 0, 0); const auto mine = p.stepPattern (p.chosen()); check (! (mine.steps == was.steps), "a click in the grid writes"); drag (128, hy + 520 + 48 + 90, 0, 0); check (! (p.stepPattern (p.chosen()).steps == mine.steps), "RANDOM"); drag (360, hy + 520 + 48 + 16, 0, 0); drag (360, hy + 520 + 48 + 16, 0, 0); check (p.stepPattern (p.chosen()).steps == was.steps, "and UNDO twice goes back");
            setP (p, "revon", 1.0f); const int bare = box(); v.refresh(); check (box() == bare + 98, "the effects of the first version show when they are on");
        }
        struct Shot { const char* file; int drawers, prog; bool pedals; float age; };      // drawers: 1 steps, 4 keys, 8 ADVANCED
        for (auto sh : { Shot { "gui.png", 4, 22, false, 0.0f }, Shot { "gui_steps.png", 5, 23, true, 3.0f }, Shot { "gui_midi.png", 1, 13, false, 6.0f }, Shot { "gui_old.png", 4, 2, true, 10.0f }, Shot { "gui_adv.png", 8, 24, false, 0.0f } })
        {
            TwoVcoProcessor proc; proc.setPlayConfigDetails (0, 2, fs, block); proc.setCurrentProgram (sh.prog); setP (proc, "age", sh.age); proc.prepareToPlay (fs, block);
            proc.apvts.state.setProperty ("drawers", sh.drawers, nullptr); proc.apvts.state.setProperty ("pedalsOpen", sh.pedals, nullptr); proc.apvts.state.setProperty ("uiScale", 1.0f, nullptr);
            std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor()); auto& view = static_cast<TwoVcoEditor&> (*ed).view;
            proc.keyboardState.noteOn (1, 57, 0.9f); proc.keyboardState.noteOn (1, 49, 0.9f); play (proc, 330, 45, true); for (int i = 0; i < 25; ++i) { play (proc, 3, 45, true); view.refresh(); }
            auto img = view.createComponentSnapshot (view.getLocalBounds(), true, std::getenv ("GUI2X") ? 2.0f : 1.0f);
            auto f = outDir.getChildFile (sh.file); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os); printf ("%s %d x %d\n", sh.file, view.getWidth(), view.getHeight());
        }
    }
    return bad;
}
