#include "DrumEditor.h"
#include "DrumImg.h"

using namespace juce;

namespace
{
const Colour kGreen (0xffb9d63c), kLcd (0xff1c2708), kRed (0xffff3a22);
Image picture (const char* name) { int size = 0; auto* data = DrumImg::getNamedResource (name, size); return data != nullptr ? ImageCache::getFromMemory (data, size) : Image(); }
Font bold (float h) { return ui::Fonts::get().interBold (h); }
Rectangle<int> padAt (int k) { return { roundToInt (292 + 144.8 * (k % 6)), k < 6 ? 394 : 498, 132, 92 }; }
String letter (int k) { return String::charToString ((juce_wchar) ('A' + k)); }
}

// ------------------------------------------------------------------ the green screen
LcdField::LcdField (DrumProcessor& p, const String& w, const String& n, const String& tip) : proc (p), what (w), name (n) { setTooltip (tip); stepped = dynamic_cast<AudioParameterChoice*> (&param()) != nullptr || dynamic_cast<AudioParameterBool*> (&param()) != nullptr; setMouseCursor (stepped ? MouseCursor::PointingHandCursor : MouseCursor::UpDownResizeCursor); refresh(); }
RangedAudioParameter& LcdField::param() const { return *proc.apvts.getParameter (DrumProcessor::padId (proc.pad.load(), what)); }
void LcdField::refresh()
{
    auto t = param().getCurrentValueAsText().toUpperCase().replace (" DB", "").replace (" ST", ""); const bool f = asleep && asleep(); if (t != shown || f != faint) { shown = t; faint = f; repaint(); }
}
void LcdField::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f); const bool hot = isMouseOverOrDragging(); if (hot) { g.setColour (kLcd); g.fillRoundedRectangle (r, 3.0f); }
    const auto ink = hot ? Colour (0xffc6e04e) : kLcd.withAlpha (faint ? 0.38f : 1.0f); g.setColour (ink.withMultipliedAlpha (0.78f)); g.setFont (bold (9.5f)); g.drawText (name, r.withHeight (14), Justification::centred, false);
    g.setColour (ink); g.setFont (bold (15.0f)); g.drawText (shown, r.withTrimmedTop (12), Justification::centred, false);
}
void LcdField::mouseDown (const MouseEvent&) { moved = false; start = param().getValue(); if (! stepped) param().beginChangeGesture(); }
void LcdField::mouseDrag (const MouseEvent& e) { if (stepped || (! moved && e.getDistanceFromDragStart() < 3)) return; moved = true; param().setValueNotifyingHost (jlimit (0.0f, 1.0f, start + (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / (e.mods.isShiftDown() ? 1200.0f : 240.0f))); refresh(); }
void LcdField::mouseUp (const MouseEvent& e)
{
    if (! stepped) { param().endChangeGesture(); return; } if (! e.mouseWasClicked()) return; auto* q = &param(); auto pick = [q] (float v) { q->beginChangeGesture(); q->setValueNotifyingHost (v); q->endChangeGesture(); };
    if (auto* c = dynamic_cast<AudioParameterChoice*> (q))
    {
        PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); for (int i = 0; i < c->choices.size(); ++i) m.addItem (i + 1, c->choices[i], true, i == c->getIndex());
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (getTopLevelComponent()), [safe = SafePointer<LcdField> (this), c, pick] (int r) { if (safe && r > 0) { pick (c->convertTo0to1 ((float) r - 1)); safe->refresh(); } });
    }
    else { pick (q->getValue() > 0.5f ? 0.0f : 1.0f); refresh(); }
}
void LcdField::mouseDoubleClick (const MouseEvent&) { if (stepped) return; auto& q = param(); q.beginChangeGesture(); q.setValueNotifyingHost (q.getDefaultValue()); q.endChangeGesture(); refresh(); }

// ---- SYNTH
namespace
{
using Recipe = decade::DrumRecipe;
const std::pair<const char*, const char*> kSynthKnobs[] { { "SHAPE", "What the tone is made of. TWIN: the two notes of a drum head. METAL: six squares out of tune, for hats and cymbals" }, { "TONE", "The pitch it falls to" }, { "DROP", "How far above it starts, in semitones. Below zero, it rises" }, { "FALL", "How long it takes to fall" }, { "BODY", "How long the tone lasts" }, { "DRIVE", "It squeezes and dirties all of it" },
    { "FM", "Another tone that bends this one: bells, iron, dirt. The harder the hit, the more" }, { "RATIO", "The pitch of that other tone, in times of this one" }, { "NOISE", "From only tone to only noise" }, { "COLOUR", "To the left the noise gets dark, to the right thin" }, { "TAIL", "How long the noise lasts" }, { "CLICK", "The knock at the start. The harder the hit, the more" } };
}
SynthField::SynthField (DrumProcessor& p, int w, int k) : proc (p), part (w), knob (k) { setTooltip (kSynthKnobs[k].second); setMouseCursor (k == Recipe::shape ? MouseCursor::PointingHandCursor : MouseCursor::UpDownResizeCursor); }
int SynthField::now() const { return drum::recipeOf (proc.waveKey (proc.pad.load(), part)).v[(size_t) knob]; }
String SynthField::textOf (int k, int v)
{
    static const char* const shapes[] { "SINE", "TRI", "SAW", "SQR", "TWIN", "METAL" };
    switch (k)
    {
        case Recipe::shape: return shapes[jlimit (0, 5, v)];
        case Recipe::tone: { const double hz = Recipe::hertz (v); return hz < 1000 ? String (roundToInt (hz)) : String (hz / 1000, 1) + "K"; }
        case Recipe::drop: return (v > 0 ? "+" : "") + String (v);
        case Recipe::ratio: { const double q = Recipe::ratioOf (v); return "x" + String (q, std::abs (q - std::round (q)) < 0.01 ? 0 : 1); }
        case Recipe::colour: return v == 50 ? String ("FULL") : (v < 50 ? "LP" : "HP") + String (2 * std::abs (v - 50));
        default: return String (0.1 * v, 1);
    }
}
void SynthField::refresh() { const auto key = proc.waveKey (proc.pad.load(), part); setVisible (drum::isSynth (key)); if (! isVisible()) return; if (auto t = textOf (knob, now()); t != shown) { shown = t; repaint(); } }
void SynthField::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const bool hot = isMouseOverOrDragging(); if (hot) { g.setColour (kLcd); g.fillRoundedRectangle (r, 3.0f); }
    const auto ink = hot ? Colour (0xffc6e04e) : kLcd; g.setColour (ink.withMultipliedAlpha (0.78f)); g.setFont (bold (9.0f)); g.drawText (kSynthKnobs[knob].first, r.withHeight (13), Justification::centred, false); g.setColour (ink); g.setFont (bold (13.5f)); g.drawText (shown, r.withTrimmedTop (12), Justification::centred, false);
}
void SynthField::set (int v, bool sounds)
{
    const int k = proc.pad.load(); const auto key = proc.waveKey (k, part); if (! drum::isSynth (key)) return; auto r = drum::recipeOf (key); v = jlimit (Recipe::least (knob), Recipe::most (knob), v); if (r.v[(size_t) knob] == v) return;
    r.v[(size_t) knob] = v; proc.setWave (k, part, drum::synthKey (drum::Library::nameOf (key), r)); if (sounds && ! proc.running.load()) proc.tap (k, 0.8f); refresh();
}
void SynthField::mouseDown (const MouseEvent&) { start = now(); moved = false; }
void SynthField::mouseDrag (const MouseEvent& e) { if (knob == Recipe::shape || (! moved && e.getDistanceFromDragStart() < 3)) return; moved = true; const int span = Recipe::most (knob) - Recipe::least (knob); set (start + roundToInt ((e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) * span / (e.mods.isShiftDown() ? 900.0 : 200.0)), false); }
void SynthField::mouseUp (const MouseEvent& e)
{
    if (moved) { if (! proc.running.load()) proc.tap (proc.pad.load(), 0.8f); return; } if (knob != Recipe::shape || ! e.mouseWasClicked()) return;
    PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); static const char* const names[] { "Sine", "Triangle", "Saw", "Square", "Twin", "Metal" }; for (int i = 0; i < 6; ++i) m.addItem (i + 1, names[i], true, i == now());
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (getTopLevelComponent()), [safe = SafePointer<SynthField> (this)] (int r) { if (safe && r > 0) safe->set (r - 1, true); });
}
void SynthField::mouseDoubleClick (const MouseEvent&) { if (knob == Recipe::shape) return; const auto* m = drum::modelOf (proc.waveKey (proc.pad.load(), part)); set (m != nullptr ? m->recipe.v[(size_t) knob] : Recipe().v[(size_t) knob], true); }

