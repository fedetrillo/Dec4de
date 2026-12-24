#include "AcidEditor.h"
#include "AcidImg.h"

using namespace juce;

namespace
{
const Colour kPink (0xffff2d95);
constexpr int kScreenX = 20, kScreenY = AcidWindow::kHead + 322, kPanelW = 232;
Image picture (const char* name) { int size = 0; auto* data = AcidImg::getNamedResource (name, size); return data != nullptr ? ImageCache::getFromMemory (data, size) : Image(); }
Image roundStrip (const char* name)
{
    static std::map<String, Image> made; auto& im = made[name]; if (im.isNull()) { int size = 0; if (auto* data = AcidImg::getNamedResource (name, size)) im = loadRoundFilmStrip (data, size); } return im;
}
int patternX (int i) { return 146 + 42 * i + (i > 7 ? 24 : 0); }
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
void AcidWindow::Key::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); if (isMouseButtonDown()) { g.setColour (Colours::black.withAlpha (0.32f)); g.fillRoundedRectangle (r, round); } else if (isMouseOver()) { g.setColour (Colours::white.withAlpha (0.18f)); g.fillRoundedRectangle (r, round); }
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
AcidWindow::Key& AcidWindow::key (Rectangle<int> r, const String& tip, std::function<void()> press)
{
    auto* k = keys.add (new Key); k->setBounds (r.translated (0, kHead)); k->setTooltip (tip); k->press = std::move (press); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); addAndMakeVisible (k); return *k;
}
AcidWindow::Soft& AcidWindow::soft (Rectangle<int> r, const String& text, const String& tip, std::function<void()> press)
{
    auto* k = softs.add (new Soft); k->setBounds (r); k->text = text; k->setTooltip (tip); k->press = std::move (press); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); addAndMakeVisible (k); return *k;
}
void AcidWindow::field (Rectangle<int> r, const char* id, const char* name, const char* tip) { auto* f = fields.add (new ScreenField (proc.apvts, id, name, tip)); f->setBounds (r); addAndMakeVisible (f); }
void AcidWindow::toggle (const char* id) { if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getValue() > 0.5f ? 0.0f : 1.0f); p->endChangeGesture(); } }

