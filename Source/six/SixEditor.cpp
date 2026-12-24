#include "SixEditor.h"
#include "SixImg.h"

using namespace juce;

namespace
{
const Colour kBlue (0xff45a6ff);
Image picture (const char* name) { int size = 0; auto* data = SixImg::getNamedResource (name, size); return data != nullptr ? ImageCache::getFromMemory (data, size) : Image(); }
Image roundStrip (const char* name)
{
    static std::map<String, Image> made; auto& im = made[name]; if (im.isNull()) { int size = 0; if (auto* data = SixImg::getNamedResource (name, size)) im = loadRoundFilmStrip (data, size); } return im;
}
Point<int> voiceLamp (int i) { return { 74 + 25 * (i % 6), 152 + 17 * (i / 6) }; }
}

// ------------------------------------------------------------------ pieces
SixWindow::FilmKnob::FilmKnob (AudioProcessorValueTreeState& s, const String& id, const Image& strip, const String& tip) : film (strip), att (s, id, *this)
{
    setSliderStyle (RotaryHorizontalVerticalDrag); setTextBoxStyle (NoTextBox, false, 0, 0); setMouseDragSensitivity (240); setPopupDisplayEnabled (true, true, nullptr); setTooltip (tip);
    if (auto* p = s.getParameter (id)) setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}
void SixWindow::FilmKnob::paint (Graphics& g)
{
    if (film.isNull()) return; const int c = film.getWidth(), n = film.getHeight() / c, f = jlimit (0, n - 1, roundToInt (valueToProportionOfLength (getValue()) * (n - 1)));
    g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImageTransformed (film.getClippedImage ({ 0, f * c, c, c }), AffineTransform::scale ((float) getWidth() / (float) c));
}
void SixWindow::Key::paint (Graphics& g)
{
    const bool down = isMouseButtonDown(); if (! down && ! isMouseOver()) return;
    g.setColour (down ? Colours::black.withAlpha (0.32f) : Colours::white.withAlpha (0.22f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 2.5f);
}
void SixWindow::Wheel::mouseDrag (const MouseEvent& e) { value = jlimit (springs ? -1.0f : 0.0f, 1.0f, from - (float) e.getDistanceFromDragStartY() / (springs ? 38.0f : 76.0f)); moved(); repaint(); }
void SixWindow::Wheel::mouseUp (const MouseEvent&) { if (springs) { value = 0.0f; moved(); } repaint(); }
void SixWindow::Wheel::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); g.setColour (Colour (0xff020408)); g.fillRoundedRectangle (r, 5.0f);
    const auto w = r.reduced (4.0f, 3.0f); ColourGradient body (Colour (0xff05070c), 0, w.getY(), Colour (0xff05070c), 0, w.getBottom(), false); body.addColour (0.42, Colour (0xff3a424f)); body.addColour (0.6, Colour (0xff272d38)); g.setGradientFill (body); g.fillRoundedRectangle (w, 3.0f);
    // the ridges go round with it, closer together towards the edges
    const float turn = (springs ? value : value * 2.0f - 1.0f) * 0.95f; auto y = [&w] (float a) { return w.getCentreY() - std::sin (a) * w.getHeight() * 0.5f; };
    for (int i = -16; i <= 16; ++i) { const float a = turn + (float) i * 0.16f; if (std::abs (a) > 1.45f) continue; g.setColour (Colours::black.withAlpha (0.55f * std::cos (a))); g.fillRect (w.getX() + 1.0f, y (a), w.getWidth() - 2.0f, 1.4f); }
    g.setColour (kBlue); g.fillRoundedRectangle (w.getX() + 1.0f, y (turn) - 1.8f, w.getWidth() - 2.0f, 3.6f, 1.5f);
}

