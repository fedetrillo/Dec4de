#include "BeatGrid.h"

using namespace juce;
namespace steps
{
Rectangle<float> BeatGrid::cell (int l, int s) const { const float w = (float) getWidth() / (float) stepsShown(), h = (float) (getHeight() - kRuler) / (float) kLanes; return { w * (float) s, (float) kRuler + h * (float) l, w, h }; }
bool BeatGrid::at (Point<int> p, int& l, int& s) const { s = jlimit (0, stepsShown() - 1, p.x * stepsShown() / jmax (1, getWidth())); l = p.y < kRuler ? -1 : jlimit (0, kLanes - 1, (p.y - kRuler) * kLanes / jmax (1, getHeight() - kRuler)); return l >= 0 && s < shown.length; }
void BeatGrid::remember() { const std::pair<int, Beat> now { chosen(), bank.get (chosen()) }; if (! past.empty() && past.back() == now) return; future.clear(); past.push_back (now); if (past.size() > 100) past.erase (past.begin()); }
void BeatGrid::change (const std::function<void (Beat&)>& f) { remember(); auto b = bank.get (chosen()); f (b); bank.set (chosen(), b); refresh(); }
void BeatGrid::back (Past& from, Past& to)
{
    while (! from.empty()) { const auto [i, b] = from.back(); from.pop_back(); const auto now = bank.get (i); if (now == b) continue; to.push_back ({ i, now }); bank.set (i, b); if (i != chosen()) if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); break; } refresh();
}
void BeatGrid::twice() { if (shown.length <= kBeatSteps / 2) change ([] (Beat& b) { for (auto& l : b.lanes) for (int i = 0; i < b.length; ++i) l[(size_t) (i + b.length)] = l[(size_t) i]; b.length *= 2; }); }
void BeatGrid::shift (int by) { change ([by] (Beat& b) { const auto was = b.lanes; for (size_t l = 0; l < kLanes; ++l) for (int i = 0; i < b.length; ++i) b.lanes[l][(size_t) ((i + by + b.length) % b.length)] = was[l][(size_t) i]; }); }
void BeatGrid::refresh()
{
    const int i = chosen(), v = bank.version.load(), now = bank.nowStep.load(); if (i != shownIndex || v != shownVersion) { shownIndex = i; shownVersion = v; shown = bank.get (i); repaint(); }
    if (now != playing) { for (int s : { playing, now }) if (s >= 0) repaint (cell (0, s).withY (0).withHeight ((float) getHeight()).expanded (2, 0).getSmallestIntegerContainer()); playing = now; }
}
void BeatGrid::mouseDown (const MouseEvent& e)
{
    int l, s; const bool in = at (e.getPosition(), l, s); lane = -2; if (l < 0) { remember(); lane = -1; mouseDrag (e); return; } if (! in) return; if (e.mods.isPopupMenu()) { menu (l, s); return; }
    lane = l; last = s; brush = shown.lanes[(size_t) l][(size_t) s]; if (e.mods.isShiftDown()) brush.level = (int8) (brush.level % 3 + 1); else { brush = {}; if (shown.lanes[(size_t) l][(size_t) s].level == 0) brush.level = 2; } change ([this, l, s] (Beat& b) { b.lanes[(size_t) l][(size_t) s] = brush; });
}
void BeatGrid::mouseDrag (const MouseEvent& e)
{
    if (lane == -2) return; int l, s; at (e.getPosition(), l, s); auto b = shown; if (lane == -1) b.length = jlimit (1, kBeatSteps, s + 1); else { for (int k = jmin (s, last); k <= jmax (s, last); ++k) if (k < b.length) b.lanes[(size_t) lane][(size_t) k] = brush; last = s; } if (b != shown) { bank.set (chosen(), b); refresh(); }
}
void BeatGrid::mouseMove (const MouseEvent& e) { int l, s; if (! at (e.getPosition(), l, s)) s = l < 0 ? s : -1; if (l != overLane || s != overStep) { overLane = l; overStep = s; setMouseCursor (l < 0 ? MouseCursor::LeftRightResizeCursor : s >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); repaint(); } }
void BeatGrid::mouseExit (const MouseEvent&) { overLane = overStep = -1; repaint(); }
void BeatGrid::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { int l, s; if (std::abs (w.deltaY) < 0.01f || ! at (e.getPosition(), l, s) || shown.lanes[(size_t) l][(size_t) s].level == 0) return; change ([l, s, up = w.deltaY > 0] (Beat& b) { auto& h = b.lanes[(size_t) l][(size_t) s]; h.level = (int8) jlimit (1, 3, h.level + (up ? 1 : -1)); }); }
void BeatGrid::menu (int l, int s)
{
    const auto h = shown.lanes[(size_t) l][(size_t) s]; PopupMenu m, r, c; m.setLookAndFeel (&getLookAndFeel()); m.addSectionHeader ("STEP " + String (s + 1)); static const char* names[] { "Nothing", "Soft", "As it is", "Accent" }; for (int i = 0; i < 4; ++i) m.addItem (1 + i, names[i], true, h.level == i);
    for (int i = 1; i <= 4; ++i) r.addItem (10 + i, String (i), true, h.hits == i); for (int i = 10; i > 0; --i) c.addItem (20 + i, String (10 * i) + " %", true, h.chance == i); m.addSeparator(); m.addSubMenu ("Repeats", r); m.addSubMenu ("Chance", c);
    m.showMenuAsync (PopupMenu::Options().withParentComponent (getTopLevelComponent()).withMousePosition(), [safe = SafePointer<BeatGrid> (this), l, s] (int k) { if (safe && k > 0) safe->change ([=] (Beat& b) { auto& q = b.lanes[(size_t) l][(size_t) s]; if (k > 20) q.chance = (int8) (k - 20); else if (k > 10) q.hits = (int8) (k - 10); else q.level = (int8) (k - 1); if (k > 10 && q.level == 0) q.level = 2; }); });
}
void BeatGrid::paint (Graphics& g)
{
    const int n = stepsShown(); g.setFont (ui::Fonts::get().interBold (10.0f));
    for (int s = 0; s < n; ++s)
    {
        const auto top = cell (0, s).withY (0).withHeight ((float) kRuler - 2.0f); const bool in = s < shown.length, now = s == playing; if (! g.clipRegionIntersects (cell (0, s).withY (0).withHeight ((float) getHeight()).getSmallestIntegerContainer())) continue;
        g.setColour (now ? ink.main : in ? ink.deep.withAlpha (s % 4 == 0 ? 0.9f : 0.5f) : ink.field); g.fillRect (top.reduced (0.7f, 0)); g.setColour (now ? ink.onMain : in ? ink.lit : ink.dim); g.drawText (String (s + 1), top, Justification::centred, false);
        for (int l = 0; l < kLanes; ++l)
        {
            const auto c = cell (l, s).reduced (1.7f, 2.5f); const auto& h = shown.lanes[(size_t) l][(size_t) s]; g.setColour ((s / 4 % 2 ? ink.rowDark : ink.row).brighter (now ? 0.25f : overLane == l && overStep == s ? 0.15f : 0.0f).withAlpha (in ? 1.0f : 0.35f)); g.fillRoundedRectangle (c, 4.0f); if (h.level == 0) continue;
            const auto q = c.withTop (c.getBottom() - c.getHeight() * (h.level == 1 ? 0.45f : h.level == 2 ? 0.8f : 1.0f)); const auto colour = (now ? ink.lit : h.level == 3 ? ink.hot : ink.main).withAlpha ((in ? 1.0f : 0.3f) * (0.4f + 0.06f * (float) h.chance)); g.setColour (colour);
            const float gap = 2.0f, w = (q.getWidth() - gap * (float) (h.hits - 1)) / (float) h.hits; for (int k = 0; k < h.hits; ++k) g.fillRoundedRectangle (q.withX (q.getX() + (w + gap) * (float) k).withWidth (w), jmin (4.0f, 0.5f * w));
            if (h.chance < 10) { g.setColour (ink.onMain); g.drawText (String (10 * h.chance), q.withTop (q.getBottom() - 15.0f), Justification::centred, false); }
        }
    }
}
}
