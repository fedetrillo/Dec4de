#include "DrumGrid.h"
#include "../ui/Common.h"

using namespace juce;
using drum::Pattern; using drum::Hit;

namespace
{
const Colour kGreen (0xffb9d63c), kDeep (0xff47551a), kInk (0xffb4bba4), kDim (0xff6c7262), kField (0xff181a15), kFill (0xfff0a030);
const char* const kTabs[] { "VELOCITY", "CHANCE", "ROLL", "PLACE", "PITCH", "DECAY", "PAN", "FILTER", "BALANCE" };
Font narrow (float h) { return ui::Fonts::get().interBold (h); }
}

DrumGrid::DrumGrid (DrumProcessor& p) : proc (p) { refresh(); }
Rectangle<float> DrumGrid::cell (int step, int pad) const { const float w = ((float) getWidth() - kLeft) / (float) stepsShown(); return { kLeft + w * (float) step, kRuler + kRow * (float) pad, w, kRow }; }
Rectangle<float> DrumGrid::laneCell (int step) const { return cell (step, 0).withY (kRuler + 12 * kRow + 8).withHeight (kLane); }
Rectangle<float> DrumGrid::tab (int i) const { return Rectangle<float> (i < 5 ? 0.0f : 64.0f, kRuler + 12 * kRow + 8 + 12.5f * (float) (i % 5), 62.0f, 11.8f); }
int DrumGrid::stepAt (float x) const { return jlimit (0, stepsShown() - 1, (int) ((x - kLeft) / cell (0, 0).getWidth())); }

