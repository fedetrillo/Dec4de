#include "PedalEditor.h"
#include "PedalImg.h"
#include "Arcs.h"

using namespace juce;

namespace
{
    constexpr int kBar = 86, kSlotW = 224, kHead = 30, kPick = 30, kSlotH = 404, kGap = 8, kScroll = 10;     // kSlotW: of an empty slot, and of the pedals of the usual width
    const Rectangle<float> kWhole (0, 0, 560, 700);     // the stage of a single pedal

    Image picture (const char* name)
    {
        int size = 0; auto* data = PedalImg::getNamedResource (name, size); return data ? ImageCache::getFromMemory (data, size) : Image();
    }
    // the knob strips are square cells of rendered panel: only a circle of each is kept. Done once and shared by the slots
    struct Strips { std::map<String, Image> made; };
    Image strip (const char* name)
    {
        static Strips cache;
        auto& im = cache.made[name];
        if (im.isNull()) { int size = 0; if (auto* data = PedalImg::getNamedResource (name, size)) im = loadRoundFilmStrip (data, size); }
        return im;
    }
}

// ---------------------------------------------------------------- one pedal
PedalView::PedalView (AudioProcessorValueTreeState& s, int slot, const PedalDef& d, Rectangle<float> seen) : def (d), part (seen)
{
    const auto& l = d.look; panel = picture (part == kWhole ? l.panel : l.boardPanel); led = picture (l.led.image); if (l.turns.image != nullptr) led2 = picture (l.turns.image); if (l.spin.strip != nullptr) spin = picture (l.spin.strip); if (l.otherCap != nullptr) otherCap = picture (l.otherCap);
    for (size_t k = 0; k < l.knobs.size(); ++k)
    {
        const bool treadle = ! l.knobs[k].film.isEmpty(), fader = l.knobs[k].travel > 0.0f || treadle; strips.push_back (fader ? picture (l.knobs[k].strip) : strip (l.knobs[k].strip));
        auto* sl = knobs.add (new Film); sl->setSliderStyle (l.knobs[k].across ? Slider::RotaryHorizontalDrag : fader ? Slider::RotaryVerticalDrag : Slider::RotaryHorizontalVerticalDrag); sl->setTextBoxStyle (Slider::NoTextBox, false, 0, 0); sl->setMouseDragSensitivity (220);
        sl->moved = [this, k] { repaint (place (knobArea (k)).getSmallestIntegerContainer()); };
        sl->setPopupDisplayEnabled (true, true, nullptr); sl->setTooltip (d.knobs[k]);
        knobAtt.add (new AudioProcessorValueTreeState::SliderAttachment (s, PedalProcessor::id (slot, "k" + String (k + 1)), *sl));
        sl->setNumDecimalPlacesToDisplay (1); sl->setDoubleClickReturnValue (true, d.defaults.knob[k]); addAndMakeVisible (sl);
    }
    for (size_t k = 0; k < l.switchHit.size(); ++k)      // one without a picture is a pad: it acts as it goes down
    {
        const bool pad = k >= l.switches.size(); pieces.push_back (pad ? Image() : picture (l.switches[k].image)); auto* b = switches.add (new Hit); b->setTooltip (d.switches[k]); b->setTriggeredOnMouseDown (pad); b->changed = [this] { repaint(); };
        buttonAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (s, PedalProcessor::id (slot, PedalProcessor::sw ((int) k)), *b)); addAndMakeVisible (b);
    }
    for (const auto& lever : l.levers)      // click a position to put the lever there
        for (int k = 0; k < 3; ++k)
        {
            auto* b = places.add (new Hit); b->setClickingTogglesState (false); b->setTooltip (k < 2 ? d.switches[(size_t) (lever.first + k)] : lever.neither); addAndMakeVisible (b);
            b->onClick = [this, k, first = lever.first] { for (int o = 0; o < 2; ++o) if (switches[first + o]->getToggleState() != (o == k)) switches[first + o]->setToggleState (o == k, sendNotificationSync); };
        }
    foot.setTooltip ("Footswitch"); foot.changed = [this] { repaint(); };
    buttonAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (s, PedalProcessor::id (slot, "on"), foot)); if (! l.foot.isOrigin()) addAndMakeVisible (foot);
    if (l.turns.second >= 0)
    {
        for (int k = 0; k < 2; ++k) switches[l.levers[0].first + k]->changed = [this] { switches[def.look.turns.second]->setVisible (between()); repaint(); };
        auto* b = switches[l.turns.second]; b->setVisible (between()); b->onClick = [this] { if (! foot.getToggleState()) foot.setToggleState (true, sendNotificationSync); }; b->toFront (false);
    }
    setInterceptsMouseClicks (false, true);
}
Rectangle<float> PedalView::knobArea (size_t k) const
{
    const auto& n = def.look.knobs[k]; const float c = def.look.knobCell; if (! n.film.isEmpty()) return n.film;
    return n.travel > 0.0f ? (n.across ? Rectangle<float> (n.travel + 60, 60) : Rectangle<float> (60, n.travel + 60)).withCentre ({ n.x, n.y }) : Rectangle<float> (c, c).withCentre ({ n.x, n.y });
}
void PedalView::resized()
{
    scale = (float) getWidth() / part.getWidth(); const auto& l = def.look;
    for (int k = 0; k < knobs.size(); ++k)
    {
        const auto& n = l.knobs[(size_t) k]; const bool treadle = ! n.film.isEmpty(), fader = n.travel > 0.0f || treadle;
        knobs[k]->setBounds (place (fader ? knobArea ((size_t) k) : Rectangle<float> (n.cell > 0.0f ? n.cell : l.knobHit, n.cell > 0.0f ? n.cell : l.knobHit).withCentre ({ n.x, n.y })).getSmallestIntegerContainer());
        if (fader) knobs[k]->setMouseDragSensitivity (jmax (1, roundToInt ((treadle ? 260.0f : n.travel) * scale)));      // the cap stays under the mouse
    }
    for (int k = 0; k < switches.size(); ++k) switches[k]->setBounds (place (l.switchHit[(size_t) k]).getSmallestIntegerContainer());
    for (int k = 0; k < places.size(); ++k) places[k]->setBounds (place (k % 3 == 2 ? l.levers[(size_t) k / 3].off : l.switchHit[(size_t) (l.levers[(size_t) k / 3].first + k % 3)]).getSmallestIntegerContainer());
    foot.setBounds (place (l.footArea()).getSmallestIntegerContainer());
}
void PedalView::setTurn (float t)
{
    if (def.look.arcs.rx > 0.0f)
    {
        const float now = foot.getToggleState() ? jlimit (0.0f, 1.0f, t) : 0.0f, was = std::exchange (turned, now);
        if (jmax (now, was) > 0.01f) repaint (place (def.look.spin.at).getSmallestIntegerContainer());      // no two flashes alike
        return;
    }
    if (spin.isNull()) for (size_t k = 0; k < def.look.knobs.size(); ++k) if (! def.look.knobs[k].film.isEmpty())      // the playing pushes the treadle
    {
        const float now = foot.getToggleState() ? t : 0.0f; if (std::abs (now - turned) < 0.003f && (now > 0.0f || turned <= 0.0f)) return;
        turned = now; repaint (place (knobArea (k)).getSmallestIntegerContainer()); return;
    }
    if (spin.isNull() || ! foot.getToggleState() || std::abs (t - turned) < 0.004f) return;
    turned = t; repaint (place (def.look.spin.at).getSmallestIntegerContainer());
}
void PedalView::paint (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality); const auto& l = def.look;
    if (panel.isValid()) g.drawImage (panel, 0, 0, getWidth(), getHeight(), roundToInt (part.getX() * 2), roundToInt (part.getY() * 2), roundToInt (part.getWidth() * 2), roundToInt (part.getHeight() * 2));
    for (size_t k = 0; k < l.knobs.size(); ++k) if (const auto& film = l.knobs[k].film; ! film.isEmpty() && strips[k].isValid())      // a treadle, under all the rest: between two places one picture passes into the next
    {
        const auto& im = strips[k]; const int h = roundToInt (film.getHeight() * 2), n = im.getHeight() / h; const float at = jlimit (0.0f, 1.0f, (float) knobs[(int) k]->getValue() / 10.0f + (spin.isNull() ? turned : 0.0f)) * (float) (n - 1); const int i = jmin ((int) at, n - 2);
        for (int j = 0; j < 2; ++j) { g.setOpacity (j == 0 ? 1.0f : at - (float) i); g.drawImage (im.getClippedImage ({ 0, (i + j) * h, im.getWidth(), h }), place (film)); }
        g.setOpacity (1.0f);
    }
    for (size_t k = 0; k < l.switches.size(); ++k) if (switches[(int) k]->getToggleState() == l.switches[k].shownWhen && pieces[k].isValid()) g.drawImage (pieces[k], place (l.switches[k].at));
    for (int k = (int) l.switches.size(); k < switches.size(); ++k) if (switches[k]->isDown() && k != l.turns.second) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (place (l.switchHit[(size_t) k])); }
    const bool other = l.turns.second >= 0 && (switches[l.levers[0].first + 1]->getToggleState() || (between() && switches[l.turns.second]->getToggleState()));
    if (foot.getToggleState() == l.led.shownWhen && led.isValid()) { if (other) g.drawImage (led2, place (l.turns.at)); else g.drawImage (led, place (l.led.at)); }
    if (l.arcs.rx > 0.0f && foot.getToggleState())      // the window glows with the coil
    {
        if (spin.isValid()) { g.setOpacity (0.35f + 0.65f * turned); g.drawImage (spin, place (l.spin.at)); g.setOpacity (1.0f); }
        auto at = [this] (Point<float> p) { return place (Rectangle<float> (p, p)).getPosition(); }; const Point<float> balls[] { at (l.arcs.balls[0]), at (l.arcs.balls[1]) };
        arcs::draw (g, place (l.arcs.room), at (l.arcs.top), l.arcs.rx * scale, l.arcs.ry * scale, balls, scale, switches[0]->getToggleState() ? 1 : switches[1]->getToggleState() ? 2 : 0, turned, dice);
    }
    else if (spin.isValid() && foot.getToggleState())       // between two places the light passes from one picture to the next
    {
        const int n = l.spin.frames, h = spin.getHeight() / n; const float at = turned * (float) n; const int i = (int) at % n; const auto r = place (l.spin.at);
        for (int k = 0; k < 2; ++k) { g.setOpacity (k == 0 ? 1.0f : at - std::floor (at)); g.drawImage (spin.getClippedImage ({ 0, (i + k) % n * h, spin.getWidth(), h }), r); }
        g.setOpacity (1.0f);
    }
    for (size_t k = 0; k < l.knobs.size(); ++k)
    {
        const auto& im = l.knobs[k].travel > 0.0f && otherCap.isValid() && switches[0]->getToggleState() ? otherCap : strips[k]; if (im.isNull()) continue;
        if (! l.knobs[k].film.isEmpty()) continue;
        if (l.knobs[k].travel > 0.0f)
        {
            const float up = l.knobs[k].travel * ((float) knobs[(int) k]->getValue() / 10.0f - 0.5f); const bool across = l.knobs[k].across;
            const auto cap = place (Rectangle<float> ((float) im.getWidth() / 2, (float) im.getHeight() / 2).withCentre ({ l.knobs[k].x + (across ? up : 0.0f), l.knobs[k].y - (across ? 0.0f : up) }));
            for (int i = 4; i > 0; --i) { g.setColour (Colours::black.withAlpha (0.13f)); g.fillRoundedRectangle (cap.expanded ((float) i * 0.8f * scale).translated (3.0f * scale, 5.0f * scale), 5.0f * scale); }
            Graphics::ScopedSaveState keep (g); Path p; p.addRoundedRectangle (cap, 4.0f * scale); g.reduceClipRegion (p); g.setOpacity (1.0f); g.drawImage (im, cap);
            continue;
        }
        const int cell = im.getWidth(), frames = im.getHeight() / cell, f = jlimit (0, frames - 1, roundToInt (knobs[(int) k]->getValue() / 10.0 * (frames - 1)));
        g.setOpacity (1.0f);
        const float size = l.knobs[k].cell > 0.0f ? l.knobs[k].cell : l.knobCell; const auto r = place (Rectangle<float> (size, size).withCentre ({ l.knobs[k].x, l.knobs[k].y }));
        Graphics::ScopedSaveState keep (g); g.reduceClipRegion (r.getSmallestIntegerContainer());
        g.drawImageTransformed (im.getClippedImage ({ 0, f * cell, cell, cell }), AffineTransform::scale (r.getWidth() / (float) cell).translated (r.getPosition()));
    }
}

