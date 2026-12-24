#include "AcidEditor.h"
#include "AcidImg.h"

using namespace juce;

namespace
{
const Colour kPink (0xffff2d95), kAmber (0xffffe63a);
constexpr int kScreenX = 20, kScreenY = 12, kPanelW = 232, kNoteX = 359;
constexpr bool kSharp[] { false, true, false, true, false, false, true, false, true, false, true, false, false };
Image picture (const char* name) { int size = 0; auto* data = AcidImg::getNamedResource (name, size); return data != nullptr ? ImageCache::getFromMemory (data, size) : Image(); }
Image roundStrip (const char* name)
{
    static std::map<String, Image> made; auto& im = made[name]; if (im.isNull()) { int size = 0; if (auto* data = AcidImg::getNamedResource (name, size)) im = loadRoundFilmStrip (data, size); } return im;
}
int noteX (int k) { static constexpr float w[] { 0, 0.5f, 1, 1.5f, 2, 3, 3.5f, 4, 4.5f, 5, 5.5f, 6, 7 }; return kNoteX + roundToInt (77.5f * w[k]); }
int actX (int i) { return 990 + 76 * i; }
int whiteOf (int k) { int n = 0; for (int i = 0; i < k; ++i) n += kSharp[i] ? 0 : 1; return n; }      // 0..7
}

// ------------------------------------------------------------------ pieces
AcidWindow::FilmKnob::FilmKnob (AudioProcessorValueTreeState& s, const String& id, const char* strip, const String& tip) : film (roundStrip (strip)), att (s, id, *this)
{
    setSliderStyle (RotaryHorizontalVerticalDrag); setTextBoxStyle (NoTextBox, false, 0, 0); setMouseDragSensitivity (240); setPopupDisplayEnabled (true, true, nullptr); setTooltip (tip);
    if (auto* p = s.getParameter (id)) setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}
