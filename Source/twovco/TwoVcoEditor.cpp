#include "TwoVcoEditor.h"
#include "TwoVcoImg.h"

using namespace juce;

namespace
{
const Colour kRed (0xffe5382c), kInk (0xffe9e6dc), kDim (0xff8d8b84);
Image picture (const char* name) { int size = 0; auto* data = TwoVcoImg::getNamedResource (name, size); return data != nullptr ? ImageCache::getFromMemory (data, size) : Image(); }
Font bold (float h) { return ui::Fonts::get().interBold (h); }
// the frames of a knob, each cut round just at its edge: the shadow is in the front
Image knobStrip (const char* name)
{
    static std::map<String, Image> made; auto& im = made[name]; if (im.isValid()) return im;
    const auto src = picture (name); if (src.isNull()) return {}; im = src.convertedToFormat (Image::ARGB); im.duplicateIfShared();
    const int c = im.getWidth(); const float mid = 0.5f * (float) c, edge = mid - 3.0f; Image::BitmapData px (im, Image::BitmapData::readWrite);
    for (int y = 0; y < im.getHeight(); ++y) for (int x = 0; x < c; ++x) { const float a = jlimit (0.0f, 1.0f, edge - std::hypot ((float) x + 0.5f - mid, (float) (y % c) + 0.5f - mid) + 0.5f); if (a < 1.0f) px.setPixelColour (x, y, px.getPixelColour (x, y).withMultipliedAlpha (a)); }
    return im;
}
// the places of the lamps, and the meter
const Point<int> kLamps[] { { 206, 88 }, { 1230, 88 }, { 584, 459 } };      // LFO, envelope, guitar
const Rectangle<int> kMeter { 1121, 375, 158, 90 }; const Point<float> kNeedle { 1200.0f, 488.0f };
float needleAngle (float vu)
{
    static constexpr float db[] { -30, -20, -10, -7, -5, -3, 0, 3, 5 }, deg[] { -47, -42, -27, -13, 0, 10, 20, 42, 45 };
    if (vu <= db[0]) return deg[0]; for (int i = 1; i < 9; ++i) if (vu <= db[i]) return deg[i - 1] + (deg[i] - deg[i - 1]) * (vu - db[i - 1]) / (db[i] - db[i - 1]); return deg[8];
}
constexpr int kKeysX = 148; static constexpr float kKeyW = 1254.0f / 36.0f;
const char* const kOldOn[] { "drvon", "modon", "dlyon", "revon" };
}

// ------------------------------------------------------------------ pieces
TwoVcoWindow::Control::Control (AudioProcessorValueTreeState& s, const String& id, const Image& im, bool isKnob, const String& tip) : film (im), att (s, id, *this)
{
    setSliderStyle (isKnob ? RotaryHorizontalVerticalDrag : LinearVertical); setTextBoxStyle (NoTextBox, false, 0, 0); if (isKnob) setMouseDragSensitivity (240); setPopupDisplayEnabled (true, true, nullptr); setTooltip (tip);
    if (auto* p = s.getParameter (id)) setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}