DrumLcd::DrumLcd (DrumProcessor& p) : proc (p)
{
    for (int w = 0; w < 2; ++w) for (int i = 0; i < Recipe::kKnobs; ++i) { auto* f = synth.add (new SynthField (proc, w, i)); f->setBounds (column (w).getX() + 2 + 50 * (i % 6), column (w).getY() + 96 + 35 * (i / 6), 50, 33); addChildComponent (f); }
    auto add = [this] (Rectangle<int> r, const String& what, const String& name, const String& tip) -> LcdField& { auto* f = fields.add (new LcdField (proc, what, name, tip)); f->setBounds (r); addAndMakeVisible (f); return *f; };
    const std::tuple<const char*, const char*, const char*> items[] { { "level", "LEVEL", "How loud this wave is" }, { "tune", "PITCH", "In semitones; Shift for fine" }, { "decay", "DECAY", "How long it lasts. At 10, all of it" }, { "pan", "PAN", "Left or right" }, { "reverse", "REVERSE", "From its end to its beginning" },
        { "filter", "FILTER", "Low pass or high pass, 12 or 24 dB per octave" }, { "cutoff", "CUTOFF", "Where the filter cuts" }, { "reso", "RESON", "Resonance" }, { "env", "ENV", "How far each hit opens the filter, or shuts it" }, { "rate", "RATE", "How fast the filter comes back: at 0 it stays there" } };
    for (int w = 0; w < 2; ++w) for (int i = 0; i < 10; ++i)
    {
        const auto c = column (w); const String x = w == 0 ? "a_" : "b_"; auto& f = add ({ c.getX() + 61 * (i % 5), c.getY() + 172 + 38 * (i / 5), 60, 34 }, x + std::get<0> (items[i]), std::get<1> (items[i]), std::get<2> (items[i]));
        f.asleep = [this, w, i, x] { return proc.waveKey (proc.pad.load(), w).isEmpty() || (i == 4 && drum::isSynth (proc.waveKey (proc.pad.load(), w))) || (i > 5 && proc.apvts.getRawParameterValue (DrumProcessor::padId (proc.pad.load(), x + "filter"))->load() < 0.5f); };
    }
    const std::tuple<const char*, const char*, const char*> own[] { { "level", "LEVEL", "How loud the pad is" }, { "out", "OUTPUT", "Its own output in the DAW, or the mix" }, { "fx", "PEDALS", "How much of it goes through the row of pedals" }, { "poly", "POLY", "Its hits sound over one another, or each cuts the one before" }, { "group", "GROUP", "Pads of the same group cut each other: a closed hat and an open one" }, { "penv", "PITCH ENV", "The pitch starts higher, or lower, and comes back" }, { "prate", "RATE", "How fast the pitch comes back" },
        { "slev", "> LEVEL", "How much louder a hard hit is" }, { "stune", "> PITCH", "How much higher a hard hit is" }, { "sdec", "> DECAY", "How much longer a hard hit is" }, { "scut", "> FILTER", "How much a hard hit opens the filter" } };
    const Rectangle<int> at[] { { 0, 0, 66, 34 }, { 68, 0, 66, 34 }, { 136, 0, 66, 34 }, { 0, 37, 66, 34 }, { 68, 37, 66, 34 }, { 0, 98, 100, 34 }, { 102, 98, 100, 34 }, { 0, 158, 100, 34 }, { 102, 158, 100, 34 }, { 0, 195, 100, 34 }, { 102, 195, 100, 34 } };
    for (int i = 0; i < 11; ++i) add (at[i].translated (646, 50), std::get<0> (own[i]), std::get<1> (own[i]), std::get<2> (own[i]));
    fields[20 + 2]->asleep = [this] { return proc.wholeKit(); };
    fields[25 + 1]->asleep = [this] { return std::abs (proc.apvts.getRawParameterValue (DrumProcessor::padId (proc.pad.load(), "penv"))->load()) < 0.05f; };
}
void DrumLcd::refresh()
{
    for (auto* f : fields) f->refresh(); for (auto* f : synth) f->refresh(); String s; const int k = proc.pad.load(); for (auto* id : { "a_decay", "b_decay", "a_reverse", "b_reverse", "a_level", "b_level", "a_filter", "b_filter", "a_cutoff", "b_cutoff", "a_reso", "b_reso" }) s << proc.apvts.getRawParameterValue (DrumProcessor::padId (k, id))->load() << ' ';
    s << (int) proc.apvts.getRawParameterValue ("target")->load() << (Time::getMillisecondCounter() < noteUntil ? 1 : 0); const int v = proc.soundVersion.load(); if (k != shownPad || v != shownSound || s != shape) { shownPad = k; shownSound = v; shape = s; repaint(); }
}
// of a wave's header: 0 back, 1 its name, 2 on; 10 more for the second
int DrumLcd::hotAt (Point<int> p) const { const int w = partAt (p); if (w < 0) return -1; const auto q = p - column (w).getPosition(); if (q.y > 24) return q.y < (drum::isSynth (proc.waveKey (proc.pad.load(), w)) ? 94 : 168) ? 10 * w + 1 : -1; return 10 * w + (q.x < 26 ? 0 : q.x > column (w).getWidth() - 26 ? 2 : 1); }
void DrumLcd::mouseMove (const MouseEvent& e) { const int h = hotAt (e.getPosition()); if (std::exchange (over, h) != h) repaint(); setMouseCursor (h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); setTooltip (h < 0 ? "" : h % 10 == 1 ? "Click for every sound, or drop a file here" : "The one next to it, in its folder"); }
void DrumLcd::mouseDown (const MouseEvent& e) { const int h = hotAt (e.getPosition()); if (h < 0) return; if (h % 10 == 1) waveMenu (h / 10); else step (h / 10, h % 10 - 1); }
void DrumLcd::step (int w, int by)
{
    const int k = proc.pad.load(); const auto now = proc.waveKey (k, w); StringArray list; int at = 0;
    if (now.isEmpty() || now.startsWithChar ('@')) { for (auto& b : drum::builtins()) list.add ("@" + String (b.name)); at = now.isEmpty() ? (by > 0 ? -1 : 0) : list.indexOf (now); }
    else if (drum::isSynth (now)) { for (auto& m : drum::models()) list.add (drum::synthKey (m.name, m.recipe)); const auto* m = drum::modelOf (now); at = m != nullptr ? (int) (m - drum::models().data()) : 0; }
    else { const auto dir = now.upToLastOccurrenceOf ("/", true, false); for (auto& f : proc.library.files()) if (f.path.upToLastOccurrenceOf ("/", true, false) == dir) list.add (f.path); at = list.indexOf (now); }
    if (list.isEmpty()) return; proc.setWave (k, w, list[(at + by + list.size()) % list.size()]); if (! proc.running.load()) proc.tap (k, 0.8f); refresh();
}
void DrumLcd::waveMenu (int w)
{
    const int k = proc.pad.load(); const auto now = proc.waveKey (k, w); auto keys = std::make_shared<StringArray>(); PopupMenu m, own; m.setLookAndFeel (&getLookAndFeel()); auto item = [&] (PopupMenu& to, const String& key, const String& name) { keys->add (key); to.addItem (100 + keys->size() - 1, name, true, key == now); };
    m.addItem (1, "Nothing", now.isNotEmpty()); m.addItem (2, "Open a file..."); m.addSeparator();
    std::map<String, PopupMenu> dirs; std::vector<String> order; for (auto& f : proc.library.files()) { const auto dir = f.path.upToLastOccurrenceOf ("/", false, false); if (dirs.find (dir) == dirs.end()) order.push_back (dir); auto& d = dirs[dir]; if (d.getNumItems() < 500) item (d, f.path, proc.library.labelOf (f.path) + (proc.library.labelOf (f.path) != drum::Library::nameOf (f.path) ? "   (" + drum::Library::nameOf (f.path) + ")" : String())); }
    if (order.empty()) m.addItem (3, "Your folder of sounds..."); else { m.addSectionHeader (proc.library.folder().getFileName()); for (auto& d : order) m.addSubMenu (d.isEmpty() ? proc.library.folder().getFileName() : d, dirs[d]); }
    { m.addSectionHeader ("SYNTH"); StringArray gs; for (auto& b : drum::models()) gs.addIfNotAlreadyThere (b.group); for (auto& gr : gs) { PopupMenu s; for (auto& b : drum::models()) if (gr == b.group) { keys->add (drum::synthKey (b.name, b.recipe)); s.addItem (100 + keys->size() - 1, b.name, true, drum::isSynth (now) && drum::Library::nameOf (now) == b.name); } m.addSubMenu (gr, s); } }
    m.addSectionHeader ("MADE BY TR31NT4"); StringArray groups; for (auto& b : drum::builtins()) groups.addIfNotAlreadyThere (b.group); for (auto& gr : groups) { PopupMenu s; for (auto& b : drum::builtins()) if (gr == b.group) item (s, "@" + String (b.name), b.name); m.addSubMenu (gr, s); }
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (column (w).withHeight (24))).withParentComponent (getTopLevelComponent()), [safe = SafePointer<DrumLcd> (this), keys, k, w] (int r)
    {
        if (! safe || r <= 0) return; auto& self = *safe;
        if (r == 3) { if (self.chooseFolder) self.chooseFolder(); return; }
        if (r == 2) { self.chooser = std::make_unique<FileChooser> ("A sound", self.proc.library.folder(), "*.wav;*.aif;*.aiff;*.flac"); self.chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe, k, w] (const FileChooser& c) { if (safe && c.getResult().existsAsFile()) { safe->proc.setWave (k, w, safe->proc.library.keyFor (c.getResult())); safe->proc.tap (k, 0.8f); safe->refresh(); } }); return; }
        self.proc.setWave (k, w, r == 1 ? String() : (*keys)[r - 100]); if (r > 1 && ! self.proc.running.load()) self.proc.tap (k, 0.8f); self.refresh();
    });
}
void DrumLcd::paint (Graphics& g)
{
    const int k = proc.pad.load(); const auto light = Colour (0xffc6e04e); auto val = [&] (const String& id) { return proc.apvts.getRawParameterValue (DrumProcessor::padId (k, id))->load(); };
    g.setColour (kLcd); g.fillRect (12, 6, 832, 20); g.setColour (light); g.setFont (bold (14.0f)); g.drawText ("PAD " + letter (k) + "   " + drum::kPadNames[k], 20, 6, 300, 20, Justification::centredLeft, false); g.drawText (Time::getMillisecondCounter() < noteUntil ? note : proc.kitName(), 330, 6, 506, 20, Justification::centredRight, true);
    for (int w = 0; w < 2; ++w)
    {
        const auto c = column (w); const auto wave = proc.wave (k, w); const auto key = proc.waveKey (k, w); const String x = w == 0 ? "a_" : "b_"; g.setColour (kLcd.withAlpha (0.45f)); g.drawRect (c.withTrimmedBottom (4), 1);
        const auto head = c.withHeight (24); if (over >= 0 && over / 10 == w) { const int h = over % 10; g.setColour (kLcd.withAlpha (0.18f)); g.fillRect (h == 0 ? head.withWidth (26) : h == 2 ? head.withTrimmedLeft (head.getWidth() - 26) : head.reduced (26, 0)); }
        g.setColour (kLcd); for (int d : { -1, 1 }) { const float ax = d < 0 ? (float) head.getX() + 13 : (float) head.getRight() - 13, ay = (float) head.getCentreY(); Path t; t.addTriangle (ax + 4.0f * (float) d, ay, ax - 3.0f * (float) d, ay - 5, ax - 3.0f * (float) d, ay + 5); g.fillPath (t); }
        g.setFont (bold (15.0f)); const bool made = drum::isSynth (key); g.drawText ((wave != nullptr ? String (made ? "SYNTH: " : "") + proc.library.labelOf (key) : key.isEmpty() ? String ("WAVE ") + String (w + 1) + ": NOTHING" : "MISSING: " + drum::Library::nameOf (key)).toUpperCase(), head.reduced (28, 0), Justification::centred, true);
        const auto plot = c.withTrimmedTop (26).withHeight (made ? 68 : 92).reduced (8, 2).toFloat(); g.setColour (kLcd.withAlpha (0.25f)); g.fillRect (plot.withY (plot.getCentreY()).withHeight (1));
        const auto low = c.withTrimmedTop (122).withHeight (44).reduced (8, 0).toFloat();
        if (wave != nullptr && wave->length() > 1)
        {
            // the wave as it sounds: its level, its end, backwards or not
            const int px = (int) plot.getWidth(), n = wave->loops ? wave->length() * 6 : wave->length(); const double seconds = wave->loops ? 0.6 : n / wave->rate; const float dec = val (x + "decay") * 0.1f, lev = val (x + "level") / 10.0f; const bool rev = val (x + "reverse") > 0.5f; const double tau = decade::DrumVoice::decaySeconds (dec) / 2.3; Path body; std::vector<float> lo;
            for (int i = 0; i < px; ++i)
            {
                const double t = seconds * i / px, e = (dec >= 0.995f && ! wave->loops ? 1.0 : std::exp (-t / tau)) * lev; float a = 0, b = 0; const int from = (int) ((int64) n * i / px), to = jmax (from + 1, (int) ((int64) n * (i + 1) / px));
                for (int j = from; j < to; j += jmax (1, (to - from) / 48)) for (int ch = 0; ch < wave->channels(); ++ch) { const float v = wave->data.getSample (ch, rev ? wave->length() - 1 - j % wave->length() : j % wave->length()); a = jmin (a, v); b = jmax (b, v); }
                const float half = plot.getHeight() * 0.5f, yb = plot.getCentreY() - (float) e * b * half - 0.5f; lo.push_back (plot.getCentreY() - (float) e * a * half + 0.5f); if (i == 0) body.startNewSubPath (plot.getX(), yb); else body.lineTo (plot.getX() + (float) i, yb);
            }
            for (int i = px; --i >= 0;) body.lineTo (plot.getX() + (float) i, lo[(size_t) i]); body.closeSubPath(); g.setColour (kLcd); g.fillPath (body);
            if (made) continue;      // its own settings take that place
            // what the filter lets through
            const int type = (int) val (x + "filter"); const double fc = decade::DrumVoice::cutoffHz (val (x + "cutoff") * 0.1), q = 1.0 / ((type == 2 || type == 4 ? 1.35 : 1.41421) * std::pow (0.045, val (x + "reso") * 0.1)); Path f;
            for (int i = 0; i < (int) low.getWidth(); ++i)
            {
                const double hz = 30.0 * std::pow (2.0, 9.4 * i / low.getWidth()), r = hz / fc; auto part = [&] (double qq) { const double den = std::sqrt ((1 - r * r) * (1 - r * r) + r * r / (qq * qq)); return (type >= 3 ? r * r : 1.0) / jmax (1.0e-6, den); }; const double gain = type == 0 ? 1.0 : part (q) * (type == 2 || type == 4 ? part (0.7071) : 1.0);
                const float y = jlimit (low.getY() + 1, low.getBottom(), low.getY() + low.getHeight() * (float) (0.45 - 20.0 * std::log10 (jmax (1.0e-6, gain)) / 60.0)); if (i == 0) f.startNewSubPath (low.getX(), y); else f.lineTo (low.getX() + (float) i, y);
            }
            g.setColour (kLcd.withAlpha (type == 0 ? 0.35f : 1.0f)); g.strokePath (f, PathStrokeType (2.0f)); auto fill = f; fill.lineTo (low.getRight() - 1, low.getBottom()); fill.lineTo (low.getX(), low.getBottom()); fill.closeSubPath(); g.setColour (kLcd.withAlpha (type == 0 ? 0.06f : 0.16f)); g.fillPath (fill);
        }
        else { g.setColour (kLcd.withAlpha (0.55f)); g.setFont (bold (12.0f)); g.drawText ("CLICK FOR THE LIST, OR DROP A FILE HERE", plot, Justification::centred, false); }
    }
    g.setColour (kLcd); g.setFont (bold (10.0f)); for (auto [y, t] : { std::pair { 34, "THE WHOLE PAD" }, std::pair { 130, "PITCH ENVELOPE" }, std::pair { 190, "HOW HARD YOU HIT IT" } }) { g.drawText (t, 648, y, 200, 14, Justification::centredLeft, false); g.fillRect (648 + 6 + (int) GlyphArrangement::getStringWidth (bold (10.0f), t), y + 7, 196 - 6 - (int) GlyphArrangement::getStringWidth (bold (10.0f), t), 1); }
}