// ---------------------------------------------------------------- one slot of the board
PedalWindow::SlotView::SlotView (PedalWindow& e, int i) : ed (e), index (i)
{
    remove.getProperties().set ("flat", true); remove.setTooltip ("Take this pedal off the board"); remove.onClick = [this] { ed.proc.choosePedal (index, 0); }; addChildComponent (remove);
    presets.setSmall(); addChildComponent (presets); presets.onOpen = [this] { presetMenu(); };
    presets.onStep = [this] (int d) { const int n = (int) pedalPresets (type).list.size(), now = ed.proc.slotPreset (index); if (n > 0) ed.proc.setSlotPreset (index, now < 0 ? (d > 0 ? 0 : n - 1) : (now + d + n) % n); showPreset(); };
}
void PedalWindow::SlotView::show (int t)
{
    if (t == type) return;
    type = t; view.reset(); shown = -2; last.clear();
    if (t > 0) { view = std::make_unique<PedalView> (ed.proc.apvts, index, allPedals()[(size_t) t - 1], allPedals()[(size_t) t - 1].look.part); addAndMakeVisible (*view); }
    setSize (t > 0 ? PedalView::widthFor (allPedals()[(size_t) t - 1], kSlotH) : kSlotW, kHead + kPick + kSlotH); ed.layBoard();
    remove.setVisible (t > 0); presets.setVisible (t > 0); showPreset(); resized(); repaint();
}
void PedalWindow::SlotView::resized()
{
    auto r = getLocalBounds(); auto head = r.removeFromTop (kHead); remove.setBounds (head.withTrimmedBottom (4).removeFromRight (28).reduced (3)); if (type > 0) presets.setBounds (r.removeFromTop (kPick).withTrimmedBottom (4)); if (view) view->setBounds (r);
}
void PedalWindow::SlotView::showPreset()       // once its knobs are moved, the preset they come from with a star
{
    const int now = type > 0 ? ed.proc.slotPreset (index) : -1; if (now == shown) return;
    shown = now; if (now >= 0) last = pedalPresets (type).list[(size_t) now].name;
    presets.show (now >= 0 ? last : last.isEmpty() ? String ("PRESETS") : last + " *", false);
}
void PedalWindow::SlotView::presetMenu()
{
    if (type <= 0) return;
    PopupMenu m; const auto& list = pedalPresets (type).list; const int now = ed.proc.slotPreset (index);
    for (int i = 0; i < (int) list.size(); ++i) m.addItem (i + 1, list[(size_t) i].name, true, i == now);
    m.setLookAndFeel (&ed.lnf);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presets).withParentComponent (&ed).withMinimumWidth (180), [safe = SafePointer<SlotView> (this), t = type] (int r) { if (safe && r > 0 && safe->type == t) { safe->ed.proc.setSlotPreset (safe->index, r - 1); safe->showPreset(); } });
}
void PedalWindow::SlotView::paint (Graphics& g)
{
    auto r = getLocalBounds(); auto head = r.removeFromTop (kHead); const auto& f = ui::Fonts::get();
    g.setColour (ed.dropAt == index ? ui::accent.withAlpha (0.35f) : ui::card); g.fillRoundedRectangle (head.toFloat().withTrimmedBottom (4), 4.0f);
    g.setColour (ui::textDim); g.setFont (f.interBold (14.0f)); g.drawText (String (index + 1), head.withTrimmedLeft (9).withTrimmedBottom (4), Justification::centredLeft);
    if (type > 0)
    {
        g.setColour (Colours::white); g.setFont (suite::Picker::font (17.0f)); g.drawText (allPedals()[(size_t) type - 1].name, head.withTrimmedLeft (30).withTrimmedBottom (4), Justification::centredLeft);
        g.setColour (ui::textFaint); for (int k = 0; k < 6; ++k) g.fillEllipse ((float) head.getRight() - 46.0f + 4.5f * (float) (k % 3), (float) head.getCentreY() - 5.0f + 4.5f * (float) (k / 3), 2.0f, 2.0f);
        return;
    }
    const auto box = r.toFloat().reduced (14, 18); Path p, d; p.addRoundedRectangle (box, 12.0f); const float dash[] { 7.0f, 6.0f }; PathStrokeType (1.4f).createDashedStroke (d, p, dash, 2);
    g.setColour (isMouseOver() || ed.dropAt == index ? ui::text : ui::textDim); g.fillPath (d);
    const auto c = box.getCentre(); g.fillRect (Rectangle<float> (26, 2).withCentre (c.translated (0, -12))); g.fillRect (Rectangle<float> (2, 26).withCentre (c.translated (0, -12)));
    g.setFont (suite::Picker::font (15.0f)); g.drawText ("ADD PEDAL", box.withY (c.y + 10).withHeight (20), Justification::centred);
}
void PedalWindow::SlotView::mouseMove (const MouseEvent&) { setMouseCursor (type > 0 ? MouseCursor::DraggingHandCursor : MouseCursor::PointingHandCursor); if (type <= 0) repaint(); }
void PedalWindow::SlotView::mouseDown (const MouseEvent& e) { dragging = type > 0 && ! e.mods.isPopupMenu(); downX = atX = e.getEventRelativeTo (&ed.rail).x; if (type > 0) toFront (false); }
void PedalWindow::SlotView::mouseDrag (const MouseEvent& e)
{
    if (! dragging || (ed.dropAt < 0 && e.getDistanceFromDragStart() < 6)) return;
    atX = e.getEventRelativeTo (&ed.rail).x; follow();
}
void PedalWindow::SlotView::follow()       // the pedal goes with the mouse; the slot under it is where it would land
{
    int to = 0; for (int i = 1; i < ed.slots.size(); ++i) if (atX > ed.slots[i]->getBoundsInParent().getX() - (i == index ? atX - downX : 0)) to = i;
    setTransform (AffineTransform::translation ((float) (atX - downX), 0.0f)); setAlpha (0.8f);
    if (to != ed.dropAt) { ed.dropAt = to; ed.repaint(); for (auto* s : ed.slots) s->repaint(); }
}
void PedalWindow::SlotView::mouseUp (const MouseEvent& e)
{
    setTransform ({}); setAlpha (1.0f); const int to = ed.dropAt; ed.dropAt = -1; for (auto* s : ed.slots) s->repaint();
    if (dragging && to >= 0) { dragging = false; if (to != index) ed.proc.movePedal (index, to); return; }
    dragging = false;
    if (e.mouseWasClicked() && (type <= 0 || e.y < kHead || e.mods.isPopupMenu())) menu();
}
void PedalWindow::SlotView::menu()
{
    PopupMenu m; const auto& all = allPedals();      // two kinds to a column, paired so that the three are about as long; the window has room for some 30 rows
    const std::pair<PedalKind, bool> order[kKinds] { { PedalKind::fuzz, false }, { PedalKind::space, false }, { PedalKind::drive, true }, { PedalKind::octave, false }, { PedalKind::motion, true }, { PedalKind::dynamics, false } };      // true: starts a column
    for (const auto& [kind, column] : order)
    {
        if (column) m.addColumnBreak();
        m.addSectionHeader (kindName (kind));
        for (int i = 0; i < (int) all.size(); ++i) if (all[(size_t) i].kind == kind) m.addItem (i + 1, String (all[(size_t) i].name) + "   " + all[(size_t) i].blurb, true, type == i + 1);
    }
    m.setLookAndFeel (&ed.lnf);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (&ed), [safe = SafePointer<SlotView> (this)] (int r) { if (safe && r > 0 && r != safe->type) { safe->ed.reveal = safe->index; safe->ed.proc.choosePedal (safe->index, r); } });
}