void AcidWindow::FilmKnob::paint (Graphics& g)
{
    if (film.isNull()) return; const int c = film.getWidth(), n = film.getHeight() / c, f = jlimit (0, n - 1, roundToInt (valueToProportionOfLength (getValue()) * (n - 1)));
    g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImageTransformed (film.getClippedImage ({ 0, f * c, c, c }), AffineTransform::scale ((float) getWidth() / (float) c));
}
AcidWindow::Serial::Serial (AudioProcessorValueTreeState& s) : param (*s.getParameter ("unit")) { setTooltip ("No two machines sound the same, so each number is one of its own: a little off in tune, filter, envelope and accent. 000 is the one of the service notes. Drag it, or double click for any"); setMouseCursor (MouseCursor::UpDownResizeCursor); }
void AcidWindow::Serial::mouseDrag (const MouseEvent& e) { param.setValueNotifyingHost (param.convertTo0to1 ((float) jlimit (0, 999, start + (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 4))); repaint(); }
void AcidWindow::Serial::mouseDoubleClick (const MouseEvent&) { param.setValueNotifyingHost (param.convertTo0to1 ((float) Random::getSystemRandom().nextInt ({ 1, 1000 }))); repaint(); }
void AcidWindow::Serial::paint (Graphics& g) { g.setColour (kAmber); g.setFont (ui::Fonts::get().interBold (12.5f)); g.drawText (String (shown = value()).paddedLeft ('0', 3), getLocalBounds(), Justification::centred, false); }
void AcidWindow::Selector::paint (Graphics& g)
{
    if (film.isNull()) return; const int c = film.getWidth();
    g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImageTransformed (film.getClippedImage ({ 0, jlimit (0, places() - 1, get()) * c, c, c }), AffineTransform::scale ((float) getWidth() / (float) c));
}
void AcidWindow::Selector::mouseDrag (const MouseEvent& e)
{
    const int by = e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY(); if (std::abs (by) > 8) rolled = true;
    if (const int to = jlimit (0, places() - 1, start + by / 26); to != get()) { set (to); refresh(); }
}
void AcidWindow::Key::paint (Graphics& g)
{
    const auto r = cap.toFloat(); if (isMouseButtonDown()) { g.setColour (Colours::black.withAlpha (0.32f)); g.fillRoundedRectangle (r, round); } else if (isMouseOver()) { g.setColour (Colours::white.withAlpha (0.18f)); g.fillRoundedRectangle (r, round); }
}
void AcidWindow::Soft::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f); const bool down = isMouseButtonDown(), hover = isMouseOver();
    if (big) { g.setColour (down ? kPink.darker (0.3f) : hover ? kPink.brighter (0.25f) : kPink); g.fillRoundedRectangle (r, 6.0f); g.setColour (Colour (0xff2a0616)); }
    else { g.setColour (down ? kPink : hover ? Colour (0xff7d1248) : Colour (0xff1f1219)); g.fillRoundedRectangle (r, 4.0f); g.setColour (kPink); g.drawRoundedRectangle (r, 4.0f, 1.0f); g.setColour (Colours::white); }
    if (text.length() == 1)      // an arrow: < > ^ v
    {
        const auto c = r.getCentre(); Path p; p.addTriangle (-3.5f, -4.5f, 4.5f, 0.0f, -3.5f, 4.5f); g.fillPath (p, AffineTransform::rotation (text == ">" ? 0.0f : text == "v" ? MathConstants<float>::halfPi : text == "<" ? MathConstants<float>::pi : -MathConstants<float>::halfPi).translated (c)); return;
    }
    g.setFont (big ? ui::Fonts::get().anton (24.0f) : ui::Fonts::get().interBold (12.0f)); g.drawText (text, r, Justification::centred, false);
}
AcidWindow::Key& AcidWindow::key (Rectangle<int> r, const String& tip, std::function<void()> press, Rectangle<int> hit)
{
    if (hit.isEmpty()) hit = r;
    auto* k = keys.add (new Key); k->setBounds (hit.translated (0, kHead)); k->cap = r - hit.getPosition(); k->setTooltip (tip); k->press = std::move (press); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); addAndMakeVisible (k); return *k;
}
AcidWindow::Soft& AcidWindow::soft (Rectangle<int> r, const String& text, const String& tip, std::function<void()> press)
{
    auto* k = softs.add (new Soft); k->setBounds (r); k->text = text; k->setTooltip (tip); k->press = std::move (press); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); board.addAndMakeVisible (k); return *k;
}
void AcidWindow::field (Rectangle<int> r, const char* id, const char* name, const char* tip) { auto* f = fields.add (new ScreenField (proc.apvts, id, name, tip)); f->setBounds (r); board.addAndMakeVisible (f); }
void AcidWindow::choose (const char* id, int i) { if (auto* q = proc.apvts.getParameter (id)) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) i)); q->endChangeGesture(); } }
void AcidWindow::toggle (const char* id) { if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); p->endChangeGesture(); } }

