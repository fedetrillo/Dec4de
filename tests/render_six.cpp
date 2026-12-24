// Offline render (2SIX): every preset with a phrase of its own kind, and checks of keys, arpeggiator and state.
// RenderSix outDir            ONLY=text  CHECK=1 checks only  GUI=1 pictures of the window
#include "../Source/six/SixProcessor.h"
#include "../Source/six/SixEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <chrono>

struct Host : juce::AudioPlayHead
{
    double bpm = 104, ppq = 0; bool on = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (on); return p; }
};
struct Note { double at, length; int key; float vel; };
using Phrase = std::vector<Note>;
static void put (SixProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); jassert (q != nullptr); q->setValueNotifyingHost (q->convertTo0to1 (v)); }

// beats in, samples out
static juce::AudioBuffer<float> play (SixProcessor& p, Host& h, const Phrase& notes, double beats, double fs, int block = 256)
{
    const double perBeat = fs * 60.0 / h.bpm; juce::AudioBuffer<float> out (2, (int) (beats * perBeat)); out.clear(); juce::MidiBuffer mb;
    for (int s = 0; s < out.getNumSamples(); s += block)
    {
        const int n = juce::jmin (block, out.getNumSamples() - s); juce::AudioBuffer<float> io (2, n); io.clear(); mb.clear();
        for (auto& k : notes)
        {
            const int on = (int) (k.at * perBeat), off = (int) ((k.at + k.length) * perBeat);
            if (off >= s && off < s + n) mb.addEvent (juce::MidiMessage::noteOff (1, k.key), off - s);
            if (on >= s && on < s + n) mb.addEvent (juce::MidiMessage::noteOn (1, k.key, k.vel), on - s);
        }
        p.processBlock (io, mb); for (int c = 0; c < 2; ++c) out.copyFrom (c, s, io, c, 0, n); h.ppq += n / perBeat;
    }
    return out;
}
static void save (const juce::File& f, const juce::AudioBuffer<float>& b, double fs)
{
    f.deleteFile(); juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
static double rms (const juce::AudioBuffer<float>& b, double fs, double loudest = 0.4)      // of its loudest stretch
{
    const int w = (int) (loudest * fs); double best = 0; for (int s = 0; s + w <= b.getNumSamples(); s += w / 2) best = juce::jmax (best, 0.5 * (juce::square ((double) b.getRMSLevel (0, s, w)) + juce::square ((double) b.getRMSLevel (1, s, w)))); return std::sqrt (best);
}
static bool finite (const juce::AudioBuffer<float>& b) { for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }

static Phrase chords (double each, double hold, float vel, bool low)
{
    const int c[4][5] { { 45, 60, 64, 67, 71 }, { 41, 57, 60, 64, 67 }, { 48, 55, 60, 64, 71 }, { 43, 59, 62, 65, 69 } }; Phrase p;
    for (int i = 0; i < 4; ++i) for (int k = low ? 0 : 1; k < 5; ++k) p.push_back ({ i * each + 0.004 * k, each * hold, c[i][k], vel - 0.03f * k }); return p;
}
static Phrase bass() { Phrase p; const int k[] { 33, 33, 45, 33, 36, 33, 40, 43 }; for (int i = 0; i < 16; ++i) p.push_back ({ i * 0.5, i % 4 == 2 ? 0.2 : 0.42, k[i % 8] - (i >= 8 ? 4 : 0), i % 4 == 0 ? 1.0f : 0.7f }); return p; }
static Phrase funk() { Phrase p; const double t[] { 0, 0.75, 1.5, 2.25, 2.5, 3.25 }; for (int b = 0; b < 2; ++b) for (int i = 0; i < 6; ++i) for (int k : { 57, 60, 64, 67 }) p.push_back ({ b * 4 + t[i], 0.18, k + (b ? 2 : 0), i % 2 ? 0.6f : 1.0f }); return p; }
static Phrase tune() { Phrase p; const int k[] { 69, 72, 76, 74, 72, 67, 69 }; const double t[] { 0, 1, 1.5, 3, 4, 5, 6 }, l[] { 1, 0.5, 1.5, 1, 1, 1, 2 }; for (int i = 0; i < 7; ++i) p.push_back ({ t[i], l[i] * 0.96, k[i], 0.85f }); return p; }

static void window (const juce::File& dir, double fs)
{
    SixProcessor p; Host h; p.setPlayHead (&h); p.prepareToPlay (fs, 256); std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& win = dynamic_cast<SixEditor*> (ed.get())->view;
    auto shot = [&] (const char* name, float scale) { win.refresh(); const auto im = win.createComponentSnapshot (win.getLocalBounds(), true, scale); auto f = dir.getChildFile (name); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); };
    p.setCurrentProgram (1); play (p, h, chords (1, 9, 0.9f, true), 2.4, fs); p.handWheels (0, 0.4f); play (p, h, {}, 0.2, fs); shot ("gui.png", 2.0f);
    using W = SixWindow; win.open (W::Fx, false); win.open (W::Seq, true); put (p, "seq", 1); play (p, h, { { 0, 9, 60, 1 } }, 1.6, fs); shot ("gui_seq.png", 1.5f);
    win.open (W::Seq, false); win.open (W::Arp, true); win.open (W::Advanced, true); put (p, "seq", 0); put (p, "arp", 1); put (p, "second", 1); put (p, "envto", 1); play (p, h, chords (1, 0.9, 1, true), 4, fs); shot ("gui_arp.png", 1.0f);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui; const double fs = 48000.0; const juce::File dir (argc > 1 ? juce::String (argv[1]) : juce::String ("/tmp/six")); dir.createDirectory();
    if (juce::SystemStats::getEnvironmentVariable ("GUI", "").isNotEmpty()) { window (dir, fs); return 0; }
    if (juce::SystemStats::getEnvironmentVariable ("SEQ", "").isNotEmpty())      // the bank of patterns, each with a sound for it
    {
        const char* with[] { "Cloakroom Keys", "Opening Night", "Six Little Steps", "Stage Door Riot", "Glass Slipper", "Tight Shoes Funk", "Adriatic Brass" };
        for (int i = 0; i < 7; ++i) { SixProcessor p; Host h; p.setPlayHead (&h); for (int k = 0; k < p.getNumPrograms(); ++k) if (p.getProgramName (k) == with[i]) p.setCurrentProgram (k); put (p, "arp", 0); put (p, "seq", 1); put (p, "seqpat", (float) i); p.prepareToPlay (fs, 256); const auto b = play (p, h, { { 0, 15.9, 60, 1 } }, 18, fs); printf ("pattern %d  rms %.1f dB peak %.1f\n", i + 1, juce::Decibels::gainToDecibels (rms (b, fs)), juce::Decibels::gainToDecibels (b.getMagnitude (0, b.getNumSamples()))); save (dir.getChildFile ("seq_" + juce::String (i + 1) + ".wav"), b, fs); }
        return 0;
    }
    int bad = 0; auto check = [&bad] (bool ok, const char* what) { printf ("%s  %s\n", ok ? "ok  " : "FAIL", what); if (! ok) ++bad; };
    {
        SixProcessor p; Host h; h.on = false; p.setPlayHead (&h); p.prepareToPlay (fs, 256); put (p, "voices", 0); auto quiet = [&] { return play (p, h, {}, 6.0, fs); };
        auto a = play (p, h, { { 0, 1, 69, 1.0f } }, 2.0, fs); check (rms (a, fs) > 0.01, "a key sounds"); check (quiet().getMagnitude (0, (int) (3 * fs), (int) (0.2 * fs)) < 1.0e-5f, "and ends in silence");
        play (p, h, { { 0, 9, 40, 1 }, { 0, 9, 45, 1 }, { 0, 9, 50, 1 }, { 0, 9, 55, 1 }, { 0, 9, 59, 1 }, { 0, 9, 64, 1 }, { 0.5, 9, 69, 1 } }, 1.0, fs); int on = 0; for (auto& l : p.lamps) on += l.load() > 0.05f; check (on == 6, "seven keys, six voices");
        p.reset(); p.prepareToPlay (fs, 256); put (p, "unison", 3); play (p, h, { { 0, 9, 57, 1 } }, 1.0, fs); on = 0; for (auto& l : p.lamps) on += l.load() > 0.05f; check (on == 6, "unison takes all six"); put (p, "unison", 0);
        p.prepareToPlay (fs, 256); put (p, "voices", 1); { Phrase n; for (int k = 0; k < 14; ++k) n.push_back ({ 0.05 * k, 9, 40 + 3 * k, 1 }); play (p, h, n, 2.0, fs); on = 0; for (auto& l : p.lamps) on += l.load() > 0.05f; check (on == 12, "and twelve with both sixes"); put (p, "voices", 0); play (p, h, {}, 4.0, fs); on = 0; for (auto& l : p.lamps) on += l.load() > 0.05f; check (on <= 6, "back to six"); }
        p.prepareToPlay (fs, 256); put (p, "arp", 1); put (p, "hold", 1); auto r = play (p, h, { { 0, 0.5, 57, 1 }, { 0, 0.5, 64, 1 } }, 8.0, fs); check (r.getMagnitude (0, r.getNumSamples() - (int) fs, (int) fs) > 0.01f, "HOLD keeps the arpeggio"); put (p, "hold", 0); quiet(); check (quiet().getMagnitude (0, 0, (int) fs) < 1.0e-4f, "and lets it go");
        put (p, "arp", 0); put (p, "cutoff", 3.3f); juce::MemoryBlock mb; p.row.move (0, 5); const auto order = p.row.orderText(); p.getStateInformation (mb); p.setCurrentProgram (5); p.setStateInformation (mb.getData(), (int) mb.getSize());
        check (std::abs (p.apvts.getRawParameterValue ("cutoff")->load() - 3.3f) < 0.02f && p.row.orderText() == order, "the session keeps knobs and order");
        {
            SixProcessor q; Host g; g.on = false; q.setPlayHead (&g); q.prepareToPlay (fs, 256); put (q, "seq", 1); put (q, "release", 0); seq::Pattern a; a.length = 4; a.put ({ 60, 0, 2, 100 }); a.put ({ 64, 0, 1, 100 }); q.setPattern (0, a); check (seq::Pattern::fromText (a.toText()) == a, "a pattern comes back from its text");
            const auto last = [&fs] (const juce::AudioBuffer<float>& b) { return b.getMagnitude (0, b.getNumSamples() - (int) (0.1 * fs), (int) (0.1 * fs)); };
            check (last (play (q, g, {}, 2, fs)) < 1e-5f, "the sequencer waits for a key"); check (rms (play (q, g, { { 0, 7.5, 60, 1 } }, 7, fs), fs) > 0.01, "and plays with it"); play (q, g, {}, 3, fs); check (last (play (q, g, {}, 2, fs)) < 1e-4f, "and stops with it");
            put (q, "seqmode", 1); g.on = true; g.ppq = 0; check (rms (play (q, g, {}, 4, fs), fs) > 0.01, "WITH HOST it runs with the host"); g.on = false; play (q, g, {}, 3, fs); check (last (play (q, g, {}, 1, fs)) < 1e-4f, "and stops with it"); put (q, "seqrun", 1); check (rms (play (q, g, {}, 4, fs), fs) > 0.01, "RUN");
            put (q, "seqgate", 100); q.setPattern (1, a); check (q.importMidi (2, q.exportMidi (0)) && q.pattern (2).count == 2 && q.pattern (2).at (60, 1) >= 0, "out as MIDI and in again"); juce::MemoryBlock m2; q.getStateInformation (m2); SixProcessor w; w.setStateInformation (m2.getData(), (int) m2.getSize()); check (w.pattern (0) == a, "the session keeps the patterns");
            SeqEditor e (q); e.setSize (1160, 366); e.clear(); e.record (true); play (q, g, { { 0, 0.5, 60, 1 }, { 0.1, 0.5, 67, 1 }, { 1, 0.5, 62, 1 } }, 2, fs); e.refresh(); const auto z = q.pattern (0); check (z.count == 3 && z.at (67, 0) >= 0 && z.at (62, 1) >= 0 && e.cursor == 2, "REC writes a chord to a step"); e.tie(); check (q.pattern (0).at (62, 2) >= 0, "TIE"); e.record (false); e.undo(); check (q.pattern (0).at (62, 2) < 0, "UNDO");
        }
        p.compare.go (1); put (p, "cutoff", 9); p.compare.go (0); check (std::abs (p.apvts.getRawParameterValue ("cutoff")->load() - 3.3f) < 0.02f, "A / B");
        for (double rate : { 44100.0, 96000.0 }) for (int block : { 1, 64, 1024 }) { SixProcessor q; Host g; q.setPlayHead (&g); q.prepareToPlay (rate, block); q.setCurrentProgram (15); const auto x = play (q, g, chords (1, 0.9, 1, true), 4.0, rate, block); check (finite (x) && rms (x, rate) > 0.01, "other rates and blocks"); }
    }
    if (juce::SystemStats::getEnvironmentVariable ("CHECK", "").isNotEmpty()) return bad;
    const auto only = juce::SystemStats::getEnvironmentVariable ("ONLY", ""); SixProcessor names;
    for (int i = 0; i < names.getNumPrograms(); ++i)
    {
        const auto name = names.getProgramName (i); if (only.isNotEmpty() && ! name.containsIgnoreCase (only)) continue;
        SixProcessor p; Host h; p.setPlayHead (&h); p.setCurrentProgram (i); p.prepareToPlay (fs, 256);
        auto is = [&name] (std::initializer_list<const char*> l) { for (auto* q : l) if (name == q) return true; return false; }; const bool slow = is ({ "Slow Applause", "Second Balcony" });
        Phrase n = is ({ "Tight Shoes Funk" }) ? funk() : is ({ "Orchestra Pit Bass" }) ? bass() : is ({ "Fat Lady Sings", "Whistling Is Bad Luck" }) ? tune() : is ({ "Cloakroom Keys", "Glass Slipper" }) ? chords (2, 0.3, 0.9f, true) : is ({ "Stage Door Riot" }) ? chords (2, 0.8, 0.9f, false) : chords (slow ? 4 : 2, 0.97, 0.9f, true);
        if (is ({ "Harder You Hit" })) for (size_t k = 0; k < n.size(); ++k) n[k].vel = k < 5 || (k >= 10 && k < 15) ? 0.35f : 1.0f;
        if (is ({ "Nobody Home" })) n = { { 0, 7, 33, 0.9f }, { 0, 7, 40, 0.8f } };
        const auto t = std::chrono::steady_clock::now(); const auto b = play (p, h, n, slow ? 20.0 : 10.0, fs); const double took = std::chrono::duration<double> (std::chrono::steady_clock::now() - t).count();
        const double level = rms (b, fs); printf ("%2d %-24s rms %6.1f dB  peak %6.1f  limiter %5.1f  cpu %4.1f %%%s\n", i, name.toRawUTF8(), juce::Decibels::gainToDecibels (level), juce::Decibels::gainToDecibels (b.getMagnitude (0, b.getNumSamples())), p.limitGR.load(), 100.0 * took * fs / b.getNumSamples(), finite (b) ? "" : "  NOT FINITE");
        save (dir.getChildFile (juce::String (i).paddedLeft ('0', 2) + "_" + name.toLowerCase().replaceCharacter (' ', '_').removeCharacters ("'") + ".wav"), b, fs);
    }
    return bad;
}