void TwoVcoWindow::Control::paint (Graphics& g)
{
    if (film.isNull()) return; g.setImageResamplingQuality (Graphics::highResamplingQuality); const float at = (float) valueToProportionOfLength (getValue());
    if (isRotary()) { const int c = film.getWidth(), n = film.getHeight() / c, f = jlimit (0, n - 1, roundToInt (at * (float) (n - 1))); g.drawImageTransformed (film.getClippedImage ({ 0, f * c, c, c }), AffineTransform::scale ((float) getWidth() / (float) c)); return; }
    const float y = 12.0f + ((float) getHeight() - 24.0f) * (1.0f - at), x = 0.5f * (float) getWidth();
    for (int i = 5; --i >= 0;) { g.setColour (Colours::black.withAlpha (0.13f)); g.fillRoundedRectangle (Rectangle<float> (27.0f + 2.0f * (float) i, 15.0f + 2.0f * (float) i).withCentre ({ x + 2.0f, y + 4.0f }), 3.0f + (float) i); }
    g.setOpacity (1.0f); g.drawImage (film, Rectangle<float> (32.0f, 20.0f).withCentre ({ x, y }));
}
void TwoVcoWindow::Key::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); if (shown) owner->light (g, r, getPosition().translated (0, -kHead).toFloat(), 1.0f, false);
    if (isMouseButtonDown()) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.reduced (3.0f), 3.0f); } else if (isMouseOver()) { g.setColour (Colours::white.withAlpha (0.10f)); g.fillRoundedRectangle (r.reduced (3.0f), 3.0f); }
}
void TwoVcoWindow::Pad::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f); const bool down = isMouseButtonDown();
    g.setColour (on ? (down ? kRed.darker (0.3f) : kRed) : down ? Colour (0xff3a1512) : Colour (isMouseOver() ? 0xff33302c : 0xff1c1b1a)); g.fillRoundedRectangle (r, 4.0f);
    if (! on) { g.setColour (Colour (0xff55524a)); g.drawRoundedRectangle (r, 4.0f, 1.0f); }
    g.setColour (on ? Colours::white : kInk);
    if (text.length() == 1 && String ("<>^v").contains (text)) { Path p; p.addTriangle (-3.5f, -4.5f, 4.5f, 0.0f, -3.5f, 4.5f); g.fillPath (p, AffineTransform::rotation (text == ">" ? 0.0f : text == "v" ? MathConstants<float>::halfPi : text == "<" ? MathConstants<float>::pi : -MathConstants<float>::halfPi).translated (r.getCentre())); return; }
    g.setFont (big ? ui::Fonts::get().anton (21.0f) : bold (11.5f)); g.drawText (text, r, Justification::centred, false);
}
void TwoVcoWindow::Wheel::paint (Graphics& g)
{
    const auto w = getLocalBounds().toFloat(); ColourGradient body (Colour (0xff040404), 0, 0, Colour (0xff040404), 0, w.getBottom(), false); body.addColour (0.4, Colour (0xff3b3b3d)); body.addColour (0.6, Colour (0xff29292b)); g.setGradientFill (body); g.fillRect (w);
    const float turn = value * 0.95f; auto y = [&w] (float a) { return w.getCentreY() - std::sin (a) * w.getHeight() * 0.5f; };
    for (int i = -16; i <= 16; ++i) { const float a = turn + (float) i * 0.16f; if (std::abs (a) > 1.45f) continue; g.setColour (Colours::black.withAlpha (0.6f * std::cos (a))); g.fillRect (1.0f, y (a), w.getWidth() - 2.0f, 1.5f); }
    g.setColour (kInk); g.fillRoundedRectangle (1.0f, y (turn) - 1.8f, w.getWidth() - 2.0f, 3.6f, 1.5f);
}
Range<float> TwoVcoWindow::Keyboard::getKeyPosition (int note, float w) const
{
    static constexpr int white[] { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 }; const int n = note % 12; const bool black = n == 1 || n == 3 || n == 6 || n == 8 || n == 10; const float x = (float) (note / 12 * 7 + white[n]) * w, b = w * getBlackNoteWidthProportion();
    return black ? Range<float> (x - 0.5f * b, x + 0.5f * b) : Range<float> (x, x + w);
}
void TwoVcoWindow::Keyboard::drawWhiteNote (int, Graphics& g, Rectangle<float> r, bool down, bool over, Colour, Colour)
{
    if (down) { g.setGradientFill ({ Colours::black.withAlpha (0.45f), 0, r.getY(), kRed.withAlpha (0.55f), 0, r.getBottom(), false }); g.fillRect (r.reduced (1.0f, 0.0f)); } else if (over) { g.setColour (kRed.withAlpha (0.15f)); g.fillRect (r.reduced (1.0f, 0.0f)); }
}
void TwoVcoWindow::Keyboard::drawBlackNote (int, Graphics& g, Rectangle<float> r, bool down, bool over, Colour)
{
    if (down || over) { g.setColour (kRed.withAlpha (down ? 0.6f : 0.2f)); g.fillRoundedRectangle (r.reduced (1.0f), 2.0f); }
}