// ------------------------------------------------------------------ pieces of the front
DrumWindow::Wheel::Wheel (DrumWindow& o) : w (o), film (picture ("wheel_jpg")) { setTooltip ("It bends the chosen pad while you hold it, and springs back. With RECORD on, each hit keeps what it was given. The pitch wheel of your keyboard does the same"); setMouseCursor (MouseCursor::UpDownResizeCursor); }
void DrumWindow::Wheel::paint (Graphics& g) { const int f = film.getWidth() / 21; shown = jlimit (0, 20, roundToInt (10 + 10 * w.proc.apvts.getRawParameterValue ("wheel")->load())); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (film.getClippedImage ({ shown * f, 0, f, film.getHeight() }), getLocalBounds().toFloat()); }
void DrumWindow::Wheel::mouseDown (const MouseEvent&) { w.proc.wheelHeld = true; w.par ("wheel").beginChangeGesture(); if (w.proc.pRecOn()) w.grid.remember(); }
void DrumWindow::Wheel::mouseDrag (const MouseEvent& e) { auto& q = w.par ("wheel"); q.setValueNotifyingHost (q.convertTo0to1 (jlimit (-1.0f, 1.0f, (float) -e.getDistanceFromDragStartY() / 90.0f))); repaint(); }
void DrumWindow::Wheel::mouseUp (const MouseEvent&) { auto& q = w.par ("wheel"); q.setValueNotifyingHost (q.convertTo0to1 (0)); q.endChangeGesture(); w.proc.wheelHeld = false; repaint(); }

DrumWindow::Fader::Fader (RangedAudioParameter& p, Image c, bool v, bool f) : param (p), cap (std::move (c)), vertical (v), flipped (f) { setMouseCursor (v ? MouseCursor::UpDownResizeCursor : MouseCursor::LeftRightResizeCursor); }
void DrumWindow::Fader::paint (Graphics& g)
{
    const int w = cap.getWidth() / 2, h = cap.getHeight() / 2; const float v = flipped ? 1 - param.getValue() : param.getValue(); g.setImageResamplingQuality (Graphics::highResamplingQuality);
const auto r = vertical ? Rectangle<float> (0.5f * (float) (getWidth() - w), v * (float) (getHeight() - h), (float) w, (float) h) : Rectangle<float> (v * (float) (getWidth() - w), 0.5f * (float) (getHeight() - h), (float) w, (float) h);
    const auto body = vertical ? r.withTrimmedLeft (3.2f).withTrimmedRight (3.2f).withTrimmedTop (5.0f).withTrimmedBottom (5.2f) : r.withTrimmedLeft (5.2f).withTrimmedRight (5.2f).withTrimmedTop (2.2f).withTrimmedBottom (3.4f);      // only the cap: the metal around it is not the same all along the slot
    for (int i = 3; i > 0; --i) { g.setColour (Colours::black.withAlpha (0.13f)); g.fillRoundedRectangle (body.translated (0, 1.0f).expanded (0.6f * (float) i), 3.0f); }
    Path p; p.addRoundedRectangle (body, 2.6f); g.reduceClipRegion (p); g.setOpacity (1.0f); g.drawImage (cap, r);
}
void DrumWindow::Fader::mouseDown (const MouseEvent& e) { param.beginChangeGesture(); mouseDrag (e); }
void DrumWindow::Fader::mouseDrag (const MouseEvent& e) { const float half = (float) (vertical ? cap.getHeight() : cap.getWidth()) / 4.0f, v = jlimit (0.0f, 1.0f, ((vertical ? e.position.y : e.position.x) - half) / ((float) (vertical ? getHeight() : getWidth()) - 2 * half)); param.setValueNotifyingHost (param.convertTo0to1 (param.convertFrom0to1 (flipped ? 1 - v : v))); refresh(); if (auto* w = findParentComponentOfClass<DrumWindow>()) w->lcd.say (param.getName (30).toUpperCase() + ": " + text()); }
void DrumWindow::Fader::mouseUp (const MouseEvent&) { param.endChangeGesture(); }
void DrumWindow::Fader::mouseDoubleClick (const MouseEvent&) { param.beginChangeGesture(); param.setValueNotifyingHost (param.getDefaultValue()); param.endChangeGesture(); refresh(); }
String DrumWindow::Fader::text() const { return param.getCurrentValueAsText().toUpperCase(); }