void SixWindow::Keyboard::drawBlackNote (int, Graphics& g, Rectangle<float> r, bool down, bool over, Colour)
{
    g.setColour (Colour (0xff020306)); g.fillRoundedRectangle (r.withTrimmedTop (-4.0f), 2.5f); const auto top = r.reduced (2.5f, 0.0f).withTrimmedBottom (down ? 4.0f : 7.0f).withTrimmedTop (-4.0f);
    g.setGradientFill ({ down ? kBlue.darker (0.6f) : Colour (0xff0d1119), 0, r.getY(), down ? kBlue : Colour (over ? 0xff34465f : 0xff2b313c), 0, r.getBottom(), false }); g.fillRoundedRectangle (top, 2.0f);
}
void SixWindow::Pad::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f); const bool down = isMouseButtonDown(), hover = isMouseOver();
    g.setColour (on ? (down ? fill.darker (0.3f) : fill) : down ? fill.withMultipliedBrightness (0.5f) : hover ? Colour (0xff1c3354) : Colour (0xff101a2a)); g.fillRoundedRectangle (r, 4.0f);
    if (! on) { g.setColour (fill.withAlpha (0.55f)); g.drawRoundedRectangle (r, 4.0f, 1.0f); }
    g.setColour (on ? Colour (0xff04101f) : Colours::white);
    if (text.length() == 1 && String ("<>^v").contains (text))
    {
        Path p; p.addTriangle (-3.5f, -4.5f, 4.5f, 0.0f, -3.5f, 4.5f); g.fillPath (p, AffineTransform::rotation (text == ">" ? 0.0f : text == "v" ? MathConstants<float>::halfPi : text == "<" ? MathConstants<float>::pi : -MathConstants<float>::halfPi).translated (r.getCentre())); return;
    }
    g.setFont (ui::Fonts::get().interBold (big ? 13.5f : 11.5f)); g.drawText (text, r.withTrimmedLeft (hasLamp ? 12.0f : 0.0f), Justification::centred, false);
    if (hasLamp) { const auto c = r.withWidth (22.0f).getCentre(); g.setColour (lamp ? Colour (0xffff3a24) : Colour (0xff3a0f10)); g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (c)); if (lamp) { g.setColour (Colour (0xffff3a24).withAlpha (0.25f)); g.fillEllipse (Rectangle<float> (14.0f, 14.0f).withCentre (c)); } }
}

// ------------------------------------------------------------------ putting them on the front
void SixWindow::knob (int x, int y, bool small, int half, const char* id, const char* tip)
{
    auto* k = knobs.add (new FilmKnob (proc.apvts, id, roundStrip (small ? "band_jpg" : "main_jpg"), tip)); k->setBounds (Rectangle<int> (2 * half, 2 * half).withCentre ({ x, y + kHead })); addAndMakeVisible (k);
}
void SixWindow::field (Component& on, Rectangle<int> r, const char* id, const char* name, const char* tip) { auto* f = fields.add (new ScreenField (proc.apvts, id, name, tip)); f->setBounds (r); on.addAndMakeVisible (f); }
SixWindow::Pad& SixWindow::pad (Component& on, Rectangle<int> r, const String& text, const String& tip, std::function<void()> press, std::function<bool()> isOn)
{
    auto* k = pads.add (new Pad); k->setBounds (r); k->text = text; k->setTooltip (tip); k->press = std::move (press); k->isOn = std::move (isOn); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); on.addAndMakeVisible (k); return *k;
}
void SixWindow::key (int x, int y, int w, int lamps, int step, const char* tip, std::function<void()> press, std::function<int()> on)
{
    auto* k = keys.add (new Key); k->setBounds (Rectangle<int> (w, 18).withCentre ({ x, y + kHead })); k->setTooltip (tip); k->press = std::move (press); k->lit = std::move (on);
    for (int i = 0; i < lamps; ++i) k->lamps.push_back ({ x + roundToInt (((float) i - (float) (lamps - 1) * 0.5f) * (float) step), y - 19 });
    k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); addAndMakeVisible (k);
}
void SixWindow::choose (const char* id, int i) { if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); p->endChangeGesture(); } }
void SixWindow::toggle (int x, int y, int w, const char* id, const char* tip) { key (x, y, w, 1, 0, tip, [this, id] { choose (id, choice (id) > 0 ? 0 : 1); }, [this, id] { return choice (id) > 0 ? 1 : 0; }); }
void SixWindow::choices (int x, int y, int w, int step, const char* id, int first, const char* tip)
{
    const int n = proc.apvts.getParameter (id)->getNumSteps(); key (x, y, w, n - first, step, tip, [this, id, n] { choose (id, (choice (id) + 1) % n); }, [this, id, first] { const int i = choice (id) - first; return i < 0 ? 0 : 1 << i; });
}