// ------------------------------------------------------------------ the .mid file of MIDI mode
void TwoVcoWindow::Roll::refresh()
{
    if (const int v = proc.patternVersion.load(); v != version) { version = v; pat = proc.patternCopy(); repaint(); }
    if (const float p = proc.running.load() ? proc.patternPos.load() : -1.0f; std::abs (p - pos) > 0.01f) { pos = p; repaint(); }
}
void TwoVcoWindow::Roll::step (int by)
{
    auto files = TwoVcoProcessor::patternFolder().findChildFiles (File::findFiles, false, "*.mid;*.midi"); if (files.isEmpty()) return; files.sort(); int at = -1;
    for (int i = 0; i < files.size(); ++i) if (files[i].getFileNameWithoutExtension() == proc.patternName()) at = i;
    proc.loadPattern (files[at < 0 ? (by > 0 ? 0 : files.size() - 1) : (at + by + files.size()) % files.size()]);
}
void TwoVcoWindow::Roll::load()
{
    chooser = std::make_unique<FileChooser> ("Load a MIDI pattern", TwoVcoProcessor::patternFolder(), "*.mid;*.midi");
    chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [safe = SafePointer<Roll> (this)] (const FileChooser& c) { if (safe && c.getResult().existsAsFile()) safe->proc.loadPattern (c.getResult()); });
}
void TwoVcoWindow::Roll::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); g.setColour (Colour (0xff080808)); g.fillRoundedRectangle (r, 4.0f); if (pat.events.empty()) return;
    const double L = pat.lengthBeats; for (int b = 1; b < (int) L; ++b) { g.setColour (Colours::white.withAlpha (b % 4 == 0 ? 0.20f : 0.07f)); g.fillRect (r.getX() + r.getWidth() * (float) (b / L), r.getY(), 1.0f, r.getHeight()); }
    const int lo = pat.lowest - 1, hi = pat.highest + 1; const float row = r.getHeight() / (float) jmax (6, hi - lo + 1);
    for (auto& e : pat.events)
    {
        const bool now = pos >= e.start && pos < e.start + e.len; g.setColour (now ? Colours::white : kRed.withAlpha (0.45f + 0.55f * e.vel));
        g.fillRoundedRectangle (r.getX() + r.getWidth() * (float) (e.start / L) + 0.5f, r.getBottom() - row * (float) (e.offset - lo + 1) + 1.0f, jmax (2.0f, r.getWidth() * (float) (e.len / L) - 1.0f), jmax (2.0f, row - 2.0f), 2.5f);
    }
    if (pos >= 0.0f) { g.setColour (kInk); g.fillRect (r.getX() + r.getWidth() * (float) (pos / L) - 0.75f, r.getY(), 1.5f, r.getHeight()); }
}

// ------------------------------------------------------------------ putting them on the front
void TwoVcoWindow::knob (int x, int y, int radius, bool small, const char* id, const char* tip)
{
    auto* k = controls.add (new Control (proc.apvts, id, knobStrip (small ? "small_jpg" : "big_jpg"), true, tip)); const float half = (float) radius * (small ? 30.0f / 28.0f : 52.0f / 50.0f);      // the cells leave two pixels round the knob
    k->setBounds (Rectangle<float> (2.0f * half, 2.0f * half).withCentre ({ (float) x, (float) (y + kHead) }).toNearestInt()); addAndMakeVisible (k);
}
void TwoVcoWindow::slider (int x, int y, int travel, const char* id, const char* tip, bool red)
{
    auto* k = controls.add (new Control (proc.apvts, id, picture (red ? "capred_png" : "cap_png"), false, tip)); k->setBounds (x - 20, y + kHead - 12, 40, travel + 24); k->setLookAndFeel (&lnf); addAndMakeVisible (k);
}
TwoVcoWindow::Key& TwoVcoWindow::key (int x, int y, int w, int h, const char* tip, std::function<void (bool)> press, std::function<bool()> on)
{
    auto* k = keys.add (new Key); k->owner = this; k->setBounds (Rectangle<int> (w + 8, h + 8).withCentre ({ x, y + kHead })); k->setTooltip (tip); k->press = std::move (press); k->lit = std::move (on); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); addAndMakeVisible (k); return *k;
}
void TwoVcoWindow::choose (const char* id, int i) { if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); p->endChangeGesture(); } }
void TwoVcoWindow::toggle (int x, int y, const char* id, const char* tip, int w, int h) { key (x, y, w, h, tip, [this, id] (bool down) { if (down) choose (id, choice (id) > 0 ? 0 : 1); }, [this, id] { return choice (id) > 0; }); }
void TwoVcoWindow::option (int x, int y, const char* id, int v, const char* tip, int w, int h) { key (x, y, w, h, tip, [this, id, v] (bool down) { if (down) choose (id, v); }, [this, id, v] { return choice (id) == v; }); }
ScreenField& TwoVcoWindow::field (Component& on, Rectangle<int> r, const char* id, const char* name, const char* tip) { auto* f = fields.add (new ScreenField (proc.apvts, id, name, tip)); f->setBounds (r); on.addAndMakeVisible (f); return *f; }
TwoVcoWindow::Pad& TwoVcoWindow::pad (Component& on, Rectangle<int> r, const String& text, const String& tip, std::function<void()> press, std::function<bool()> isOn)
{
    auto* k = pads.add (new Pad); k->setBounds (r); k->text = text; k->setTooltip (tip); k->press = std::move (press); k->isOn = std::move (isOn); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); on.addAndMakeVisible (k); return *k;
}