void DrumWindow::Key::paint (Graphics& g) { const auto r = getLocalBounds().toFloat(); if (isMouseButtonDown()) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r, 5.0f); } else if (isMouseOver()) { g.setColour (Colours::white.withAlpha (0.10f)); g.fillRoundedRectangle (r, 5.0f); } }
void DrumWindow::Soft::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f); const bool down = isMouseButtonDown(), hover = isMouseOver(), on = lit && lit(); const auto main = amber ? Colour (0xfff0a030) : kGreen;
    if (big || on) { g.setColour (down ? main.darker (0.3f) : hover ? main.brighter (0.2f) : main); g.fillRoundedRectangle (r, big ? 6.0f : 4.0f); g.setColour (Colour (0xff141a05)); }
    else { g.setColour (down ? kGreen : hover ? Colour (0xff47551a) : Colour (0xff1a1c16)); g.fillRoundedRectangle (r, 4.0f); g.setColour (Colour (0xff6f7f31)); g.drawRoundedRectangle (r, 4.0f, 1.0f); g.setColour (Colours::white); }
    if (const int s = state ? state() : 0; s > 0) { g.setColour (Colours::white.withAlpha (s == 2 ? 0.85f : 0.25f)); g.fillRoundedRectangle (r, 6.0f); g.setColour (Colour (0xff141a05)); }      // it comes, or it sounds
    if (text == "<" || text == ">") { Path p; p.addTriangle (-3.5f, -4.5f, 4.5f, 0.0f, -3.5f, 4.5f); g.fillPath (p, AffineTransform::rotation (text == ">" ? 0.0f : MathConstants<float>::pi).translated (r.getCentre())); return; }
    g.setFont (big ? ui::Fonts::get().anton (r.getHeight() < 40 ? 20.0f : 24.0f) : bold (11.5f)); g.drawText (text, r, Justification::centred, false);
}
// ---- who goes through the pedals
DrumWindow::Targets::Targets (DrumWindow& o) : w (o) { setMouseCursor (MouseCursor::PointingHandCursor); }
Rectangle<float> DrumWindow::Targets::cell (int k) const { return k < 0 ? Rectangle<float> (104, 5, 112, 24) : Rectangle<float> (226.0f + 99.8f * (float) k, 5, 95, 24); }
int DrumWindow::Targets::at (Point<int> p) const { for (int k = -1; k < drum::kPads; ++k) if (cell (k).contains (p.toFloat())) return k; return -2; }
void DrumWindow::Targets::mouseMove (const MouseEvent& e) { if (const int k = at (e.getPosition()); k != hot) { hot = k; repaint(); } }
void DrumWindow::Targets::mouseDown (const MouseEvent& e) { const int k = at (e.getPosition()); if (k == -1) w.proc.pedalsOnAll(); else if (k >= 0) { w.proc.pedalsOn (k); w.proc.pad = k; } w.refresh(); }
String DrumWindow::Targets::getTooltip() { return hot == -1 ? "Everything in the mix goes through the pedals. Pads with their own output stay out" : hot >= 0 ? "Only the pads you light go through the pedals, and by their own output if they have one. How much of each: PEDALS, on the green screen" : String(); }
void DrumWindow::Targets::refresh() { String t; t << (int) w.proc.wholeKit(); for (int k = 0; k < drum::kPads; ++k) t << "," << w.value (DrumProcessor::padId (k, "fx")); if (t != shown) { shown = t; repaint(); } }
void DrumWindow::Targets::paint (Graphics& g)
{
    g.setColour (Colour (0xff9aa08c)); g.setFont (bold (11.0f)); g.drawText ("PEDALS ON", 12, 0, 90, getHeight(), Justification::centredLeft, false); const bool all = w.proc.wholeKit();
    for (int k = -1; k < drum::kPads; ++k)
    {
        const auto r = cell (k); const float much = k < 0 ? (all ? 1.0f : 0.0f) : all ? 0.0f : 0.1f * w.proc.apvts.getRawParameterValue (DrumProcessor::padId (k, "fx"))->load();
        g.setColour (k == hot ? Colour (0xff343d18) : Colour (0xff1a1c16)); g.fillRoundedRectangle (r, 4.0f); if (much > 0) { Graphics::ScopedSaveState s (g); Path p; p.addRoundedRectangle (r, 4.0f); g.reduceClipRegion (p); g.setColour (kGreen); g.fillRect (r.withWidth (r.getWidth() * much)); }
        g.setColour (Colour (0xff6f7f31).withAlpha (all && k >= 0 ? 0.45f : 1.0f)); g.drawRoundedRectangle (r, 4.0f, 1.0f); g.setColour (much > 0.6f ? Colour (0xff141a05) : Colours::white.withAlpha (all && k >= 0 ? 0.55f : 1.0f)); g.setFont (bold (11.0f)); g.drawText (k < 0 ? "WHOLE KIT" : drum::kPadNames[k], r, Justification::centred, false);
    }
}
void DrumWindow::Pad::mouseDown (const MouseEvent& e) { w.proc.pad = k; if (w.proc.pRecOn() && w.proc.running.load()) w.grid.remember(); w.proc.tap (k, jlimit (0.25f, 1.0f, 0.3f + 0.75f * e.position.y / (float) getHeight())); w.refresh(); repaint(); }
void DrumWindow::Pad::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); if (isMouseButtonDown()) { g.setColour (Colours::black.withAlpha (0.22f)); g.fillRoundedRectangle (r, 7.0f); } else if (isMouseOver()) { g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (r, 7.0f); }
    if (glow > 0.02f) { g.setGradientFill ({ kGreen.withAlpha (0.55f * glow), r.getCentre(), kGreen.withAlpha (0.0f), r.getCentre().translated (72, 0), true }); g.fillRoundedRectangle (r, 7.0f); }
    if (w.proc.pad.load() == k) { g.setColour (kGreen); g.drawRoundedRectangle (r.reduced (1.5f), 6.5f, 2.2f); } if (w.dropPad == k) { g.setColour (Colours::white); g.drawRoundedRectangle (r.reduced (1.5f), 6.5f, 3.0f); }
    const Colour ink (0xff16181a); g.setColour (ink); g.setFont (ui::Fonts::get().anton (21.0f)); g.drawText (letter (k), r.reduced (10, 6).withHeight (22), Justification::topLeft, false);
    g.setFont (bold (10.5f)); g.drawText (drum::kPadNames[k], r.reduced (10, 9).withHeight (14), Justification::topRight, false);
    String name; for (int p = 0; p < 2; ++p) { const auto key = w.proc.waveKey (k, p); if (key.isNotEmpty()) name << (name.isEmpty() ? "" : " + ") << w.proc.library.labelOf (key); } g.setColour (ink.withAlpha (0.82f)); g.setFont (bold (10.0f)); g.drawFittedText (name, getLocalBounds().reduced (10, 8).removeFromBottom (26), Justification::bottomLeft, 2, 0.9f);
}
DrumWindow::Key& DrumWindow::key (Rectangle<int> r, const String& tip, std::function<void()> f) { auto* k = keys.add (new Key); k->setBounds (r.translated (0, kHead)); k->setTooltip (tip); k->press = std::move (f); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); addAndMakeVisible (k); return *k; }
DrumWindow::Soft& DrumWindow::soft (Rectangle<int> r, const String& t, const String& tip, std::function<void()> f) { auto* k = softs.add (new Soft); k->setBounds (r); k->text = t; k->setTooltip (tip); k->press = std::move (f); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); board.addAndMakeVisible (k); return *k; }
void DrumWindow::field (Rectangle<int> r, const char* id, const char* name, const char* tip) { auto* f = fields.add (new ScreenField (proc.apvts, id, name, tip)); f->setBounds (r); board.addAndMakeVisible (f); }
void DrumWindow::choose (const String& id, int i) { auto& q = par (id); q.beginChangeGesture(); q.setValueNotifyingHost (q.convertTo0to1 ((float) i)); q.endChangeGesture(); refresh(); }