// ------------------------------------------------------------------ the window
AcidWindow::AcidWindow (AcidProcessor& p) : steps (p), proc (p), keyboard (p.keyboard, MidiKeyboardComponent::horizontalKeyboard), pedals (p.apvts, p.row, kPink), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf); getProperties().set ("accent", kPink.toString()); face = picture ("face_jpg"); lit = picture ("lit_jpg"); square = picture ("square_jpg"); neg2 = picture ("neg2_jpg");
    addAndMakeVisible (presets); addAndMakeVisible (compare); addAndMakeVisible (advButton); addAndMakeVisible (sizeBtn); addChildComponent (advPanel); advPanel.setWaveView (true);
    presets.onStep = [this] (int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n); showPreset(); }; presets.onOpen = [this] { presetMenu(); };
    advButton.setTooltip ("Analyser, six-band EQ and limiter"); advButton.onClick = [this] { setAdvanced (! advOpen); };

    // ---- knobs: where they stand on the front, and the cell of each strip
    auto knob = [this] (int x, int y, int half, const char* id, const char* strip, const char* tip) { auto* k = knobs.add (new FilmKnob (proc.apvts, id, strip, tip)); k->setBounds (Rectangle<int> (2 * half, 2 * half).withCentre ({ x, y + kHead })); addAndMakeVisible (k); };
    const std::pair<const char*, const char*> top[] { { "tune", "Tuning" }, { "cutoff", "Cut off frequency" }, { "reso", "Resonance" }, { "envmod", "How far the envelope opens the filter" }, { "decay", "How long the envelope lasts" }, { "accent", "How much the accents stand out" } };
    for (int i = 0; i < 6; ++i) knob (440 + 118 * i, 90, 43, top[i].first, "mid_jpg", top[i].second);
    knob (1190, 86, 57, "tempo", "big_jpg", "Tempo, when it does not follow the host"); knob (1336, 86, 57, "volume", "big_jpg", "Volume");
    const std::pair<const char*, const char*> more[] { { "sub", "A square wave below the note" }, {}, { "push", "The oscillator pushes the filter harder, until it folds" }, { "scream", "Resonance beyond what the original allowed: it sings by itself" }, { "range", "The cut off goes further, up and down" },
        { "fm", "The oscillator shakes the filter: metal" }, { "attack", "The notes come in slowly" }, { "track", "The filter follows the notes" }, { "accdecay", "How long the accented notes last" }, { "slide", "How long a slide takes" }, { "drive", "Its own distortion, before the pedals" }, { "drvtone", "How bright the drive is" } };
    for (int i = 0; i < 12; ++i) if (more[i].first != nullptr) knob (226 + 104 * i, 206, 28, more[i].first, "small_jpg", more[i].second);
    key ({ 346, 44, 44, 88 }, "Waveform: saw or square", [this] { toggle ("wave"); }).round = 5.0f; key ({ 292, 180, 58, 52 }, "The sub, one octave down or two", [this] { toggle ("suboct"); }).round = 5.0f;

    // ---- silver keys
    key ({ 28, 279, 76, 29 }, "Run or stop the sequencer without the host", [this] { toggle ("run"); });
    for (int i = 0; i < acid::kPatterns; ++i) key ({ patternX (i) - 15, 279, 30, 29 }, "Pattern " + String (i < 8 ? "A" : "B") + String (i % 8 + 1) + ". While it plays, it comes in when the one that sounds ends", [this, i] { if (auto* q = proc.apvts.getParameter ("pattern")) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) i)); q->endChangeGesture(); } });
    const std::tuple<const char*, std::function<void()>> acts[] { { "Undo the last change to a pattern", [this] { steps.undo(); } }, { "Redo it", [this] { steps.redo(); } }, { "Copy this pattern", [this] { steps.copy(); } }, { "Paste it into the one on the screen", [this] { steps.paste(); } },
        { "Empty the pattern", [this] { steps.clear(); } }, { "Twice as long: the second half repeats the first", [this] { steps.twice(); } }, { "The notes in the opposite order", [this] { steps.reverse(); } }, { "Drag it to a track of your DAW: the pattern as MIDI", {} } };
    for (int i = 0; i < 8; ++i) { auto& k = key ({ 839 + 73 * i, 279, 58, 29 }, std::get<0> (acts[i]), std::get<1> (acts[i])); if (i == 7) k.drag = [this] { DragAndDropContainer::performExternalDragDropOfFiles ({ proc.exportMidi (proc.chosen()).getFullPathName() }, false, this); }; }

    // ---- the screen, left: how it runs, and what writes patterns by itself
    const int x0 = kScreenX + 6, y0 = kScreenY + 4, w = kPanelW - 12, h = 28; auto left = [&] (int row) { return Rectangle<int> (x0, y0 + row * h, w / 2, h); }; auto right = [&] (int row) { return left (row).translated (w / 2, 0); };
    field (left (0), "mode", "MODE", "SEQ: the pattern plays, and a MIDI note moves it to that key (C1 is as written). KEYS: you play it"); field (right (0), "sync", "HOST", "On: it runs with the host and at its tempo");
    field (left (1), "rate", "STEP", "How long a step is"); { auto* f = fields.add (new ScreenField ("STEPS", "How many steps the pattern has: drag", [this] { return steps.length(); }, [this] (int n) { steps.setLength (n); }, 1, acid::kSteps)); f->setBounds (right (1)); addAndMakeVisible (f); }
    field (left (2), "swing", "SWING", "Every other step comes later"); field (right (2), "gate", "GATE", "How long the notes are held");
    field (left (3), "chain", "CHAIN", "How many patterns play one after another, from the chosen one on");
    const std::tuple<const char*, const char*, int, int> moves[] { { "<", "Everything a step earlier", -1, 0 }, { ">", "Everything a step later", 1, 0 }, { "v", "Everything a semitone down", 0, -1 }, { "^", "Everything a semitone up", 0, 1 } };
    for (int i = 0; i < 4; ++i) { const auto& [t, tip, s, n] = moves[i]; soft (right (3).withWidth (w / 8).translated (i * w / 8, 0).reduced (0, 1), t, tip, [this, s = s, n = n] { steps.shift (s, n); }); }
    const int y1 = y0 + 4 * h + 14; soft ({ x0, y1 + 2, 138, 60 }, "RANDOM", "A new pattern out of nowhere, in this scale and with this density. UNDO brings the old one back", [this] { steps.remember(); proc.randomise(); steps.refresh(); }).big = true;
    { auto* k = knobs.add (new FilmKnob (proc.apvts, "density", "small_jpg", "How many of the steps have a note")); k->setBounds (Rectangle<int> (56, 56).withCentre ({ x0 + 179, y1 + 27 })); addAndMakeVisible (k); }
    const int y2 = y1 + 70; field ({ x0, y2, w, h }, "scale", "SCALE", "The notes RANDOM and MUTATE choose from"); field ({ x0, y2 + h, w / 2, h }, "rndacc", "ACCENTS", "How many of the new notes have an accent"); field ({ x0 + w / 2, y2 + h, w / 2, h }, "rndslide", "SLIDES", "How many of them slide");
    soft ({ x0, y2 + 2 * h + 4, w, 32 }, "MUTATE", "Changes a few steps and leaves the rest: press it again and again", [this] { steps.remember(); proc.mutate(); steps.refresh(); });

    steps.setBounds (kScreenX + kPanelW + 4, kScreenY, 1400 - kPanelW - 14, 326); addAndMakeVisible (steps);
    keyboard.setBounds (steps.getBounds().withTrimmedLeft (4).reduced (0, 8)); keyboard.setAvailableRange (24, 84); keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f); keyboard.setScrollButtonsVisible (false); keyboard.setWantsKeyboardFocus (false); keyboard.setVelocity (0.85f, true); keyboard.setOctaveForMiddleC (4);
    keyboard.setColour (MidiKeyboardComponent::keyDownOverlayColourId, kPink); keyboard.setColour (MidiKeyboardComponent::mouseOverKeyOverlayColourId, kPink.withAlpha (0.35f)); keyboard.setColour (MidiKeyboardComponent::whiteNoteColourId, Colour (0xffeee3e9)); keyboard.setColour (MidiKeyboardComponent::blackNoteColourId, Colour (0xff170d13));
    addChildComponent (keyboard);

    pedals.setTopLeftPosition ((kW - pedals.getWidth()) / 2, kHead + kFace + 6); addAndMakeVisible (pedals); setSize (kW, kHead + kFace + kRow); refresh(); startTimerHz (30);
}
void AcidWindow::setAdvanced (bool open)
{
    advOpen = open; advButton.getProperties().set ("active", open); advButton.repaint(); advPanel.setVisible (open); setSize (kW, kHead + kFace + kRow + (open ? kDrawer : 0)); if (changedSize) changedSize();
}
void AcidWindow::resized()
{
    auto h = Rectangle<int> (0, 0, kW, kHead).reduced (14, 8); h.removeFromLeft (126);
    sizeBtn.setBounds (h.removeFromRight (20).withSizeKeepingCentre (18, 18)); h.removeFromRight (38); advButton.setBounds (h.removeFromRight (108).withSizeKeepingCentre (108, 28));
    compare.setBounds (h.removeFromRight (compare.width() + 16).withTrimmedRight (16).withSizeKeepingCentre (compare.width(), compare.kHeight));
    presets.setBounds (Rectangle<int> (0, 0, kW, kHead).withSizeKeepingCentre (420, 36)); advPanel.setBounds (0, kHead + kFace + kRow, kW, kDrawer);
}
Rectangle<int> AcidWindow::lamp (int i) const { return Rectangle<int> (28, 18).withCentre ({ i < 0 ? 97 : patternX (i) + 6, kHead + 267 }); }
void AcidWindow::paint (Graphics& g)
{
    g.fillAll (Colour (0xff0d0c0d)); g.setImageResamplingQuality (Graphics::highResamplingQuality);
    paintMakerLogo (g, { 10, 3, 122, (float) kHead - 6 }); paintMeter (g, { kW - 58, 9, 4, kHead - 18 }, outLv);
    g.drawImage (face, Rectangle<float> (0, (float) kHead, (float) kW, (float) kFace));
    auto over = [&g] (const Image& im, Rectangle<int> r) { g.drawImage (im, r.toFloat()); };
    if (on ("wave")) over (square, { 350, kHead + 60, 32, 56 });
    if (on ("suboct")) over (neg2, { 302, kHead + 180, 26, 52 });
    // the lamps: only the red of them, the digit beside stays
    auto light = [&] (int i) { Graphics::ScopedSaveState keep (g); const auto r = lamp (i); g.reduceClipRegion (r.withTrimmedLeft (8)); over (lit, r); };
    if (shown[0] > 0) light (-1);
    if (shown[1] >= 0) light (shown[1]);
    if (shown[2] >= 0) light (shown[2]);
    g.setColour (Colour (0xff3b2130)); g.fillRect (kScreenX + kPanelW - 1, kScreenY + 8, 1, 310); g.fillRect (kScreenX + 8, kScreenY + 123, kPanelW - 18, 1);
    g.setColour (Colour (0xffc9a5b7)); g.setFont (ui::Fonts::get().interBold (10.0f)); g.drawText ("DENSITY", kScreenX + 150, kScreenY + 183, 70, 12, Justification::centred);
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
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f); repaint (kW - 62, 7, 8, kHead - 14); if (shownPreset != proc.getCurrentProgram()) showPreset();
    steps.refresh(); for (auto* f : fields) f->refresh();
    const bool runs = proc.running.load(), blink = (Time::getMillisecondCounter() / 180) % 2 != 0; const int chosen = proc.chosen(), plays = runs ? proc.nowPattern.load() : chosen;      // one that waits its turn blinks
    const std::array<int, 4> now { runs ? 1 : 0, chosen == plays || blink ? chosen : -1, plays, (on ("wave") ? 1 : 0) + (on ("suboct") ? 2 : 0) }; if (std::exchange (shown, now) != now) repaint (0, kHead, kW, 320);
    const bool seq = on ("mode"); if (steps.isVisible() != seq) { steps.setVisible (seq); keyboard.setVisible (! seq); }
    pedals.refresh();
}