// the same places as in the script that renders it (blender/2vc0/v2/sov_front.py)
void TwoVcoWindow::buildFront()
{
    const int s = 74, t = 104, a = 236, b = 290;
    slider (92, s, t, "lfoamount", "How far the LFO moves whatever has LFO MOD lit"); slider (152, s, t, "lfofreq", "How fast it goes");
    { static const char* tips[] { "LFO: a ramp up", "LFO: a square", "LFO: a triangle", "LFO: a saw, falling" }; for (int i = 0; i < 4; ++i) option (roundToInt (72 + 45.5f * (float) i), a, "lfowave", i, tips[i]); }
    option (118, b, "lforange", 0, "The LFO from 50 seconds to 2 times a second"); option (164, b, "lforange", 1, "The LFO from 3 seconds to 30 times a second");
    knob (310, 128, 38, false, "v1tune", "Pitch of VCO 1, two octaves each way"); toggle (281, b, "v1ar", "The envelope moves the pitch of VCO 1"); toggle (339, b, "v1lfo", "The LFO moves the pitch of VCO 1");
    knob (455, 128, 38, false, "v2tune", "Pitch of VCO 2, two octaves each way"); slider (540, s, t, "v2fine", "VCO 2 a little out of tune with VCO 1"); slider (592, s, t, "v2pw", "The width of VCO 2's square");
    option (426, a, "v2wave", 0, "VCO 2: ramp"); option (484, a, "v2wave", 1, "VCO 2: square"); toggle (540, a, "v2sync", "VCO 1 restarts VCO 2 every cycle: move the pitch of VCO 2 and it tears"); toggle (592, a, "v2pwm", "The LFO moves the width");
    toggle (426, b, "v2ar", "The envelope moves the pitch of VCO 2"); toggle (484, b, "v2lfo", "The LFO moves the pitch of VCO 2");
    { const std::pair<const char*, const char*> m[] { { "mix1", "How much of VCO 1" }, { "mix2", "How much of VCO 2" }, { "mixnoise", "How much noise" }, { "mixext", "How much of the guitar or bass at the input goes through the filter" } }; for (int i = 0; i < 4; ++i) slider (653 + 48 * i, s, 216, m[i].first, m[i].second, true); }
    knob (904, 140, 50, false, "cutoff", "Cut off frequency of the filter"); knob (1012, 128, 25, true, "q", "Resonance");
    option (988, a, "vcfmode", 0, "Low pass"); option (1032, a, "vcfmode", 1, "Band pass"); toggle (875, b, "vcfar", "The envelope opens the filter"); toggle (933, b, "vcflfo", "The LFO moves the filter");
    slider (1082, s, t, "attack", "Attack"); slider (1138, s, t, "release", "Release"); slider (1194, s, t, "aramount", "How far the envelope moves whatever has AR MOD lit");
    option (1108, a, "armode", 0, "The envelope stays up while the key is down"); option (1166, a, "armode", 1, "The envelope goes up and comes straight down"); toggle (1108, b, "arrepeat", "The envelope starts again by itself while the key is down");
    key (1166, b, 30, 22, "Fires the envelope once, without a key", [this] (bool down) { choose ("oneshot", down ? 1 : 0); }, [this] { return choice ("oneshot") > 0; });
    slider (1292, s, t, "initial", "How open the output is with no key down: a drone"); slider (1354, s, t, "volume", "Volume", true); toggle (1294, b, "vcaar", "The envelope opens the output"); toggle (1352, b, "vcalfo", "The LFO moves the output: tremolo");
    // ---- second row
    slider (406, 402, 56, "ingain", "Level of the guitar or bass. Send it to the side chain input of this instrument"); slider (460, 402, 56, "inthr", "How loud it has to play to count as a note");
    option (508, 413, "track", 0, "The guitar plays nothing", 24, 18); option (546, 413, "track", 1, "Each note of the guitar fires the envelope; the pitch is the keyboard's", 24, 18); option (584, 413, "track", 2, "The guitar plays the synth: one note at a time", 24, 18); toggle (508, 463, "quant", "Its pitch goes to the nearest semitone", 24, 18);
    { const std::pair<const char*, const char*> m[] { { "glide", "How long it takes from one note to the next" }, { "kbdtrack", "How much the filter follows the keys" }, { "velocity", "How much the force of the keys counts" }, { "bendrange", "How many semitones the wheel bends" } }; for (int i = 0; i < 4; ++i) slider (632 + 40 * i, 402, 56, m[i].first, m[i].second); }
    for (int i = 0; i < 5; ++i) option (794 + 25 * i, 440, "octave", i - 2, "Octave of the whole synth", 15, 22);
    knob (1006, 438, 28, true, "age", "From new to forty years in a shed: out of tune, tired filter, a leaking output, hum and crackle. The front ages with it");
}
void TwoVcoWindow::buildSteps()
{
    static const char* modes[] { "OFF", "UP", "DOWN", "UP DOWN", "RANDOM", "AS PLAYED", "STEPS", "MIDI FILE" }; int x = 16;
    for (int i = 0; i < 8; ++i) { pad (stepBox, { x, 8, 92, 34 }, modes[i], i == 0 ? "The keys play it" : i < 6 ? "Arpeggiator: the order in which it plays the keys you hold" : i == 6 ? "The pattern below, from the key you hold" : "A .mid file, from the key you hold", [this, i] { choose ("arpmode", i); }, [this, i] { return choice ("arpmode") == i; }); x += i == 0 || i == 5 ? 102 : 94; }
    { const std::tuple<const char*, const char*, const char*> f[] { { "arprate", "STEP", "How long a step is" }, { "arpgate", "GATE", "How long its notes are held" }, { "arpswing", "SWING", "Every other step comes later" }, { "arpoct", "OCTAVES", "How many octaves the arpeggio covers" }, { "arplatch", "HOLD", "It goes on when you let go of the keys" } }; x += 10; for (auto& [id, name, tip] : f) { field (stepBox, { x, 8, 125, 34 }, id, name, tip); x += 127; } }
    // ---- left: the pattern, and what writes one by itself
    const int w = 226, h = 29; int y = 4; auto half = [&] (int i) { return Rectangle<int> (16 + i * w / 2, y, w / 2, h); };
    field (gridBox, half (0), "pattern", "PATTERN", "The pattern in the grid. While one plays, another waits for its end"); { auto* f = fields.add (new ScreenField ("STEPS", "How many steps it has: drag", [this] { return grid.length(); }, [this] (int n) { grid.setLength (n); }, 1, acid::kSteps)); f->setBounds (half (1)); gridBox.addAndMakeVisible (f); } y += h + 2;
    { const std::tuple<const char*, const char*, int, int> m[] { { "<", "Everything a step earlier", -1, 0 }, { ">", "Everything a step later", 1, 0 }, { "v", "Everything a semitone down", 0, -1 }, { "^", "Everything a semitone up", 0, 1 } }; for (int i = 0; i < 4; ++i) { const auto [t, tip, st, no] = m[i]; pad (gridBox, { 16 + i * w / 4, y, w / 4, h }, t, tip, [this, st = st, no = no] { grid.shift (st, no); }); } } y += h + 12;
    pad (gridBox, { 16, y, w, 52 }, "RANDOM", "A new pattern out of nowhere, with what is set below. UNDO brings the old one back", [this] { grid.remember(); proc.randomise(); }).big = true; y += 56;
    field (gridBox, { 16, y, w, h }, "scale", "SCALE", "The notes RANDOM and MUTATE choose from"); y += h; field (gridBox, { 16, y, w, h }, "density", "DENSITY", "How many of the steps have a note"); y += h;
    field (gridBox, half (0), "rndacc", "ACCENTS", "How many of the new notes have an accent"); field (gridBox, half (1), "rndslide", "SLIDES", "How many of them slide"); y += h + 5;
    pad (gridBox, { 16, y, w, 34 }, "MUTATE", "Changes a few steps and leaves the rest: press it again and again", [this] { grid.remember(); proc.mutate(); });
    // ---- right: what is done to it, and the grid
    { const std::tuple<const char*, const char*, std::function<void()>> acts[] { { "UNDO", "Undo the last change to a pattern", [this] { grid.undo(); } }, { "REDO", "Redo it", [this] { grid.redo(); } }, { "COPY", "Copy this pattern", [this] { grid.copy(); } }, { "PASTE", "Paste it into this one", [this] { grid.paste(); } }, { "DOUBLE", "Twice as long: the second half repeats the first", [this] { grid.twice(); } }, { "REVERSE", "The notes in the opposite order", [this] { grid.reverse(); } }, { "CLEAR", "Empty the pattern", [this] { grid.clear(); } }, { "DRAG AS MIDI", "Drag it to a track of your DAW", {} } };
      for (int i = 0; i < 8; ++i) { auto& k = pad (gridBox, { 256 + 62 + 92 * i, 4, i == 7 ? 116 : 88, 26 }, std::get<0> (acts[i]), std::get<1> (acts[i]), std::get<2> (acts[i])); if (i == 7) k.drag = [this] { DragAndDropContainer::performExternalDragDropOfFiles ({ proc.exportMidi (proc.chosen()).getFullPathName() }, false, this); }; } }
    grid.setBounds (256, 34, kW - 272, 284); gridBox.addAndMakeVisible (grid);
    // ---- MIDI FILE
    pad (midiBox, { 16, 4, 110, 28 }, "LOAD", "Load a .mid file, or drop it on the grid. It is copied to the folder of patterns", [this] { roll.load(); }); pad (midiBox, { 130, 4, 34, 28 }, "<", "Previous file of the folder", [this] { roll.step (-1); }); pad (midiBox, { 166, 4, 34, 28 }, ">", "Next file of the folder", [this] { roll.step (1); });
    pad (midiBox, { 204, 4, 110, 28 }, "FOLDER", "Open the folder of patterns", [] { TwoVcoProcessor::patternFolder().startAsProcess(); }); roll.setBounds (16, 38, kW - 32, 280); midiBox.addAndMakeVisible (roll);
    midiBox.draw = [this] (Graphics& g) { g.setColour (kInk); g.setFont (bold (15.0f)); const int bars = roundToInt (roll.pat.lengthBeats / 4.0); g.drawText (roll.pat.name + "   " + String (jmax (1, bars)) + (bars > 1 ? " bars" : " bar"), Rectangle<int> (330, 4, 700, 28), Justification::centredLeft); };
    gridBox.setBounds (0, 48, kW, 322); midiBox.setBounds (0, 48, kW, 322); stepBox.addChildComponent (gridBox); stepBox.addChildComponent (midiBox);
}
// the effects of the first version, for the sessions and sounds that use them
void TwoVcoWindow::buildOldEffects()
{
    struct F { const char *id, *name, *tip; }; auto group = [this] (int& x, int y, int w, const char* id, const char* name, std::initializer_list<F> list)
    {
        pad (oldBox, { x, y, 112, 32 }, name, "On or off", [this, id] { choose (id, choice (id) > 0 ? 0 : 1); }, [this, id] { return choice (id) > 0; }); x += 114; for (auto& f : list) { field (oldBox, { x, y, w, 32 }, f.id, f.name, f.tip); x += w; } x += 14;
    };
    int x = 16; group (x, 26, 146, "drvon", "DISTORTION", { { "drive", "DRIVE", "How much" }, { "drvtone", "TONE", "Dark or bright" }, { "drvmix", "MIX", "With the clean sound" } });
    group (x, 26, 146, "modon", "MODULATION", { { "modtype", "TYPE", "Flanger, phaser or chorus" }, { "modrate", "RATE", "How fast" }, { "moddepth", "DEPTH", "How far" }, { "modfb", "FEEDBACK", "How much of it goes round again" }, { "modmix", "MIX", "With the dry sound" } });
    x = 16; group (x, 60, 106, "dlyon", "DELAY", { { "dlysync", "SYNC", "On: follows the tempo" }, { "dlydiv", "NOTE", "With SYNC: how long" }, { "dlytime", "TIME", "Without SYNC: how long" }, { "dlyfb", "REPEAT", "How many repeats" }, { "dlytone", "TONE", "Dark or bright" }, { "dlymix", "MIX", "With the dry sound" }, { "dlypp", "PING", "From one side to the other" } });
    group (x, 60, 106, "revon", "REVERB", { { "revsize", "SIZE", "The room" }, { "revdecay", "DECAY", "How long it lasts" }, { "revdamp", "DAMP", "How soon it goes dark" }, { "revmix", "MIX", "With the dry sound" } });
    oldBox.draw = [] (Graphics& g) { g.setColour (kDim); g.setFont (bold (10.5f)); g.drawText ("THIS SOUND USES THE EFFECTS OF THE FIRST 2VC0. THEY COME AFTER THE PEDALS", Rectangle<int> (18, 6, 900, 16), Justification::centredLeft); };
}
bool TwoVcoWindow::oldEffectsOn() const { for (auto* id : kOldOn) if (choice (id) > 0) return true; return false; }