// ------------------------------------------------------------------ the window
DrumWindow::DrumWindow (DrumProcessor& p) : grid (p), browser (p), sounds (p), lcd (p), pedals (p.apvts, p.row, kGreen), wheel (*this), proc (p), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf); getProperties().set ("accent", kGreen.toString()); face = picture ("face_jpg"); screen = picture ("screen_jpg"); board.setInterceptsMouseClicks (false, true);
    for (Component* c : std::initializer_list<Component*> { &board, &kits, &compare, &stepsButton, &pedals.toggleButton, &advButton, &helpButton, &sizeBtn, &lcd, &wheel }) addAndMakeVisible (c); addChildComponent (advPanel); advPanel.setWaveView (true);
    kits.onStep = [this] (int d) { stepKit (d); }; kits.onOpen = [this] { kitMenu(); }; lcd.chooseFolder = [this] { pickFolder(); }; pedals.onSize = [this] { lay(); };
    advButton.setTooltip ("Analyser, six-band EQ and limiter"); advButton.onClick = [this] { setAdvanced (! advOpen); }; helpButton.setTooltip ("What everything is, in short"); helpButton.onClick = [this] { setGuide (! guide.isVisible()); }; stepsButton.setTooltip ("Show or hide the screen with the pattern"); stepsButton.onClick = [this] { setSteps (! stepsOpen); };
    lcd.setBounds (292, 22 + kHead, 856, 290); wheel.setBounds (36, 124 + kHead, 66, 222);
    auto fader = [this] (Rectangle<int> r, const char* id, const char* img, bool v, bool up, const char* tip) { auto* f = faders.add (new Fader (par (id), picture (img), v, up)); f->setBounds (r.translated (0, kHead)); f->setTooltip (tip); addAndMakeVisible (f); };
    fader ({ 118, 134, 32, 202 }, "target", "capv_jpg", true, false, "What the wheel moves"); fader ({ 220, 177, 32, 116 }, "range", "capv_jpg", true, true, "How far the wheel goes");
    fader ({ 39, 430, 210, 30 }, "volume", "caph_jpg", false, false, "Volume"); fader ({ 1189, 234, 210, 30 }, "tempo", "caph_jpg", false, false, "Tempo, when it does not follow the host");
    auto on = [this] (const char* id) { return [this, id] { return value (id) > 0; }; };
    key ({ 206, 362, 54, 24 }, "On: the wheel bends every pad. Off: only the chosen one", [this] { toggle ("wheelall"); }); lamps.push_back ({ { 182, 374 }, on ("wheelall") });
    const std::pair<const char*, std::function<void()>> under[] { { "Silence this pad", [this] { toggle (DrumProcessor::padId (proc.pad.load(), "mute")); } }, { "Hear only this pad", [this] { toggle (DrumProcessor::padId (proc.pad.load(), "solo")); } }, { "Everything of this pad at rest. Its sounds stay", [this] { proc.padToRest (proc.pad.load()); lcd.say ("PAD " + letter (proc.pad.load()) + " AT REST"); } },
        { "A kit out of the sounds of your folder, each in its pad by its name. Without a folder, out of the ones TR31NT4 makes", [this] { folderKit (true); } }, { "Where your sounds are: a folder with WAV, AIFF or FLAC files. It is remembered", [this] { pickFolder(); } }, { "Save this kit whole, with its tuning, pedals, EQ and volume, in the Kits folder of your sounds", [this] { saveKit(); } } };
    for (int i = 0; i < 6; ++i) key ({ roundToInt (292 + 144.8 * i) + 74, 341, 58, 24 }, under[i].first, under[i].second);
    lamps.push_back ({ { 306, 353 }, [this] { return value (DrumProcessor::padId (proc.pad.load(), "mute")) > 0; } }); lamps.push_back ({ { 451, 353 }, [this] { return value (DrumProcessor::padId (proc.pad.load(), "solo")) > 0; } });
    for (int k = 0; k < drum::kPads; ++k) { auto* q = pads.add (new Pad (*this, k)); q->setBounds (padAt (k).translated (0, kHead)); q->setTooltip ("Play it: the lower you press, the harder. MIDI note " + String (drum::kFirstKey + k) + ". Drop a file on it for its first wave"); q->setRepaintsOnMouseActivity (true); addAndMakeVisible (q); }
    for (int i = 0; i < 12; ++i)
    {
        const Rectangle<int> r (1178 + 61 * (i % 4), 44 + 52 * (i / 4), 50, 26); const Point<int> l (r.getCentreX(), r.getY() - 9);
        if (i < 8) { key (r, "Pattern " + String (i + 1) + ". While it plays, it waits for the end of this one", [this, i] { choose ("pattern", proc.chosen() / 8 * 8 + i); }); lamps.push_back ({ l.toFloat(), [this, i] { return proc.chosen() % 8 == i; } }); }
        else if (i < 10) { key (r, i == 8 ? "Patterns A1 to A8" : "Patterns B1 to B8", [this, i] { choose ("pattern", proc.chosen() % 8 + 8 * (i - 8)); }); lamps.push_back ({ l.toFloat(), [this, i] { return proc.chosen() / 8 == i - 8; } }); }
        else key (r, i == 10 ? "A new pattern in the chosen style. UNDO brings the old one back" : "Changes a few hits and leaves the rest", [this, i] { if (i == 10) grid.random (onlyPad()); else grid.mutate (onlyPad()); });
    }
    key ({ 1350, 288, 50, 24 }, "It runs with the host and at its tempo", [this] { toggle ("sync"); }); lamps.push_back ({ { 1284, 300 }, on ("sync") }); key ({ 1350, 328, 50, 24 }, "What you record goes on its step. Off: just where you played it", [this] { toggle ("quant"); }); lamps.push_back ({ { 1284, 340 }, on ("quant") });
    key ({ 1184, 410, 92, 66 }, "While it plays, what you hit is written in the pattern, and so is what the wheel does", [this] { grid.remember(); toggle ("rec"); }); lamps.push_back ({ { 1262, 396 }, on ("rec") }); key ({ 1308, 410, 92, 66 }, "Undo the last change to a pattern", [this] { grid.undo(); });
    key ({ 1184, 514, 216, 80 }, "Run or stop without the host", [this] { toggle ("run"); }); lamps.push_back ({ { 1338, 500 }, [this] { return proc.running.load(); } });

    // ---- the screen, left
    const int x0 = 28, y0 = 24, w = 220, h = 28; auto cellL = [&] (int row) { return Rectangle<int> (x0, y0 + row * h, w / 2, h); }; auto cellR = [&] (int row) { return cellL (row).translated (w / 2, 0); };
    field (cellL (0), "pattern", "PATTERN", "The pattern on the screen. MIDI notes C-1 to D#0 choose it too, and so does your DAW's automation"); field (cellR (0), "chain", "CHAIN", "How many patterns play one after another, from the chosen one on"); field (cellL (1), "rate", "STEP", "How long a step is");
    { auto* f = fields.add (new ScreenField ("STEPS", "How many steps the pattern has: drag", [this] { return grid.length(); }, [this] (int n) { grid.setLength (n); }, 1, drum::kSteps)); f->setBounds (cellR (1)); board.addAndMakeVisible (f); }
    field (cellL (2), "swing", "SWING", "Every other step comes later"); field (cellR (2), "feel", "FEEL", "A hand instead of a machine: small changes of time and strength"); field (cellL (3).withWidth (w), "converter", "CONVERTER", "The mix as an older machine would give it");
    const int y1 = y0 + 4 * h + 12; soft ({ x0, y1, w, 54 }, "RANDOM", "A new pattern in this style. UNDO brings the old one back", [this] { grid.random (onlyPad()); }).big = true; field ({ x0, y1 + 58, w, h }, "style", "STYLE", "What RANDOM and MUTATE go by"); field ({ x0, y1 + 58 + h, w / 2, h }, "density", "DENSITY", "How many hits"); field ({ x0 + w / 2, y1 + 58 + h, w / 2, h }, "ghosts", "GHOSTS", "How many soft ones");
    soft ({ x0, y1 + 58 + 2 * h + 4, w / 2, 30 }, "MUTATE", "Changes a few hits and leaves the rest: press it again and again", [this] { grid.mutate (onlyPad()); }); soft ({ x0 + w / 2, y1 + 58 + 2 * h + 4, w / 2, 30 }, "ONLY THIS PAD", "RANDOM and MUTATE touch only the chosen pad", [this] { proc.apvts.state.setProperty ("onlyPad", ! onlyPad(), nullptr); board.repaint(); }).lit = [this] { return onlyPad(); };
    soft ({ x0, y1 + 58 + 3 * h + 10, w / 2, 30 }, "<", "Everything a step earlier", [this] { grid.shift (-1); }); soft ({ x0 + w / 2, y1 + 58 + 3 * h + 10, w / 2, 30 }, ">", "Everything a step later", [this] { grid.shift (1); });

    // ---- right
    const int gx = x0 + w + 16; grid.setBounds (gx, 52, 1412 - gx, DrumGrid::kTall); board.addAndMakeVisible (grid);
    const std::tuple<const char*, const char*, std::function<void()>> acts[] { { "UNDO", "Undo the last change to a pattern", [this] { grid.undo(); } }, { "REDO", "Redo it", [this] { grid.redo(); } }, { "COPY", "Copy this pattern", [this] { grid.copy(); } }, { "PASTE", "Paste it into the one on the screen", [this] { grid.paste(); } }, { "DOUBLE", "Twice as long: the second half repeats the first", [this] { grid.twice(); } }, { "CLEAR PAD", "Take away the hits of the chosen pad", [this] { grid.clear (true); } }, { "CLEAR ALL", "Empty the pattern. UNDO brings it back", [this] { grid.clear (false); } }, { "DRAG MIDI", "Drag it to a track of your DAW: the pattern as MIDI", {} } };
    for (int i = 0; i < 8; ++i) { auto& k = soft ({ gx + (int) DrumGrid::kLeft + 86 * i, 24, 81, 25 }, std::get<0> (acts[i]), std::get<1> (acts[i]), std::get<2> (acts[i])); if (i == 7) k.dragOut = [this] { DragAndDropContainer::performExternalDragDropOfFiles ({ proc.exportMidi (proc.chosen()).getFullPathName() }, false, this); }; }

    const int kx = gx + (int) DrumGrid::kLeft + 86 * 8 + 6;
    soft ({ kx, 24, 102, 25 }, "SOUNDS", "Every sound of your folders and of TR31NT4, to hear them and put them in the pads", [this] { setSounds (! sounds.isVisible()); }).lit = [this] { return sounds.isVisible(); };
    soft ({ kx + 108, 24, 102, 25 }, "PATTERNS", "Patterns to choose from: yours, your MIDI files, the packs of Ableton, and the ones it brings. Point at one and it sounds", [this] { setBrowsing (! browser.isVisible()); }).lit = [this] { return browser.isVisible(); };
    soft ({ kx + 216, 24, 102, 25 }, "SAVE...", "Keep this pattern, in My patterns or in the folder you want", [this] { savePattern(); });
    // ---- the fills, in a row of their own
    {
        const int y = kScreen + 7, tall = 30; auto& f = soft ({ 28, y - 1, 124, 33 }, "FILL", "This bar ends in a fill, made out of the pattern that plays. MIDI note E0 does it too, and so does your DAW's automation. With nothing playing, you hear it alone", {}); f.big = f.amber = true; f.hold = [this] (bool d) { pressFill (d); }; fillKey = &f; f.state = [this] { return proc.fillState.load(); };
        field ({ 162, y, 146, tall }, "fillauto", "AUTO", "A fill by itself, every so many bars"); field ({ 312, y, 146, tall }, "filllen", "LENGTH", "How much of the bar it takes"); field ({ 462, y, 130, tall }, "fillhot", "AMOUNT", "From a few hits to all of them"); field ({ 596, y, 130, tall }, "fillend", "CRASH", "A crash and the kick as the pattern comes back");
        int x = 740; auto add = [&] (int w, const char* t, const char* tip, std::function<void()> go) -> Soft& { auto& k = soft ({ x, y + 2, w, 27 }, t, tip, std::move (go)); x += w + 7; return k; };
        add (92, "NEW", "Another one. A kept one gives way to it: UNDO brings it back", [this] { anotherFill(); }); auto& keep = add (92, "KEEP", "This pattern always has this fill. Again: a different one each time", [this] { const bool k = ! proc.hasFill (proc.chosen()); grid.keepFill (k); lcd.say (k ? DrumProcessor::nameOf (proc.chosen()) + " KEEPS THIS FILL" : "A DIFFERENT FILL EACH TIME"); }); keep.amber = true; keep.lit = [this] { return proc.hasFill (proc.chosen()); };
        auto& draw = add (112, "DRAW FILL", "The fill of this pattern on the screen, to draw it: it is kept, and sounds every time round while you do", [this] { drawFill (! grid.isFill()); }); draw.amber = true; draw.lit = [this] { return grid.isFill(); };
        for (const bool bar : { false, true }) add (152, bar ? "DRAG BAR WITH FILL" : "DRAG ONLY FILL", bar ? "Drag it to a track of your DAW: the last bar of the pattern with its fill, as MIDI" : "Drag it to a track of your DAW: the fill alone, as MIDI", {}).dragOut = [this, bar] { DragAndDropContainer::performExternalDragDropOfFiles ({ proc.exportFill (proc.chosen(), bar).getFullPathName() }, false, this); };
    }
    sounds.setBounds (gx, 54, 1412 - gx, DrumGrid::kTall - 2); sounds.say = [this] (const String& t) { lcd.say (t); }; board.addChildComponent (sounds); sounds.onCarry = [this] (const String& k, const MouseEvent& e, bool let)
    {
        const auto at = e.getEventRelativeTo (this).getPosition(); const auto was = std::pair { dropPad, dropPart }; drop (at.x, at.y); const int q = dropPad >= 0 ? dropPad : dropPart >= 0 ? proc.pad.load() : -1, w = dropPad >= 0 ? sounds.toPart() : jmax (0, dropPart);
        if (let) { dropPad = dropPart = -1; if (q >= 0) { proc.pad = q; proc.setWave (q, w, k); if (! proc.running.load()) proc.tap (q, 0.8f); refresh(); } repaint(); } else if (was != std::pair { dropPad, dropPart }) repaint();
    };
    nameBox.setBounds (gx + (int) DrumGrid::kLeft - 8, 18, 1412 - gx - (int) DrumGrid::kLeft + 12, 36); board.addChildComponent (nameBox); nameBox.name.onReturnKey = [this] { keepPattern (drum::ClipShelf::myPatterns()); }; nameBox.name.onEscapeKey = [this] { nameBox.setVisible (false); }; nameBox.name.onTextChange = [this] { sure = File(); if (saveHere != nullptr) { saveHere->text = "IN MY PATTERNS"; saveHere->repaint(); } };
    {
        auto add = [this] (Rectangle<int> q, const char* t, const char* tip, std::function<void()> go) { auto& k = soft (q, t, tip, std::move (go)); nameBox.addAndMakeVisible (k); return &k; }; saveHere = add ({ 556, 6, 140, 25 }, "IN MY PATTERNS", "The first folder of PATTERNS, for every session", [this] { keepPattern (drum::ClipShelf::myPatterns()); });
        add ({ 702, 6, 150, 25 }, "ANOTHER FOLDER...", "In the folder you want", [this] { chooser = std::make_unique<FileChooser> ("Where to keep the pattern", drum::ClipShelf::myPatterns().getParentDirectory()); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [safe = SafePointer<DrumWindow> (this)] (const FileChooser& c) { if (safe && c.getResult().isDirectory()) safe->keepPattern (c.getResult()); }); }); add ({ 858, 6, 90, 25 }, "CANCEL", "Leave it", [this] { nameBox.setVisible (false); });
    }
    browser.setBounds (gx, 54, 1412 - gx, DrumGrid::kTall - 2); browser.say = [this] (const String& t) { lcd.say (t); }; browser.onLoad = [this] (const std::vector<drum::Pattern>& q, const String& n) { loadClip (q, n); }; board.addChildComponent (browser);
    addAndMakeVisible (targets); addAndMakeVisible (pedals); addChildComponent (guide); addChildComponent (numbers); guide.close = [this] { setGuide (false); }; if (proc.apvts.state.hasProperty ("stepsOpen")) stepsOpen = proc.apvts.state["stepsOpen"]; lay(); refresh(); startTimerHz (30);
}
void DrumWindow::lay()
{
    int y = kHead + kFace; board.setVisible (stepsOpen); board.setBounds (0, y, kW, kScreen + kFills); if (stepsOpen) y += kScreen + kFills; guide.setBounds (board.getBounds()); numbers.setBounds (0, 0, kW, kHead + kFace);
    targets.setBounds (0, y + 4, kW, Targets::kTall); y += Targets::kTall; pedals.setTopLeftPosition ((kW - pedals.getWidth()) / 2, y + 8); y += pedals.getHeight() + 14; advPanel.setBounds (0, y, kW, kDrawer); advPanel.setVisible (advOpen); if (advOpen) y += kDrawer;
    for (auto [b, open] : { std::pair { &stepsButton, stepsOpen }, std::pair { &advButton, advOpen } }) { b->getProperties().set ("active", open); b->repaint(); }
    if (y != getHeight()) { setSize (kW, y); if (changedSize) changedSize(); } repaint();
}
void DrumWindow::drawFill (bool o) { if (o) { setBrowsing (false); setSounds (false); } grid.setFill (o); if (o) lcd.say ("DRAWING THE FILL OF " + DrumProcessor::nameOf (proc.chosen())); board.repaint(); }
void DrumWindow::pressFill (bool down)
{
    if (down && ! proc.running.load()) { proc.hearFill(); return; } auto& q = par ("fill"); if (down) { fillHeld = true; proc.fillNow(); q.beginChangeGesture(); q.setValueNotifyingHost (1.0f); } else if (std::exchange (fillHeld, false)) { q.setValueNotifyingHost (0.0f); q.endChangeGesture(); }
}
void DrumWindow::anotherFill() { grid.newFill(); if (proc.running.load()) proc.fillNow(); else proc.hearFill(); board.repaint(); }
void DrumWindow::setBrowsing (bool o) { if (o) { grid.setFill (false); sounds.setVisible (false); } browser.setVisible (o); grid.setVisible (! o && ! sounds.isVisible()); nameBox.setVisible (false); board.repaint(); }
void DrumWindow::setSounds (bool o) { if (o) { grid.setFill (false); browser.setVisible (false); } sounds.setVisible (o); grid.setVisible (! o && ! browser.isVisible()); nameBox.setVisible (false); board.repaint(); }
void DrumWindow::setGuide (bool o) { if (o && ! stepsOpen) setSteps (true); guide.setVisible (o); numbers.setVisible (o); if (o) { guide.toFront (false); numbers.toFront (false); } helpButton.getProperties().set ("active", o); helpButton.repaint(); repaint(); }
// ---- keeping a pattern
void DrumWindow::savePattern()
{
    const int i = proc.chosen(); nameBox.title = "SAVE " + DrumProcessor::nameOf (i) + " AS"; auto& t = names[(size_t) i]; nameBox.name.setText (t.isNotEmpty() ? t : proc.kitName() + " " + DrumProcessor::nameOf (i), false); sure = File(); saveHere->text = "IN MY PATTERNS"; nameBox.setVisible (true); nameBox.toFront (false); nameBox.repaint(); if (isShowing()) nameBox.name.grabKeyboardFocus(); nameBox.name.selectAll();
}
void DrumWindow::keepPattern (const File& folder)
{
    const auto n = File::createLegalFileName (nameBox.name.getText().trim()); if (n.isEmpty()) { lcd.say ("GIVE IT A NAME"); return; } const int i = proc.chosen(); const auto f = folder.getChildFile (n + ".mid");
    if (f.existsAsFile() && sure != f) { sure = f; lcd.say ("THERE IS ONE WITH THIS NAME. AGAIN, TO REPLACE IT"); if (folder == drum::ClipShelf::myPatterns()) { saveHere->text = "REPLACE IT"; saveHere->repaint(); } return; }
    const bool ok = folder.createDirectory().wasOk() && proc.writeMidi (i, f); lcd.say (ok ? n.toUpperCase() + " IS IN " + drum::ClipShelf::nameOf (folder).toUpperCase() : String ("IT COULD NOT BE SAVED THERE")); if (! ok) return; names[(size_t) i] = n; nameBox.setVisible (false); if (browser.isVisible()) browser.visibilityChanged();
}
DrumWindow::NameBox::NameBox()
{
    name.setFont (bold (13.0f)); name.setColour (TextEditor::backgroundColourId, Colour (0xff181a15)); name.setColour (TextEditor::textColourId, Colours::white); name.setColour (TextEditor::outlineColourId, Colour (0xff6f7f31)); name.setColour (TextEditor::focusedOutlineColourId, kGreen); name.setColour (TextEditor::highlightColourId, Colour (0xff47551a)); name.setColour (CaretComponent::caretColourId, kGreen); name.setIndents (7, 5); name.setInputRestrictions (80); name.setBounds (118, 6, 430, 25); addAndMakeVisible (name);
}
void DrumWindow::NameBox::paint (Graphics& g) { g.fillAll (Colour (0xff10110e)); g.setColour (kGreen); g.setFont (bold (12.0f)); g.drawText (title, 8, 0, 106, getHeight(), Justification::centredLeft, false); }

