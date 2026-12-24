#include "PedalRowView.h"
#include "../ui/Common.h"

using namespace juce;

namespace fx
{
PedalRowView::Slot::Slot (PedalRowView& r, AudioProcessorValueTreeState& s, int which)
    : row (r), pedal (which), view (s, which, pedals()[(size_t) which], pedals()[(size_t) which].look.part), on (*s.getRawParameterValue (slotParam (which, "on")))
{
    addAndMakeVisible (view); setMouseCursor (MouseCursor::DraggingHandCursor);
    if (which == champ) { echo = std::make_unique<ScreenField> (s, "echosync", "", "The echo follows the tempo, or its TIME knob (FREE)"); addAndMakeVisible (*echo); }
    setSize (PedalView::widthFor (pedals()[(size_t) which], kPedalH), kHead + kPedalH);
}
void PedalRowView::Slot::resized() { auto r = getLocalBounds(); auto h = r.removeFromTop (kHead); view.setBounds (r); if (echo) echo->setBounds (h.removeFromRight (58).withTrimmedBottom (3)); }
void PedalRowView::Slot::paint (Graphics& g)
{
    const auto h = getLocalBounds().removeFromTop (kHead).withTrimmedBottom (3); g.setColour (lit ? row.accent.withMultipliedBrightness (0.5f) : Colour (0xff1d1a1c)); g.fillRoundedRectangle (h.toFloat(), 4.0f);
    g.setColour (lit ? Colours::white : Colour (0xff8d858a)); for (int k = 0; k < 6; ++k) g.fillEllipse ((float) h.getX() + 8.0f + 4.5f * (float) (k % 2), (float) h.getCentreY() - 5.5f + 4.5f * (float) (k / 2), 2.2f, 2.2f);
    g.setFont (ui::Fonts::get().interBold (12.0f)); g.drawText (String (row.placeOf (pedal) + 1) + " " + String::fromUTF8 (pedals()[(size_t) pedal].name), h.withTrimmedLeft (21).withTrimmedRight (echo ? 58 : 0), Justification::centredLeft, false);
}
void PedalRowView::Slot::mouseDown (const MouseEvent& e) { downX = e.getEventRelativeTo (&row).x; target = -1; toFront (false); }
void PedalRowView::Slot::mouseDrag (const MouseEvent& e)
{
    if (target < 0 && e.getDistanceFromDragStart() < 6) return;
    const int x = e.getEventRelativeTo (&row).x; int to = 0; for (int i = 1; i < kPedals; ++i) if (x >= row.slots[row.order[(size_t) i]]->getX()) to = i;
    setTransform (AffineTransform::translation ((float) (x - downX), 0.0f)); setAlpha (0.85f); target = to; if (std::exchange (row.dropAt, to) != to) row.repaint();
}
void PedalRowView::Slot::mouseUp (const MouseEvent&)
{
    setTransform ({}); setAlpha (1.0f); row.dropAt = -1; const int to = std::exchange (target, -1); if (to < 0) return;
    if (const int from = row.placeOf (pedal); from != to) row.pedalRow.move (from, to);
    row.lay();
}

PedalRowView::PedalRowView (AudioProcessorValueTreeState& s, PedalRow& r, Colour c) : pedalRow (r), accent (c)
{
    getProperties().set ("accent", c.toString()); int w = -kGap; for (int i = 0; i < kPedals; ++i) { auto* v = slots.add (new Slot (*this, s, i)); addAndMakeVisible (v); w += v->getWidth() + kGap; }
    setSize (w, kHead + kPedalH); lay(); refresh();
}
int PedalRowView::placeOf (int pedal) const { return (int) (std::find (order.begin(), order.end(), pedal) - order.begin()); }
void PedalRowView::lay()
{
    order = pedalRow.getOrder(); int x = 0; for (int i : order) { slots[i]->setTopLeftPosition (x, 0); x += slots[i]->getWidth() + kGap; }
    repaint();
}
void PedalRowView::refresh()
{
    if (dropAt < 0 && order != pedalRow.getOrder()) lay();
    for (auto* s : slots) { s->view.setTurn (pedalRow.turn[(size_t) s->pedal].load()); if (s->echo) s->echo->refresh(); const bool now = s->on.load() > 0.5f; if (std::exchange (s->lit, now) != now) s->repaint (0, 0, s->getWidth(), kHead); }
}
void PedalRowView::paintOverChildren (Graphics& g)
{
    if (dropAt < 0) return;
    g.setColour (accent); g.drawRoundedRectangle (slots[order[(size_t) dropAt]]->getBounds().toFloat().reduced (1.0f), 6.0f, 2.0f);
}
}