// ------------------------------------------------------------------ the window
SixWindow::SixWindow (SixProcessor& p) : proc (p), roll (p), keyboard (p.keyboard, MidiKeyboardComponent::horizontalKeyboard), pedals (p.apvts, p.row, kBlue), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf); getProperties().set ("accent", kBlue.toString()); face = picture ("panel_jpg"); lit = picture ("lit_jpg");
    addAndMakeVisible (presets); addAndMakeVisible (compare); addAndMakeVisible (sizeBtn); for (auto* c : std::initializer_list<Component*> { &arpBox, &seqBox, &keyBox, &advPanel }) addChildComponent (c); addAndMakeVisible (pedals); advPanel.setWaveView (true);
    presets.onStep = [this] (int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n); showPreset(); }; presets.onOpen = [this] { presetMenu(); };

    // ---- first row: the slow triangles and the two oscillators. The knob of the strip has a radius of 32 in a cell of 86
    struct K { int x; const char *id, *tip; };
    for (auto& k : { K { 300, "speed12", "How fast LFO I and LFO II go. One moves VCO A and the other VCO B, and they never quite agree" }, K { 390, "depth12", "How far they move the pitch" },
                     K { 546, "speed3", "How fast LFO III goes" }, K { 666, "depth3", "How far it moves whatever is lit below" },
                     K { 842, "awidth", "The width of VCO A's pulse, from a square to a sliver" }, K { 948, "alevel", "How much of VCO A" },
                     K { 1090, "bwidth", "The width of VCO B's pulse" }, K { 1184, "blevel", "How much of VCO B" }, K { 1278, "coarse", "VCO B up, in semitones" }, K { 1370, "fine", "VCO B a little out of tune with VCO A" } }) knob (k.x, 87, false, 32, k.id, k.tip);
    toggle (284, 164, 40, "alfo", "LFO I moves the pitch of VCO A"); toggle (345, 164, 40, "blfo", "LFO II moves the pitch of VCO B"); toggle (406, 164, 40, "wheel12", "The modulation wheel brings the vibrato in");
    choices (496, 164, 40, 28, "shape3", 0, "LFO III: triangle or square"); toggle (556, 164, 40, "apwm", "LFO III moves the pulse width of VCO A"); toggle (608, 164, 40, "bpwm", "LFO III moves the pulse width of VCO B"); toggle (660, 164, 40, "lfo3vcf", "LFO III moves the filter"); toggle (712, 164, 40, "wheel3", "The modulation wheel brings LFO III in");
    choices (806, 164, 44, 23, "afoot", 0, "VCO A: 16, 8 or 4 feet"); choices (1090, 164, 44, 23, "bfoot", 0, "VCO B: 16, 8 or 4 feet");
    auto wave = [this] (int x, const char* id, int bit, const char* tip) { key (x, 164, 40, 1, 0, tip, [this, id, bit] { choose (id, choice (id) ^ bit); }, [this, id, bit] { return (choice (id) & bit) != 0 ? 1 : 0; }); };
    wave (876, "awave", 1, "VCO A: saw. Both waves can sound at once"); wave (931, "awave", 2, "VCO A: pulse. Both waves can sound at once"); wave (1184, "bwave", 1, "VCO B: saw. Both waves can sound at once"); wave (1278, "bwave", 2, "VCO B: pulse. Both waves can sound at once");
    toggle (986, 164, 40, "abend", "The pitch wheel bends VCO A"); toggle (1370, 164, 40, "bbend", "The pitch wheel bends VCO B");

    // ---- second row
    for (auto& k : { K { 74, "tune", "Tuning of the whole instrument" }, K { 172, "volume", "Volume" }, K { 295, "noise", "Noise, into the filter with the oscillators" },
                     K { 530, "reso", "Resonance. Past two thirds the filter sings by itself" }, K { 630, "track", "How much the filter follows the keys" }, K { 728, "envamt", "How far the envelope opens the filter" },
                     K { 856, "attack", "Attack" }, K { 948, "decay", "Decay" }, K { 1040, "sustain", "Sustain" }, K { 1132, "release", "Release" } }) knob (k.x, 288, false, 36, k.id, k.tip);
    knob (422, 288, false, 47, "cutoff", "Cut off frequency");
    key (1228, 301, 44, 2, 30, "What the envelope drives: the loudness, the filter or both", [this] { choose ("envto", (choice ("envto") + 1) % 3); }, [this] { const int e = choice ("envto"); return (e > 0 ? 1 : 0) | (e != 1 ? 2 : 0); });
    toggle (1324, 301, 44, "vellevel", "The harder you play, the louder and brighter"); toggle (1382, 301, 44, "velattack", "The harder you play, the faster the attack");

    // ---- ENCORE
    toggle (186, 447, 40, "second", "An envelope of its own for the filter, with the four knobs beside");
    for (auto& k : { K { 254, "attack2", "Attack of the filter envelope" }, K { 316, "decay2", "Decay of the filter envelope" }, K { 378, "sustain2", "Sustain of the filter envelope" }, K { 440, "release2", "Release of the filter envelope" },
                     K { 686, "detune", "How far apart the voices of a unison are" }, K { 748, "spread", "Opens the voices from left to right" }, K { 810, "vintage", "Forty years of use: every voice a little different" } }) knob (k.x, 436, true, 26, k.id, k.tip);
    choices (520, 447, 40, 24, "voices", 0, "Six voices, as the original, or both sixes"); choices (604, 447, 48, 19, "unison", 1, "How many voices play each key. All dark: one");

    // ---- the glass: what there is under the front, and what the arpeggiator and the sequencer share
    struct D { const char *text, *tip; std::function<bool()> lit; }; const D doors[kDrawers] {
        { "ARP", "The arpeggiator. The lamp: it has the keys", [this] { return choice ("arp") > 0; } }, { "SEQ", "The sequencer. The lamp: it is on", [this] { return choice ("seq") > 0; } },
        { "FX", "The pedals. Hidden, they keep working. The lamp: one of them is on", [this] { for (int i = 1; i <= 8; ++i) if (choice (("s" + String (i) + "on").toRawUTF8()) > 0) return true; return false; } },
        { "KEYS", "The keyboard and its two wheels", {} }, { "ADVANCED", "Analyser, six-band EQ and limiter. The lamp: the limiter is holding it back", [this] { return proc.limitGR.load() < -0.1f || proc.limitGR.load() > 0.1f; } } };
    const int wide[] { 98, 98, 98, 98, 146 }; int x = 869; for (int i = 0; i < kDrawers; ++i) { auto& k = pad (*this, { x, kHead + 387, wide[i], 40 }, doors[i].text, doors[i].tip, [this, i] { open ((Drawer) i, ! isOpen (i)); }, [this, i] { return isOpen (i); }); k.isLit = doors[i].lit; k.hasLamp = k.isLit != nullptr; k.big = true; x += wide[i]; }
    auto shared = [this] (int i, const char* id, const char* name, const char* tip) { field (*this, { 869 + 135 * i, kHead + 431, 133, 38 }, id, name, tip); };
    shared (0, "sync", "HOST", "On: arpeggiator and sequencer follow the tempo of the host"); shared (1, "tempo", "TEMPO", "Their tempo, when they do not follow the host"); shared (2, "hold", "HOLD", "Arpeggiator and sequencer go on when you let go of the keys"); shared (3, "bendrange", "BEND", "How many semitones the pitch wheel bends");
    buildArp(); buildSeq();

    // ---- the keyboard
    const int h = kTall[Keys] - 12; bend.springs = true; bend.setBounds (30, 6, 34, h - 14); mod.setBounds (78, 6, 34, h - 14); bend.setTooltip ("Pitch"); mod.setTooltip ("Modulation"); bend.moved = mod.moved = [this] { proc.handWheels (bend.value, mod.value); };
    for (auto* w : { &bend, &mod }) { w->setMouseCursor (MouseCursor::UpDownResizeCursor); keyBox.addAndMakeVisible (w); }
    keyboard.setBounds (134, 6, kW - 150, h); keyboard.setAvailableRange (36, 96); keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f); keyboard.setScrollButtonsVisible (false); keyboard.setWantsKeyboardFocus (false); keyboard.setVelocity (0.85f, true); keyboard.setOctaveForMiddleC (4);
    keyboard.setColour (MidiKeyboardComponent::keyDownOverlayColourId, kBlue); keyboard.setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, kBlue.withAlpha (0.3f)); keyboard.setColour (MidiKeyboardComponent::whiteNoteColourId, Colour (0xffe6eaf0)); keyboard.setColour (MidiKeyboardComponent::blackNoteColourId, Colour (0xff0b0e15));
    keyBox.addAndMakeVisible (keyboard);

    const int was = proc.apvts.state.getProperty ("drawers", 1 << Keys); for (int i = 0; i < kDrawers; ++i) shownDrawer[(size_t) i] = (was >> i & 1) != 0;
    pedals.onSize = [this] { lay(); if (changedSize) changedSize(); }; lay(); refresh(); startTimerHz (30);
}
SixWindow::~SixWindow() { proc.recording.store (false); setLookAndFeel (nullptr); }

