#include "DrumBrowser.h"

using namespace juce;

namespace
{
const Colour kGreen (0xffb9d63c), kDeep (0xff47551a), kInk (0xffb4bba4), kDim (0xff6c7262), kField (0xff181a15), kLine (0xff6f7f31);
Font bold (float h) { return ui::Fonts::get().interBold (h); }
}

DrumBrowser::DrumBrowser (DrumProcessor& p) : proc (p)
{
    for (auto [v, c] : { std::pair<Viewport*, Component*> { &gridView, &grid }, std::pair<Viewport*, Component*> { &nameView, &names } }) { v->setViewedComponent (c, false); v->setScrollBarsShown (true, false); v->setScrollBarThickness (9); v->getVerticalScrollBar().setColour (ScrollBar::thumbColourId, kLine); addAndMakeVisible (v); }
    grid.setMouseCursor (MouseCursor::PointingHandCursor); names.setMouseCursor (MouseCursor::PointingHandCursor);
}
int DrumBrowser::cards() const { return isPositiveAndBelow (folder, (int) shelf.folders.size()) ? (int) shelf.folders[(size_t) folder].items.size() : 0; }
void DrumBrowser::visibilityChanged()
{
    if (! isVisible()) { hover (-1); return; } const auto was = isPositiveAndBelow (folder, (int) shelf.folders.size()) ? shelf.folders[(size_t) folder].name : String(); shelf.scan (fallback()); int at = 0; for (int i = 0; i < (int) shelf.folders.size(); ++i) if (shelf.folders[(size_t) i].name == was) at = i; open (at);
}
void DrumBrowser::open (int f) { if (! isPositiveAndBelow (f, (int) shelf.folders.size())) return; hover (-1); folder = f; gridView.setViewPosition (0, 0); resized(); repaint(); }
void DrumBrowser::resized()
{
    nameView.setBounds (0, kTop, kList - 6, getHeight() - kTop); names.setSize (kList - 6 - 11, jmax (nameView.getHeight(), kRowH * (int) shelf.folders.size()));
    gridView.setBounds (kList, kTop, getWidth() - kList, getHeight() - kTop); grid.setSize (gridView.getWidth() - 11, jmax (gridView.getHeight(), kCardH * ((cards() + kCols - 1) / kCols)));
}
Rectangle<int> DrumBrowser::cardAt (int i) const { const int w = grid.getWidth() / kCols; return Rectangle<int> (w * (i % kCols), kCardH * (i / kCols), w, kCardH).reduced (3, 3); }
int DrumBrowser::Cards::at (Point<int> p) const { for (int i = 0; i < b.cards(); ++i) if (b.cardAt (i).contains (p)) return i; return -1; }
void DrumBrowser::hover (int i)
{
    if (i == heard) return; heard = i; grid.repaint(); if (i < 0) { proc.audition ({}); return; }
    const auto& c = shelf.clip (shelf.folders[(size_t) folder].items[(size_t) i]); if (c.isEmpty()) { proc.audition ({}); if (say) say ("NO DRUMS IN THIS FILE"); return; }
    proc.audition (proc.patternsOf (c, times(), 4)); if (say) { String t = c.name.toUpperCase(); if (c.bpm > 0) t << "   " << roundToInt (c.bpm) << " BPM"; if (c.lost > 0) t << "   " << c.lost << " NOTES WITHOUT A PAD"; say (t); }
}
void DrumBrowser::setSpeed (int s) { fast = jlimit (0, 2, s); const int was = std::exchange (heard, -2); hover (jmax (-1, was)); repaint(); }
void DrumBrowser::load (int i)
{
    if (! isPositiveAndBelow (i, cards())) return; const auto& c = shelf.clip (shelf.folders[(size_t) folder].items[(size_t) i]); if (c.isEmpty()) return; if (onLoad) onLoad (proc.patternsOf (c, times(), drum::kPatterns - proc.chosen()), c.name);
}
void DrumBrowser::refresh() { if (! isVisible()) return; const int s = heard >= 0 ? proc.nowStep.load() : -1; if (std::exchange (step, s) != s && heard >= 0) grid.repaint (cardAt (heard)); }

void DrumBrowser::mouseMove (const MouseEvent& e)
{
    int h = -1; for (int i = 0; i < 3; ++i) if (speedAt (i).contains (e.getPosition())) h = i; if (folderKey().contains (e.getPosition())) h = 3; if (std::exchange (hot, h) != h) repaint (0, 0, getWidth(), kTop);
    setMouseCursor (h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); setTooltip (h == 0 ? "At half speed: it lasts twice as long" : h == 1 ? "As it is" : h == 2 ? "Twice as fast: it lasts half as long" : h == 3 ? "Where your MIDI patterns are. At first, the Patterns folder beside your sounds. It is remembered" : "");
}
void DrumBrowser::mouseExit (const MouseEvent&) { hot = -1; repaint (0, 0, getWidth(), kTop); }
void DrumBrowser::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 3; ++i) if (speedAt (i).contains (e.getPosition())) { setSpeed (i); return; }
    if (folderKey().contains (e.getPosition()))
    {
        chooser = std::make_unique<FileChooser> ("The folder with your MIDI patterns", shelf.folder().isDirectory() ? shelf.folder() : proc.library.folder());
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [safe = SafePointer<DrumBrowser> (this)] (const FileChooser& c) { if (! safe || ! c.getResult().isDirectory()) return; safe->shelf.setFolder (c.getResult()); safe->shelf.scan (safe->fallback()); safe->open (0); if (safe->say && safe->shelf.folders.front().own) safe->say ("NO MIDI FILES IN THAT FOLDER"); });
    }
}