// ---- the guide
namespace
{
struct Help { Point<int> at; const char *title, *text; };      // at: where its number goes on the front; nowhere at 0, 0
const Help kHelp[] {
    { { 412, 25 }, "KITS", "The arrows go through them and the name opens the list. A kit of yours keeps sounds, tuning, pedals, EQ and volume. SAVE KIT, above the pads." },
    { { 300, 448 }, "THE PADS", "Play them: the lower you press, the harder. MIDI notes C1 to B1. Drop a file, or drag a sound from SOUNDS, on any of them." },
    { { 300, 80 }, "TWO SOUNDS A PAD", "Each a file, a sound of TR31NT4 or SYNTH. Click its name for the list, and drag the numbers up or down. Double click: at rest." },
    { { 1180, 64 }, "PATTERNS", "Sixteen: 1 to 8, in A and in B. CHAIN plays several in a row. RANDOM makes a new one in the chosen STYLE, and MUTATE changes a few hits." },
    { { 1196, 564 }, "START", "HOST SYNC: it runs with your DAW. Without it, START and TEMPO. RECORD writes what you play, and the wheel." },
    { { 46, 182 }, "WHEEL", "It bends the chosen pad, or all: pitch, decay, pan, filter or balance. It springs back. Recorded, each hit keeps its own." },
    { {}, "THE GRID", "Click for a hit, drag it up or down for how hard, right click for all about it. The lane below: one thing of every hit. Drag DRAG MIDI to a track." },
    { {}, "SOUNDS", "ADD FOLDER for as many as you like. A click plays it, if AUTOPLAY is on, and double click puts it in the pad. Stars are favourites; headings sort." },
    { {}, "PATTERNS, THE KEY", "Point at one and it sounds with your kit; double click loads it. 1/2 and x2: its speed. ADD FOLDER takes MIDI files and packs of Ableton, one by one." },
    { {}, "SAVE...", "Keeps the pattern on the screen, in My patterns or where you like. It is a MIDI file, and here it comes back whole, with its chances and bends." },
    { {}, "FILLS", "FILL ends this bar with one; AUTO, every so many. NEW for another, KEEP to fix it, DRAW FILL to draw it, and drag it to your DAW." },
    { {}, "PEDALS AND ADVANCED", "PEDALS ON: the whole kit, or only the pads you light. ADVANCED: analyser, EQ with a SOLO for each band, and limiter. OUTPUT, on each pad: its own." } };
void badge (Graphics& g, Point<int> c, const String& t, bool rim) { const auto r = Rectangle<float> (22.0f, 22.0f).withCentre (c.toFloat()); if (rim) { g.setColour (Colours::white); g.fillEllipse (r.expanded (2.0f)); } g.setColour (rim ? Colour (0xff141a05) : kGreen); g.fillEllipse (r); g.setColour (rim ? kGreen : Colour (0xff141a05)); g.setFont (bold (13.0f)); g.drawText (t, r, Justification::centred, false); }
}
void DrumWindow::Guide::paint (Graphics& g)
{
    g.fillAll (Colour (0xff10120d)); g.setColour (kGreen); g.fillRect (0, 0, getWidth(), 2);
    for (int i = 0; i < 12; ++i)
    {
        const auto& h = kHelp[i]; const int x = 24 + 352 * (i % 4), y = 22 + 142 * (i / 4); const bool n = ! h.at.isOrigin(); if (n) badge (g, { x + 11, y + 13 }, String (i + 1), false); else { g.setColour (kGreen); g.fillRect (x + 8, y + 10, 6, 6); } g.setColour (kGreen); g.setFont (ui::Fonts::get().anton (18.0f)); g.drawText (h.title, x + 32, y, 300, 26, Justification::centredLeft);
        AttributedString s; s.setLineSpacing (3.0f); s.append (h.text, bold (13.5f), Colour (0xffd6d9ce)); s.draw (g, Rectangle<float> ((float) x + 32.0f, (float) y + 32.0f, 296.0f, 106.0f));
    }
}
void DrumWindow::Numbers::paint (Graphics& g) { for (int i = 0; i < 12; ++i) if (! kHelp[i].at.isOrigin()) badge (g, kHelp[i].at, String (i + 1), true); }
void DrumWindow::loadClip (const std::vector<drum::Pattern>& q, const String& name)
{
    const int from = proc.chosen(), n = jmin ((int) q.size(), drum::kPatterns - from); auto say = [] (int i) { return String (i < 8 ? "A" : "B") + String (i % 8 + 1); }; grid.load (q); names[(size_t) from] = File::createLegalFileName (name); lcd.say (name.toUpperCase() + " IS IN " + say (from) + (n > 1 ? " TO " + say (from + n - 1) : String())); refresh();
}
void DrumWindow::setAdvanced (bool o) { advOpen = o; lay(); }
void DrumWindow::setSteps (bool o) { stepsOpen = o; if (! o) { setBrowsing (false); setSounds (false); setGuide (false); grid.setFill (false); } proc.apvts.state.setProperty ("stepsOpen", o, nullptr); lay(); }
void DrumWindow::resized()
{
    auto h = Rectangle<int> (0, 0, kW, kHead).reduced (14, 8); h.removeFromLeft (126);
    sizeBtn.setBounds (h.removeFromRight (20).withSizeKeepingCentre (18, 18)); h.removeFromRight (38); for (auto [b, w] : { std::pair { &helpButton, 28 }, std::pair { &advButton, 104 }, std::pair { &pedals.toggleButton, 84 }, std::pair { &stepsButton, 72 } }) { b->setBounds (h.removeFromRight (w).withSizeKeepingCentre (w, 28)); h.removeFromRight (6); }
    kits.setBounds (420, 7, 420, 36); h.removeFromRight (12); compare.setBounds (h.removeFromRight (compare.width()).withSizeKeepingCentre (compare.width(), compare.kHeight));
}
void DrumWindow::refresh()
{
    proc.endHearing(); if (const int s = proc.fillState.load() * 100 + (proc.hasFill (proc.chosen()) ? 10 : 0) + (grid.isFill() ? 1 : 0); s != fillLit) { fillLit = s; board.repaint (0, kScreen, kW, kFills); }
    grid.refresh(); browser.refresh(); sounds.refresh(); lcd.refresh(); pedals.refresh(); targets.refresh(); for (auto* f : fields) f->refresh(); for (auto* f : faders) f->refresh(); if (proc.kitName() != shownKit) showKit();
    for (auto& l : lamps) if (const bool b = l.on(); b != l.lit) { l.lit = b; repaint (Rectangle<int> (40, 40).withCentre (l.at.toInt().translated (0, kHead))); }
    for (auto* q : pads) { const int n = proc.strikes[(size_t) q->k].load(); const float was = q->glow; q->glow = n != std::exchange (q->seen, n) ? 1.0f : q->glow < 0.02f ? 0.0f : q->glow * 0.80f; if (q->glow != was) q->repaint(); }
    if (roundToInt (10 + 10 * proc.apvts.getRawParameterValue ("wheel")->load()) != wheel.shown) wheel.repaint();
    const int state = proc.pad.load() * 100000 + proc.soundVersion.load() % 100000; if (state != padState) { padState = state; for (auto* q : pads) q->repaint(); }
    if (meterMoved (outLv, proc.outLevel.load())) repaint (kW - 60, 6, 10, kHead - 12);
}
void DrumWindow::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0d0e0d)); g.setImageResamplingQuality (Graphics::highResamplingQuality); paintMakerLogo (g, { 10, 3, 122, (float) kHead - 6 }); paintMeter (g, { kW - 58, 9, 4, kHead - 18 }, outLv);
    g.drawImage (face, Rectangle<float> (0, kHead, kW, kFace)); if (stepsOpen) g.drawImage (screen, Rectangle<float> (0, kHead + kFace, kW, kScreen));
    for (auto& l : lamps) if (l.lit)
    {
        const auto c = l.at.toFloat().translated (0, (float) kHead); auto disc = [&] (float r) { return Rectangle<float> (2 * r, 2 * r).withCentre (c); }; g.setGradientFill ({ kRed.withAlpha (0.55f), c, kRed.withAlpha (0.0f), c.translated (15, 0), true }); g.fillEllipse (disc (15));
        ColourGradient b (Colour (0xffffe0d0), c.translated (-0.6f, -0.9f), Colour (0xffe01800), c.translated (4.8f, 0), true); b.addColour (0.45, kRed); g.setGradientFill (b); g.fillEllipse (disc (4.4f));
    }
    if (dropPart >= 0) { g.setColour (kLcd); g.drawRect (lcd.column (dropPart).translated (lcd.getX(), lcd.getY()), 3); }
}