// ------------------------------------------------------------------ the pattern
Pattern DrumGrid::get (int k) const { if (k < drum::kPatterns) return proc.pattern (k); return proc.hasFill (k - drum::kPatterns) ? proc.fill (k - drum::kPatterns) : DrumProcessor::noFill(); }
void DrumGrid::set (int k, const Pattern& p) { if (k < drum::kPatterns) proc.setPattern (k, p); else proc.setFill (k - drum::kPatterns, p); }
void DrumGrid::remember()
{
    const std::pair<int, Pattern> now { key(), get (key()) }; if (! past.empty() && past.back().first == now.first && past.back().second == now.second) return;
    future.clear(); past.push_back (now); if (past.size() > 100) past.erase (past.begin());
}
void DrumGrid::change (const std::function<void (Pattern&)>& f) { remember(); auto p = get (key()); f (p); set (key(), p); refresh(); }
void DrumGrid::back (std::vector<std::pair<int, Pattern>>& from, std::vector<std::pair<int, Pattern>>& to)
{
    while (! from.empty())
    {
        const auto [i, p] = from.back(); from.pop_back(); const auto now = get (i); if (now == p) continue; const int n = i % drum::kPatterns;
        to.push_back ({ i, now }); set (i, p); if (n != proc.chosen()) { if (drawsFill) setFill (false); if (auto* q = proc.apvts.getParameter ("pattern")) q->setValueNotifyingHost (q->convertTo0to1 ((float) n)); } if (drawsFill && i < drum::kPatterns) setFill (false); break;
    }
    refresh();
}
void DrumGrid::keepFill (bool yes)
{
    const int i = proc.chosen(), k = i + drum::kPatterns; if (yes == proc.hasFill (i)) return; future.clear(); past.push_back ({ k, get (k) });
    if (yes) { const auto p = proc.pattern (i); proc.setFill (i, drum::inBar (proc.fill (i), p, proc.lastBarOf (p))); } else proc.dropFill (i); refresh();
}
void DrumGrid::newFill()      // another one; a kept one gives way to it, and UNDO brings it back
{
    const int i = proc.chosen(), k = i + drum::kPatterns; if (! proc.hasFill (i)) { proc.newFill(); return; }
    future.clear(); past.push_back ({ k, get (k) }); proc.newFill(); proc.dropFill (i); const auto p = proc.pattern (i); proc.setFill (i, drum::inBar (proc.fill (i), p, proc.lastBarOf (p))); refresh();
}
void DrumGrid::setFill (bool yes) { if (yes == drawsFill) return; if (yes) keepFill (true); drag = none; drawsFill = yes; proc.fillShown = yes ? proc.chosen() : -1; shownVersion = -1; refresh(); repaint(); }
void DrumGrid::shift (int by) { change ([by] (Pattern& p) { const auto was = p.tracks; for (size_t k = 0; k < drum::kPads; ++k) for (int i = p.from, n = p.length - p.from; i < p.length; ++i) p.tracks[k][(size_t) (p.from + (i - p.from + by + n) % n)] = was[k][(size_t) i]; }); }
void DrumGrid::paste()      // into a fill, the end of what was copied; out of one, its whole bar
{
    if (hasCopy) change ([this] (Pattern& p) { if (! drawsFill) { p = board; p.from = 0; return; } const int off = board.length - p.length; for (size_t k = 0; k < drum::kPads; ++k) for (int i = p.from; i < p.length; ++i) p.tracks[k][(size_t) i] = i + off >= 0 ? board.tracks[k][(size_t) (i + off)] : Hit(); });
}
void DrumGrid::clear (bool one) { change ([one, k = proc.pad.load()] (Pattern& p) { for (size_t n = 0; n < drum::kPads; ++n) if (! one || (int) n == k) for (size_t i = (size_t) p.from; i < drum::kSteps; ++i) p.tracks[n][i] = {}; }); }
void DrumGrid::twice() { if (! drawsFill && shown.length <= drum::kSteps / 2) change ([] (Pattern& p) { for (auto& t : p.tracks) for (int i = 0; i < p.length; ++i) t[(size_t) (i + p.length)] = t[(size_t) i]; p.length *= 2; }); }
void DrumGrid::setLength (int n) { if (drawsFill) { if (n != length()) change ([n] (Pattern& p) { p.from = p.length - jlimit (1, p.length, n); }); } else if (n != shown.length) change ([n] (Pattern& p) { p.length = jlimit (1, drum::kSteps, n); }); }
void DrumGrid::load (const std::vector<Pattern>& all)      // from the chosen one on; UNDO brings them back one by one
{
    setFill (false); const int from = proc.chosen(); for (int i = jmin ((int) all.size(), drum::kPatterns - from); --i >= 0;) { future.clear(); past.push_back ({ from + i, proc.pattern (from + i) }); proc.setPattern (from + i, all[(size_t) i]); }
    if (all.size() > 1) if (auto* q = proc.apvts.getParameter ("chain")) { q->beginChangeGesture(); q->setValueNotifyingHost (q->convertTo0to1 ((float) all.size())); q->endChangeGesture(); } refresh();
}
void DrumGrid::random (bool one) { if (drawsFill) { newFill(); return; } change ([this, one] (Pattern& p) { drum::randomise (p, Random::getSystemRandom(), proc.dice(), one ? proc.pad.load() : -1); }); }
void DrumGrid::mutate (bool one) { change ([this, one] (Pattern& p) { const auto was = p; drum::mutate (p, Random::getSystemRandom(), proc.dice(), one ? proc.pad.load() : -1); for (size_t k = 0; k < drum::kPads; ++k) for (size_t i = 0; i < (size_t) p.from; ++i) p.tracks[k][i] = was.tracks[k][i]; }); }
void DrumGrid::flip (const char* what, int k) { auto* q = proc.apvts.getParameter (DrumProcessor::padId (k, what)); q->beginChangeGesture(); q->setValueNotifyingHost (q->getValue() > 0.5f ? 0.0f : 1.0f); q->endChangeGesture(); repaint(); }

void DrumGrid::refresh()
{
    const int i = proc.chosen(), v = proc.bankVersion.load(); if (drawsFill && (i != proc.fillShown.load() || ! proc.hasFill (i))) { drawsFill = false; proc.fillShown = -1; shownVersion = -1; }      // another pattern, or its fill has gone
    int now = proc.running.load() && proc.nowPattern.load() == i ? proc.nowStep.load() : -1; if (drawsFill && now >= 0) { now -= proc.pattern (i).length - shown.length; if (now < 0) now = -1; } const int k = proc.pad.load();
    if (i != shownIndex || v != shownVersion) { shownIndex = i; shownVersion = v; shown = get (key()); if (drawsFill) { const auto p = proc.pattern (i); shown = drum::inBar (shown, p, proc.lastBarOf (p)); } repaint(); }
    int f = 0; for (int n = 0; n < drum::kPads; ++n) for (auto* w : { "mute", "solo" }) f = f * 2 + (proc.apvts.getRawParameterValue (DrumProcessor::padId (n, w))->load() > 0.5f ? 1 : 0);
    if (k != shownPad || f != flags) { playing = now; shownPad = k; flags = f; repaint(); }
    if (now != playing) for (int s : { std::exchange (playing, now), now }) if (s >= 0) repaint (cell (s, 0).withY (0).withHeight ((float) getHeight()).expanded (2.0f, 0.0f).getSmallestIntegerContainer());
}

