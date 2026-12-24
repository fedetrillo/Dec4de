#include "SeqEditor.h"

using namespace juce;

namespace { bool black (int key) { const int k = key % 12; return k == 1 || k == 3 || k == 6 || k == 8 || k == 10; } }

SeqEditor::SeqEditor (SixProcessor& p) : proc (p) { refresh(); centre(); }
void SeqEditor::centre()
{
    if (shown.count == 0) return; int lo = 127, hi = 0; for (int i = 0; i < shown.count; ++i) { lo = jmin (lo, shown.notes[(size_t) i].key); hi = jmax (hi, shown.notes[(size_t) i].key); }
    low = jlimit (0, 128 - kRows, (lo + hi) / 2 - kRows / 2); repaint();
}
Rectangle<float> SeqEditor::cell (int step, int key) const { return { kLeft + (float) step * stepW(), kTop + (float) (low + kRows - 1 - key) * rowH(), stepW(), rowH() }; }

// ------------------------------------------------------------------ changing it
void SeqEditor::remember() { past.push_back ({ proc.chosen(), proc.pattern (proc.chosen()) }); if (past.size() > 100) past.erase (past.begin()); future.clear(); }
void SeqEditor::back (Past& from, Past& to)
{
    if (from.empty()) return; const auto [i, p] = from.back(); from.pop_back(); to.push_back ({ i, proc.pattern (i) }); proc.setPattern (i, p);
    if (i != proc.chosen()) if (auto* q = proc.apvts.getParameter ("seqpat")) q->setValueNotifyingHost (q->convertTo0to1 ((float) i));
    refresh();
}
void SeqEditor::change (const std::function<void (seq::Pattern&)>& f) { auto p = shown; f (p); if (p == shown) return; remember(); proc.setPattern (proc.chosen(), p); refresh(); }
void SeqEditor::twice() { change ([] (auto& p) { if (p.length > seq::kSteps / 2) return; const int n = p.length, count = p.count; p.length = 2 * n; for (int i = 0; i < count; ++i) { auto a = p.notes[(size_t) i]; if (a.start < n) { a.start += n; p.put (a); } } }); }
void SeqEditor::move (int steps, int semitones)
{
    change ([=] (auto& p)
    {
        const auto old = p; for (int i = 0; i < old.count; ++i) if (const int k = old.notes[(size_t) i].key + semitones; k < 0 || k > 127) return;
        p.count = 0; for (int i = 0; i < old.count; ++i) { auto n = old.notes[(size_t) i]; n.key += semitones; if (n.start < p.length) { n.start = (n.start + steps + p.length) % p.length; n.length = jmin (n.length, p.length - n.start); } p.put (n); }
    });
}
void SeqEditor::setLength (int n) { change ([n] (auto& p) { p.length = jlimit (1, seq::kSteps, n); }); }

void SeqEditor::record (bool on)
{
    int a, b; if (on) while (proc.nextKey (a, b)) {} handsDown = 0; cursor = 0; proc.recording.store (on); if (on) { remember(); } repaint();
}
void SeqEditor::rest() { cursor = (cursor + 1) % shown.length; repaint(); }
void SeqEditor::tie()      // what ends at the cursor goes on over it
{
    change ([this] (auto& p) { for (int i = 0; i < p.count; ++i) if (auto& n = p.notes[(size_t) i]; cursor > 0 && n.start + n.length == cursor) ++n.length; }); rest();
}
void SeqEditor::refresh()
{
    int note, vel;
    while (proc.nextKey (note, vel))
    {
        if (! isRecording()) continue;
        if (vel > 0) { auto p = proc.pattern (proc.chosen()); if (handsDown++ == 0) for (int i = p.count; --i >= 0;) if (p.notes[(size_t) i].start == cursor) p.take (i); p.put ({ note, cursor, 1, vel }); proc.setPattern (proc.chosen(), p); if (note < low || note >= low + kRows) low = jlimit (0, 128 - kRows, note - kRows / 2); }
        else if (handsDown > 0 && --handsDown == 0) cursor = (cursor + 1) % shown.length;
    }
    const int index = proc.chosen(), version = proc.seqVersion.load(), step = proc.nowStep.load();
    if (index != shownIndex || version != shownVersion) { const bool other = std::exchange (shownIndex, index) != index; shownVersion = version; shown = proc.pattern (index); cursor = jmin (cursor, shown.length - 1); if (other && drag == none) centre(); repaint(); }
    if (cursor != shownCursor) { playing = step; shownCursor = cursor; repaint(); }
    if (step != playing)      // only the steps that change, and the notes that begin or stop sounding
    {
        const int was = std::exchange (playing, step); auto dirty = [this] (Rectangle<float> r) { repaint (r.expanded (2.0f, 0.0f).getSmallestIntegerContainer()); };
        for (int s : { was, step }) if (s >= 0) dirty (cell (s, low).withY (0).withHeight ((float) getHeight()));
        for (int i = 0; i < shown.count; ++i) { const auto& n = shown.notes[(size_t) i]; auto sounds = [&n] (int s) { return s >= n.start && s < n.start + n.length; }; if (sounds (was) != sounds (step) && n.key >= low && n.key < low + kRows) dirty (cell (n.start, n.key).withWidth ((float) n.length * stepW()).expanded (0.0f, 1.0f)); }
    }
}