// ---------------------------------------------------------------- the window
PedalWindow::PedalWindow (PedalProcessor& p)
    : proc (p), inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"), gateAtt (p.apvts, "gateon", gateToggle), title (p.config.name)
{
    setLookAndFeel (&lnf); gateToggle.setButtonText ("GATE");
    for (Component* c : std::initializer_list<Component*> { &inKnob, &thrKnob, &outKnob, &gateToggle, &autoBtn, &presets, &compare, &sizeBtn }) addAndMakeVisible (c);
    presets.onStep = [this] (int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n); showPreset(); };
    presets.onOpen = [this] { presetMenu(); };
    showPreset();
    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit about -10 dBFS"); autoBtn.onClick = [this] { proc.startAutoInput(); };
    if (proc.config.fixed > 0) { single = std::make_unique<PedalView> (proc.apvts, 0, allPedals()[(size_t) proc.config.fixed - 1], kWhole); addAndMakeVisible (*single); setSize (560, 700 + 2 * kBar); }
    else
    {
        addAndMakeVisible (title);      // a single pedal has its name on the panel
        addAndMakeVisible (board); board.setViewedComponent (&rail, false); board.setScrollBarsShown (false, true); board.setScrollBarThickness (kScroll); board.getHorizontalScrollBar().setColour (ScrollBar::thumbColourId, Colour (0xff5a5d64));
        for (int i = 0; i < proc.config.slots; ++i) { auto* s = slots.add (new SlotView (*this, i)); rail.addAndMakeVisible (s); }
        for (int i = 0; i < proc.config.slots; ++i) slots[i]->show (proc.typeOf (i));
        setSize (kGap + proc.config.slots * (kSlotW + kGap), 2 * kBar + kHead + kPick + kSlotH + 2 * kGap + kScroll);
    }
    timerCallback(); startTimerHz (30);
}
void PedalWindow::layBoard()
{
    int x = kGap; for (auto* s : slots) { s->setTopLeftPosition (x, kGap); x += s->getWidth() + kGap; }
    rail.setSize (x, kHead + kPick + kSlotH + 2 * kGap);
}
void PedalWindow::showPreset() { if (std::exchange (shownPreset, proc.getCurrentProgram()) != shownPreset) board.setViewPosition (0, 0); presets.show (proc.getProgramName (shownPreset), false); }
void PedalWindow::presetMenu()
{
    PopupMenu m; for (int i = 0; i < proc.getNumPrograms(); ++i) m.addItem (i + 1, proc.getProgramName (i), true, i == proc.getCurrentProgram());
    m.setLookAndFeel (&lnf); presets.show (proc.getProgramName (shownPreset), true);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presets).withParentComponent (this), [safe = SafePointer<PedalWindow> (this)] (int r) { if (! safe) return; if (r > 0) safe->proc.setCurrentProgram (r - 1); safe->showPreset(); });
}
void PedalWindow::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f); outLv = jmax (proc.outLevel.load(), outLv * 0.85f); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    for (int i = 0; i < slots.size(); ++i) { slots[i]->show (proc.typeOf (i)); slots[i]->showPreset(); if (slots[i]->view) slots[i]->view->setTurn (proc.turn[(size_t) i].load()); }
    if (single) single->setTurn (proc.turn[0].load());
    if (dropAt >= 0)       // carried to an edge: the board comes along
    {
        for (auto* s : slots) if (s->dragging)
        {
            const int left = board.getViewPositionX(), in = s->atX - left, d = in < 40 ? -14 : in > board.getWidth() - 40 ? 14 : 0;
            board.setViewPosition (left + d, 0); if (const int went = board.getViewPositionX() - left; went != 0) { s->atX += went; s->follow(); }
        }
    }
    if (reveal >= 0 && slots[reveal]->type > 0)      // a pedal just added is seen whole
    {
        const auto r = slots[reveal]->getBounds().expanded (kGap, 0); const int left = board.getViewPositionX();
        board.setViewPosition (r.getRight() > left + board.getWidth() ? r.getRight() - board.getWidth() : jmin (left, r.getX()), 0); reveal = -1;
    }
    if (float db; proc.takeAutoResult (db)) if (auto* prm = proc.apvts.getParameter ("input")) prm->setValueNotifyingHost (prm->convertTo0to1 (db));
    const bool listening = proc.isAutoInputRunning(); if (const String t = listening ? "LISTEN" : "AUTO"; autoBtn.getButtonText() != t) autoBtn.setButtonText (t);
    autoBtn.getProperties().set ("active", listening);
    if (shownPreset != proc.getCurrentProgram()) showPreset();
    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
}
void PedalWindow::paint (Graphics& g)
{
    g.fillAll (single ? ui::bg : Colour (0xff0d0d0e));
    for (auto bar : { topBar, bottomBar }) { g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, (float) bar.getY(), Colour (0xff141517), 0, (float) bar.getBottom(), false)); g.fillRect (bar); }
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth()); g.drawHorizontalLine (bottomBar.getY(), 0, (float) getWidth());
    paintMeter (g, inMeter, inLv); paintMeter (g, outMeter, outLv);
}
void PedalWindow::resized()
{
    auto r = getLocalBounds(); topBar = r.removeFromTop (kBar); bottomBar = r.removeFromBottom (kBar); stage = r;
    auto t = topBar.reduced (16, 8); if (! single) { title.setBounds (t.removeFromLeft (300)); t = t.removeFromRight (160); }
    gateToggle.setBounds (t.removeFromLeft (84).withSizeKeepingCentre (84, 24)); t.removeFromLeft (6);
    thrKnob.setBounds (t.removeFromLeft (70).withSizeKeepingCentre (70, 76)); t.removeFromLeft (16);
    auto pa = single ? t.withSizeKeepingCentre (t.getWidth(), 40) : topBar.withSizeKeepingCentre (420, 40);
    presets.setBounds (pa);
    auto b = bottomBar.reduced (14, 8); inMeter = b.removeFromLeft (4).withSizeKeepingCentre (4, 56); b.removeFromLeft (8);
    inKnob.setBounds (b.removeFromLeft (64).withSizeKeepingCentre (64, 76)); b.removeFromLeft (4); autoBtn.setBounds (b.removeFromLeft (52).withSizeKeepingCentre (52, 22));
    sizeBtn.setBounds (b.removeFromRight (20).withSizeKeepingCentre (18, 18)); b.removeFromRight (18); outMeter = b.removeFromRight (4).withSizeKeepingCentre (4, 56); b.removeFromRight (8);
    outKnob.setBounds (b.removeFromRight (64).withSizeKeepingCentre (64, 76));
    compare.setBounds (bottomBar.withSizeKeepingCentre (compare.width(), compare.kHeight));
    if (single) single->setBounds (stage);
    else board.setBounds (stage);
}