// ------------------------------------------------------------------ what the lane says of a hit
int DrumGrid::valueOf (const Hit& h, int l) { switch (l) { case velocity: return h.vel; case chance: return h.chance * 10; case rolls: return h.hits; case place: return h.shift; default: return h.bend[(size_t) (l - pitch)]; } }
void DrumGrid::setValue (Hit& h, int l, int v) { switch (l) { case velocity: h.vel = (int8) v; break; case chance: h.chance = (int8) jlimit (1, 10, roundToInt (v / 10.0)); break; case rolls: h.hits = (int8) v; break; case place: h.shift = (int8) v; break; default: h.bend[(size_t) (l - pitch)] = (int8) v; } }
Range<int> DrumGrid::rangeOf (int l) { switch (l) { case velocity: return { 1, 127 }; case chance: return { 10, 100 }; case rolls: return { 1, 4 }; case place: return { -50, 50 }; default: return { -100, 100 }; } }
String DrumGrid::textOf (int l, int v) { if (l == chance) return String (v) + "%"; if (l == rolls) return "x" + String (v); if (l == pitch) return (v > 0 ? "+" : "") + String (0.24 * v, 1); return (l > rolls && v > 0 ? "+" : "") + String (v); }
void DrumGrid::setLaneValue (int step, float y)
{
    if (step >= shown.length || step < shown.from || ! shown.tracks[(size_t) proc.pad.load()][(size_t) step].on) return; const auto r = laneCell (step).reduced (0, 5), full = r; const auto range = rangeOf (lane);
    int v = roundToInt ((float) range.getStart() + (float) range.getLength() * jlimit (0.0f, 1.0f, (full.getBottom() - y) / full.getHeight())); if (lane >= place && std::abs (v) < 5) v = 0;
    auto p = shown; auto& h = p.tracks[(size_t) proc.pad.load()][(size_t) step]; setValue (h, lane, v); if (! (p == shown)) { set (key(), p); refresh(); }
}