// ------------------------------------------------------------------ the mouse
void SeqEditor::mouseMove (const MouseEvent& e)
{
    auto c = MouseCursor::NormalCursor; const auto p = e.position;
    if (p.x < kLeft || p.y > (float) getHeight() - kLane) c = MouseCursor::UpDownResizeCursor; else if (p.y < kTop) c = MouseCursor::LeftRightResizeCursor;
    else if (const int i = shown.at (keyAt (p.y), stepAt (p.x)); i >= 0) { const auto& n = shown.notes[(size_t) i]; c = p.x > cell (n.start + n.length - 1, n.key).getRight() - 6.0f ? MouseCursor::LeftRightResizeCursor : MouseCursor::DraggingHandCursor; }
    setMouseCursor (c);
}
void SeqEditor::lane (const MouseEvent& e)
{
    const int step = stepAt (e.position.x), vel = jlimit (1, 127, roundToInt (127.0f * ((float) getHeight() - 3.0f - e.position.y) / (kLane - 8.0f))); auto p = proc.pattern (proc.chosen());
    for (int i = 0; i < p.count; ++i) if (p.notes[(size_t) i].start == step) p.notes[(size_t) i].vel = vel;
    proc.setPattern (proc.chosen(), p); refresh();
}
void SeqEditor::mouseDown (const MouseEvent& e)
{
    const auto p = e.position; moved = false; before = shown; lowWas = low;
    if (p.x < kLeft) { drag = scrolls; return; }
    if (p.y > (float) getHeight() - kLane) { remember(); drag = forces; lane (e); return; }
    if (p.y < kTop) { if (isRecording()) { cursor = jmin (stepAt (p.x), shown.length - 1); repaint(); return; } remember(); drag = lengths; mouseDrag (e); return; }
    const int step = stepAt (p.x), key = keyAt (p.y), i = shown.at (key, step); remember();
    if (i < 0) { held = { key, step, 1, 100 }; drag = draws; auto q = before; q.put (held); proc.setPattern (proc.chosen(), q); refresh(); return; }
    held = before.notes[(size_t) i]; before.take (i); grab = step - held.start; drag = p.x > cell (held.start + held.length - 1, key).getRight() - 6.0f ? stretches : moves;
}
void SeqEditor::mouseDrag (const MouseEvent& e)
{
    const auto p = e.position;
    if (drag == scrolls) { low = jlimit (0, 128 - kRows, lowWas + roundToInt ((float) e.getDistanceFromDragStartY() / rowH())); repaint(); return; }
    if (drag == forces) { lane (e); return; }
    if (drag == lengths) { auto q = proc.pattern (proc.chosen()); q.length = stepAt (p.x) + 1; proc.setPattern (proc.chosen(), q); shown.length = q.length; return; }      // the picture waits, or the steps would run from under the mouse
    if (drag == none || (! moved && e.getDistanceFromDragStart() < 4)) return; moved = true; auto n = held;
    if (drag == moves) { n.start = jlimit (0, seq::kSteps - n.length, stepAt (p.x) - grab); n.key = jlimit (low, low + kRows - 1, keyAt (p.y)); } else n.length = jmax (1, stepAt (p.x) - n.start + 1);
    auto q = before; q.put (n); if (! (q == shown)) { proc.setPattern (proc.chosen(), q); refresh(); }
}
void SeqEditor::mouseUp (const MouseEvent&)
{
    if (! moved && drag == moves) { proc.setPattern (proc.chosen(), before); } drag = none; shownVersion = -1; refresh();
}
void SeqEditor::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) { low = jlimit (0, 128 - kRows, low + (w.deltaY > 0 ? 2 : -2)); repaint(); }

