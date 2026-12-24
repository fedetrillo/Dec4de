// Offline render (CH1CL3): every preset with a pattern of the bank, plus checks of the sequencer; GUI=1 for the window.
// RenderAcidBox outDir            ONLY=text  BPM=125  PAT=n (0..15) for all  RAW=1 no presets, checks only
#include "../Source/acidbox/AcidProcessor.h"
#include "../Source/acidbox/AcidEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

struct Host : juce::AudioPlayHead
{
    double bpm = 125, ppq = 0; bool on = true;
    juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (on); return p; }
};
static void put (AcidProcessor& p, const char* id, float v) { auto* q = p.apvts.getParameter (id); jassert (q != nullptr); q->setValueNotifyingHost (q->convertTo0to1 (v)); }
static juce::AudioBuffer<float> play (AcidProcessor& p, Host& h, double seconds, double fs, int block = 256, std::function<void (int)> each = {})
{
    juce::AudioBuffer<float> out (2, (int) (seconds * fs)); juce::MidiBuffer mb;
    for (int s = 0; s < out.getNumSamples(); s += block)
    {
        const int n = juce::jmin (block, out.getNumSamples() - s); juce::AudioBuffer<float> io (2, n); io.clear(); mb.clear(); if (each) each (s);
        p.processBlock (io, mb); for (int c = 0; c < 2; ++c) out.copyFrom (c, s, io, c, 0, n); h.ppq += n / fs * h.bpm / 60.0;
    }
    return out;
}
static void save (const juce::File& f, const juce::AudioBuffer<float>& b, double fs)
{
    f.deleteFile(); juce::WavAudioFormat wav; std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (f), fs, 2, 24, {}, 0)); w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}