// ------------------------------------------------------------------ the mouse
void DrumGrid::mouseDown (const MouseEvent& e)
{
    refresh(); drag = none; moved = false; const auto q = e.position; const float bottom = kRuler + 12 * kRow;
    for (int i = 0; i < kLanes; ++i) if (tab (i).contains (q)) { setLane (i); return; }
    if (q.y < kRuler) { if (q.x >= kLeft) { remember(); drag = lengths; mouseDrag (e); } return; }
    const int step = stepAt (q.x);
    if (q.y >= bottom) { if (q.x >= kLeft && q.y >= bottom + 8) { if (e.mods.isPopupMenu()) return; remember(); drag = lanes; setLaneValue (step, q.y); } return; }
    const int k = jlimit (0, drum::kPads - 1, (int) ((q.y - kRuler) / kRow)); proc.pad = k;
    if (q.x < kLeft) { if (q.x >= kLeft - 46 && q.x < kLeft - 24) flip ("mute", k); else if (q.x >= kLeft - 24) flip ("solo", k); else proc.tap (k, 0.8f); refresh(); return; }
    if (step >= shown.length || step < shown.from) return; downPad = k; downStep = step; const auto& h = shown.tracks[(size_t) k][(size_t) step];
    if (e.mods.isPopupMenu()) { menu (k, step); return; }
    remember(); if (h.on) { drag = hardness; startVel = h.vel; return; }
    drag = writes; change ([k, step] (Pattern& p) { Hit n; n.on = true; p.tracks[(size_t) k][(size_t) step] = n; }); if (! proc.running.load()) proc.tap (k, 100.0f / 127.0f);
}
void DrumGrid::mouseDrag (const MouseEvent& e)
{
    if (drag == none) return; const int step = stepAt (e.position.x); auto p = shown; auto& t = p.tracks[(size_t) downPad];
    if (drag == lengths) { if (drawsFill) p.from = jmin (step, p.length - 1); else p.length = step + 1; }
    else if (drag == lanes) { setLaneValue (step, e.position.y); return; }
    else if (drag == hardness)
    {
        if (! moved && e.getDistanceFromDragStart() < 4) return; if (! moved && std::abs (e.getDistanceFromDragStartX()) > std::abs (e.getDistanceFromDragStartY())) { drag = erases; t[(size_t) downStep] = {}; } moved = true;
        if (drag == hardness) t[(size_t) downStep].vel = (int8) jlimit (1, 127, startVel - e.getDistanceFromDragStartY());
    }
    else if (step < p.length && step >= p.from) { if (drag == erases) t[(size_t) step] = {}; else if (! t[(size_t) step].on) { t[(size_t) step] = {}; t[(size_t) step].on = true; } }
    if (! (p == shown)) { set (key(), p); refresh(); }
}
void DrumGrid::mouseUp (const MouseEvent&) { if (drag == hardness && ! moved) change ([this] (Pattern& p) { p.tracks[(size_t) downPad][(size_t) downStep] = {}; }); drag = none; repaint(); }
void DrumGrid::mouseDoubleClick (const MouseEvent& e)
{
    if (e.position.x < kLeft || e.position.y < kRuler + 12 * kRow + 8) return; const int step = stepAt (e.position.x); if (step >= shown.length || step < shown.from) return;
    change ([this, step] (Pattern& p) { auto& h = p.tracks[(size_t) proc.pad.load()][(size_t) step]; if (h.on) setValue (h, lane, valueOf (Hit(), lane)); });
}
void DrumGrid::mouseMove (const MouseEvent& e)
{
    const auto q = e.position; int s = -1, k = -1, t = -1; for (int i = 0; i < kLanes; ++i) if (tab (i).contains (q)) t = i;
    if (q.x >= kLeft && q.y >= kRuler) { s = stepAt (q.x); if (s >= shown.length || (s < shown.from && q.y >= kRuler + 12 * kRow)) s = -1; } if (q.y >= kRuler && q.y < kRuler + 12 * kRow) k = (int) ((q.y - kRuler) / kRow);
    if (s != overStep || k != overPad || t != overTab) { overStep = s; overPad = k; overTab = t; repaint(); }
    setMouseCursor (q.y < kRuler && q.x >= kLeft ? MouseCursor::LeftRightResizeCursor : s >= 0 || k >= 0 || t >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}
void DrumGrid::mouseExit (const MouseEvent&) { overStep = overPad = overTab = -1; repaint(); }
String DrumGrid::getTooltip()
{
    static const char* const tips[] { "How hard each hit is", "How often each hit plays", "How many times it plays within its step", "Early or late: up to half a step", "Pitch of each hit, in semitones", "How long each hit lasts", "Where each hit is", "How open the filter is in each hit", "Wave 1 or wave 2 in each hit" };
    const auto q = getMouseXYRelative().toFloat(); if (overTab >= 0) return tips[overTab]; if (q.y < kRuler) return drawsFill ? "Drag: where the fill starts" : "Drag: how many steps the pattern has"; if (drawsFill && overStep >= 0 && overStep < shown.from) return "This is the pattern: the fill starts later. Drag along the numbers to start it here";
    if (overPad >= 0 && overStep >= 0) return "Click: a hit, or none. Drag across for several, or a hit up and down for how hard it is. Right click: all of it"; if (overPad >= 0) return q.x >= kLeft - 24 ? "Solo" : q.x >= kLeft - 46 ? "Mute" : "Choose this pad, and hear it"; if (overStep >= 0) return String (tips[lane]) + ". Double click: at rest"; return {};
}
void DrumGrid::menu (int k, int step)
{
    const auto h = shown.tracks[(size_t) k][(size_t) step]; PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); if (! h.on) m.addItem (1, "Add a hit");
    else
    {
        m.addSectionHeader (String (drum::kPadNames[k]) + ", STEP " + String (step + 1)); PopupMenu v, c, r, s;
        for (int i : { 127, 110, 100, 85, 70, 50, 30 }) v.addItem (100 + i, String (i), true, h.vel == i); for (int i = 10; i > 0; --i) c.addItem (10 + i, String (i * 10) + " %", true, h.chance == i); for (int i = 1; i <= 4; ++i) r.addItem (30 + i, String (i), true, h.hits == i); for (int i : { -50, -25, -10, 0, 10, 25, 50 }) s.addItem (400 + i, i == 0 ? String ("On the step") : i < 0 ? String (-i) + " % early" : String (i) + " % late", true, h.shift == i);
        m.addSubMenu ("Velocity", v); m.addSubMenu ("Chance", c); m.addSubMenu ("Roll", r); m.addSubMenu ("Place", s); m.addItem (3, "Forget the wheel", h.bend != Hit().bend); m.addSeparator(); m.addItem (2, "Remove");
    }
    m.showMenuAsync (PopupMenu::Options().withParentComponent (getTopLevelComponent()).withMousePosition(), [safe = SafePointer<DrumGrid> (this), k, step] (int r)
    {
        if (safe && r > 0) safe->change ([=] (Pattern& p) { auto& q = p.tracks[(size_t) k][(size_t) step]; if (r == 1) { q = {}; q.on = true; } else if (r == 2) q = {}; else if (r == 3) q.bend = {}; else if (r <= 20) q.chance = (int8) (r - 10); else if (r <= 34) q.hits = (int8) (r - 30); else if (r <= 227) q.vel = (int8) (r - 100); else q.shift = (int8) (r - 400); });
    });
}