// ------------------------------------------------------------------ the window
TwoVcoWindow::TwoVcoWindow (TwoVcoProcessor& p) : proc (p), grid (p), roll (p), keyboard (p.keyboardState, MidiKeyboardComponent::horizontalKeyboard), pedals (p.apvts, p.row, kRed), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf); getProperties().set ("accent", kRed.toString()); lit = picture ("lit_jpg"); wear();
    addAndMakeVisible (presets); addAndMakeVisible (compare); addAndMakeVisible (sizeBtn); for (auto* c : std::initializer_list<Component*> { &stepBox, &keyBox, &oldBox, &advPanel }) addChildComponent (c); addAndMakeVisible (pedals); advPanel.setWaveView (true);
    presets.onStep = [this] (int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n); showPreset(); }; presets.onOpen = [this] { presetMenu(); };
    { const std::tuple<const char*, const char*, int> d[kDrawers] { { "STEPS", "The arpeggiator and the patterns of steps", 72 }, { "PEDALS", "The pedals. Hidden, they keep working", 78 }, { "KEYS", "The keyboard and its wheel", 62 }, { "ADVANCED", "Analyser, six-band EQ and limiter", 98 } }; int x = 1052; for (int i = 0; i < kDrawers; ++i) { auto [t, tip, w] = d[i]; pad (*this, { x, 10, w, 30 }, t, tip, [this, i] { open ((Drawer) i, ! isOpen (i)); }, [this, i] { return isOpen (i); }); x += w + 3; } }
    buildFront(); buildSteps(); buildOldEffects();
    // ---- the keyboard
    keyBox.draw = [this] (Graphics& g) { g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (deck, keyBox.getLocalBounds().toFloat()); };
    bend.setBounds (76, 36, 30, 104); bend.setTooltip ("Pitch"); bend.setMouseCursor (MouseCursor::UpDownResizeCursor); bend.moved = [this] { proc.handWheel (bend.value); }; keyBox.addAndMakeVisible (bend);
    for (int c : { (int) MidiKeyboardComponent::whiteNoteColourId, (int) MidiKeyboardComponent::blackNoteColourId, (int) MidiKeyboardComponent::keySeparatorLineColourId, (int) MidiKeyboardComponent::shadowColourId, (int) MidiKeyboardComponent::mouseOverKeyOverlayColourId, (int) MidiKeyboardComponent::keyDownOverlayColourId }) keyboard.setColour (c, Colours::transparentBlack);
    keyboard.setBlackNoteWidthProportion (20.0f / kKeyW); keyboard.setBlackNoteLengthProportion (106.0f / 176.0f); keyboard.setKeyWidth (kKeyW); keyboard.setScrollButtonsVisible (false); keyboard.setBounds (kKeysX, 6, 1254, 176); keyboard.setAvailableRange (36, 96); keyboard.setWantsKeyboardFocus (false); keyboard.setVelocity (0.85f, true); keyBox.addAndMakeVisible (keyboard);

    const int was = proc.apvts.state.getProperty ("drawers", 1 << Keys); for (int i = 0; i < kDrawers; ++i) shownDrawer[(size_t) i] = (was >> i & 1) != 0;
    oldShown = oldEffectsOn(); shownPreset = proc.getCurrentProgram(); showPreset(); pedals.onSize = [this] { lay(); if (changedSize) changedSize(); }; lay(); refresh(); startTimerHz (30);
}
TwoVcoWindow::~TwoVcoWindow() { for (auto* c : controls) c->setLookAndFeel (nullptr); setLookAndFeel (nullptr); }