// ------------------------------------------------------------------ kits and files
void DrumWindow::showKit() { shownKit = proc.kitName(); kits.show (shownKit, false); lcd.repaint(); }
void DrumWindow::stepKit (int by)
{
    auto own = proc.kitFolder().findChildFiles (File::findFiles, false, "*.tr31nt4"); own.sort(); const int f = proc.getNumPrograms(), n = f + own.size(); int at = proc.getCurrentProgram(); for (int i = 0; i < own.size(); ++i) if (own[i].getFileNameWithoutExtension() == proc.kitName()) at = f + i;
    at = (at + by + n) % n; if (at < f) proc.setCurrentProgram (at); else proc.loadKit (own[at - f]); refresh();
}
void DrumWindow::kitMenu()
{
    auto own = proc.kitFolder().findChildFiles (File::findFiles, false, "*.tr31nt4"); own.sort(); PopupMenu m; m.setLookAndFeel (&lnf); const auto now = proc.kitName();
    if (! own.isEmpty()) { m.addSectionHeader ("YOUR KITS"); for (int i = 0; i < own.size(); ++i) m.addItem (1000 + i, own[i].getFileNameWithoutExtension(), true, own[i].getFileNameWithoutExtension() == now); }
    m.addSectionHeader ("MADE BY TR31NT4"); for (int i = 0; i < proc.getNumPrograms(); ++i) m.addItem (100 + i, proc.getProgramName (i), true, proc.getProgramName (i) == now);
    m.addSectionHeader ("YOUR FOLDER: " + proc.library.folder().getFileName()); const bool any = ! proc.library.files().empty(); m.addItem (1, "A kit out of it, by the names of the files", any); m.addItem (2, "Another one, at random", any); m.addItem (3, "Another folder..."); m.addItem (5, "Look again for files"); m.addItem (4, "Save this kit..."); m.addItem (6, "Open a kit from another folder..."); m.addSeparator(); m.addItem (7, "Your kits also bring their pedals, EQ and volume", true, proc.kitsWhole());
    kits.show (now, true); m.showMenuAsync (PopupMenu::Options().withTargetComponent (kits).withParentComponent (this).withMinimumWidth (kits.getWidth()), [safe = SafePointer<DrumWindow> (this), own] (int r)
    {
        if (! safe) return; auto& w = *safe; if (r >= 1000) { if (! w.proc.loadKit (own[r - 1000])) w.lcd.say ("THIS KIT COULD NOT BE READ"); } else if (r >= 100) w.proc.setCurrentProgram (r - 100); else if (r == 1 || r == 2) w.folderKit (r == 2); else if (r == 3) w.pickFolder(); else if (r == 4) w.saveKit(); else if (r == 7) w.proc.setKitsWhole (! w.proc.kitsWhole()); else if (r == 6) { SafePointer<DrumWindow> me (&w); w.chooser = std::make_unique<FileChooser> ("A kit", w.proc.kitFolder(), "*.tr31nt4"); w.chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [me] (const FileChooser& c) { if (me && c.getResult().existsAsFile()) { me->lcd.say (me->proc.loadKit (c.getResult()) ? "HERE IT IS" : "THIS KIT COULD NOT BE READ"); me->refresh(); } }); } else if (r == 5) { w.proc.setFolder (w.proc.library.folder()); w.lcd.say (String ((int) w.proc.library.files().size()) + " SOUNDS"); } w.showKit(); w.refresh();
    });
}
void DrumWindow::folderKit (bool any)
{
    if (proc.library.files().empty()) { auto& r = Random::getSystemRandom(); static const char* const groups[] { "Kicks", "Snares", "Snares", "Snares", "Snares", "Toms", "Hats", "Toms", "Cymbals", "Toms", "Hats", "Cymbals" }; for (int k = 0; k < drum::kPads; ++k) { StringArray l; for (auto& b : drum::builtins()) if (String (groups[k]) == b.group && (String (b.group) != "Hats" || String (b.name).contains ("Open") == (k == 10))) l.add (b.name); proc.setWave (k, 0, "@" + l[r.nextInt (l.size())]); } return; }
    lcd.say (proc.kitFromFolder ({}, any) ? "KIT FROM " + proc.library.folder().getFileName().toUpperCase() : "NO DRUM NAMES IN THIS FOLDER: CHOOSE THEM PAD BY PAD");
}
void DrumWindow::pickFolder()
{
    chooser = std::make_unique<FileChooser> ("The folder with your sounds", proc.library.folder()); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [safe = SafePointer<DrumWindow> (this)] (const FileChooser& c) { if (safe && c.getResult().isDirectory()) { safe->proc.setFolder (c.getResult()); if (safe->sounds.isVisible()) safe->sounds.visibilityChanged(); safe->lcd.say (String ((int) safe->proc.library.files().size()) + " SOUNDS IN " + c.getResult().getFileName().toUpperCase()); safe->refresh(); } });
}
void DrumWindow::saveKit()
{
    proc.kitFolder().createDirectory(); chooser = std::make_unique<FileChooser> ("Save the kit", proc.kitFolder().getChildFile (proc.kitName() + ".tr31nt4"), "*.tr31nt4"); chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [safe = SafePointer<DrumWindow> (this)] (const FileChooser& c) { if (! safe || c.getResult() == File()) return; const bool ok = safe->proc.saveKit (c.getResult().withFileExtension ("tr31nt4")); safe->lcd.say (ok ? "KIT SAVED" : "IT COULD NOT BE SAVED THERE"); safe->refresh(); });
}
void DrumWindow::drop (int x, int y)
{
    dropPad = dropPart = -1; const Point<int> p (x, y); for (auto* q : pads) if (q->getBounds().contains (p)) dropPad = q->k; if (dropPad < 0 && lcd.getBounds().contains (p)) dropPart = lcd.partAt (p - lcd.getPosition()); if (dropPad < 0 && stepsOpen && grid.isVisible() && board.getBounds().contains (p)) { const auto q = p - board.getPosition() - grid.getPosition(); if (q.x >= 0 && q.y >= DrumGrid::kRuler && q.y < DrumGrid::kRuler + 12 * DrumGrid::kRow) dropPad = (int) (((float) q.y - DrumGrid::kRuler) / DrumGrid::kRow); }
}
bool DrumWindow::isInterestedInFileDrag (const StringArray& f) { for (auto& p : f) if (const File x (p); x.isDirectory() || drum::Library::isAudio (x) || isMidi (x) || x.hasFileExtension ("tr31nt4")) return true; return false; }
void DrumWindow::fileDragMove (const StringArray&, int x, int y) { const auto was = std::pair { dropPad, dropPart }; drop (x, y); if (was != std::pair { dropPad, dropPart }) repaint(); }
void DrumWindow::filesDropped (const StringArray& f, int x, int y)
{
    const File one (f[0]); if (one.hasFileExtension ("tr31nt4")) { lcd.say (proc.loadKit (one) ? "HERE IT IS" : "THIS KIT COULD NOT BE READ"); refresh(); return; } if (one.isDirectory() && guide.isVisible()) setGuide (false);
    if (one.isDirectory() && sounds.isVisible() && ! proc.library.files().empty()) { sounds.addFolder (one); return; } if (one.isDirectory() && browser.isVisible()) { browser.addFolder (one); return; }
    if (isMidi (one))
    {
        const auto c = drum::ClipShelf::read (one); if (c.isEmpty()) lcd.say ("NO DRUMS IN THIS FILE"); else loadClip (proc.patternsOf (c, 1.0, drum::kPatterns - proc.chosen()), c.name); dropPad = dropPart = -1; repaint(); return;
    }
    drop (x, y); int k = dropPad >= 0 ? dropPad : proc.pad.load(); const int part = jmax (0, dropPart); if (File (f[0]).isDirectory()) { proc.setFolder (File (f[0])); lcd.say (String ((int) proc.library.files().size()) + " SOUNDS"); }
    else { proc.pad = k; for (auto& p : f) if (drum::Library::isAudio (File (p)) && k < drum::kPads) { proc.setWave (k, part, proc.library.keyFor (File (p))); if (proc.isMissing (k, part)) lcd.say ("THIS FILE COULD NOT BE READ"); ++k; } if (! proc.running.load()) proc.tap (proc.pad.load(), 0.8f); }      // several: one pad after another
    dropPad = dropPart = -1; refresh(); repaint();
}