void SixWindow::buildArp()
{
    static const char* names[] { "OFF", "UP", "DOWN", "UP DOWN", "RANDOM", "AS PLAYED" }; int x = 20; for (int i = 0; i < 6; ++i) { pad (arpBox, { x, 8, 104, 36 }, names[i], "The order in which it plays the keys you hold", [this, i] { choose ("arp", i); }, [this, i] { return choice ("arp") == i; }); x += 106; }
    x += 24; const std::tuple<const char*, const char*, const char*> f[] { { "arprate", "STEP", "How long each step of the arpeggio is" }, { "arpoct", "OCTAVES", "How many octaves the arpeggio covers" }, { "arpgate", "GATE", "How long its notes are held" } };
    for (auto& [id, name, tip] : f) { field (arpBox, { x, 7, 160, 38 }, id, name, tip); x += 164; }
}
void SixWindow::buildSeq()
{
    const int w = 226, h = 30; int y = 6; auto row = [&] (int n) { return Rectangle<int> (16, y, w, n); }; auto half = [&] (int i) { return Rectangle<int> (16 + i * w / 2, y, w / 2, h); };
    pad (seqBox, { 16, y, w / 2 - 2, 34 }, "SEQ ON", "The sequencer on or off", [this] { choose ("seq", choice ("seq") > 0 ? 0 : 1); }, [this] { return choice ("seq") > 0; }).big = true;
    auto& rec = pad (seqBox, { 16 + w / 2, y, w / 2, 34 }, "REC", "Write with the hands: play a chord, and the red step moves on when you let go. Click the numbers to move it", [this] { roll.record (! roll.isRecording()); }, [this] { return roll.isRecording(); }); rec.big = true; rec.fill = Colour (0xffff4a38); y += 38;
    for (int i = 0; i < seq::kPatterns; ++i) pad (seqBox, { 16 + i * w / 8, y, w / 8, 28 }, String (i + 1), "Pattern " + String (i + 1), [this, i] { choose ("seqpat", i); }, [this, i] { return choice ("seqpat") == i; }); y += 33;
    field (seqBox, half (0), "seqmode", "WITH", "KEYS: it plays while you hold a key, and moves to it (C4 is as written). HOST: it plays when the host does, and the keyboard is yours");
    pad (seqBox, half (1).reduced (0, 1), "RUN", "With HOST: runs it without the host", [this] { choose ("seqrun", choice ("seqrun") > 0 ? 0 : 1); }, [this] { return choice ("seqrun") > 0; }); y += h;
    field (seqBox, half (0), "seqrate", "STEP", "How long a step is"); { auto* f = fields.add (new ScreenField ("LENGTH", "How many steps the pattern has: drag", [this] { return roll.length(); }, [this] (int n) { roll.setLength (n); }, 1, seq::kSteps)); f->setBounds (half (1)); seqBox.addAndMakeVisible (f); } y += h;
    field (seqBox, half (0), "seqgate", "GATE", "How long the last step of each note is held"); field (seqBox, half (1), "seqswing", "SWING", "Every other step comes later"); y += h + 5;
    const std::tuple<const char*, const char*, std::function<void()>> acts[] {
        { "REST", "While you write: an empty step", [this] { roll.rest(); } }, { "TIE", "While you write: the last chord goes on for another step", [this] { roll.tie(); } }, { "UNDO", "Undo the last change", [this] { roll.undo(); } }, { "REDO", "Redo it", [this] { roll.redo(); } },
        { "COPY", "Copy this pattern", [this] { roll.copy(); } }, { "PASTE", "Paste it into this one", [this] { roll.paste(); } }, { "x 2", "Twice as long: the second half repeats the first", [this] { roll.twice(); } }, { "CLEAR", "Empty the pattern", [this] { roll.clear(); } },
        { "<", "Everything a step earlier", [this] { roll.move (-1, 0); } }, { ">", "Everything a step later", [this] { roll.move (1, 0); } }, { "v", "Everything a semitone down", [this] { roll.move (0, -1); } }, { "^", "Everything a semitone up", [this] { roll.move (0, 1); } } };
    for (int i = 0; i < 12; ++i) pad (seqBox, { 16 + (i % 4) * w / 4, y + (i / 4) * 30, w / 4, 29 }, std::get<0> (acts[i]), std::get<1> (acts[i]), std::get<2> (acts[i])); y += 94;
    pad (seqBox, row (32), "DRAG AS MIDI", "Drag it to a track of your DAW. A MIDI file dropped on the grid comes in", {}).drag = [this] { DragAndDropContainer::performExternalDragDropOfFiles ({ proc.exportMidi (proc.chosen()).getFullPathName() }, false, this); };
    roll.setBounds (256, 6, kW - 256 - 16, kTall[Seq] - 12); seqBox.addAndMakeVisible (roll);
}
// what is open, one under the other
void SixWindow::lay()
{
    int y = kHead + kFace, flags = 0; Component* const boxes[kDrawers] { &arpBox, &seqBox, &pedals, &keyBox, &advPanel };
    for (int d : { (int) Keys, (int) Arp, (int) Seq, (int) Fx, (int) Advanced })
    {
        auto* c = boxes[d]; if (d == Fx) { c->setTopLeftPosition ((kW - c->getWidth()) / 2, y + 6); y += c->getHeight() + 14; continue; }      // hidden, their names stay
        c->setVisible (isOpen (d)); if (! isOpen (d)) continue;
        c->setBounds (0, y, kW, kTall[d]); y += kTall[d]; flags |= 1 << d;
    }
    proc.apvts.state.setProperty ("drawers", flags, nullptr); setSize (kW, y); repaint();
}
void SixWindow::open (Drawer d, bool now) {
    if (d == Fx) { pedals.setOpen (now); return; }
    if (d == Seq && ! now && roll.isRecording()) roll.record (false); shownDrawer[(size_t) d] = now; lay(); if (changedSize) changedSize();
}
void SixWindow::resized()
{
    auto h = Rectangle<int> (0, 0, kW, kHead).reduced (14, 8); h.removeFromLeft (126);
    sizeBtn.setBounds (h.removeFromRight (20).withSizeKeepingCentre (18, 18)); h.removeFromRight (38);
    compare.setBounds (h.removeFromRight (compare.width() + 16).withTrimmedRight (16).withSizeKeepingCentre (compare.width(), compare.kHeight));
    presets.setBounds (Rectangle<int> (0, 0, kW, kHead).withSizeKeepingCentre (420, 36));
}
void SixWindow::light (Graphics& g, Point<int> c, float level) const      // that lamp out of the picture with all of them lit
{
    const auto r = Rectangle<int> (16, 16).withCentre (c).translated (0, kHead).toFloat(); Path round; round.addEllipse (r);
    Graphics::ScopedSaveState keep (g); g.reduceClipRegion (round); g.setOpacity (level); g.drawImage (lit, Rectangle<float> (0, (float) kHead, (float) kW, (float) kFace));
}
void SixWindow::paint (Graphics& g)
{
    g.fillAll (Colour (0xff080b13)); g.setImageResamplingQuality (Graphics::highResamplingQuality);
    paintMakerLogo (g, { 10, 3, 122, (float) kHead - 6 }); paintMeter (g, { kW - 58, 9, 4, kHead - 18 }, outLv);
    g.drawImage (face, Rectangle<float> (0, (float) kHead, (float) kW, (float) kFace));
    for (int i = 0; i < (int) voices.size(); ++i) if (voices[(size_t) i] > 0) light (g, voiceLamp (i), 0.35f + 0.65f * (float) voices[(size_t) i] / 8.0f);
    for (auto* k : keys) for (size_t i = 0; i < k->lamps.size(); ++i) if ((k->shown >> i & 1) != 0) light (g, k->lamps[i], 1.0f);
    g.setColour (Colour (0xff9db4d0)); g.setFont (ui::Fonts::get().interBold (9.5f)); if (isOpen (Keys)) for (auto* w : { &bend, &mod }) g.drawText (w == &bend ? "PITCH" : "MOD", w->getBounds().translated (0, keyBox.getY()).withY (keyBox.getY() + w->getBottom() + 2).withHeight (12).expanded (8, 0), Justification::centred);
}
void SixWindow::showPreset() { shownPreset = proc.getCurrentProgram(); presets.show (proc.getProgramName (shownPreset), false); }
void SixWindow::presetMenu()
{
    PopupMenu m; for (int i = 0; i < proc.getNumPrograms(); ++i) m.addItem (i + 1, proc.getProgramName (i), true, i == proc.getCurrentProgram());
    m.setLookAndFeel (&lnf); presets.show (proc.getProgramName (shownPreset), true);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presets).withParentComponent (this), [safe = SafePointer<SixWindow> (this)] (int r) { if (! safe) return; if (r > 0) safe->proc.setCurrentProgram (r - 1); safe->showPreset(); });
}
void SixWindow::refresh()
{
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f); repaint (kW - 62, 7, 8, kHead - 14); if (shownPreset != proc.getCurrentProgram()) showPreset();
    for (int i = 0; i < (int) voices.size(); ++i) { const float v = proc.lamps[(size_t) i].load(); const int now = v < 0.004f ? 0 : jlimit (1, 8, roundToInt (std::sqrt (v) * 8.0f)); if (std::exchange (voices[(size_t) i], now) != now) repaint (Rectangle<int> (16, 16).withCentre (voiceLamp (i)).translated (0, kHead)); }
    for (auto* k : keys) if (const int now = k->lit(); std::exchange (k->shown, now) != now) repaint (k->getBounds().expanded (22, 0).withTop (k->getY() - 20));
    bend.set (proc.bendNow()); mod.set (proc.modNow()); for (auto* f : fields) f->refresh(); for (auto* k : pads) k->refresh(); roll.refresh(); pedals.refresh();
}