// what is open, one under the other
void TwoVcoWindow::lay()
{
    int y = kHead + kFace, flags = 0; Component* const boxes[kDrawers] { &stepBox, &pedals, &keyBox, &advPanel };
    for (int d : { (int) Keys, (int) Steps, (int) Fx, (int) Advanced })
    {
        auto* c = boxes[d]; if (d == Fx) { c->setTopLeftPosition ((kW - c->getWidth()) / 2, y + 6); y += c->getHeight() + 14; oldBox.setVisible (oldShown); if (oldShown) { oldBox.setBounds (0, y - 6, kW, 98); y += 98; } continue; }      // hidden, their names stay
        c->setVisible (isOpen (d)); if (! isOpen (d)) continue;
        c->setBounds (0, y, kW, kTall[d]); y += kTall[d]; flags |= 1 << d;
    }
    proc.apvts.state.setProperty ("drawers", flags, nullptr); setSize (kW, y); repaint();
}
void TwoVcoWindow::open (Drawer d, bool now) { if (d == Fx) { pedals.setOpen (now); return; } shownDrawer[(size_t) d] = now; lay(); if (changedSize) changedSize(); }
void TwoVcoWindow::mode()      // which of the two is under the modes
{
    const int m = choice ("arpmode"); if (std::exchange (shownMode, m) == m) return; gridBox.setVisible (m != 7); midiBox.setVisible (m == 7); gridBox.setAlpha (m == 6 ? 1.0f : 0.45f);
}
void TwoVcoWindow::resized()
{
    sizeBtn.setBounds (1396, 16, 18, 18); compare.setBounds (Rectangle<int> (880, 0, compare.width(), kHead).withSizeKeepingCentre (compare.width(), compare.kHeight)); presets.setBounds (Rectangle<int> (420, 0, 440, kHead).withSizeKeepingCentre (440, 36));
}
// that piece of the picture with everything lit, drawn where g has it
void TwoVcoWindow::light (Graphics& g, Rectangle<float> to, Point<float> from, float level, bool round) const
{
    Graphics::ScopedSaveState keep (g); Path p; if (round) p.addEllipse (to); else p.addRoundedRectangle (to, 4.0f); g.reduceClipRegion (p); g.setOpacity (level); g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (lit, Rectangle<float> ((float) kW, (float) kFace).withPosition (to.getPosition() - from));
}
// CONDITION in the picture: new, half way and at the end of its days, one over the other
void TwoVcoWindow::wear()
{
    const int at = roundToInt (4.0f * proc.apvts.getRawParameterValue ("age")->load()); if (std::exchange (wornAt, at) == at) return; const float a = (float) at / 40.0f;
    auto blend = [] (const Image& below, const Image& above, float k) { if (k <= 0.0f) return below; auto im = below.createCopy(); Graphics g (im); g.setOpacity (jmin (1.0f, k)); g.drawImageAt (above, 0, 0); return im; };
    face = a <= 0.5f ? blend (picture ("new_jpg"), picture ("mid_jpg"), 2.0f * a) : blend (picture ("mid_jpg"), picture ("old_jpg"), 2.0f * a - 1.0f); deck = blend (picture ("keys_jpg"), picture ("keysold_jpg"), a); repaint();
}
void TwoVcoWindow::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0c0c0d)); g.setImageResamplingQuality (Graphics::highResamplingQuality); paintMakerLogo (g, { 10, 3, 122, (float) kHead - 6 }); paintMeter (g, { kW - 16, 9, 4, kHead - 18 }, outLv);
    g.setOpacity (1.0f); g.drawImage (face, Rectangle<float> (0, (float) kHead, (float) kW, (float) kFace));
    for (int i = 0; i < 3; ++i) if (lamps[(size_t) i] > 0) { const auto c = kLamps[i].toFloat(); light (g, Rectangle<float> (15.0f, 15.0f).withCentre (c.translated (0, (float) kHead)), c - Point<float> (7.5f, 7.5f), (float) lamps[(size_t) i] / 12.0f, true); }
    Graphics::ScopedSaveState keep (g); g.reduceClipRegion (kMeter.translated (0, kHead)); const float t = degreesToRadians (needleAngle (needle)); const auto o = kNeedle.translated (0, (float) kHead); const Point<float> d (std::sin (t), -std::cos (t));
    g.setColour (Colours::black.withAlpha (0.22f)); g.drawLine ({ o + d * 20.0f + Point<float> (3, 4), o + d * 92.0f + Point<float> (3, 4) }, 2.0f); g.setColour (Colour (0xff15110c)); g.drawLine ({ o + d * 20.0f, o + d * 94.0f }, 1.7f);
}
void TwoVcoWindow::showPreset()
{
    const int i = proc.getCurrentProgram(); presets.show (proc.getProgramName (i), false); shownPreset = i; if (const bool old = oldEffectsOn(); std::exchange (oldShown, old) != old) { lay(); if (changedSize) changedSize(); }
}
void TwoVcoWindow::presetMenu()
{
    PopupMenu m; for (int i = 0; i < proc.getNumPrograms(); ++i) m.addItem (i + 1, proc.getProgramName (i), true, i == proc.getCurrentProgram());
    m.setLookAndFeel (&lnf); presets.show (proc.getProgramName (proc.getCurrentProgram()), true);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presets).withParentComponent (this), [safe = SafePointer<TwoVcoWindow> (this)] (int r) { if (! safe) return; if (r > 0) safe->proc.setCurrentProgram (r - 1); safe->showPreset(); });
}
void TwoVcoWindow::refresh()
{
    if (meterMoved (outLv, proc.outLevel.load())) repaint (kW - 18, 7, 8, kHead - 14); if (shownPreset != proc.getCurrentProgram()) showPreset();
    if (! oldShown && oldEffectsOn()) { oldShown = true; lay(); if (changedSize) changedSize(); }      // the host, or the other side of A / B, put one on
    const float vu = jlimit (-30.0f, 5.0f, Decibels::gainToDecibels (proc.outLevel.load(), -60.0f) + 6.0f); if (const float to = needle + (vu > needle ? 0.45f : 0.16f) * (vu - needle); std::abs (to - needle) > 0.02f) { needle = to; repaint (kMeter.translated (0, kHead)); }      // 0 VU: peaks at -6 dBFS
    const float levels[] { jlimit (0.0f, 1.0f, 0.5f + 0.5f * proc.lfoMeter.load()), jlimit (0.0f, 1.0f, proc.envMeter.load()), jlimit (0.0f, 1.0f, 2.5f * proc.inLevel.load()) };
    for (size_t i = 0; i < 3; ++i) if (const int l = roundToInt (12.0f * levels[i]); std::exchange (lamps[i], l) != l) repaint (Rectangle<int> (18, 18).withCentre (kLamps[i].translated (0, kHead)));
    for (auto* k : keys) if (const bool l = k->lit(); std::exchange (k->shown, l) != l) k->repaint();
    wear(); mode(); if (bend.isShowing()) bend.set (proc.bendNow()); for (auto* f : fields) f->refresh(); for (auto* k : pads) k->refresh(); if (isOpen (Steps)) { grid.refresh(); const int v = roll.version; roll.refresh(); if (v != roll.version) midiBox.repaint(); } pedals.refresh();
}
