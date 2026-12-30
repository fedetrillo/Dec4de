// Offline render of N4T1LL4: every sound as a WAV, its checks and its window.
// RenderNatilla outDir     ONLY=text: only those; CHECK=1: notes, rhythms, steps, state and A / B; GUI=1: the window with a pretend mouse, and its pictures; NORENDER=1
#include "../Source/natilla/NatillaProcessor.h"
#include "../Source/natilla/NatillaEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

static const double fs = 48000; static const int block = 256;
struct Ev { double t; int note; double len; float vel = 0.85f; };
struct Song : juce::AudioPlayHead { double ppq = 0, bpm = 120; bool on = true; juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (on); return p; } };
static void setP (NatillaProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static juce::AudioBuffer<float> render (NatillaProcessor& p, const std::vector<Ev>& ev, double seconds)
{
    const int N = (int) (seconds * fs); juce::AudioBuffer<float> out (2, N); std::vector<std::pair<int, juce::MidiMessage>> all;
    for (auto& x : ev) { all.push_back ({ (int) (x.t * fs), juce::MidiMessage::noteOn (1, x.note, x.vel) }); all.push_back ({ (int) ((x.t + x.len) * fs), juce::MidiMessage::noteOff (1, x.note) }); }
    std::stable_sort (all.begin(), all.end(), [] (auto& a, auto& b) { return a.first < b.first; }); size_t k = 0;
    for (int s = 0; s < N; s += block) { const int n = juce::jmin (block, N - s); juce::AudioBuffer<float> io (2, n); io.clear(); juce::MidiBuffer m; while (k < all.size() && all[k].first < s + n) { m.addEvent (all[k].second, juce::jmax (0, all[k].first - s)); ++k; } p.processBlock (io, m); for (int c = 0; c < 2; ++c) out.copyFrom (c, s, io, c, 0, n); }
    return out;
}
static void write (const juce::File& f, const juce::AudioBuffer<float>& b) { f.deleteFile(); juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples()); }
static std::vector<Ev> phrase (NatillaProcessor& p)
{
    auto at = [&p] (const char* id) { return (int) p.apvts.getRawParameterValue (id)->load(); }; std::vector<Ev> e; const double b = 60.0 / 131.0; const int mode = at ("arpmode");
    if (mode == steps::oneKey) { for (int i = 0; i < 16; ++i) e.push_back ({ i * b * 0.5, 60, b * 0.4 }); return e; }
    if (mode == steps::pattern) { e = { { 0, 57, 8 * b - 0.05 }, { 8 * b, 53, 4 * b - 0.05 }, { 12 * b, 55, 4 * b - 0.05 } }; return e; }
    if (mode > 0 || at ("voices") >= 1) { static constexpr int c[4][4] { { 60, 64, 67, 71 }, { 57, 60, 64, 67 }, { 53, 57, 60, 64 }, { 55, 59, 62, 65 } }; for (int i = 0; i < 4; ++i) for (int k = 0; k < 4; ++k) e.push_back ({ 4 * b * i + (mode ? 0 : 0.012 * k), c[i][k], 3.8 * b, 0.7f + 0.08f * (float) k }); return e; }
    static constexpr int mel[] { 67, 64, 60, 64, 67, 72, 71, 67, 69, 65, 62, 65, 67, 64, 60 }; static constexpr double len[] { 1, 0.5, 0.5, 0.5, 0.5, 1, 1, 1, 1, 0.5, 0.5, 1, 1, 1, 2 }; double t = 0; for (int i = 0; i < 15; ++i) { e.push_back ({ t * b, mel[i], 0.9 * len[i] * b }); t += len[i]; } return e;
}
static double pitchOf (const juce::AudioBuffer<float>& b, int from, int n)      // autocorrelation, for low clean notes
{
    const float* x = b.getReadPointer (0, from); int best = 0; double top = 0; std::vector<double> r (1200); for (int lag = 60; lag < 1200; ++lag) { double s = 0; for (int i = 0; i < n; ++i) s += x[i] * x[i + lag]; r[(size_t) lag] = s; top = std::max (top, s); }
    for (int lag = 61; lag < 1199; ++lag) if (r[(size_t) lag] > 0.93 * top && r[(size_t) lag] >= r[(size_t) lag - 1] && r[(size_t) lag] > r[(size_t) lag + 1]) { best = lag; break; } if (best == 0) return 0; const double a = r[(size_t) best - 1], c = r[(size_t) best], d = r[(size_t) best + 1]; return fs / (best + 0.5 * (a - d) / (a - 2 * c + d));
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; juce::File outDir = juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : "."); outDir.createDirectory(); int bad = 0; auto check = [&bad] (bool ok, const juce::String& what) { printf ("%s  %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); if (! ok) ++bad; };
    if (! std::getenv ("NORENDER")) for (int i = 0, all = NatillaProcessor().getNumPrograms(); i < all; ++i)
    {
        NatillaProcessor p; const auto name = juce::String (i).paddedLeft ('0', 2) + "_" + p.getProgramName (i).replaceCharacter (' ', '_'); if (const char* o = std::getenv ("ONLY")) if (! name.contains (o)) continue;
        p.setPlayConfigDetails (0, 2, fs, block); p.setCurrentProgram (i); p.prepareToPlay (fs, block); const auto t0 = juce::Time::getMillisecondCounterHiRes(); const auto e = phrase (p); double end = 0; for (auto& x : e) end = juce::jmax (end, x.t + x.len); const auto b = render (p, e, end + 2.0); const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        printf ("%-26s peak %5.2f  rms %6.1f dB  cpu %.1f%%\n", name.toRawUTF8(), b.getMagnitude (0, b.getNumSamples()), juce::Decibels::gainToDecibels (b.getRMSLevel (0, 0, (int) (end * fs))), 0.1 * ms / (b.getNumSamples() / fs)); write (outDir.getChildFile (name + ".wav"), b);
    }
    auto fresh = [] (int prog) { auto p = std::make_unique<NatillaProcessor>(); p->setPlayConfigDetails (0, 2, fs, block); p->setCurrentProgram (prog); p->prepareToPlay (fs, block); return p; };
    if (std::getenv ("DEMO"))      // what goes with the pictures: scenes one after another, each file about half a minute
    {
        const double b = 60.0 / 131.0; struct Scene { int prog, rhythm; std::vector<std::pair<const char*, float>> set; double beats; }; juce::AudioBuffer<float> all; auto part = [&] (const Scene& s) { auto p = fresh (s.prog); setP (*p, "rhythm", (float) juce::jmax (0, s.rhythm)); for (auto& [id, v] : s.set) setP (*p, id, v); if (s.rhythm >= 0) setP (*p, "rhythmon", 1); auto e = phrase (*p); for (auto& x : e) x.len = juce::jmin (x.len, juce::jmax (0.01, s.beats * b - x.t - 0.02)); e.erase (std::remove_if (e.begin(), e.end(), [&] (auto& x) { return x.t > s.beats * b - 0.05; }), e.end()); if (s.beats < 0.1) e.clear();
            const int from = all.getNumSamples(), n = (int) (std::abs (s.beats) * b * fs); auto a = render (*p, e, n / fs); a.applyGainRamp (n - 1200, 1200, 1.0f, 0.0f); all.setSize (2, from + n, true, true); for (int c = 0; c < 2; ++c) all.copyFrom (c, from, a, c, 0, n); };
        auto save = [&] (const char* name) { write (outDir.getChildFile (name), all); printf ("%s %.1f s\n", name, all.getNumSamples() / fs); all.setSize (2, 0); };
        for (auto [p, r] : { std::pair { 0, 4 }, { 1, 1 }, { 2, 9 }, { 3, 8 }, { 4, 6 }, { 5, 2 }, { 6, 5 } }) part ({ p, r, { { "balance", 1 } }, 8 }); save ("1_original.wav");
        for (int r = 0; r < 10; ++r) part ({ 0, r, {}, -8 }); part ({ 0, 4, { { "drumtune", -12 }, { "drumlen", 3 }, { "drumdrop", 6 } }, -8 }); part ({ 0, 5, { { "drumtune", -14 }, { "drumlen", 4 }, { "drumdrop", 8 }, { "drumfx", 1 }, { "s7on", 1 } }, -8 }); save ("2_rhythms.wav");
        for (auto [p, r] : { std::pair { 16, 4 }, { 17, 5 }, { 18, 4 }, { 19, 5 } }) part ({ p, r, {}, 16 }); part ({ 20, 9, {}, 8 }); save ("3_arpeggiator_and_steps.wav");
        for (int p : { 7, 8, 10, 12, 14, 25 }) part ({ p, -1, {}, 12 }); save ("4_what_it_never_had.wav");
        for (int p : { 21, 22, 23 }) part ({ p, -1, {}, 16 }); save ("5_flat_batteries.wav");
    }
    if (std::getenv ("CHECK"))
    {
        { static constexpr double ratio[] { 1, 2, 1, 1, 0.5, 0.5, 0.5 }; for (int i = 0; i < 7; ++i) { auto p = fresh (0); p->setCode (juce::String (i) + "0099900"); const auto b = render (*p, { { 0, 57, 1.5 } }, 1.5); const double hz = pitchOf (b, 24000, 8000), want = 220 * ratio[i]; check (std::abs (1200 * std::log2 (hz / want)) < 4, "pitch of sound " + juce::String (i) + ": " + juce::String (hz, 2) + " Hz"); } }
        { auto p = fresh (0); setP (*p, "speaker", 0); const auto b = render (*p, { { 0.1, 60, 0.2 } }, 6); check (b.getMagnitude (0, 5 * 48000, 40000) < 1e-5f, "it dies away"); }
        { auto p = fresh (0); setP (*p, "voices", 3); p->setCode ("30099900"); const auto one = render (*p, { { 0, 60, 0.9 } }, 1); auto q = fresh (0); setP (*q, "voices", 3); q->setCode ("30099900"); const auto four = render (*q, { { 0, 60, 0.9 }, { 0, 64, 0.9 }, { 0, 67, 0.9 }, { 0, 71, 0.9 } }, 1); const auto a = one.getRMSLevel (0, 9600, 24000), b = four.getRMSLevel (0, 9600, 24000); check (b > 1.7f * a && b < 2.3f * a, "four voices"); auto r = fresh (0); r->setCode ("30099900"); const auto mono = render (*r, { { 0, 60, 0.9 }, { 0, 64, 0.9 }, { 0, 67, 0.9 } }, 1); check (std::abs (mono.getRMSLevel (0, 9600, 24000) / a - 1) < 0.1, "and one, as the original"); check (std::abs (pitchOf (mono, 24000, 8000) - 392) < 2, "the last key wins"); }
        {   // the rhythm against the song
            auto p = fresh (0); Song s; p->setPlayHead (&s); setP (*p, "rhythm", 4); setP (*p, "rhythmon", 1); std::vector<double> hits; float before = 0; int quiet = 99999; juce::MidiBuffer m; for (int k = 0; k < 8 * 24000 / block; ++k) { juce::AudioBuffer<float> io (2, block); io.clear(); p->processBlock (io, m); for (int i = 0; i < block; ++i) { const float v = std::abs (io.getSample (0, i)); if (v > 0.02f) { if (quiet > 3000) hits.push_back ((k * block + i - p->getLatencySamples()) / 24000.0); quiet = 0; } else ++quiet; before = v; } s.ppq += block / 24000.0; }
            juce::ignoreUnused (before); int off = 0; for (double h : hits) if (std::abs (h * 2 - std::round (h * 2)) > 0.02) ++off; check (hits.size() == 16 && off == 0, "ROCK 1 on the beat: " + juce::String ((int) hits.size()) + " hits in 8 beats, " + juce::String (off) + " out of place");
            juce::MemoryBlock mb; p->getStateInformation (mb); auto q = fresh (0); q->setStateInformation (mb.getData(), (int) mb.getSize()); s.on = false; q->setPlayHead (&s); check (render (*q, {}, 2).getMagnitude (0, 96000) < 1e-6f && ! q->rhythmGoes(), "a session that comes back is silent"); s.on = true; check (render (*q, {}, 1).getMagnitude (0, 48000) > 0.05f, "until the song plays"); q->pressStart(); check (! q->rhythmGoes(), "START stops it"); s.on = false; q->pressStart(); check (q->rhythmGoes() && render (*q, {}, 1).getMagnitude (0, 48000) > 0.05f, "and starts it with the song stopped"); q->setPlayHead (nullptr); p->setPlayHead (nullptr);
        }
        {
            auto p = fresh (0); setP (*p, "arpmode", steps::pattern); render (*p, { { 0, 57, 3 } }, 1); check (p->bank.running.load() && p->bank.nowStep.load() >= 0, "the pattern plays while a key is down"); render (*p, { { 0, 57, 0.01 } }, 1); check (! p->bank.running.load(), "and stops with it");
            setP (*p, "arplatch", 1); render (*p, { { 0, 57, 0.1 } }, 1); check (p->bank.running.load(), "HOLD keeps it"); setP (*p, "arplatch", 0); render (*p, {}, 0.1); check (! p->bank.running.load(), "until it is let go"); render (*p, {}, 6); check (render (*p, {}, 0.5).getMagnitude (0, 24000) < 1e-4f, "no note is left behind");
            setP (*p, "arpmode", steps::oneKey); setP (*p, "pattern", 4); p->setCode ("30099000"); const auto b = render (*p, { { 0, 40, 0.4 }, { 0.5, 80, 0.4 }, { 1, 41, 0.4 } }, 1.5); const double a = pitchOf (b, 6000, 8000), c = pitchOf (b, 30000, 8000), d = pitchOf (b, 54000, 8000); check (std::abs (a - 523.25) < 3 && std::abs (c - 493.9) < 3 && std::abs (d - 440) < 3, "ONE KEY plays the tune whatever the key");
            setP (*p, "arpmode", 0); setP (*p, "pattern", 9); p->record (true); render (*p, { { 0, 60, 0.1 }, { 0.2, 64, 0.1 }, { 0.4, 79, 0.1 }, { 0.6, 47, 0.1 } }, 1); p->collect(); p->record (false); const auto r = p->bank.get (9); check (r.length == 4 && r.steps[0].pitch() == 0 && r.steps[1].pitch() == 4 && r.steps[2].pitch() == 19 && r.steps[3].pitch() == -13, "RECORD writes what is played");
        }
        {
            auto p = fresh (3); p->bank.randomise (3, { 0, 0.8, 0.5, 0.5 }); auto t = p->bank.get (3); t.steps[0].octave = -2; p->bank.set (3, t); p->row.move (0, 4); setP (*p, "own", 12345); setP (*p, "ownpi", 54321); juce::MemoryBlock mb; p->getStateInformation (mb); NatillaProcessor q; q.setStateInformation (mb.getData(), (int) mb.getSize());
            check (q.bank.get (3).steps == t.steps && q.row.orderText() == p->row.orderText() && q.code() == p->code() && q.getCurrentProgram() == 3 && q.apvts.getRawParameterValue ("own")->load() == 12345.0f && q.apvts.getRawParameterValue ("ownpi")->load() == 54321.0f, "all of it comes back with the session");
            p->compare.toggle(); p->setCurrentProgram (1); p->bank.mutate (3, { 0, 0.8, 0.5, 0.5 }); p->bank.mutate (3, { 0, 0.8, 0.5, 0.5 }); p->compare.toggle(); check (p->bank.get (3).steps == t.steps && p->code() == "33099130", "A keeps its own"); p->compare.toggle(); check (p->code() == "10099630", "and B");
            const auto file = p->exportMidi (0); juce::MidiFile f; juce::FileInputStream in (file); check (in.openedOk() && f.readFrom (in) && f.getTrack (0)->getNumEvents() == 33, "the pattern as MIDI");
        }
        { auto p = fresh (0); setP (*p, "battery", 10); setP (*p, "speaker", 10); setP (*p, "voices", 3); setP (*p, "twin", 10); const auto b = render (*p, { { 0, 60, 3 }, { 0, 64, 3 }, { 0, 67, 3 } }, 4); check (std::isfinite (b.getMagnitude (0, 4 * 48000)) && b.getMagnitude (0, 4 * 48000) < 1.01f, "flat batteries, everything up"); }
        { NatillaWindow::Calculator c; for (auto k : juce::String ("12.5*4=")) c.press (k); check (c.shown == "50", "12.5 x 4 = " + c.shown); for (auto k : juce::String ("C1/3=")) c.press (k); check (c.shown == "0.3333333", "1 / 3 = " + c.shown); for (auto k : juce::String ("C2+3*4=")) c.press (k); check (c.shown == "20", "as cheap calculators do it: " + c.shown); for (auto k : juce::String ("C00453200")) c.press (k); check (c.shown == "00453200", "zeros in front stay"); for (auto k : juce::String ("C5/0=")) c.press (k); check (c.shown == "E", "5 / 0 = E"); }
    }
    if (std::getenv ("GUI"))
    {
        {
            auto p = fresh (0); std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor()); auto& v = static_cast<NatillaEditor&> (*ed).view; auto at = [&p] (const char* id) { return p->apvts.getRawParameterValue (id)->load(); }; const int hy = 50;
            auto mouse = [] (juce::Component& c, juce::Point<float> a, juce::Point<float> from, bool moved) { return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), a, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, juce::Time::getCurrentTime(), from, juce::Time::getCurrentTime(), 1, moved); };
            auto drag = [&] (int x, int y, int dx, int dy) { auto* c = v.getComponentAt (x, y); if (c == nullptr) return; if (auto* sl = dynamic_cast<juce::Slider*> (c)) sl->setPopupDisplayEnabled (false, false, nullptr); const auto a = c->getLocalPoint (&v, juce::Point<int> (x, y)).toFloat(), b = a + juce::Point<int> (dx, dy).toFloat(); const bool moved = dx != 0 || dy != 0; c->mouseDown (mouse (*c, a, a, false)); if (moved) c->mouseDrag (mouse (*c, b, a, true)); c->mouseUp (mouse (*c, b, a, moved)); };
            int dead = 0; for (int i = 9; i >= 0; --i) { drag (336 + 78 * (i % 6), hy + 200 + 55 * (i / 6), 0, 0); if (p->code() != NatillaProcessor::factoryCode (i)) ++dead; } check (dead == 0, "the ten sounds"); dead = 0;
            struct K { int x, y; const char* id; float v; }; for (auto k : { K { 726, 255, "smooth", 1 }, K { 836, 255, "octave", 0 }, K { 928, 255, "octave", 2 }, K { 882, 255, "octave", 1 }, K { 1142, 255, "voices", 3 }, K { 1050, 255, "voices", 1 }, K { 1004, 255, "voices", 0 }, K { 1262, 255, "sync", 0 }, K { 1352, 255, "drumfx", 1 }, K { 238, 348, "rhythm", 5 }, K { 184, 348, "rhythm", 4 }, K { 82, 348, "rhythmon", 1 }, K { 82, 348, "rhythmon", 0 }, K { 145, 421, "arpmode", steps::oneKey }, K { 145, 421, "arpmode", 0 } }) { drag (k.x, k.y + hy, 0, 0); if (at (k.id) != k.v) { ++dead; printf ("dead: %s %g\n", k.id, k.v); } } check (dead == 0, "every key of the front");
            static const char* ids[] { "volume", "balance", "tune", "glide", "twin", "detune", "speaker", "battery", "drumtune", "drumlen", "drumdrop", "tempo" }; dead = 0; for (int i = 0; i < 12; ++i) { const float was = at (ids[i]); drag (842 + 104 * (i % 6), hy + 62 + 102 * (i / 6), 0, -50); if (at (ids[i]) <= was) { ++dead; printf ("stuck: %s\n", ids[i]); } } check (dead == 0, "every knob");
            p->setCode ("00453200"); drag (356 + 50 * 2, hy + 100, 0, -33); check (p->code() == "00753200", "a digit goes up with the mouse: " + p->code());
            auto key = [&] (int k) { static constexpr bool blacks[] { false, true, false, true, false, false, true, false, true, false, false, true }; int w = 0; for (int i = 0; i < k; ++i) w += ! blacks[i % 12]; return blacks[k % 12] ? juce::Point<int> ((int) (306 + 64.4 * w), hy + 340) : juce::Point<int> ((int) (306 + 64.4 * (w + 0.5)), hy + 418); };
            { int heard = 0; for (int k = 0; k < 29; ++k) { auto q = key (k); auto* c = v.getComponentAt (q.x, q.y); if (c == nullptr) continue; const auto a = c->getLocalPoint (&v, q).toFloat(); c->mouseDown (mouse (*c, a, a, false)); heard += p->keyboardState.isNoteOn (1, 55 + k); c->mouseUp (mouse (*c, a, a, false)); heard -= p->keyboardState.isNoteOn (1, 55 + k) ? 100 : 0; } check (heard == 29, "the 29 keys play their notes"); }
            drag (66, 421 + hy, 0, 0); check (v.calculating, "CALC"); for (char ch : juce::String ("61079130").toStdString()) { static const int white[] { 0, 2, 4, 5, 7, 9, 10, 12, 14, 16 }; const auto q = key (white[ch - '0']); drag (q.x, q.y, 0, 0); } check (v.calc.shown == "61079130", "figures on the keys: " + v.calc.shown); { const auto q = key (28); drag (q.x, q.y, 0, 0); } check (p->code() == "61079130" && ! v.calculating, "SOUND makes the horn");
            const int shut = v.getHeight(); for (int x : { 1080, 1155, 1230, 1320 }) { const int was = v.getHeight(); drag (x, 25, 0, 0); const bool moved = v.getHeight() != was; drag (x, 25, 0, 0); if (! moved || v.getHeight() != was) check (false, "a drawer"); } check (v.getHeight() == shut, "the drawers open and close");
            drag (1080, 25, 0, 0); v.refresh(); const auto was = p->bank.get (0); drag (490, hy + 470 + 200, 0, 0); check (! (p->bank.get (0).steps == was.steps), "a click in the grid writes"); drag (360, hy + 470 + 65, 0, 0); check (p->bank.get (0).steps == was.steps, "UNDO"); drag (128, hy + 470 + 140, 0, 0); check (! (p->bank.get (0).steps == was.steps), "RANDOM"); drag (1080, 25, 0, 0);
            drag (1155, 25, 0, 0); v.refresh(); setP (*p, "own", 0); drag (30, hy + 470 + 50, 190, 0); check (at ("own") == 0xff && at ("wave") == 10, "a wave drawn with one stroke: " + juce::String::toHexString ((int) at ("own"))); drag (612, hy + 470 + 50, 0, 0); check (at ("rhythm") == 10 && ((int) at ("ownpo") & 1) == 0, "a beat of one's own");
        }
        struct Shot { const char* file; int drawers, prog; bool pedals, calc; }; for (auto sh : { Shot { "window.png", 0, 0, false, false }, Shot { "window_steps.png", 1, 18, true, false }, Shot { "window_draw.png", 2, 25, false, false }, Shot { "window_calculator.png", 0, 0, false, true }, Shot { "window_advanced.png", 8, 7, false, false } })
        {
            auto p = fresh (sh.prog); p->apvts.state.setProperty ("drawers", sh.drawers, nullptr); p->apvts.state.setProperty ("pedalsOpen", sh.pedals, nullptr); p->apvts.state.setProperty ("uiScale", 1.0f, nullptr); if (sh.drawers == 2) setP (*p, "rhythm", 10); setP (*p, "rhythmon", sh.calc ? 0.0f : 1.0f);
            std::unique_ptr<juce::AudioProcessorEditor> ed (p->createEditor()); auto& v = static_cast<NatillaEditor&> (*ed).view; if (sh.calc) { v.calculating = true; for (auto c : juce::String ("81*3.1416=")) v.calc.press (c); } else for (int n : { 60, 64, 67 }) p->keyboardState.noteOn (1, n, 0.8f); for (int i = 0; i < 40; ++i) { render (*p, {}, 0.04); v.refresh(); }
            const auto img = v.createComponentSnapshot (v.getLocalBounds(), true, std::getenv ("GUI2X") ? 2.0f : 1.0f); auto f = outDir.getChildFile (sh.file); f.deleteFile(); juce::FileOutputStream os (f); juce::PNGImageFormat().writeImageToStream (img, os); printf ("%s %d x %d\n", sh.file, v.getWidth(), v.getHeight());
        }
    }
    printf (bad ? "%d failed\n" : "all of it passes\n", bad); return bad;
}
