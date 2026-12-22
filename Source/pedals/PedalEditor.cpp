#include "PedalEditor.h"
#include "PedalImg.h"

using namespace juce;

namespace
{
    constexpr int kBar = 86, kSlotW = 224, kHead = 30, kSlotH = 404, kGap = 8;
    const Rectangle<float> kWhole (0, 0, 560, 700), kPedal (86, 0, 388, 700);   // the stage, and the pedal alone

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
    const auto& l = d.look; panel = picture (part == kWhole ? l.panel : l.boardPanel); led = picture (l.led.image);
    for (size_t k = 0; k < l.knobs.size(); ++k)
    {
        strips.push_back (strip (l.knobs[k].strip));
        auto* sl = knobs.add (new Film); sl->setSliderStyle (Slider::RotaryHorizontalVerticalDrag); sl->setTextBoxStyle (Slider::NoTextBox, false, 0, 0); sl->setMouseDragSensitivity (220);
        sl->moved = [this, k] { repaint (place (Rectangle<float> (def.look.knobCell, def.look.knobCell).withCentre ({ def.look.knobs[k].x, def.look.knobs[k].y })).getSmallestIntegerContainer()); };
        sl->setPopupDisplayEnabled (true, true, nullptr); sl->setTooltip (d.knobs[k]);
        knobAtt.add (new AudioProcessorValueTreeState::SliderAttachment (s, PedalProcessor::id (slot, "k" + String (k + 1)), *sl));
        sl->setNumDecimalPlacesToDisplay (1); sl->setDoubleClickReturnValue (true, d.defaults.knob[k]); addAndMakeVisible (sl);
    }
    for (size_t k = 0; k < l.switches.size(); ++k)
    {
        pieces.push_back (picture (l.switches[k].image)); auto* b = switches.add (new Hit); b->setTooltip (d.switches[k]); b->changed = [this] { repaint(); };
        buttonAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (s, PedalProcessor::id (slot, k == 0 ? "a" : "b"), *b)); addAndMakeVisible (b);
    }
    foot.setTooltip ("Footswitch"); foot.changed = [this] { repaint(); };
    buttonAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (s, PedalProcessor::id (slot, "on"), foot)); addAndMakeVisible (foot);
    setInterceptsMouseClicks (false, true);
}
void PedalView::resized()
{
    scale = (float) getWidth() / part.getWidth(); const auto& l = def.look;
    for (int k = 0; k < knobs.size(); ++k) knobs[k]->setBounds (place (Rectangle<float> (l.knobHit, l.knobHit).withCentre ({ l.knobs[(size_t) k].x, l.knobs[(size_t) k].y })).getSmallestIntegerContainer());
    for (int k = 0; k < switches.size(); ++k) switches[k]->setBounds (place (l.switchHit[(size_t) k]).getSmallestIntegerContainer());
    foot.setBounds (place (Rectangle<float> (80, 80).withCentre (l.foot)).getSmallestIntegerContainer());
}
void PedalView::paint (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality); const auto& l = def.look;
    if (panel.isValid()) g.drawImage (panel, 0, 0, getWidth(), getHeight(), roundToInt (part.getX() * 2), roundToInt (part.getY() * 2), roundToInt (part.getWidth() * 2), roundToInt (part.getHeight() * 2));
    for (size_t k = 0; k < l.switches.size(); ++k) if (switches[(int) k]->getToggleState() == l.switches[k].shownWhen && pieces[k].isValid()) g.drawImage (pieces[k], place (l.switches[k].at));
    if (foot.getToggleState() == l.led.shownWhen && led.isValid()) g.drawImage (led, place (l.led.at));
    for (size_t k = 0; k < l.knobs.size(); ++k)
    {
        const auto& im = strips[k]; if (im.isNull()) continue;
        const int cell = im.getWidth(), frames = im.getHeight() / cell, f = jlimit (0, frames - 1, roundToInt (knobs[(int) k]->getValue() / 10.0 * (frames - 1)));
        const auto r = place (Rectangle<float> (l.knobCell, l.knobCell).withCentre ({ l.knobs[k].x, l.knobs[k].y }));
        Graphics::ScopedSaveState keep (g); g.reduceClipRegion (r.getSmallestIntegerContainer());
        g.drawImageTransformed (im.getClippedImage ({ 0, f * cell, cell, cell }), AffineTransform::scale (r.getWidth() / (float) cell).translated (r.getPosition()));
    }
}

