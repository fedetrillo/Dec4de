#include "PedalRowView.h"
#include "../ui/Common.h"

using namespace juce;

namespace fx
{
PedalRowView::Slot::Slot (PedalRowView& r, AudioProcessorValueTreeState& s, int which)
    : row (r), pedal (which), view (s, which, pedals()[(size_t) which], pedals()[(size_t) which].look.part), on (*s.getParameter (slotParam (which, "on")))
{
    addAndMakeVisible (view); setMouseCursor (MouseCursor::DraggingHandCursor);
    if (auto* id = syncParam (which)) { sync = std::make_unique<ScreenField> (s, id, "SYNC", which == champ ? "The echo follows the tempo, or its TIME knob (FREE)" : "How long a whole sweep takes, at the tempo; FREE: as its own knob says"); addAndMakeVisible (*sync); }
    setSize (PedalView::widthFor (pedals()[(size_t) which], kPedalH), kHead + kPedalH);
}
void PedalRowView::Slot::resized() { auto r = Rectangle<int> (getWidth(), kHead + kPedalH); auto h = r.removeFromTop (kHead); view.setBounds (r); if (sync) sync->setBounds (h.withTrimmedLeft (jmax (84, getWidth() - 96)).withTrimmedBottom (3)); }
void PedalRowView::Slot::paint (Graphics& g)
{
    const auto h = getLocalBounds().removeFromTop (kHead).withTrimmedBottom (3); g.setColour (lit ? row.accent.withMultipliedBrightness (0.5f) : Colour (0xff1d1a1c)); g.fillRoundedRectangle (h.toFloat(), 4.0f);
    const auto lamp = Rectangle<float> (10.0f, 10.0f).withCentre ({ 13.0f, h.toFloat().getCentreY() }); g.setColour (Colour (0xff0a0809)); g.fillEllipse (lamp.expanded (2.0f)); g.setColour (lit ? Colour (0xffffe63a) : Colour (0xff4a4022)); g.fillEllipse (lamp);
    g.setColour (lit ? Colours::white : Colour (0xff9d959a)); g.setFont (ui::Fonts::get().interBold (11.5f));
    g.drawText (String (row.placeOf (pedal) + 1) + " " + String::fromUTF8 (pedals()[(size_t) pedal].name), h.withTrimmedLeft (24).withRight (sync ? sync->getX() : getWidth() - 3), Justification::centredLeft, false);
}
void PedalRowView::Slot::mouseMove (const MouseEvent& e) { setMouseCursor (onLamp (e.getPosition()) ? MouseCursor::PointingHandCursor : MouseCursor::DraggingHandCursor); }
void PedalRowView::Slot::mouseDown (const MouseEvent& e) { downX = e.getEventRelativeTo (&row).x; target = -1; toFront (false); }
void PedalRowView::Slot::mouseDrag (const MouseEvent& e)
{
    if (target < 0 && e.getDistanceFromDragStart() < 6) return;
    const int x = e.getEventRelativeTo (&row).x; int to = 0; for (int i = 1; i < kPedals; ++i) if (x >= row.slots[row.order[(size_t) i]]->getX()) to = i;
    setTransform (AffineTransform::translation ((float) (x - downX), 0.0f)); setAlpha (0.85f); target = to; if (std::exchange (row.dropAt, to) != to) row.repaint();
}
void PedalRowView::Slot::mouseUp (const MouseEvent& e)
{
    setTransform ({}); setAlpha (1.0f); row.dropAt = -1; const int to = std::exchange (target, -1);
    if (to < 0) { if (onLamp (e.getMouseDownPosition())) { on.beginChangeGesture(); on.setValueNotifyingHost (on.getValue() > 0.5f ? 0.0f : 1.0f); on.endChangeGesture(); row.refresh(); } return; }
    if (const int from = row.placeOf (pedal); from != to) row.pedalRow.move (from, to);
    row.lay();
}

PedalRowView::PedalRowView (AudioProcessorValueTreeState& s, PedalRow& r, Colour c) : apvts (s), pedalRow (r), accent (c)
{
    getProperties().set ("accent", c.toString()); for (int i = 0; i < kPedals; ++i) addAndMakeVisible (slots.add (new Slot (*this, s, i)));
    toggleButton.setTooltip ("Show or hide the pedals. Hidden, they keep working"); toggleButton.onClick = [this] { setOpen (! isOpen()); };
    open = isOpen(); lay(); fit(); refresh();
}
bool PedalRowView::isOpen() const { return apvts.state.getProperty ("pedalsOpen", true); }
void PedalRowView::setOpen (bool o) { apvts.state.setProperty ("pedalsOpen", o, nullptr); refresh(); }
void PedalRowView::fit()
{
    toggleButton.getProperties().set ("active", open); toggleButton.repaint(); int w = -kGap;
    for (auto* s : slots) { s->setSize (s->getWidth(), kHead + (open ? kPedalH : 0)); w += s->getWidth() + kGap; }
    setSize (w, kHead + (open ? kPedalH : 0));
}
int PedalRowView::placeOf (int pedal) const { return (int) (std::find (order.begin(), order.end(), pedal) - order.begin()); }
void PedalRowView::lay()
{
    order = pedalRow.getOrder(); int x = 0; for (int i : order) { slots[i]->setTopLeftPosition (x, 0); x += slots[i]->getWidth() + kGap; }
    repaint();
}
void PedalRowView::refresh()
{
    if (const bool want = isOpen(); want != open) { open = want; fit(); if (onSize) onSize(); }      // also when a session comes back
    if (dropAt < 0 && order != pedalRow.getOrder()) lay();
    for (auto* s : slots) { s->view.setTurn (pedalRow.turn[(size_t) s->pedal].load()); if (s->sync) s->sync->refresh(); const bool now = s->on.getValue() > 0.5f; if (std::exchange (s->lit, now) != now) s->repaint (0, 0, s->getWidth(), kHead); }
}
void PedalRowView::paintOverChildren (Graphics& g)
{
    if (dropAt < 0) return;
    g.setColour (accent); g.drawRoundedRectangle (slots[order[(size_t) dropAt]]->getBounds().toFloat().reduced (1.0f), 6.0f, 2.0f);
}
}
