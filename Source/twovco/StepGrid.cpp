#include "StepGrid.h"

using namespace juce;
using acid::Pattern; using acid::Step;

namespace
{
const Colour kRed (0xffe5382c), kHot (0xffffd9a0), kDeep (0xff6f1c17), kInk (0xffb9b5a8), kDim (0xff6d6a62), kLine (0xff3d3a36), kField (0xff1a1917);
const char* const kNames[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B", "C" };
bool black (int n) { n %= 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
Font narrow (float h) { return ui::Fonts::get().interBold (h); }
}

// ------------------------------------------------------------------ where things are
StepGrid::StepGrid (TwoVcoProcessor& p) : proc (p) { refresh(); }
Rectangle<float> StepGrid::area (Row r) const
{
    static constexpr float top[] { 2, 18, 42, 46, 67, 88, 111 }, high[] { 14, 22, 46, 19, 19, 21, 16 };      // the notes take what the lanes leave
    const float rest = (float) getHeight() - 131.0f; return r == outside ? Rectangle<float>() : Rectangle<float> (kLeft, top[r] + (r > notes ? rest : 0.0f), (float) getWidth() - kLeft, r == notes ? rest : high[r]);
}
Rectangle<float> StepGrid::cell (int step, Row r) const { const auto a = area (r); const float w = a.getWidth() / (float) stepsShown(); return { a.getX() + w * (float) step, a.getY(), w, a.getHeight() }; }
Rectangle<float> StepGrid::noteCell (int step, int note) const { const auto c = cell (step, notes); const float h = c.getHeight() / kNotes; return { c.getX(), c.getBottom() - h * (float) (note + 1), c.getWidth(), h }; }
StepGrid::Place StepGrid::at (Point<float> p, Row held) const
{
    Place q; const auto all = area (notes); q.step = jlimit (0, stepsShown() - 1, (int) ((p.x - kLeft) / all.getWidth() * (float) stepsShown()));
    q.note = jlimit (0, kNotes - 1, (int) ((all.getBottom() - p.y) / all.getHeight() * (float) kNotes));
    if (held != outside) { q.row = held; return q; }
    if (p.x >= kLeft) for (int r = ruler; r < outside; ++r) if (area ((Row) r).expanded (0, 1).contains (p)) { q.row = (Row) r; break; }
    if (q.row != ruler && q.step >= shown.length) q.row = outside;
    return q;
}

// ------------------------------------------------------------------ the pattern
int StepGrid::owner (const Pattern& p, int i) { while (i > 0 && p.steps[(size_t) i].kind == Step::tie) --i; return p.steps[(size_t) i].kind == Step::play ? i : -1; }
int StepGrid::endOf (const Pattern& p, int i) { int e = i + 1; while (e < p.length && p.steps[(size_t) e].kind == Step::tie) ++e; return e; }
void StepGrid::take (Pattern& p, int start) { for (int i = start, e = endOf (p, start); i < e; ++i) p.steps[(size_t) i] = {}; }
void StepGrid::put (Pattern& p, int i, int note)
{
    if (i + 1 < p.length && p.steps[(size_t) i].kind == Step::tie) for (int k = i + 1; k < p.length && p.steps[(size_t) k].kind == Step::tie; ++k) p.steps[(size_t) k] = {};      // it cuts the one that was sounding
    p.steps[(size_t) i] = {}; p.steps[(size_t) i].kind = Step::play; p.steps[(size_t) i].note = (int8) note;
}
void StepGrid::remember()
{
    const std::pair<int, Pattern> now { proc.chosen(), proc.stepPattern (proc.chosen()) };
    if (! past.empty() && past.back().first == now.first && past.back().second.length == now.second.length && past.back().second.steps == now.second.steps) return;
    future.clear(); past.push_back (now); if (past.size() > 100) past.erase (past.begin());
}
void StepGrid::change (const std::function<void (Pattern&)>& f) { remember(); auto p = proc.stepPattern (proc.chosen()); f (p); proc.setStepPattern (proc.chosen(), p); refresh(); }
void StepGrid::back (std::vector<std::pair<int, Pattern>>& from, std::vector<std::pair<int, Pattern>>& to)
{
    while (! from.empty())
    {
        const auto [i, p] = from.back(); from.pop_back(); const auto now = proc.stepPattern (i); if (now.length == p.length && now.steps == p.steps) continue;      // a click that changed nothing
        to.push_back ({ i, now }); proc.setStepPattern (i, p); if (i != proc.chosen()) if (auto* q = proc.apvts.getParameter ("pattern")) q->setValueNotifyingHost (q->convertTo0to1 ((float) i));
        break;
    }
    refresh();
}
void StepGrid::shift (int steps, int semitones)
{
    change ([=] (Pattern& p)
    {
        if (steps != 0) { const auto was = p.steps; for (int i = 0; i < p.length; ++i) p.steps[(size_t) ((i + steps + p.length) % p.length)] = was[(size_t) i]; if (p.steps[0].kind == Step::tie) p.steps[0] = {}; }
        if (semitones == 0) return;
        auto q = p.steps; for (auto& s : q) if (s.kind == Step::play)
        {
            int n = s.note + semitones, o = s.octave; if (n < 0) { n += 12; --o; } else if (n > 12) { n -= 12; ++o; }
            if (std::abs (o) > 2) return;      // it does not fit
            s.note = (int8) n; s.octave = (int8) o;
        }
        p.steps = q;
    });
}
void StepGrid::reverse()       // the notes in the opposite order, each as long as it was
{
    change ([] (Pattern& p)
    {
        const auto was = p; int at = p.length; p.steps = {};
        for (int i = 0; i < was.length;) { const int len = was.steps[(size_t) i].kind == Step::play ? endOf (was, i) - i : 1; at -= len; for (int k = 0; k < len; ++k) p.steps[(size_t) (at + k)] = was.steps[(size_t) (i + k)]; i += len; }
        for (int i = p.length; i < acid::kSteps; ++i) p.steps[(size_t) i] = was.steps[(size_t) i];
    });
}
void StepGrid::paste() { if (hasCopy) change ([this] (Pattern& p) { p = board; }); }
void StepGrid::clear() { change ([] (Pattern& p) { p.steps = {}; }); }
void StepGrid::twice() { if (shown.length <= acid::kSteps / 2) change ([] (Pattern& p) { for (int i = 0; i < p.length; ++i) p.steps[(size_t) (i + p.length)] = p.steps[(size_t) i]; p.length *= 2; }); }
void StepGrid::setLength (int n) { if (n != shown.length) change ([n] (Pattern& p) { p.length = jlimit (1, acid::kSteps, n); }); }

void StepGrid::refresh()
{
    const int i = proc.chosen(), v = proc.bankVersion.load(), now = proc.running.load() && proc.nowPattern.load() == i ? proc.currentStep.load() : -1;
    if (i != shownIndex || v != shownVersion) { shownIndex = i; shownVersion = v; shown = proc.stepPattern (i); repaint(); }
    if (now != playing)      // only the steps that change: the one before, the new one, and the notes that go on over them
    {
        const int was = std::exchange (playing, now); auto columns = [this] (int a, int b) { repaint (cell (a, notes).withRight (cell (b, notes).getRight()).withY (0).withHeight ((float) getHeight()).expanded (4.0f, 0.0f).getSmallestIntegerContainer()); };
        for (int s : { was, now }) if (s >= 0 && s < stepsShown()) { const int o = s < shown.length ? owner (shown, s) : -1; if (o < 0) columns (s, s); else columns (o, jmax (s, endOf (shown, o) - 1)); }
    }
}

// ------------------------------------------------------------------ the mouse
void StepGrid::mouseDown (const MouseEvent& e)
{
    refresh(); down = at (e.position); drag = none; moved = false; before = shown; if (down.row == outside) return;
    if (e.mods.isPopupMenu()) { if (down.row != ruler) menu (down.step); return; }
    remember();
    if (down.row == ruler) { drag = lengths; mouseDrag (e); return; }
    if (down.row != notes) { drag = lanes; lane (down.step); return; }
    const int o = owner (shown, down.step);
    if (o >= 0 && shown.steps[(size_t) o].note == down.note)
    {
        const float end = cell (endOf (shown, o) - 1, notes).getRight(), w = cell (0, notes).getWidth();
        grabbed = o; drag = end - e.position.x < jmin (12.0f, 0.3f * w) ? stretches : moves; return;
    }
    drag = draws; change ([this] (Pattern& p) { put (p, down.step, down.note); });
}
void StepGrid::mouseDrag (const MouseEvent& e)
{
    if (drag == none) return;
    const auto q = at (e.position, drag == lanes ? down.row : notes); const int step = jmin (q.step, before.length - 1); auto p = shown;
    if (drag == lengths) { p.length = jlimit (1, acid::kSteps, q.step + 1); }
    else if (drag == draws) { if (step == over.step && q.note == over.note && over.row == notes) return; over = { notes, step, q.note }; put (p, step, q.note); }
    else if (drag == moves)
    {
        if (! moved && e.getDistanceFromDragStart() < 4) return; moved = true; p = before; const int len = endOf (before, grabbed) - grabbed; const auto kept = before.steps[(size_t) grabbed]; take (p, grabbed);
        const int to = jlimit (0, p.length - len, grabbed + step - down.step); if (to + len < p.length && p.steps[(size_t) (to + len)].kind == Step::tie) for (int k = to + len; k < p.length && p.steps[(size_t) k].kind == Step::tie; ++k) p.steps[(size_t) k] = {};
        for (int k = 0; k < len; ++k) p.steps[(size_t) (to + k)] = before.steps[(size_t) (grabbed + k)];
        p.steps[(size_t) to] = kept; p.steps[(size_t) to].note = (int8) jlimit (0, kNotes - 1, kept.note + q.note - down.note);
    }
    else if (drag == stretches)
    {
        if (! moved && e.getDistanceFromDragStart() < 4) return; moved = true; p = before; const int was = endOf (before, grabbed), to = jmax (grabbed, step) + 1; const bool slides = before.steps[(size_t) was - 1].slide;
        for (int k = grabbed + 1; k < jmax (was, to); ++k) { p.steps[(size_t) k] = {}; if (k < to) p.steps[(size_t) k].kind = Step::tie; }
        if (to < p.length && to > was && p.steps[(size_t) to].kind == Step::tie) for (int k = to; k < p.length && p.steps[(size_t) k].kind == Step::tie; ++k) p.steps[(size_t) k] = {};
        p.steps[(size_t) grabbed].slide = false; p.steps[(size_t) to - 1].slide = slides;
    }
    else
    {
        if (down.row == chance) { const int o = owner (before, down.step); if (o >= 0) laneValue.chance = (int8) jlimit (1, 10, before.steps[(size_t) o].chance - roundToInt ((float) e.getDistanceFromDragStartY() / 7.0f)); if (e.getDistanceFromDragStart() > 3) moved = true; }
        if (step != down.step) moved = true;
        lane (step); return;
    }
    if (p.length != shown.length || ! (p.steps == shown.steps)) { proc.setStepPattern (proc.chosen(), p); refresh(); }
}
// one step of the lane under the mouse takes the value the first one got
void StepGrid::lane (int step)
{
    auto p = shown; const int o = owner (p, step), last = o >= 0 ? endOf (p, o) - 1 : step; if (o < 0) return; auto& s = p.steps[(size_t) o]; const bool first = step == down.step && ! moved;
    if (const bool fresh = first && drag == lanes && shown.steps == before.steps; fresh)
    {
        laneValue = s; laneValue.accent = ! s.accent; laneValue.slide = ! p.steps[(size_t) last].slide; laneValue.octave = (int8) (s.octave == 2 ? -2 : s.octave + 1); laneValue.hits = (int8) (s.hits % 4 + 1); if (down.row == chance) return;
    }
    switch (down.row)
    {
        case octave: s.octave = laneValue.octave; break;
        case accent: s.accent = laneValue.accent; break;
        case slide: p.steps[(size_t) last].slide = laneValue.slide; break;
        case chance: s.chance = laneValue.chance; break;
        case hits: s.hits = laneValue.hits; break;
        default: return;
    }
    if (! (p.steps == shown.steps)) { proc.setStepPattern (proc.chosen(), p); refresh(); }
}
void StepGrid::mouseUp (const MouseEvent& e)
{
    if (drag == moves && ! moved) change ([this] (Pattern& p) { take (p, grabbed); });
    else if (drag == lanes && down.row == chance && ! moved) if (const int o = owner (shown, down.step); o >= 0) change ([o] (Pattern& p) { auto& c = p.steps[(size_t) o].chance; c = (int8) (c > 8 ? 8 : c > 5 ? 5 : c > 3 ? 3 : 10); });
    drag = none; over = at (e.position); repaint();
}
void StepGrid::mouseMove (const MouseEvent& e)
{
    const auto q = at (e.position); if (! (q == over)) { over = q; repaint(); }
    auto c = MouseCursor::NormalCursor;
    if (q.row == ruler) c = MouseCursor::LeftRightResizeCursor;
    else if (q.row == notes)
    {
        const int o = owner (shown, q.step); const bool on = o >= 0 && shown.steps[(size_t) o].note == q.note; const float w = cell (0, notes).getWidth();
        c = ! on ? MouseCursor::CrosshairCursor : cell (endOf (shown, o) - 1, notes).getRight() - e.position.x < jmin (12.0f, 0.3f * w) ? MouseCursor::LeftRightResizeCursor : MouseCursor::DraggingHandCursor;
    }
    else if (q.row != outside) c = MouseCursor::PointingHandCursor;
    setMouseCursor (c);
}
void StepGrid::mouseExit (const MouseEvent&) { over = {}; repaint(); }
void StepGrid::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w)
{
    const auto q = at (e.position); if (q.row != notes || std::abs (w.deltaY) < 0.01f || drag != none) return;
    if (const int o = owner (shown, q.step); o >= 0) change ([o, up = w.deltaY > 0] (Pattern& p) { auto& s = p.steps[(size_t) o]; s.note = (int8) jlimit (0, 12, s.note + (up ? 1 : -1)); });
}
String StepGrid::getTooltip()
{
    switch (over.row)
    {
        case ruler: return "Drag: how many steps the pattern has";
        case notes: { const int o = owner (shown, over.step); return o >= 0 && shown.steps[(size_t) o].note == over.note ? "Click: remove. Drag: move. Drag its right end: longer. Right click: all of it" : "Click: a note here. Drag: more of them"; }
        case octave: return "Up to two octaves up or down: click to go through them. Drag across for several";
        case accent: return "Accent: louder and brighter, and more so when several come together";
        case slide: return "Slide: this note glides into the next one";
        case chance: return "How often it plays: drag up and down, or click";
        case hits: return "How many times it plays within its step";
        default: return {};
    }
}
void StepGrid::menu (int step)
{
    const int o = owner (shown, step); PopupMenu m; m.setLookAndFeel (&getLookAndFeel());
    if (o < 0) m.addItem (1, "Add a note"); 
    else
    {
        const auto& s = shown.steps[(size_t) o]; m.addSectionHeader ("STEP " + String (o + 1) + ": " + kNames[s.note]);
        m.addItem (2, "Accent", true, s.accent); m.addItem (3, "Slide into the next", true, shown.steps[(size_t) endOf (shown, o) - 1].slide); m.addSeparator();
        m.addItem (4, "Octave up", s.octave < 2); m.addItem (5, "Octave down", s.octave > -2);
        PopupMenu c, h; for (int i = 10; i > 0; --i) c.addItem (10 + i, String (i * 10) + " %", true, s.chance == i); for (int i = 1; i <= 4; ++i) h.addItem (30 + i, String (i), true, s.hits == i);
        m.addSubMenu ("Chance", c); m.addSubMenu ("Repeats", h); m.addSeparator(); m.addItem (6, "Remove");
    }
    m.showMenuAsync (PopupMenu::Options().withParentComponent (getTopLevelComponent()).withMousePosition(), [safe = SafePointer<StepGrid> (this), step, o] (int r)
    {
        if (! safe || r <= 0) return;
        safe->change ([=] (Pattern& p)
        {
            if (o < 0) { put (p, step, 0); return; }
            auto& s = p.steps[(size_t) o]; auto& last = p.steps[(size_t) endOf (p, o) - 1];
            if (r == 2) s.accent = ! s.accent; else if (r == 3) last.slide = ! last.slide; else if (r == 4) s.octave = (int8) jmin (2, s.octave + 1); else if (r == 5) s.octave = (int8) jmax (-2, s.octave - 1);
            else if (r == 6) take (p, o); else if (r > 30) s.hits = (int8) (r - 30); else if (r > 10) s.chance = (int8) (r - 10);
        });
    });
}

// ------------------------------------------------------------------ the picture
void StepGrid::paint (Graphics& g)
{
    const int n = stepsShown(); const auto all = area (notes); const auto end = cell (shown.length - 1, notes).getRight();
    // the keys at the left, and their rows
    for (int k = 0; k < kNotes; ++k)
    {
        const auto r = noteCell (0, k).withX (0).withWidth (kLeft - 4.0f); g.setColour (black (k) ? Colour (0xff131312) : Colour (0xffe6e0cf)); g.fillRect (r.withTrimmedLeft (black (k) ? 24.0f : 0.0f).reduced (0, 0.5f)); if (black (k)) { g.setColour (Colour (0xffe6e0cf)); g.fillRect (r.withWidth (24.0f)); }
        g.setColour (black (k) ? kInk : Colour (0xff1c1a16)); g.setFont (narrow (10.5f)); g.drawText (kNames[k], r.withTrimmedRight (6), Justification::centredRight);
        for (int i = 0; i < shown.length; ++i) { if (! g.clipRegionIntersects (noteCell (i, k).getSmallestIntegerContainer())) continue; g.setColour (Colour (black (k) ? 0xff1c1b1a : 0xff2a2826).brighter ((i / 4) % 2 ? 0.0f : 0.09f)); g.fillRoundedRectangle (noteCell (i, k).reduced (n < 64 ? 2.0f : 1.0f, 1.3f), 2.5f); }
    }
    static const char* const lanesNames[] { "STEPS", "OCTAVE", "", "SLIDE", "ACCENT", "CHANCE", "REPEAT" };
    for (int r = ruler; r <= hits; ++r) { if (r == notes) continue; const auto a = area ((Row) r); g.setColour (over.row == r ? Colours::white : kInk); g.setFont (narrow (10.5f)); g.drawText (lanesNames[r], a.withX (0).withWidth (kLeft - 10.0f), Justification::centredRight); }
    // where it is, bars and beats
    if (playing >= 0) { const auto c = cell (playing, notes); g.setColour (kRed.withAlpha (0.20f)); g.fillRect (c.withTop (0).withBottom (area (hits).getBottom())); g.setColour (kRed); g.drawRoundedRectangle (c.withTop (area (octave).getY() - 1.0f).withBottom (area (hits).getBottom()), 3.0f, 1.4f); }
    for (int i = 0; i <= n; ++i) { const float x = i < n ? cell (i, notes).getX() : all.getRight() - 1.0f; if (x > end + 1) break; g.setColour (Colour (0xff4b4842)); if (i % 4 == 0) g.fillRect (x - 0.5f, area (octave).getY(), 1.2f, area (hits).getBottom() - area (octave).getY()); }
    for (int i = 0; i < n; ++i)
    {
        const auto c = cell (i, ruler); const bool in = i < shown.length; g.setColour (i == playing ? kRed : in ? kDeep.withAlpha (i % 4 == 0 ? 0.9f : 0.5f) : Colour (0xff121211)); g.fillRect (c.reduced (0.7f, 1.0f));
        if (n < 64 || i % 4 == 0) { g.setColour (in ? Colours::white : kDim); g.setFont (narrow (n < 64 ? 10.0f : 9.0f)); g.drawText (String (i + 1), c, Justification::centred, false); }
    }
    if (over.row == notes && drag == none) { g.setColour (Colours::white.withAlpha (0.13f)); g.fillRect (noteCell (over.step, over.note).reduced (1.0f)); }
    else if (over.row != notes && over.row != ruler && over.row != outside && drag == none) { g.setColour (Colours::white.withAlpha (0.10f)); g.fillRect (cell (over.step, over.row).reduced (1.0f)); }
    paintNotes (g); paintLanes (g);
}
void StepGrid::paintNotes (Graphics& g) const
{
    // slides first, under the notes: a line from the end of one to the next
    for (int i = 0; i < shown.length; ++i)
    {
        if (! shown.steps[(size_t) i].slide || shown.steps[(size_t) i].kind == Step::rest) continue; const int o = owner (shown, i), to = i + 1; if (o < 0 || to >= shown.length || shown.steps[(size_t) to].kind != Step::play) continue;
        const auto a = noteCell (i, shown.steps[(size_t) o].note), b = noteCell (to, shown.steps[(size_t) to].note); const float w = a.getWidth(); Path p; p.startNewSubPath (a.getRight() - 0.35f * w, a.getCentreY()); p.cubicTo (a.getRight(), a.getCentreY(), b.getX(), b.getCentreY(), b.getX() + 0.35f * w, b.getCentreY());
        g.setColour (kRed.withAlpha (0.75f)); g.strokePath (p, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    for (int i = 0; i < shown.length; ++i)
    {
        const auto& s = shown.steps[(size_t) i]; if (s.kind != Step::play) continue; const int e = endOf (shown, i); auto r = noteCell (i, s.note).withRight (cell (e - 1, notes).getRight()).reduced (1.5f, 0.8f); if (! g.clipRegionIntersects (r.expanded (3.0f).getSmallestIntegerContainer())) continue; const float w = noteCell (i, 0).getWidth(), fade = 0.35f + 0.065f * (float) s.chance;
        const bool now = playing >= i && playing < e; const auto fill = now ? Colours::white : s.accent ? kHot : kRed;
        if (s.accent || now) { g.setColour (kRed.withAlpha (0.35f)); g.fillRoundedRectangle (r.expanded (2.0f), 4.5f); }
        for (int h = 0; h < s.hits; ++h) { const float part = (s.hits > 1 ? w - 3.0f : r.getWidth()) / (float) s.hits; auto q = r.withX (r.getX() + part * (float) h).withWidth (h == s.hits - 1 ? r.getWidth() - part * (float) h : part - 1.5f); g.setColour (fill.withMultipliedAlpha (fade)); g.fillRoundedRectangle (q, 3.0f); }
        if (w > 30.0f)
        {
            g.setColour (Colour (0xff1c0704)); g.setFont (narrow (10.5f)); g.drawText (String (kNames[s.note]) + String::repeatedString (s.octave > 0 ? "+" : "-", std::abs (s.octave)), r.withTrimmedLeft (5), Justification::centredLeft, false);
        }
    }
}
void StepGrid::paintLanes (Graphics& g) const
{
    for (int i = 0; i < shown.length; ++i)
    {
        const auto& s = shown.steps[(size_t) i]; const int o = owner (shown, i); if (o < 0 || ! g.clipRegionIntersects (cell (i, notes).withY (0).withHeight ((float) getHeight()).getSmallestIntegerContainer())) continue; const bool first = s.kind == Step::play, last = endOf (shown, o) - 1 == i;
        auto box = [&] (Row r) { const auto c = cell (i, r); return c.withSizeKeepingCentre (jmin (c.getWidth() - 3.0f, 46.0f), c.getHeight() - 4.0f); };
        if (first)
        {
            auto c = cell (i, octave).withSizeKeepingCentre (jmin (15.0f, cell (i, octave).getWidth() - 3.0f), 21.0f); g.setColour (kField); g.fillRoundedRectangle (c, 3.0f); g.setColour (s.octave == 0 ? kDim : kRed); g.drawRoundedRectangle (c.reduced (0.5f), 3.0f, 1.0f); g.setColour (s.octave == 0 ? kInk : Colours::white); g.fillRoundedRectangle (c.withSizeKeepingCentre (c.getWidth() - 5.0f, 5.5f).translated (0, -3.3f * (float) s.octave), 1.5f);
            c = box (accent); g.setColour (s.accent ? kHot : kLine); if (s.accent) g.fillRoundedRectangle (c, 3.0f); else g.drawRoundedRectangle (c.reduced (0.5f), 3.0f, 1.0f);
            c = box (chance); g.setColour (kLine); g.fillRoundedRectangle (c, 2.0f); g.setColour (s.chance == 10 ? kDeep : kRed); g.fillRoundedRectangle (c.withTop (c.getBottom() - c.getHeight() * 0.1f * (float) s.chance), 2.0f);
            if (c.getWidth() > 30.0f) { g.setColour (Colours::white.withAlpha (s.chance == 10 ? 0.6f : 1.0f)); g.setFont (narrow (10.0f)); g.drawText (String (s.chance * 10) + "%", c, Justification::centred, false); }
            c = box (hits); const float dot = jmin (6.0f, c.getWidth() / 5.0f), gap = dot * 1.6f; for (int k = 0; k < s.hits; ++k) { g.setColour (s.hits > 1 ? kRed : kDeep); g.fillEllipse (Rectangle<float> (dot, dot).withCentre ({ c.getCentreX() + gap * ((float) k - 0.5f * (float) (s.hits - 1)), c.getCentreY() })); }
        }
        if (last)
        {
            const auto c = box (slide); const bool on = s.slide; g.setColour (on ? kRed : kLine); if (on) g.fillRoundedRectangle (c, 3.0f); else g.drawRoundedRectangle (c.reduced (0.5f), 3.0f, 1.0f);
            if (on && c.getWidth() > 14.0f) { Path p; const float k = jmin (12.0f, 0.3f * c.getWidth()); p.startNewSubPath (c.getCentreX() - k, c.getCentreY() + 3.0f); p.cubicTo (c.getCentreX(), c.getCentreY() + 3.0f, c.getCentreX(), c.getCentreY() - 3.0f, c.getCentreX() + k, c.getCentreY() - 3.0f); g.setColour (Colour (0xff1c0704)); g.strokePath (p, PathStrokeType (2.0f)); }
        }
    }
}