void DrumBrowser::paint (Graphics& g)
{
    g.fillAll (Colour (0xff10110e)); auto key = [&] (Rectangle<int> r, const String& t, bool on, bool over) { const auto q = r.toFloat().reduced (1.0f); g.setColour (on ? kGreen : over ? kDeep : Colour (0xff1a1c16)); g.fillRoundedRectangle (q, 4.0f); if (! on) { g.setColour (kLine); g.drawRoundedRectangle (q, 4.0f, 1.0f); } g.setColour (on ? Colour (0xff141a05) : Colours::white); g.setFont (bold (11.5f)); g.drawText (t, q, Justification::centred, false); };
    key (folderKey(), "YOUR FOLDER...", false, hot == 3); static const char* const t[] { "1/2", "x1", "x2" }; for (int i = 0; i < 3; ++i) key (speedAt (i), t[i], i == fast, hot == i);
    g.setColour (kInk); g.setFont (bold (11.5f)); const int p = proc.chosen(); g.drawText ("POINT AT ONE TO HEAR IT, DOUBLE CLICK TO LOAD IT INTO " + String (p < 8 ? "A" : "B") + String (p % 8 + 1), Rectangle<int> (kList + 176, 0, getWidth() - kList - 190, 24), Justification::centredLeft, false);
}
void DrumBrowser::Names::paint (Graphics& g)
{
    for (int i = 0; i < (int) b.shelf.folders.size(); ++i)
    {
        const auto& f = b.shelf.folders[(size_t) i]; const auto r = Rectangle<int> (0, kRowH * i, getWidth(), kRowH).toFloat().reduced (1.0f, 1.5f); const bool on = i == b.folder; g.setColour (on ? kGreen : i == over ? kDeep : kField); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? Colours::black : f.own ? kInk : Colours::white); g.setFont (bold (11.5f)); g.drawText (f.name.toUpperCase(), r.reduced (8, 0).withTrimmedRight (26), Justification::centredLeft, true); g.setColour ((on ? Colours::black : kDim)); g.setFont (bold (10.0f)); g.drawText (String ((int) f.items.size()), r.reduced (8, 0), Justification::centredRight, false);
    }
}
void DrumBrowser::Cards::paint (Graphics& g)
{
    const auto clip = g.getClipBounds(); if (! isPositiveAndBelow (b.folder, (int) b.shelf.folders.size())) return; auto& items = b.shelf.folders[(size_t) b.folder].items;
    for (int i = 0; i < (int) items.size(); ++i)
    {
        const auto r = b.cardAt (i); if (! r.intersects (clip)) continue; const auto& c = b.shelf.clip (items[(size_t) i]); const bool on = i == b.heard; g.setColour (on ? Colour (0xff2b3314) : kField); g.fillRoundedRectangle (r.toFloat(), 4.0f); g.setColour (on ? kGreen : Colour (0xff343829)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 4.0f, on ? 1.6f : 1.0f);
        const auto head = r.reduced (7, 0).withHeight (17); const double beats = c.beats / b.times(); g.setColour (on ? kGreen : Colours::white); g.setFont (bold (11.0f)); g.drawText (items[(size_t) i].name, head.withTrimmedRight (50), Justification::centredLeft, true);
        g.setColour (kDim); g.setFont (bold (9.5f)); g.drawText (c.isEmpty() ? String ("NO DRUMS") : String (beats, std::abs (beats - std::round (beats)) < 0.01 ? 0 : 1) + (beats == 1 ? " BEAT" : " BEATS"), head, Justification::centredRight, false);
        const auto in = r.toFloat().reduced (7, 0).withTrimmedTop (18).withTrimmedBottom (4); g.setColour (Colour (0xff2a2d22)); for (int q = 1; q < (int) std::ceil (c.beats); ++q) if (c.beats <= 32) g.fillRect (in.getX() + in.getWidth() * (float) (q / c.beats), in.getY(), 1.0f, in.getHeight());
        const float h = in.getHeight() / (float) drum::kPads; for (auto& n : c.notes) { if (n.beat >= c.beats) continue; g.setColour (kGreen.withAlpha (0.35f + 0.65f * (float) n.vel / 127.0f)); g.fillRect (in.getX() + in.getWidth() * (float) (n.beat / c.beats), in.getY() + h * (float) n.pad, jlimit (1.5f, 6.0f, in.getWidth() * (float) (0.2 / c.beats)), jmax (1.8f, h - 0.6f)); }
        if (on && b.step >= 0) { int len = 0; for (const auto& p : b.proc.patternsOf (c, b.times(), 4)) len += p.length; const int at = b.step + 64 * jmax (0, b.proc.nowPattern.load() - drum::kPatterns); if (len > 0 && at < len) { g.setColour (Colours::white); g.fillRect (in.getX() + in.getWidth() * (float) at / (float) len, in.getY(), 1.5f, in.getHeight()); } }
    }
}