// ---------------------------------------------------------------- one slot of the board
PedalEditor::SlotView::SlotView (PedalEditor& e, int i) : ed (e), index (i)
{
    remove.getProperties().set ("flat", true); remove.setTooltip ("Take this pedal off the board"); remove.onClick = [this] { ed.proc.putPedal (index, 0); }; addChildComponent (remove);
}
void PedalEditor::SlotView::show (int t)
{
    if (t == type) return;
    type = t; view.reset();
    if (t > 0) { view = std::make_unique<PedalView> (ed.proc.apvts, index, allPedals()[(size_t) t - 1], kPedal); addAndMakeVisible (*view); }
    remove.setVisible (t > 0); resized(); repaint();
}
void PedalEditor::SlotView::resized()
{
    auto r = getLocalBounds(); auto head = r.removeFromTop (kHead); remove.setBounds (head.withTrimmedBottom (4).removeFromRight (28).reduced (3)); if (view) view->setBounds (r);
}
void PedalEditor::SlotView::paint (Graphics& g)
{
    auto r = getLocalBounds(); auto head = r.removeFromTop (kHead); const auto& f = ui::Fonts::get();
    g.setColour (ed.dropAt == index ? ui::accent.withAlpha (0.35f) : ui::card); g.fillRoundedRectangle (head.toFloat().withTrimmedBottom (4), 4.0f);
    g.setColour (ui::textFaint); g.setFont (f.interBold (11.0f)); g.drawText (String (index + 1), head.withTrimmedLeft (9).withTrimmedBottom (4), Justification::centredLeft);
    if (type > 0)
    {
        g.setColour (ui::text); g.setFont (f.interBold (12.0f)); g.drawText (allPedals()[(size_t) type - 1].name, head.withTrimmedLeft (26).withTrimmedBottom (4), Justification::centredLeft);
        g.setColour (ui::textFaint); for (int k = 0; k < 6; ++k) g.fillEllipse ((float) head.getRight() - 46.0f + 4.5f * (float) (k % 3), (float) head.getCentreY() - 5.0f + 4.5f * (float) (k / 3), 2.0f, 2.0f);
        return;
    }
    const auto box = r.toFloat().reduced (14, 18); Path p, d; p.addRoundedRectangle (box, 12.0f); const float dash[] { 7.0f, 6.0f }; PathStrokeType (1.4f).createDashedStroke (d, p, dash, 2);
    g.setColour (isMouseOver() || ed.dropAt == index ? ui::textDim : ui::textFaint.withAlpha (0.6f)); g.fillPath (d);
    const auto c = box.getCentre(); g.fillRect (Rectangle<float> (26, 2).withCentre (c.translated (0, -12))); g.fillRect (Rectangle<float> (2, 26).withCentre (c.translated (0, -12)));
    g.setFont (f.interMed (12.0f)); g.drawText ("ADD PEDAL", box.withY (c.y + 10).withHeight (20), Justification::centred);
}
void PedalEditor::SlotView::mouseMove (const MouseEvent& e) { setMouseCursor (type > 0 ? (e.y < kHead ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor) : MouseCursor::PointingHandCursor); if (type <= 0) repaint(); }
void PedalEditor::SlotView::mouseDown (const MouseEvent& e) { dragging = type > 0 && e.y < kHead; if (type > 0) toFront (false); }
void PedalEditor::SlotView::mouseDrag (const MouseEvent& e)
{
    if (! dragging || e.getDistanceFromDragStart() < 6) return;
    const int x = e.getEventRelativeTo (&ed).x, to = jlimit (0, ed.slots.size() - 1, (x - ed.stage.getX() - kGap) / (kSlotW + kGap));
    setTransform (AffineTransform::translation ((float) e.getScreenX() - (float) e.getMouseDownScreenX(), 0.0f)); setAlpha (0.8f);
    if (to != ed.dropAt) { ed.dropAt = to; ed.repaint(); for (auto* s : ed.slots) s->repaint(); }
}
void PedalEditor::SlotView::mouseUp (const MouseEvent& e)
{
    setTransform ({}); setAlpha (1.0f); const int to = ed.dropAt; ed.dropAt = -1; for (auto* s : ed.slots) s->repaint();
    if (dragging && to >= 0) { dragging = false; if (to != index) ed.proc.movePedal (index, to); return; }
    dragging = false;
    if (e.mouseWasClicked() && (type <= 0 || e.y < kHead || e.mods.isPopupMenu())) menu();
}
void PedalEditor::SlotView::menu()
{
    PopupMenu m; m.addSectionHeader (type > 0 ? "CHANGE PEDAL" : "ADD PEDAL"); const auto& all = allPedals();
    for (int i = 0; i < (int) all.size(); ++i) m.addItem (i + 1, String (all[(size_t) i].name) + "   " + all[(size_t) i].blurb, true, type == i + 1);
    m.setLookAndFeel (&ed.lnf);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (&ed), [safe = SafePointer<SlotView> (this)] (int r) { if (safe && r > 0 && r != safe->type) safe->ed.proc.putPedal (safe->index, r); });
}