static bool finite (const juce::AudioBuffer<float>& b) { for (int c = 0; c < 2; ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }

// ---- the mouse on the screen with the pattern, and pictures of the window
static juce::MouseEvent mouse (juce::Component& c, juce::Point<float> p, juce::Point<float> from, bool moved)
{
    const auto t = juce::Time::getCurrentTime(); return { juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys::leftButtonModifier, 1.0f, 0, 0, 0, 0, &c, &c, t, from, t, 1, moved };
}
static void drag (StepEditor& e, juce::Point<float> a, juce::Point<float> b)
{
    e.mouseDown (mouse (e, a, a, false)); const bool far = a.getDistanceFrom (b) > 1; if (far) for (int i = 1; i <= 40; ++i) e.mouseDrag (mouse (e, a + (b - a) * ((float) i / 40.0f), a, true)); e.mouseUp (mouse (e, b, a, far));
}
static void window (const juce::File& dir, const std::function<void (bool, const char*)>& check, double fs)
{
    using S = acid::Step; AcidProcessor p; Host h; p.setPlayHead (&h); p.prepareToPlay (fs, 256); std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); auto& win = dynamic_cast<AcidEditor*> (ed.get())->view; auto& e = win.steps;
    auto step = [&p] (int i) { return p.pattern (0).steps[(size_t) i]; }; auto mid = [&e] (int s, int n) { return e.noteCell (s, n).getCentre(); }; auto lane = [&e] (int s, StepEditor::Row r) { return e.cell (s, r).getCentre(); }; auto click = [&e] (juce::Point<float> a) { drag (e, a, a); };
    e.clear(); click (mid (3, 7)); check (step (3).kind == S::play && step (3).note == 7, "a click writes a note"); click (mid (3, 7)); check (step (3).kind == S::rest, "another takes it away");
    drag (e, mid (0, 0), mid (3, 0)); check (step (0).kind == S::play && step (3).kind == S::play && step (4).kind == S::rest, "a drag draws several"); e.undo(); check (step (0).kind == S::rest, "and UNDO takes them all"); e.redo(); check (step (3).kind == S::play, "REDO");
    e.clear(); click (mid (4, 5)); { const auto r = e.noteCell (4, 5); drag (e, { r.getRight() - 3, r.getCentreY() }, mid (6, 5)); } check (step (5).kind == S::tie && step (6).kind == S::tie && step (7).kind == S::rest, "its right end makes it longer");
    click (lane (6, StepEditor::slide)); click (lane (5, StepEditor::accent)); check (step (6).slide && step (4).accent, "slide goes on its last step, accent on its first");
    drag (e, mid (4, 5), mid (9, 9)); check (step (4).kind == S::rest && step (9).note == 9 && step (9).accent && step (11).kind == S::tie && step (11).slide, "a drag moves it whole");
    { const auto r = e.noteCell (11, 9); drag (e, { r.getRight() - 3, r.getCentreY() }, mid (9, 9)); } check (step (10).kind == S::rest && step (9).slide, "and shorter");
    click (lane (9, StepEditor::octave)); check (step (9).octave == 1, "octave"); click (lane (9, StepEditor::hits)); check (step (9).hits == 2, "repeats"); click (lane (9, StepEditor::chance)); check (step (9).chance == 8, "chance, click"); { const auto a = lane (9, StepEditor::chance); drag (e, a, a.translated (0, 28)); } check (step (9).chance == 4, "chance, drag");
    e.shift (1, 0); check (step (10).note == 9, "a step later"); e.shift (0, 5); check (step (10).pitch() == 26 || step (10).pitch() == 21, "five semitones up only if it fits"); e.reverse(); check (step (5).kind == S::play, "reversed");
    drag (e, e.cell (15, StepEditor::ruler).getCentre(), e.cell (7, StepEditor::ruler).getCentre()); check (p.pattern (0).length == 8, "the ruler sets the length"); e.twice(); check (p.pattern (0).length == 16 && step (13).kind == S::play, "twice");
    const int was = p.row.getOrder()[0]; p.row.move (0, 7); check (p.row.getOrder()[7] == was, "a pedal changes place");
    auto shot = [&] (const char* name, float scale) { win.refresh(); const auto im = win.createComponentSnapshot (win.getLocalBounds(), true, scale); auto f = dir.getChildFile (name); f.deleteFile(); juce::FileOutputStream o (f); juce::PNGImageFormat().writeImageToStream (im, o); };
    p.row.setOrder ({ 0, 1, 2, 3, 4, 5, 6, 7 }); p.setCurrentProgram (18); put (p, "pattern", 0); auto a = acid::Pattern::parse (acid::factory()[0]); a.steps[11].chance = 6; a.steps[15].hits = 3; p.setPattern (0, a); play (p, h, 0.72, fs); shot ("gui.png", 2.0f);
    put (p, "pattern", 14); put (p, "wave", 1); play (p, h, 4, fs); shot ("gui_32.png", 1.0f); put (p, "mode", 0); shot ("gui_keys.png", 1.0f); put (p, "mode", 1); win.setAdvanced (true); play (p, h, 1, fs); shot ("gui_adv.png", 1.0f);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init; const double fs = 48000; juce::File dir (juce::File::getCurrentWorkingDirectory().getChildFile (argc > 1 ? argv[1] : ".")); dir.createDirectory();
    const double bpm = std::getenv ("BPM") ? std::atof (std::getenv ("BPM")) : 125.0; int bad = 0;
    auto check = [&bad] (bool ok, const char* what) { std::printf ("%-5s %s\n", ok ? "ok" : "FAIL", what); if (! ok) ++bad; };
    {   // ---- the pattern memory, the session and A / B
        AcidProcessor a; auto p = a.pattern (0); p.length = 40; p.steps[39] = { acid::Step::play, 12, -1, true, true, 4, 3 }; a.setPattern (0, p); put (a, "cutoff", 7);
        check (acid::Pattern::fromText (p.toText()).steps == p.steps, "a pattern comes back from its text");
        juce::MemoryBlock mb; a.getStateInformation (mb); AcidProcessor b; b.setStateInformation (mb.getData(), (int) mb.getSize()); check (b.pattern (0).steps == p.steps && b.pattern (0).length == 40, "and from the session");
        a.compare.go (1); a.randomise(); put (a, "cutoff", 2); const auto r = a.pattern (0); a.compare.go (0); check (a.pattern (0).steps == p.steps && std::abs (a.apvts.getRawParameterValue ("cutoff")->load() - 7) < 0.01f, "A keeps its pattern");
        a.compare.go (1); check (a.pattern (0).steps == r.steps, "B keeps its own"); check (a.exportMidi (0).getSize() > 100, "a pattern goes out as MIDI");
        AcidProcessor c; Host h; h.on = false; c.setPlayHead (&h); c.prepareToPlay (fs, 256); check (play (c, h, 0.5, fs).getMagnitude (0, 24000) < 1e-3f, "silent while nothing runs"); put (c, "run", 1); check (play (c, h, 1, fs).getMagnitude (0, 48000) > 0.05f, "RUN starts it by itself");
        put (c, "run", 0); play (c, h, 1, fs); check (play (c, h, 0.5, fs).getMagnitude (0, 24000) < 1e-3f, "and it stops");
        for (int block : { 32, 97, 512 }) { AcidProcessor d; Host g; g.bpm = bpm; d.setPlayHead (&g); d.prepareToPlay (fs, block); const auto x = play (d, g, 2, fs, block); std::printf ("      block %d: rms %.4f\n", block, x.getRMSLevel (0, 0, x.getNumSamples())); }
    }
    if (std::getenv ("GUI") != nullptr) { window (dir, check, fs); return bad; }
    if (std::getenv ("RAW") == nullptr)
    for (int i = 0; i < AcidProcessor().getNumPrograms(); ++i)
    {
        AcidProcessor p; const auto name = juce::String (i).paddedLeft ('0', 2) + "_" + p.getProgramName (i).toLowerCase().replaceCharacter (' ', '_');
        if (const char* only = std::getenv ("ONLY")) if (! name.contains (only)) continue;
        Host h; h.bpm = bpm; p.setPlayHead (&h); p.setCurrentProgram (i); put (p, "pattern", (float) (std::getenv ("PAT") ? std::atoi (std::getenv ("PAT")) : i % 16)); p.prepareToPlay (fs, 256);
        const double t0 = juce::Time::getMillisecondCounterHiRes(), len = 16 * 60.0 / bpm; const auto out = play (p, h, len, fs); const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        std::printf ("%-28s peak %.3f rms %6.1f dB finite %d cpu %.1f%%\n", name.toRawUTF8(), out.getMagnitude (0, out.getNumSamples()), juce::Decibels::gainToDecibels (out.getRMSLevel (0, 0, out.getNumSamples())), finite (out), ms / 10.0 / len);
        save (dir.getChildFile (name + ".wav"), out, fs);
    }
    return bad;
}