// ------------------------------------------------------------------ the picture
void SeqEditor::paint (Graphics& g)
{
    const auto accent = ui::accentFor (this); const float w = stepW(), h = rowH(), bottom = kTop + kRows * h; const int steps = stepsShown(); g.fillAll (Colour (0xff060910));
    for (int k = low; k < low + kRows; ++k)
    {
        const auto r = cell (0, k); g.setColour (black (k) ? Colour (0xff0a0f1a) : Colour (0xff111a2b)); g.fillRect (kLeft, r.getY(), (float) getWidth() - kLeft, h - 0.6f);
        g.setColour (black (k) ? Colour (0xff10141d) : Colour (0xffd4dbe6)); g.fillRect (4.0f, r.getY(), black (k) ? 24.0f : kLeft - 7.0f, h - 0.8f);
        if (k % 12 == 0) { g.setColour (Colour (0xff10141d)); g.setFont (ui::Fonts::get().interBold (8.5f)); g.drawText ("C" + String (k / 12 - 1), Rectangle<float> (22.0f, r.getY() - 1.0f, 20.0f, h + 1.0f), Justification::centredRight); }
    }
    for (int s = 0; s <= steps; ++s) { g.setColour (Colours::white.withAlpha (s % 16 == 0 ? 0.30f : s % 4 == 0 ? 0.17f : 0.05f)); g.fillRect (kLeft + (float) s * w - 0.5f, kTop, 1.0f, (float) getHeight() - kTop); }
    for (int s = 0; s < steps; s += w < 30.0f ? 4 : 1) { g.setColour (Colour (s < shown.length ? 0xffa9c0dc : 0xff4a5568)); g.setFont (ui::Fonts::get().interBold (9.0f)); g.drawText (String (s + 1), Rectangle<float> (kLeft + (float) s * w + 3.0f, 2.0f, 24.0f, kTop - 5.0f), Justification::centredLeft); }
    g.setColour (accent); g.fillRect (kLeft, kTop - 3.0f, (float) shown.length * w, 2.0f);
    if (isRecording()) { g.setColour (Colour (0xffff4030).withAlpha (0.28f)); g.fillRect (kLeft + (float) cursor * w, kTop, w, (float) getHeight() - kTop); }
    else if (playing >= 0) { g.setColour (accent.withAlpha (0.20f)); g.fillRect (kLeft + (float) playing * w, kTop, w, (float) getHeight() - kTop); }
    std::array<int, seq::kSteps> force {};
    for (int i = 0; i < shown.count; ++i)
    {
        const auto& n = shown.notes[(size_t) i]; force[(size_t) n.start] = jmax (force[(size_t) n.start], n.vel); if (n.key < low || n.key >= low + kRows || n.start >= steps) continue;
        const auto r = cell (n.start, n.key).withWidth ((float) n.length * w).reduced (1.0f, 0.4f); const bool sounds = playing >= n.start && playing < n.start + n.length;
        g.setColour (sounds ? Colours::white : accent.withMultipliedBrightness (0.45f + 0.55f * (float) n.vel / 127.0f)); g.fillRoundedRectangle (r, 2.5f); g.setColour (Colours::black.withAlpha (0.35f)); g.fillRect (r.getRight() - 3.5f, r.getY() + 2.0f, 1.2f, r.getHeight() - 4.0f);
    }
    g.setColour (Colour (0xff060910)); g.fillRect (kLeft, bottom, (float) getWidth(), 3.0f);
    for (int s = 0; s < steps; ++s) if (const int v = force[(size_t) s]; v > 0) { const float tall = (kLane - 8.0f) * (float) v / 127.0f; g.setColour (accent.withAlpha (0.85f)); g.fillRoundedRectangle (kLeft + (float) s * w + 2.0f, (float) getHeight() - 3.0f - tall, jmin (w - 4.0f, 18.0f), tall, 1.5f); }
    g.setColour (Colour (0xffa9c0dc)); g.setFont (ui::Fonts::get().interBold (9.0f)); g.drawText ("FORCE", Rectangle<float> (4.0f, bottom, kLeft - 6.0f, kLane), Justification::centredLeft);
    if (shown.length < steps) { g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (kLeft + (float) shown.length * w, kTop, (float) (steps - shown.length) * w, (float) getHeight() - kTop); }
    if (shown.count == 0 && ! isRecording()) { g.setColour (Colour (0xff7f97b6)); g.setFont (ui::Fonts::get().interBold (14.0f)); g.drawText ("CLICK TO WRITE, PRESS REC AND PLAY, OR DROP A MIDI FILE HERE", getLocalBounds().toFloat().withTrimmedLeft (kLeft), Justification::centred); }
}