// ---------------------------------------------------------------- the window
PedalEditor::PedalEditor (PedalProcessor& p)
    : AudioProcessorEditor (&p), proc (p), inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"), gateAtt (p.apvts, "gateon", gateToggle)
{
    setLookAndFeel (&lnf); gateToggle.setButtonText ("GATE");
    for (Component* c : std::initializer_list<Component*> { &inKnob, &thrKnob, &outKnob, &gateToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn, &sizeBtn }) addAndMakeVisible (c);
    prevBtn.getProperties().set ("flat", true); nextBtn.getProperties().set ("flat", true);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    presetBox.onChange = [this] { if (const int i = presetBox.getSelectedItemIndex(); i >= 0) proc.setCurrentProgram (i); };
    auto step = [this] (int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n); };
    prevBtn.onClick = [step] { step (-1); }; nextBtn.onClick = [step] { step (1); };
    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit about -10 dBFS"); autoBtn.onClick = [this] { proc.startAutoInput(); };
    sizeBtn.getScale = [this] { return (float) proc.apvts.state.getProperty ("uiScale", 1.0f); };
    sizeBtn.setScale = [this] (float sc) { proc.apvts.state.setProperty ("uiScale", sc, nullptr); setScaleFactor (sc); };
    if (proc.config.fixed > 0) { single = std::make_unique<PedalView> (proc.apvts, 0, allPedals()[(size_t) proc.config.fixed - 1], kWhole); addAndMakeVisible (*single); setSize (560, 700 + 2 * kBar); }
    else
    {
        for (int i = 0; i < proc.config.slots; ++i) { auto* s = slots.add (new SlotView (*this, i)); addAndMakeVisible (s); s->show (proc.typeOf (i)); }
        setSize (kGap + proc.config.slots * (kSlotW + kGap), 2 * kBar + kHead + kSlotH + 2 * kGap);
    }
    if (const float sc = sizeBtn.getScale(); std::abs (sc - 1.0f) > 0.01f) setScaleFactor (sc);
    startTimerHz (30);
}
void PedalEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f); outLv = jmax (proc.outLevel.load(), outLv * 0.85f); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    for (int i = 0; i < slots.size(); ++i) slots[i]->show (proc.typeOf (i));
    if (float db; proc.takeAutoResult (db)) if (auto* prm = proc.apvts.getParameter ("input")) prm->setValueNotifyingHost (prm->convertTo0to1 (db));
    const bool listening = proc.isAutoInputRunning(); if (const String t = listening ? "LISTEN" : "AUTO"; autoBtn.getButtonText() != t) autoBtn.setButtonText (t);
    autoBtn.getProperties().set ("active", listening);
    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram()) presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
}
void PedalEditor::paint (Graphics& g)
{
    g.fillAll (single ? ui::bg : Colour (0xff0d0d0e));
    for (auto bar : { topBar, bottomBar }) { g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, (float) bar.getY(), Colour (0xff141517), 0, (float) bar.getBottom(), false)); g.fillRect (bar); }
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth()); g.drawHorizontalLine (bottomBar.getY(), 0, (float) getWidth());
    paintMeter (g, inMeter, inLv); paintMeter (g, outMeter, outLv);
    if (! single) paintMakerLogo (g, bottomBar.withSizeKeepingCentre (220, 44).toFloat());
}
void PedalEditor::resized()
{
    auto r = getLocalBounds(); topBar = r.removeFromTop (kBar); bottomBar = r.removeFromBottom (kBar); stage = r;
    auto t = topBar.reduced (16, 8); gateToggle.setBounds (t.removeFromLeft (84).withSizeKeepingCentre (84, 24)); t.removeFromLeft (6);
    thrKnob.setBounds (t.removeFromLeft (70).withSizeKeepingCentre (70, 76)); t.removeFromLeft (16);
    auto pa = single ? t.withSizeKeepingCentre (t.getWidth(), 36) : topBar.withSizeKeepingCentre (380, 36);
    prevBtn.setBounds (pa.removeFromLeft (32)); nextBtn.setBounds (pa.removeFromRight (32)); presetBox.setBounds (pa.reduced (4, 0));
    auto b = bottomBar.reduced (14, 8); inMeter = b.removeFromLeft (4).withSizeKeepingCentre (4, 56); b.removeFromLeft (8);
    inKnob.setBounds (b.removeFromLeft (64).withSizeKeepingCentre (64, 76)); b.removeFromLeft (4); autoBtn.setBounds (b.removeFromLeft (52).withSizeKeepingCentre (52, 22));
    sizeBtn.setBounds (b.removeFromRight (20).withSizeKeepingCentre (18, 18)); b.removeFromRight (18); outMeter = b.removeFromRight (4).withSizeKeepingCentre (4, 56); b.removeFromRight (8);
    outKnob.setBounds (b.removeFromRight (64).withSizeKeepingCentre (64, 76));
    if (single) single->setBounds (stage);
    for (int i = 0; i < slots.size(); ++i) slots[i]->setBounds (stage.getX() + kGap + i * (kSlotW + kGap), stage.getY() + kGap, kSlotW, kHead + kSlotH);
}
