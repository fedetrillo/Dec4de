// Offline render (TR31NT4): every kit with a pattern of the bank, plus checks of the engine, the sequencer and the folder; GUI=1 for the window.
// RenderDrumBox outDir            ONLY=text  BPM=120  PAT=n (0..15) for all  WAVES=1 each wave by itself
#include "../Source/drumbox/DrumProcessor.h"
#include "../Source/drumbox/DrumEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
using namespace juce;

struct Host : AudioPlayHead
{
    double bpm = 120, ppq = 0; bool on = true;
    Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (on); return p; }
};
static void put (DrumProcessor& p, const String& id, float v) { auto* q = p.apvts.getParameter (id); jassert (q != nullptr); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static float get (DrumProcessor& p, const String& id) { return p.apvts.getRawParameterValue (id)->load(); }
// 0, 1: the mix; then each pair of outs
static AudioBuffer<float> play (DrumProcessor& p, Host& h, double seconds, double fs, int block = 256, std::function<void (int, MidiBuffer&)> each = {})
{
    AudioBuffer<float> out (p.getTotalNumOutputChannels(), (int) (seconds * fs)); MidiBuffer mb;
    for (int s = 0; s < out.getNumSamples(); s += block)
    {
        const int n = jmin (block, out.getNumSamples() - s); AudioBuffer<float> io (out.getNumChannels(), n); io.clear(); mb.clear(); if (each) each (s, mb);
        p.processBlock (io, mb); for (int c = 0; c < out.getNumChannels(); ++c) out.copyFrom (c, s, io, c, 0, n); if (h.on) h.ppq += n / fs * h.bpm / 60.0;
    }
    return out;
}
static void save (const File& f, const AudioBuffer<float>& b, double fs) { f.deleteFile(); WavAudioFormat wav; std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (new FileOutputStream (f), fs, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
static bool finite (const AudioBuffer<float>& b) { for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }
static int firstOver (const AudioBuffer<float>& b, float t, int from = 0, int c = 0) { for (int i = from; i < b.getNumSamples(); ++i) if (std::abs (b.getSample (c, i)) > t) return i; return -1; }
static drum::Pattern one (int pad, std::initializer_list<int> steps, int length = 16) { drum::Pattern p; p.length = length; for (int s : steps) p.tracks[(size_t) pad][(size_t) s].on = true; return p; }
static double bright (const AudioBuffer<float>& b, int from, int n) { double d = 0, e = 1e-12; for (int i = from + 1; i < jmin (from + n, b.getNumSamples()); ++i) { const double x = b.getSample (0, i), y = x - b.getSample (0, i - 1); d += y * y; e += x * x; } return std::sqrt (d / e); }

// ---- the mouse on the window, and pictures of it
static MouseEvent mouse (Component& c, Point<float> p, Point<float> from, bool moved) { const auto t = Time::getCurrentTime(); return { Desktop::getInstance().getMainMouseSource(), p, ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, &c, &c, t, from, t, 1, moved }; }
static void drag (Component& c, Point<float> a, Point<float> b) { c.mouseDown (mouse (c, a, a, false)); const bool far = a.getDistanceFrom (b) > 1; if (far) for (int i = 1; i <= 30; ++i) c.mouseDrag (mouse (c, a + (b - a) * ((float) i / 30.0f), a, true)); c.mouseUp (mouse (c, b, a, far)); }
static void window (const File& dir, const std::function<void (bool, const char*)>& check, double fs)
{
    DrumProcessor p; if (const char* f = std::getenv ("FOLDER")) p.setFolder (File (f), false); Host h; p.setPlayHead (&h); p.prepareToPlay (fs, 256); std::unique_ptr<AudioProcessorEditor> ed (p.createEditor()); auto& win = dynamic_cast<DrumEditor*> (ed.get())->view; auto& e = win.grid;
    auto at = [&p] (int k, int i) -> drum::Hit { return p.pattern (p.chosen()).tracks[(size_t) k][(size_t) i]; }; auto mid = [&e] (int i, int k) { return e.cell (i, k).getCentre(); }; auto click = [&e] (Point<float> a) { drag (e, a, a); };
    e.clear (false); click (mid (3, 5)); check (at (5, 3).on && p.pad.load() == 5, "a click writes a hit, and chooses its pad"); click (mid (3, 5)); check (! at (5, 3).on, "another takes it away"); drag (e, mid (0, 6), mid (7, 6)); check (at (6, 0).on && at (6, 7).on && ! at (6, 8).on, "a drag writes several"); e.undo(); check (! at (6, 0).on, "UNDO"); e.redo(); check (at (6, 7).on, "REDO");
    drag (e, mid (2, 6), mid (2, 6).translated (0, 40)); check (at (6, 2).vel < 70 && at (6, 2).on, "up and down: how hard"); drag (e, mid (4, 6), mid (7, 6)); check (! at (6, 4).on && ! at (6, 7).on && at (6, 3).on, "across a hit: they go"); drag (e, e.laneCell (0).getCentre().withY (e.laneCell (0).getBottom() - 6), e.laneCell (3).getCentre().withY (e.laneCell (0).getBottom() - 6)); check (at (6, 1).vel < 20 && at (6, 3).vel < 20, "the lane, across");
    click (e.tab (DrumGrid::filter).getCentre()); drag (e, e.laneCell (1).getCentre(), e.laneCell (1).getCentre().withY (e.laneCell (1).getY() + 5)); check (at (6, 1).bend[3] > 90, "the filter of one hit"); { const auto r = e.cell (15, 0); drag (e, { r.getCentreX(), 5 }, { e.cell (11, 0).getCentreX(), 5 }); } check (p.pattern (p.chosen()).length == 12, "the ruler: its length"); e.setLength (16);
    e.random (false); int n = 0; for (int k = 0; k < 12; ++k) for (int i = 0; i < 16; ++i) n += at (k, i).on; check (n > 8 && at (0, 0).on, "RANDOM"); const auto was = p.pattern (0); p.pad = 6; e.random (true); { auto q = p.pattern (0); q.tracks[6] = was.tracks[6]; check (q == was, "only this pad"); }
    p.pad = 2; win.lcd.refresh(); const auto key = p.waveKey (2, 0); win.lcd.step (0, 1); check (p.waveKey (2, 0) != key && p.wave (2, 0) != nullptr, "the next sound"); p.setWave (2, 0, key); drag (win.wheel, { 30, 100 }, { 30, 40 }); check (get (p, "wheel") == 0, "the wheel springs back");
    { auto f = File::getSpecialLocation (File::tempDirectory).getChildFile ("drop me.wav"); auto x = drum::makeBuiltin ("Clap"); AudioBuffer<float> b (2, x->length()); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, x->data, 0, 0, x->length()); save (f, b, fs); const auto old = p.waveKey (4, 0); const auto q = win.pads[4]->getBounds().getCentre(); win.filesDropped ({ f.getFullPathName() }, q.x, q.y); check (p.waveKey (4, 0).endsWith ("drop me.wav") && p.wave (4, 0) != nullptr, "a file dropped on a pad"); p.setWave (4, 0, old); f.deleteFile(); }
    { const int tall = win.getHeight(); win.setSteps (false); check (win.getHeight() == tall - 400, "the screen is put away"); win.setSteps (true); }
    { auto t = [&win] (int k) { const auto a = win.targets.cell (k).getCentre(); drag (win.targets, a, a); }; t (0); check (! p.wholeKit() && get (p, "p1_fx") == 10 && get (p, "p3_fx") == 0, "the pedals on one pad"); t (2); check (get (p, "p3_fx") == 10 && get (p, "p1_fx") == 10, "and on another"); t (-1); check (p.wholeKit(), "and on the whole kit"); }
    auto shot = [&] (const char* name, float scale) { win.refresh(); const auto im = win.createComponentSnapshot (win.getLocalBounds(), true, scale); auto f = dir.getChildFile (name); f.deleteFile(); FileOutputStream o (f); PNGImageFormat().writeImageToStream (im, o); };
    if (std::getenv ("FOLDER") != nullptr) p.loadKit (p.kitFolder().getChildFile ("5 RY Process.tr31nt4")); else p.setCurrentProgram (7);
    auto q = drum::Pattern::parse (drum::factory()[4].first, 16); q.tracks[2][12].bend[3] = 60; q.tracks[2][15].bend[3] = -45; q.tracks[2][4].bend[3] = -20; q.tracks[6][14].hits = 3; q.tracks[2][9].shift = 18; q.tracks[2][9].bend[3] = 85; put (p, "pattern", 4); p.setPattern (4, q); p.pedalsOn (0); p.pedalsOn (2); put (p, "s1on", 1); put (p, "s7on", 1); p.pad = 2; h.ppq = 0; play (p, h, 0.53, fs); shot ("gui.png", 2.0f); put (p, "s7on", 0); put (p, "s1on", 0); p.pedalsOnAll(); put (p, "pattern", 7); put (p, "run", 1); p.pad = 5; e.setLane (0); win.pedals.setOpen (false); play (p, h, 4.2, fs); shot ("gui_32.png", 1.0f); win.setAdvanced (true); play (p, h, 1, fs); shot ("gui_adv.png", 1.0f);
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init; const double fs = 48000; File dir (File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : ".")); dir.createDirectory();
    const double bpm = std::getenv ("BPM") ? std::atof (std::getenv ("BPM")) : 120.0; int bad = 0; auto check = [&bad] (bool ok, const char* what) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", what); if (! ok) ++bad; };
    if (std::getenv ("WAVES") != nullptr) { for (auto& w : drum::builtins()) { const double t0 = Time::getMillisecondCounterHiRes(); auto p = drum::makeBuiltin (w.name); std::printf ("%-16s %.2f s  %.1f ms\n", w.name, p->length() / p->rate, Time::getMillisecondCounterHiRes() - t0); AudioBuffer<float> b (2, p->length()); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, p->data, 0, 0, p->length()); if (! p->loops) save (dir.getChildFile (String (w.name) + ".wav"), b, fs); } return 0; }
    if (std::getenv ("NOCHECKS") == nullptr)
    {
        const int late = [&] { DrumProcessor p; p.prepareToPlay (fs, 256); return p.getLatencySamples(); }();
        {   // ---- memory
            DrumProcessor a; auto p = a.pattern (0); p.length = 40; auto& h = p.tracks[11][39]; h.on = true; h.vel = 33; h.chance = 4; h.hits = 3; h.shift = -21; h.bend = { 5, -7, 100, -100, 1 }; a.setPattern (0, p); check (drum::Pattern::fromText (p.toText()) == p, "a pattern comes back from its text");
            put (a, "p3_a_cutoff", 4); a.setWave (2, 1, "@Cowbell"); MemoryBlock mb; a.getStateInformation (mb); DrumProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize()); check (b.pattern (0) == p && b.waveKey (2, 1) == "@Cowbell" && b.wave (2, 1) != nullptr && std::abs (get (b, "p3_a_cutoff") - 4) < 0.01f, "and from the session, with its sounds");
            a.compare.go (1); a.setCurrentProgram (3); a.compare.go (0); check (a.waveKey (2, 1) == "@Cowbell" && a.pattern (0) == p, "A keeps its kit and its patterns"); a.compare.go (1); check (a.waveKey (0, 0) == "@Kick Hard", "B keeps its own"); check (a.exportMidi (0).getSize() > 100, "a pattern goes out as MIDI");
        }
        {   // ---- time: every hit where it belongs, whatever the block
            for (int block : { 32, 97, 512, 2048 })
            {
                DrumProcessor p; Host h; p.setPlayHead (&h); p.prepareToPlay (fs, block); p.setWave (0, 0, "@Rim"); put (p, "p1_a_decay", 1); auto q = one (0, { 0, 3, 8 }); q.tracks[0][3].shift = 25; q.tracks[0][8].hits = 4; p.setPattern (0, q); const auto x = play (p, h, 4, fs, block); bool ok = true; const int first = firstOver (x, 0.02f);
                for (double step : { 0.0, 3.25, 8.0, 8.25, 8.5, 8.75, 16.0, 19.25 }) { const int want = roundToInt (step * 6000) + first; const int got = firstOver (x, 0.02f, jmax (0, want - 100)); ok = ok && std::abs (got - want) <= 2; if (std::abs (got - want) > 2) std::printf ("      block %d step %.2f: %d, not %d\n", block, step, got, want); }
                check (ok && first - late < 30, "hits, shifts and rolls fall in their place");
            }
            DrumProcessor p; Host h; p.setPlayHead (&h); p.prepareToPlay (fs, 256); p.setWave (0, 0, "@Rim"); auto q = one (0, { 0 }); q.tracks[0][0].shift = -50; p.setPattern (0, q); const auto x = play (p, h, 4.2, fs); int n = 0; for (int i = 0; (i = firstOver (x, 0.05f, i)) >= 0; i += 5000) ++n; check (n == 2, "an early first step sounds before the bar line, once a turn");
        }
        {   // ---- patterns one after another
            DrumProcessor p; Host h; p.setPlayHead (&h); p.prepareToPlay (fs, 256); play (p, h, 1, fs); put (p, "pattern", 7); play (p, h, 0.5, fs); check (p.nowPattern.load() == 0, "another pattern waits"); play (p, h, 0.6, fs); check (p.nowPattern.load() == 7, "and comes in at the end"); put (p, "chain", 2); play (p, h, 4, fs); check (p.nowPattern.load() == 8, "a chain goes on to the next");
            h.on = false; play (p, h, 0.1, fs); check (! p.running.load(), "it stops with the host"); put (p, "run", 1); play (p, h, 0.2, fs); check (p.running.load(), "RUN starts it by itself");
        }
        {   // ---- pads by hand, and into the pattern
            DrumProcessor p; Host h; h.on = false; p.setPlayHead (&h); p.prepareToPlay (fs, 256); check (play (p, h, 0.3, fs).getMagnitude (0, 14000) < 1e-4f, "silent while nothing is hit"); auto hit = [] (int note, float v, int at) { return [=] (int s, MidiBuffer& m) { if (s == 0) m.addEvent (MidiMessage::noteOn (1, note, v), at); }; };
            const auto soft = play (p, h, 0.5, fs, 256, hit (38, 0.3f, 100)), hard = play (p, h, 0.5, fs, 256, hit (38, 1.0f, 100)); const int f = firstOver (hard, 0.02f); check (std::abs (f - 100 - late) < 40, "a note sounds at its sample"); std::printf ("      soft %.3f hard %.3f\n", soft.getMagnitude (0, 24000), hard.getMagnitude (0, 24000)); check (soft.getMagnitude (0, 24000) < 0.5f * hard.getMagnitude (0, 24000), "and as hard as it was hit");
            p.setPattern (0, one (0, {})); h.on = true; h.ppq = 0; put (p, "rec", 1); play (p, h, 2.0, fs, 256, [&] (int s, MidiBuffer& m) { if (s == 256 * 24) m.addEvent (MidiMessage::noteOn (1, 38, 0.8f), 100); if (s == 256 * 210) m.addEvent (MidiMessage::noteOn (1, 42, 0.5f), 0); }); p.flushAsync(); auto q = p.pattern (0); check (q.tracks[2][1].on && q.tracks[2][1].shift == 0 && q.tracks[6][9].on, "REC writes what is played, on its step");
            put (p, "quant", 0); h.ppq = 0; play (p, h, 0.5, fs, 256, [&] (int s, MidiBuffer& m) { if (s == 256 * 25) m.addEvent (MidiMessage::noteOn (1, 40, 0.8f), 200); }); p.flushAsync(); std::printf ("      shift %d\n", p.pattern (0).tracks[4][1].shift); check (p.pattern (0).tracks[4][1].on && p.pattern (0).tracks[4][1].shift > 3, "or just where it was played");
            put (p, "quant", 1); p.setPattern (0, one (2, { 0, 4, 8 })); h.ppq = 0; p.pad = 2; put (p, "target", 3); put (p, "range", 2); put (p, "wheel", -0.6f); p.wheelHeld = true; play (p, h, 0.8, fs); p.wheelHeld = false; put (p, "wheel", 0); p.flushAsync(); q = p.pattern (0); std::printf ("      wheel %d %d\n", q.tracks[2][4].bend[3], q.tracks[2][8].bend[3]); check (q.tracks[2][4].bend[3] < -50 && q.tracks[2][8].bend[3] == 0, "the wheel is recorded in what plays while it is held");
        }
        {   // ---- the voice
            DrumProcessor p; Host h; h.on = false; p.setPlayHead (&h); p.prepareToPlay (fs, 256); auto snare = [&] (float v = 0.79f) { play (p, h, 1.0, fs); return play (p, h, 0.5, fs, 256, [=] (int s, MidiBuffer& m) { if (s == 0) m.addEvent (MidiMessage::noteOn (1, 38, v), 0); }); };
            const auto open = snare(); put (p, "p3_a_filter", 2); put (p, "p3_a_cutoff", 4); const auto shut = snare(); check (bright (shut, 0, 9000) < 0.4 * bright (open, 0, 9000), "the low pass shuts"); put (p, "p3_scut", 7); const auto loud = snare (1.0f); check (bright (loud, 0, 9000) > 1.2 * bright (shut, 0, 9000), "and opens with the strength"); put (p, "p3_scut", 0);
            put (p, "p3_a_env", 8); const auto env = snare(); check (bright (env, late, 1200) > 1.3 * bright (shut, late, 1200), "its envelope opens it"); p.padToRest (2); put (p, "p3_a_decay", 3); const auto brief = snare(); check (brief.getRMSLevel (0, 6000, 6000) < 0.1f * open.getRMSLevel (0, 6000, 6000), "decay cuts it short"); p.padToRest (2); put (p, "p3_a_pan", 10); const auto side = snare(); check (side.getMagnitude (0, 0, 20000) < 0.02f * side.getMagnitude (1, 0, 20000), "pan"); p.padToRest (2);
            for (int type = 1; type <= 4; ++type) { put (p, "p3_a_filter", (float) type); put (p, "p3_a_reso", 10); for (float c : { 0.0f, 3.0f, 6.0f, 10.0f }) { put (p, "p3_a_cutoff", c); const auto x = snare (1.0f); check (finite (x) && x.getMagnitude (0, x.getNumSamples()) <= 1.0f, "full resonance holds"); std::printf ("      filter %d cutoff %.0f: peak %.3f\n", type, c, x.getMagnitude (0, x.getNumSamples())); } } p.padToRest (2);
            put (p, "p3_out", 3); auto o = snare(); check (o.getMagnitude (0, 0, 20000) < 1e-4f && std::abs (o.getMagnitude (6, 0, 20000) / open.getMagnitude (0, 0, 20000) - 1) < 0.25f && std::abs (firstOver (o, 0.03f, 0, 6) - firstOver (open, 0.03f)) < 20, "a pad in its own out, as loud and at the same time"); p.padToRest (2);
p.pedalsOn (2); o = snare(); check (get (p, "p3_fx") == 10 && ! p.wholeKit() && std::abs (o.getRMSLevel (0, 0, 20000) / open.getRMSLevel (0, 0, 20000) - 1) < 0.01f, "the pedals at rest leave it as it was"); p.pedalsOnAll();
            {   // ---- the pedals: on the whole kit, or on whoever one chooses
                auto hits = [&] (int note, int pan = 0) { put (p, "p1_a_pan", (float) pan); play (p, h, 1.5, fs); return play (p, h, 0.5, fs, 256, [note] (int s, MidiBuffer& m) { if (s == 0) m.addEvent (MidiMessage::noteOn (1, note, 0.8f), 0); }); };
                auto off = [] (const AudioBuffer<float>& a, const AudioBuffer<float>& b, int c = 0) { double d = 0, e = 1e-12; for (int i = 0; i < 20000; ++i) { d += square (a.getSample (c, i) - b.getSample (c, i)); e += square (b.getSample (c, i)); } return std::sqrt (d / e); };
                put (p, "limiton", 0); const auto kick = hits (36), sn = hits (38), left = hits (36, -10); put (p, "s1on", 1); const auto k1 = hits (36), s1 = hits (38); check (off (k1, kick) > 0.2 && off (s1, sn) > 0.2, "a pedal on the whole kit");
                const auto l1 = hits (36, -10); check (l1.getRMSLevel (1, 0, 20000) < 0.05f * l1.getRMSLevel (0, 0, 20000) && off (l1, left) > 0.2, "and each pad where it was");
                p.pedalsOn (0); const auto k2 = hits (36), s2 = hits (38); std::printf ("      only the kick: kick %.3f, snare %.4f\n", off (k2, kick), off (s2, sn)); check (off (k2, kick) > 0.2 && off (s2, sn) < 0.01, "only on the kick");
                p.pedalsOn (2); check (off (hits (38), sn) > 0.2 && off (hits (36), kick) > 0.2, "on the kick and the snare"); p.pedalsOn (2);
                put (p, "p1_out", 4); const auto own = hits (36); check (own.getMagnitude (0, 0, 20000) < 1e-3f && std::abs (own.getRMSLevel (8, 0, 20000) / k2.getRMSLevel (0, 0, 20000) - 1) < 0.1f && std::abs (firstOver (own, 0.03f, 0, 8) - firstOver (k2, 0.03f)) < 20, "with its pedals, by its own out and in time");
                p.pedalsOn (0); check (p.wholeKit(), "nobody chosen is the whole kit"); const auto apart = hits (36); check (apart.getMagnitude (0, 0, 20000) < 1e-3f, "which leaves out who has its own out"); put (p, "p1_out", 0); put (p, "s1on", 0); check (off (hits (36), kick) < 0.02, "and off, as it was"); put (p, "p1_a_pan", 0); put (p, "limiton", 1);
            }
            put (p, "p7_group", 1); put (p, "p11_group", 1); play (p, h, 1, fs); const auto cut = play (p, h, 0.5, fs, 256, [] (int s, MidiBuffer& m) { if (s == 0) m.addEvent (MidiMessage::noteOn (1, 46, 0.8f), 0); if (s == 256 * 20) m.addEvent (MidiMessage::noteOn (1, 42, 0.8f), 0); }); check (cut.getRMSLevel (0, 14000, 4000) < 0.02f, "the closed hat cuts the open one");
            put (p, "p3_mute", 1); check (snare().getMagnitude (0, 20000) < 1e-4f, "mute"); put (p, "p3_mute", 0); put (p, "p1_solo", 1); check (snare().getMagnitude (0, 20000) < 1e-4f, "solo of another");
        }
        {   // ---- the folder
            auto root = File::getSpecialLocation (File::tempDirectory).getChildFile ("drumbox_test"); root.deleteRecursively(); const std::pair<const char*, const char*> files[] { { "Kicks/BD 01.wav", "Kick Dry" }, { "Kicks/BD 02.wav", "Kick Deep" }, { "Snares/SD_Gate.wav", "Snare Gate" }, { "HiHats/HH Open 1.wav", "Hat Open" }, { "HiHats/HH Closed 1.wav", "Hat Closed" }, { "Perc/Clap.wav", "Clap" }, { "Loops/Kick Loop 120 BPM.wav", "Kick Dry" }, { "Toms/Tom Lo.wav", "Tom Dry" } };
            for (auto& [f, w] : files) { auto x = drum::makeBuiltin (w); AudioBuffer<float> b (2, x->length()); for (int c = 0; c < 2; ++c) b.copyFrom (c, 0, x->data, 0, 0, x->length()); auto t = root.getChildFile (f); t.getParentDirectory().createDirectory(); save (t, b, 44100); }
            DrumProcessor p; p.setFolder (root, false); check ((int) p.library.files().size() == 8, "it finds what is in the folder"); check (p.kitFromFolder ({}, false), "a kit out of it"); for (int k = 0; k < 12; ++k) std::printf ("      %-9s %s\n", drum::kPadNames[k], p.waveKey (k, 0).toRawUTF8());
            check (p.waveKey (0, 0) == "Kicks/BD 01.wav" && p.waveKey (2, 0) == "Snares/SD_Gate.wav" && p.waveKey (6, 0) == "HiHats/HH Closed 1.wav" && p.waveKey (10, 0) == "HiHats/HH Open 1.wav" && p.waveKey (3, 0) == "Perc/Clap.wav", "each one in its pad"); check (p.wave (0, 0)->rate == 44100, "at its own rate");
            check (p.saveKit (p.kitFolder().getChildFile ("Mine.tr31nt4")), "a kit is saved"); MemoryBlock mb; p.getStateInformation (mb); p.setCurrentProgram (1); check (p.loadKit (p.kitFolder().getChildFile ("Mine.tr31nt4")) && p.waveKey (2, 0) == "Snares/SD_Gate.wav" && p.kitName() == "Mine", "and comes back");
            root.getChildFile ("Snares/SD_Gate.wav").moveFileTo (root.getChildFile ("SD_Gate.wav")); DrumProcessor q; q.setFolder (root, false); q.setStateInformation (mb.getData(), (int) mb.getSize()); check (q.wave (2, 0) != nullptr, "a file that moved is found by its name"); root.getChildFile ("SD_Gate.wav").deleteFile(); DrumProcessor r; r.setFolder (root, false); r.setStateInformation (mb.getData(), (int) mb.getSize()); check (r.isMissing (2, 0) && r.waveKey (2, 0).isNotEmpty(), "one that is gone is said to be missing, and not forgotten"); root.deleteRecursively();
        }
    }
    if (std::getenv ("GUI") != nullptr) { window (dir, check, fs); return bad; }
    if (const char* folder = std::getenv ("FOLDER"))      // the kits of a folder, each with a pattern: FOLDER=/path PAT= BPM=
    {
        static const int pats[] { 0, 2, 5, 6, 4, 9 }; static const double tempos[] { 122, 116, 110, 114, 102, 92 }; int i = 0; DrumProcessor all; all.setFolder (File (folder), false); std::printf ("%d files\n", (int) all.library.files().size());
        auto kits = all.kitFolder().findChildFiles (File::findFiles, false, "*.tr31nt4"); kits.sort(); for (auto& f : kits)
        {
            DrumProcessor p; Host h; h.bpm = std::getenv ("BPM") ? bpm : tempos[i % 6]; p.setPlayHead (&h); p.setFolder (File (folder), false); check (p.loadKit (f), f.getFileName().toRawUTF8()); for (int k = 0; k < 12; ++k) for (int w = 0; w < 2; ++w) if (p.isMissing (k, w)) check (false, p.waveKey (k, w).toRawUTF8());
            if (std::getenv ("NOLIMIT") != nullptr) put (p, "limiton", 0); put (p, "pattern", (float) (std::getenv ("PAT") ? std::atoi (std::getenv ("PAT")) : pats[i % 6])); p.prepareToPlay (fs, 256); const auto out = play (p, h, 16 * 60.0 / h.bpm, fs); std::printf ("      peak %.3f rms %.1f dB\n", out.getMagnitude (0, 0, out.getNumSamples()), Decibels::gainToDecibels (out.getRMSLevel (0, 0, out.getNumSamples()))); save (dir.getChildFile (f.getFileNameWithoutExtension() + ".wav"), out, fs); ++i;
        }
        return bad;
    }
    for (int i = 0; i < DrumProcessor().getNumPrograms(); ++i)
    {
        static const int pats[] { 4, 7, 1, 1, 5, 6, 3, 11 }; static const double tempos[] { 104, 128, 118, 132, 108, 116, 88, 124 }; DrumProcessor p; const auto name = String (i + 1).paddedLeft ('0', 2) + "_" + p.getProgramName (i).toLowerCase().replaceCharacter (' ', '_'); if (const char* only = std::getenv ("ONLY")) if (! name.contains (only)) continue;
        Host h; h.bpm = std::getenv ("BPM") ? bpm : tempos[i]; p.setPlayHead (&h); p.setCurrentProgram (i); put (p, "pattern", (float) (std::getenv ("PAT") ? std::atoi (std::getenv ("PAT")) : pats[i])); if (std::getenv ("NOLIMIT") != nullptr) put (p, "limiton", 0); p.prepareToPlay (fs, 256);
        const double len = 16 * 60.0 / h.bpm, t0 = Time::getMillisecondCounterHiRes(); const auto out = play (p, h, len, fs); const double ms = Time::getMillisecondCounterHiRes() - t0;
        std::printf ("%-22s peak %.3f rms %6.1f dB finite %d cpu %.1f%%\n", name.toRawUTF8(), out.getMagnitude (0, 0, out.getNumSamples()), Decibels::gainToDecibels (out.getRMSLevel (0, 0, out.getNumSamples())), finite (out), ms / 10.0 / len); save (dir.getChildFile (name + ".wav"), out, fs);
    }
    return bad;
}