// ------------------------------------------------------------------ the window
AcidWindow::AcidWindow (AcidProcessor& p) : steps (p), pedals (p.apvts, p.row, kPink), proc (p), serial (p.apvts), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf); getProperties().set ("accent", kPink.toString()); face = picture ("face_jpg"); screen = picture ("screen_jpg"); square = picture ("square_jpg"); neg2 = picture ("neg2_jpg"); hostOff = picture ("hostoff_jpg");
    board.setInterceptsMouseClicks (false, true); addAndMakeVisible (board); addAndMakeVisible (presets); addAndMakeVisible (compare); addAndMakeVisible (stepsButton); addAndMakeVisible (pedals.toggleButton); addAndMakeVisible (advButton); addAndMakeVisible (sizeBtn); addChildComponent (advPanel); advPanel.setWaveView (true);
    presets.onStep = [this] (int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n); showPreset(); }; presets.onOpen = [this] { presetMenu(); };
    advButton.setTooltip ("Analyser, six-band EQ and limiter"); advButton.onClick = [this] { setAdvanced (! advOpen); }; stepsButton.setTooltip ("Show or hide the screen with the pattern"); stepsButton.onClick = [this] { setSteps (! stepsOpen); };
    pedals.onSize = [this] { lay(); };

    // ---- knobs: where they stand on the front, and half the cell of each strip
    auto knob = [this] (int x, int y, int half, const char* id, const char* strip, const char* tip) { auto* k = knobs.add (new FilmKnob (proc.apvts, id, strip, tip)); k->setBounds (Rectangle<int> (2 * half, 2 * half).withCentre ({ x, y + kHead })); addAndMakeVisible (k); };
    const std::pair<const char*, const char*> top[] { { "tune", "Tuning" }, { "cutoff", "Cut off frequency" }, { "reso", "Resonance" }, { "envmod", "How far the envelope opens the filter" }, { "decay", "How long the envelope lasts" }, { "accent", "How much the accents stand out" } };
    for (int i = 0; i < 6; ++i) knob (430 + 108 * i, 65, 39, top[i].first, "mid_jpg", top[i].second);
    knob (130, 198, 60, "tempo", "big_jpg", "Tempo, when it does not follow the host"); knob (1326, 198, 60, "volume", "big_jpg", "Volume");
    knob (480, 204, 29, "drive", "pair_jpg", "How much of its own distortion"); knob (570, 204, 29, "drvtone", "pair_jpg", "How bright its own distortion is");
    const std::pair<const char*, const char*> more[] { { "sub", "A square wave below the note" }, {}, { "push", "The oscillator pushes the filter harder, until it folds" }, { "scream", "Resonance beyond what the original allowed: it sings by itself" }, { "range", "The cut off goes further, up and down" },
        { "fm", "The oscillator shakes the filter: metal" }, { "lfo", "The filter goes up and down by itself" }, { "lforate", "How long one turn of the filter takes, at the tempo" }, { "attack", "The notes come in slowly" }, { "track", "The filter follows the notes" }, { "accdecay", "How long the accented notes last" }, { "slide", "How long a slide takes" } };
    for (int i = 0; i < 12; ++i) if (more[i].first != nullptr) knob (246 + 101 * i, 539, 26, more[i].first, "small_jpg", more[i].second);
    key ({ 98, 10, 44, 20 }, "Waveform: saw or square", [this] { toggle ("wave"); }, { 66, 6, 108, 38 }); key ({ 250, 10, 44, 20 }, "On (right): it runs with the host and at its tempo", [this] { toggle ("sync"); }, { 232, 6, 80, 38 });
    key ({ 325, 528, 44, 20 }, "The sub, one octave down or two", [this] { toggle ("suboct"); }, { 303, 522, 88, 32 });

    // ---- the two selectors; their names are pressed too
    auto selector = [this] (int x, const char* strip, const char* tip, std::function<int()> get, std::function<void (int)> set)
    { auto* k = selectors.add (new Selector); k->film = roundStrip (strip); k->get = std::move (get); k->set = std::move (set); k->setTooltip (tip); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setBounds (Rectangle<int> (94, 94).withCentre ({ x, 204 + kHead })); addAndMakeVisible (k); };
    selector (340, "dist_jpg", "Its own distortion, before the pedals: off, soft, hard, fuzz or fold", [this] { return value ("drvtype"); }, [this] (int i) { choose ("drvtype", i); });
    selector (716, "mode_jpg", "What the silver keys do: choose the pattern, write it, or play", [this] { return mode(); }, [this] (int i) { setMode (i); });
    const std::pair<Rectangle<int>, const char*> kinds[] { { { 252, 212, 32, 18 }, "No distortion" }, { { 262, 153, 38, 17 }, "SOFT: round and lopsided" }, { { 322, 139, 36, 15 }, "HARD: against the rails, with a tight bass" }, { { 380, 153, 38, 17 }, "FUZZ: nearly square, it chokes on the tails" }, { { 393, 213, 38, 17 }, "FOLD: what goes over the top comes back down" } };
    for (int i = 0; i < 5; ++i) key (kinds[i].first, kinds[i].second, [this, i] { choose ("drvtype", i); });
    const char* const modes[] { "PLAY: the silver keys choose one of the 8 patterns", "WRITE: the silver keys write the pattern, a step after another", "KEYS: you play it, here or with your keyboard" };
    for (int i = 0; i < 3; ++i) key ({ 774, 172 + 24 * i, 46, 17 }, modes[i], [this, i] { setMode (i); });

    serial.setBounds (1236, 89 + kHead, 42, 17); addAndMakeVisible (serial);

    // ---- silver keys
    key ({ 76, 316, 56, 20 }, "Empty the pattern. UNDO brings it back", [this] { steps.clear(); }); key ({ 62, 381, 84, 50 }, "Run or stop the sequencer without the host", [this] { toggle ("run"); });
    key ({ 218, 327, 56, 18 }, "WRITE: the keys write the pattern, a step after another", [this] { setMode (write); }); key ({ 208, 386, 25, 46 }, "PLAY: the keys choose one of the 8 patterns", [this] { setMode (play); });
    for (int pass = 0; pass < 2; ++pass) for (int k = 0; k < 13; ++k) if (kSharp[k] == (pass == 1))      // the black ones on top
    {
        const int x = noteX (k); const bool b = kSharp[k]; auto& q = key (b ? Rectangle<int> (x - 12, 326, 24, 48) : Rectangle<int> (x - 13, 391, 26, 42), b ? String ("WRITE: this note. KEYS: play it") : "PLAY: pattern " + String (whiteOf (k) + 1) + ". WRITE: this note. KEYS: play it", {}, b ? Rectangle<int> (x - 19, 304, 38, 84) : Rectangle<int> (x - 37, 304, 74, 134));
        q.hold = [this, k] (bool d) { press (k, d); }; notes[(size_t) k] = &q;
    }
    const char* const tipsUp[] { "WRITE: the note before lasts one step more", "WRITE: a step without a note", "A new pattern out of nowhere. UNDO brings the old one back", "Changes a few steps and leaves the rest" };
    const char* const tipsDown[] { "WRITE: this note an octave down. PLAY: all of them. KEYS: the keyboard", "WRITE: this note an octave up. PLAY: all of them. KEYS: the keyboard", "WRITE: accent on this note. PLAY: patterns A1 to A8. KEYS: accented", "WRITE: this note slides into the next one. PLAY: patterns B1 to B8. KEYS: a note holds until the next one" };
    for (int i = 0; i < 4; ++i) { const int x = actX (i); key ({ x - 25, 309, 50, 20 }, tipsUp[i], [this, i] { act (i); }, { x - 33, 291, 66, 42 }); key ({ x - 13, 391, 26, 42 }, tipsDown[i], [this, i] { act (4 + i); }, { x - 30, 366, 60, 72 }); }
    key ({ 1305, 316, 56, 20 }, "WRITE: a step back", [this] { act (8); }); key ({ 1291, 381, 84, 50 }, "WRITE: the next step", [this] { act (9); });

    // ---- the screen, left: how it runs, and what writes patterns by itself
    const int x0 = kScreenX + 6, y0 = kScreenY + 6, w = kPanelW - 12, h = 28; auto left = [&] (int row) { return Rectangle<int> (x0, y0 + row * h, w / 2, h); }; auto right = [&] (int row) { return left (row).translated (w / 2, 0); };
    field (left (0), "pattern", "PATTERN", "The pattern on the screen. While it plays, another one comes in when the one that sounds ends. MIDI notes C-1 to D#0 choose it too, and so does your DAW's automation"); field (right (0), "chain", "CHAIN", "How many patterns play one after another, from the chosen one on");
    field (left (1), "rate", "STEP", "How long a step is"); { auto* f = fields.add (new ScreenField ("STEPS", "How many steps the pattern has: drag", [this] { return steps.length(); }, [this] (int n) { steps.setLength (n); }, 1, acid::kSteps)); f->setBounds (right (1)); board.addAndMakeVisible (f); }
    field (left (2), "swing", "SWING", "Every other step comes later"); field (right (2), "gate", "GATE", "How long the notes are held");
    const std::tuple<const char*, const char*, int, int> moves[] { { "<", "Everything a step earlier", -1, 0 }, { ">", "Everything a step later", 1, 0 }, { "v", "Everything a semitone down", 0, -1 }, { "^", "Everything a semitone up", 0, 1 } };
    for (int i = 0; i < 4; ++i) { const auto& [t, tip, s, n] = moves[i]; soft (left (3).withWidth (w / 4).translated (i * w / 4, 0).reduced (0, 1), t, tip, [this, s = s, n = n] { steps.shift (s, n); }); }
    const int y1 = y0 + 4 * h + 14; soft ({ x0, y1 + 2, 138, 60 }, "RANDOM", "A new pattern out of nowhere, in this scale and with this density. UNDO brings the old one back", [this] { act (2); }).big = true;
    { auto* k = knobs.add (new FilmKnob (proc.apvts, "density", "small_jpg", "How many of the steps have a note")); k->setBounds (Rectangle<int> (52, 52).withCentre ({ x0 + 179, y1 + 27 })); board.addAndMakeVisible (k); }
    const int y2 = y1 + 70; field ({ x0, y2, w, h }, "scale", "SCALE", "The notes RANDOM and MUTATE choose from"); field ({ x0, y2 + h, w / 2, h }, "rndacc", "ACCENTS", "How many of the new notes have an accent"); field ({ x0 + w / 2, y2 + h, w / 2, h }, "rndslide", "SLIDES", "How many of them slide");
    soft ({ x0, y2 + 2 * h + 4, w, 32 }, "MUTATE", "Changes a few steps and leaves the rest: press it again and again", [this] { act (3); });

    // ---- right: what is done to the pattern, and the pattern
    const auto grid = Rectangle<int> (kScreenX + kPanelW + 4, kScreenY + 2, 1400 - kPanelW - 14, 332); steps.setBounds (grid.withTrimmedTop (30)); board.addAndMakeVisible (steps);
    const std::tuple<const char*, const char*, std::function<void()>> acts[] { { "UNDO", "Undo the last change to a pattern", [this] { steps.undo(); } }, { "REDO", "Redo it", [this] { steps.redo(); } }, { "COPY", "Copy this pattern", [this] { steps.copy(); } }, { "PASTE", "Paste it into the one on the screen", [this] { steps.paste(); } },
        { "DOUBLE", "Twice as long: the second half repeats the first", [this] { steps.twice(); } }, { "REVERSE", "The notes in the opposite order", [this] { steps.reverse(); } }, { "DRAG MIDI", "Drag it to a track of your DAW: the pattern as MIDI", {} } };
    for (int i = 0; i < 7; ++i) { auto& k = soft ({ grid.getX() + 62 + 92 * i, grid.getY() + 2, 86, 25 }, std::get<0> (acts[i]), std::get<1> (acts[i]), std::get<2> (acts[i])); if (i == 6) k.drag = [this] { DragAndDropContainer::performExternalDragDropOfFiles ({ proc.exportMidi (proc.chosen()).getFullPathName() }, false, this); }; }

    addAndMakeVisible (pedals); if (proc.apvts.state.hasProperty ("stepsOpen")) stepsOpen = proc.apvts.state["stepsOpen"]; steps.setWriting (mode() == write); lay(); refresh(); startTimerHz (30);
}
// what is open, from top to bottom
void AcidWindow::lay()
{
    int y = kHead + kFace; board.setVisible (stepsOpen); board.setBounds (0, y, kW, kScreen); if (stepsOpen) y += kScreen;
    pedals.setTopLeftPosition ((kW - pedals.getWidth()) / 2, y + 8); y += pedals.getHeight() + 14; advPanel.setBounds (0, y, kW, kDrawer); advPanel.setVisible (advOpen); if (advOpen) y += kDrawer;
    for (auto [b, open] : { std::pair { &stepsButton, stepsOpen }, std::pair { &advButton, advOpen } }) { b->getProperties().set ("active", open); b->repaint(); }
    if (y != getHeight()) { setSize (kW, y); if (changedSize) changedSize(); } repaint();
}
void AcidWindow::setAdvanced (bool open) { advOpen = open; lay(); }
void AcidWindow::setSteps (bool open) { stepsOpen = open; proc.apvts.state.setProperty ("stepsOpen", open, nullptr); lay(); }
void AcidWindow::resized()
{
    auto h = Rectangle<int> (0, 0, kW, kHead).reduced (14, 8); h.removeFromLeft (126);
    sizeBtn.setBounds (h.removeFromRight (20).withSizeKeepingCentre (18, 18)); h.removeFromRight (38); for (auto [b, w] : { std::pair { &advButton, 104 }, std::pair { &pedals.toggleButton, 84 }, std::pair { &stepsButton, 72 } }) { b->setBounds (h.removeFromRight (w).withSizeKeepingCentre (w, 28)); h.removeFromRight (6); }
    presets.setBounds (Rectangle<int> (420, 36).withPosition (420, 7)); h.removeFromRight (12); compare.setBounds (h.removeFromRight (compare.width()).withSizeKeepingCentre (compare.width(), compare.kHeight));
}