// ------------------------------------------------------------------ the picture
void DrumGrid::paint (Graphics& g)
{
    const auto main = drawsFill ? kFill : kGreen; const int n = stepsShown(), sel = proc.pad.load(); bool solo = false; for (int k = 0; k < drum::kPads; ++k) solo = solo || proc.apvts.getRawParameterValue (DrumProcessor::padId (k, "solo"))->load() > 0.5f;
    for (int i = 0; i < n; ++i)
    {
        const auto c = cell (i, 0).withY (0).withHeight (kRuler); const bool in = i < shown.length && i >= shown.from; g.setColour (i == playing ? main : in ? (drawsFill ? kFill.darker (1.4f) : kDeep).withAlpha (i % 4 == 0 ? 1.0f : 0.5f) : Colour (0xff10110e)); g.fillRect (c.reduced (0.7f, 1.0f));
        if (n < 64 || i % 4 == 0) { g.setColour (i == playing ? Colours::black : in ? Colours::white : kDim); g.setFont (narrow (n < 64 ? 10.0f : 9.0f)); g.drawText (String (i + 1), c, Justification::centred, false); }
    }
    for (int k = 0; k < drum::kPads; ++k)
    {
        const bool mute = proc.apvts.getRawParameterValue (DrumProcessor::padId (k, "mute"))->load() > 0.5f, alone = proc.apvts.getRawParameterValue (DrumProcessor::padId (k, "solo"))->load() > 0.5f, quiet = mute || (solo && ! alone);
        const auto name = Rectangle<float> (0, kRuler + kRow * (float) k, kLeft - 48, kRow).reduced (0, 1); g.setColour (k == sel ? kGreen : k == overPad && overStep < 0 ? kDeep : kField); g.fillRoundedRectangle (name, 3.0f); g.setColour (k == sel ? Colours::black : quiet ? kDim : Colours::white); g.setFont (narrow (11.0f)); g.drawText (String::charToString ((juce_wchar) ('A' + k)) + "  " + drum::kPadNames[k], name.withTrimmedLeft (6), Justification::centredLeft, false);
        for (int b = 0; b < 2; ++b) { const bool on = b ? alone : mute; const auto r = Rectangle<float> (kLeft - 45 + 21 * (float) b, name.getY(), 19, name.getHeight()); g.setColour (on ? (b ? kGreen : Colour (0xffd0452e)) : kField); g.fillRoundedRectangle (r, 3.0f); g.setColour (on ? Colours::black : kDim); g.setFont (narrow (10.5f)); g.drawText (b ? "S" : "M", r, Justification::centred, false); }
        for (int i = 0; i < shown.length; ++i)
        {
            const auto c = cell (i, k).reduced (n < 64 ? 1.5f : 0.8f, 1.2f); if (! g.clipRegionIntersects (c.getSmallestIntegerContainer())) continue; const auto& h = shown.tracks[(size_t) k][(size_t) i]; g.setColour (Colour (0xff23261f).brighter ((i / 4) % 2 ? 0.0f : 0.10f).brighter (k == sel ? 0.10f : 0.0f)); g.fillRoundedRectangle (c, 2.5f);
            if (i == overStep && k == overPad && drag == none && i >= shown.from) { g.setColour (Colours::white.withAlpha (0.12f)); g.fillRoundedRectangle (c, 2.5f); }
            if (! h.on) continue; const float hard = (float) h.vel / 127.0f; const auto fill = (i == playing ? Colours::white : i < shown.from ? kGreen : main).withMultipliedAlpha ((i < shown.from ? 0.30f : 1.0f) * (quiet ? 0.35f : 1.0f) * (0.30f + 0.70f * hard) * (0.45f + 0.055f * (float) h.chance));
            const float part = c.getWidth() / (float) h.hits; for (int q = 0; q < h.hits; ++q) { g.setColour (fill); g.fillRoundedRectangle (c.withX (c.getX() + part * (float) q).withWidth (part - (h.hits > 1 ? 1.5f : 0.0f)), 2.5f); }
            if (h.shift != 0) { const float x = c.getCentreX() + 0.01f * (float) h.shift * c.getWidth(); g.setColour (Colours::black.withAlpha (0.75f)); g.fillRect (x - 1.0f, c.getY() + 3, 2.0f, c.getHeight() - 6); }
            if (h.bend != Hit().bend) { g.setColour (Colour (0xffe0522f)); g.fillEllipse (c.getRight() - 6.5f, c.getY() + 1.5f, 5.0f, 5.0f); }
        }
    }
    for (int i = 0; i <= shown.length; i += 4) { const float x = i < n ? cell (i, 0).getX() : (float) getWidth() - 1; g.setColour (Colour (0xff4b5240)); g.fillRect (x - 0.5f, kRuler, 1.2f, 12 * kRow); }
    if (shown.from > 0) { g.setColour (kFill); g.fillRect (cell (shown.from, 0).getX() - 1.0f, 0.0f, 2.4f, kRuler + 12 * kRow); }
    if (playing >= 0) { g.setColour (main); g.drawRoundedRectangle (cell (playing, 0).withHeight (12 * kRow), 3.0f, 1.4f); }
    lanePaint (g);
}
void DrumGrid::lanePaint (Graphics& g) const
{
    for (int i = 0; i < kLanes; ++i) { const auto r = tab (i); g.setColour (i == lane ? kGreen : i == overTab ? kDeep : kField); g.fillRoundedRectangle (r, 3.0f); g.setColour (i == lane ? Colours::black : i >= pitch ? kInk : Colours::white); g.setFont (narrow (9.5f)); g.drawText (kTabs[i], r, Justification::centred, false); }
    const auto main = drawsFill ? kFill : kGreen; const auto range = rangeOf (lane); const auto& t = shown.tracks[(size_t) proc.pad.load()]; const bool two = lane >= place;
    for (int i = 0; i < shown.length; ++i)
    {
        const auto c = laneCell (i).reduced (1.5f, 0); if (! g.clipRegionIntersects (c.getSmallestIntegerContainer())) continue; g.setColour (Colour (0xff1c1f18).brighter ((i / 4) % 2 ? 0.0f : 0.08f)); g.fillRoundedRectangle (c, 3.0f); const auto in = c.reduced (0, 5); if (two) { g.setColour (Colour (0xff3a4030)); g.fillRect (c.withTrimmedLeft (2).withTrimmedRight (2).withY (in.getCentreY() - 0.5f).withHeight (1)); }
        const auto& h = t[(size_t) i]; if (! h.on || i < shown.from) continue; const int v = valueOf (h, lane); const float at = (float) (v - range.getStart()) / (float) range.getLength(), y = in.getBottom() - at * in.getHeight(), base = two ? in.getCentreY() : c.getBottom(); auto bar = c.reduced (jmin (6.0f, 0.12f * c.getWidth()), 0);
        g.setColour (i == playing ? Colours::white : main); g.fillRoundedRectangle (bar.withTop (jmin (y, base) - (std::abs (y - base) < 2 ? 1.5f : 0)).withBottom (jmax (y, base) + (two && std::abs (y - base) < 2 ? 1.5f : 0)), 2.0f);
        if (c.getWidth() > 26) { const bool down = two && v < 0, above = ! down && y - c.getY() > 14; g.setFont (narrow (10.0f)); g.setColour (above || down ? Colours::white : Colours::black); g.drawText (textOf (lane, v), Rectangle<float> (c.getX(), down ? base - 13 : above ? y - 13 : y + 3, c.getWidth(), 11), Justification::centred, false); }
    }
}
