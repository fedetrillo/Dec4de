#include "PedalView.h"
#include "PedalImg.h"
#include "Arcs.h"
#include "../ui/Common.h"

using namespace juce;

namespace
{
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
        knobAtt.add (new AudioProcessorValueTreeState::SliderAttachment (s, slotParam (slot, "k" + String (k + 1)), *sl));
        sl->setNumDecimalPlacesToDisplay (1); sl->setDoubleClickReturnValue (true, d.defaults.knob[k]); addAndMakeVisible (sl);
    }
    for (size_t k = 0; k < l.switchHit.size(); ++k)      // one without a picture is a pad: it acts as it goes down
    {
        const bool pad = k >= l.switches.size(); pieces.push_back (pad ? Image() : picture (l.switches[k].image)); auto* b = switches.add (new Hit); b->setTooltip (d.switches[k]); b->setTriggeredOnMouseDown (pad); b->changed = [this] { repaint(); };
        buttonAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (s, slotParam (slot, switchParam ((int) k)), *b)); addAndMakeVisible (b);
    }
    for (const auto& lever : l.levers)      // click a position to put the lever there
        for (int k = 0; k < 3; ++k)
        {
            auto* b = places.add (new Hit); b->setClickingTogglesState (false); b->setTooltip (k < 2 ? d.switches[(size_t) (lever.first + k)] : lever.neither); addAndMakeVisible (b);
            b->onClick = [this, k, first = lever.first] { for (int o = 0; o < 2; ++o) if (switches[first + o]->getToggleState() != (o == k)) switches[first + o]->setToggleState (o == k, sendNotificationSync); };
        }
    foot.setTooltip ("Footswitch"); foot.changed = [this] { repaint(); };
    buttonAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (s, slotParam (slot, "on"), foot)); if (! l.foot.isOrigin()) addAndMakeVisible (foot);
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