// ------------------------------------------------------------------ the keys of the front
int AcidWindow::mode() const { return ! on ("mode") ? live : (bool) proc.apvts.state.getProperty ("writing", false) ? write : play; }
void AcidWindow::setMode (int m)
{
    if (m == mode()) return;
    silence(); proc.apvts.state.setProperty ("writing", m == write, nullptr); if (on ("mode") != (m != live)) toggle ("mode"); steps.setWriting (m == write); refresh();
}
void AcidWindow::silence() { if (const int n = std::exchange (liveNote, -1); n >= 0) proc.keyboard.noteOff (1, n, 0.0f); }
void AcidWindow::press (int k, bool d)
{
    const int m = mode();
    if (m == live)
    {
        const int n = 36 + k + 12 * liveOctave, was = liveNote;
        if (d) { if (was == n) { silence(); return; } proc.keyboard.noteOn (1, n, liveAccent ? 1.0f : 0.6f); if (was >= 0) proc.keyboard.noteOff (1, was, 0.0f); liveNote = n; }
        else if (! liveSlide) silence();
    }
    else if (d && m == write) steps.key (k);
    else if (d && ! kSharp[k]) choose ("pattern", proc.chosen() / 8 * 8 + whiteOf (k));
    refresh();
}
// TIE REST RANDOM MUTATE DOWN UP ACCENT SLIDE BACK NEXT
void AcidWindow::act (int i)
{
    if (i == 2 || i == 3) { steps.remember(); if (i == 2) proc.randomise(); else proc.mutate(); steps.refresh(); return; }
    if (i < 2 || i > 7) setMode (write);      // these only write
    const int m = mode(), by = i == 4 ? -1 : 1;
    switch (i)
    {
        case 0: steps.tie(); break;
        case 1: steps.rest(); break;
        case 4: case 5: if (m == write) steps.octaveBy (by); else if (m == play) steps.shift (0, 12 * by); else { silence(); liveOctave = jlimit (-2, 3, liveOctave + by); } break;
        case 6: if (m == write) steps.flipAccent(); else if (m == play) choose ("pattern", proc.chosen() % 8); else liveAccent = ! liveAccent; break;
        case 7: if (m == write) steps.flipSlide(); else if (m == play) choose ("pattern", 8 + proc.chosen() % 8); else { liveSlide = ! liveSlide; silence(); } break;
        case 8: steps.go (-1); break;
        case 9: steps.go (1); break;
        default: break;
    }
    refresh();
}
Point<float> AcidWindow::lampAt (int i)
{
    if (i == run) return { 104, 365 }; if (i == writing) return { 246, 314 }; if (i == normal) return { 280, 366 };
    if (i >= down) return { (float) actX (i - down), 379 };
    const int k = i - firstNote; return { (float) noteX (k), kSharp[k] ? 314.0f : 379.0f };
}
void AcidWindow::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0d0c0d)); g.setImageResamplingQuality (Graphics::highResamplingQuality);
    paintMakerLogo (g, { 10, 3, 122, (float) kHead - 6 }); paintMeter (g, { kW - 58, 9, 4, kHead - 18 }, outLv);
    auto over = [&g] (const Image& im, Rectangle<int> r) { g.drawImage (im, r.translated (0, kHead).toFloat()); };
    over (face, { 0, 0, kW, kFace }); if (on ("wave")) over (square, { 96, 8, 48, 24 }); if (! on ("sync")) over (hostOff, { 248, 8, 48, 24 }); if (on ("suboct")) over (neg2, { 323, 526, 48, 24 });
    for (int i = 0; i < kLamps; ++i)      // a lit lamp: its halo on the panel, its body and the shine on top
    {
        if (! lit[(size_t) i]) continue; const auto c = lampAt (i).translated (0, (float) kHead); auto disc = [&] (float r) { return Rectangle<float> (2 * r, 2 * r).withCentre (c); };
        g.setGradientFill ({ kAmber.withAlpha (0.60f), c, kAmber.withAlpha (0.0f), c.translated (17.0f, 0), true }); g.fillEllipse (disc (17.0f));
        ColourGradient body (Colour (0xfffffbd0), c.translated (-0.8f, -1.2f), Colour (0xffffb400), c.translated (6.4f, 0), true); body.addColour (0.45, Colour (0xffffec3d)); g.setGradientFill (body); g.fillEllipse (disc (5.9f));
    }
    if (! stepsOpen) return;
    const int top = kHead + kFace; over (screen, { 0, kFace, kW, kScreen });
    g.setColour (Colour (0xff3b2130)); g.fillRect (kScreenX + kPanelW - 1, top + kScreenY + 8, 1, 318); g.fillRect (kScreenX + 8, top + kScreenY + 125, kPanelW - 18, 1);
    g.setColour (Colour (0xffc9a5b7)); g.setFont (ui::Fonts::get().interBold (10.0f)); g.drawText ("DENSITY", kScreenX + 150, top + kScreenY + 187, 70, 12, Justification::centred);
}
void AcidWindow::showPreset() { shownPreset = proc.getCurrentProgram(); presets.show (proc.getProgramName (shownPreset), false); }
void AcidWindow::presetMenu()
{
    PopupMenu m; for (int i = 0; i < proc.getNumPrograms(); ++i) m.addItem (i + 1, proc.getProgramName (i), true, i == proc.getCurrentProgram());
    m.setLookAndFeel (&lnf); presets.show (proc.getProgramName (shownPreset), true);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presets).withParentComponent (this), [safe = SafePointer<AcidWindow> (this)] (int r) { if (! safe) return; if (r > 0) safe->proc.setCurrentProgram (r - 1); safe->showPreset(); });
}
void AcidWindow::refresh()
{
    if (meterMoved (outLv, proc.outLevel.load())) repaint (kW - 62, 7, 12, kHead - 14); if (shownPreset != proc.getCurrentProgram()) showPreset();
    steps.refresh(); pedals.refresh(); for (auto* f : fields) f->refresh(); for (auto* s : selectors) s->refresh(); if (serial.shown != serial.value()) serial.repaint();
    const int m = mode(), chosen = proc.chosen(); if (steps.isWriting() != (m == write)) steps.setWriting (m == write);
    if (const bool open = proc.apvts.state.getProperty ("stepsOpen", true); open != stepsOpen) { stepsOpen = open; lay(); }
    const bool runs = proc.running.load(), blink = (Time::getMillisecondCounter() / 180) % 2 != 0; std::array<bool, kLamps> now {}; now[run] = runs; now[writing] = m == write; now[normal] = m == play;
    if (m == play)
    {
        const int plays = runs ? proc.nowPattern.load() : chosen;      // one that waits its turn blinks
        for (int k = 0; k < 13; ++k) if (! kSharp[k]) now[(size_t) (firstNote + k)] = (plays / 8 == chosen / 8 && plays % 8 == whiteOf (k)) || (chosen != plays && blink && chosen % 8 == whiteOf (k));
        now[chosen < 8 ? accent : slide] = true;
    }
    else if (m == write) { const auto s = steps.atCursor(); if (s.kind == acid::Step::play) { now[(size_t) (firstNote + s.note)] = true; now[down] = s.octave < 0; now[up] = s.octave > 0; now[accent] = s.accent; now[slide] = steps.slides(); } }
    else { for (int k = 0; k < 13; ++k) now[(size_t) (firstNote + k)] = proc.keyboard.isNoteOnForChannels (0xffff, 36 + k + 12 * liveOctave); now[down] = liveOctave < 0; now[up] = liveOctave > 0; now[accent] = liveAccent; now[slide] = liveSlide; }
    const int switches = (on ("wave") ? 1 : 0) + (on ("suboct") ? 2 : 0) + (on ("sync") ? 4 : 0);
    const auto was = std::exchange (lit, now); for (int i = 0; i < kLamps; ++i) if (was[(size_t) i] != now[(size_t) i]) repaint (Rectangle<float> (36.0f, 36.0f).withCentre (lampAt (i).translated (0, (float) kHead)).getSmallestIntegerContainer());
    if (std::exchange (shownSwitches, switches) != switches) repaint (0, kHead, kW, kFace);
}
