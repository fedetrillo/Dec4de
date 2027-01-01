#include "DrumBrowser.h"
#include "Live.h"
#include "Settings.h"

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
    if (! isVisible()) { hover (-1); return; } shelf.scan (fallback()); reopen();
}
// the list has changed: the same folder, if it is still there
void DrumBrowser::reopen()
{
    int at = -1, full = -1; for (int i = 0; i < (int) shelf.folders.size(); ++i) { const auto& f = shelf.folders[(size_t) i]; if (f.name == wasName && f.group == wasGroup) at = i; if (full < 0 && ! f.items.empty()) full = i; } if (wanted != File()) for (int i = 0; i < (int) shelf.folders.size(); ++i) if (shelf.folders[(size_t) i].root == wanted && ! shelf.folders[(size_t) i].items.empty()) { full = i; at = -1; wanted = File(); break; }
    const int card = heard, top = gridView.getViewPositionY(); const bool same = at >= 0; lay(); open (same ? at : jmax (0, full)); if (same) { gridView.setViewPosition (0, top); if (card >= 0 && card < cards()) hover (card); }
}
void DrumBrowser::lay()      // the folders in the order of the shelf, under the name of the one they belong to
{
    rows.clear(); String group; for (int i = 0; i < (int) shelf.folders.size(); ++i)
    {
        const auto& f = shelf.folders[(size_t) i]; const bool alone = f.own || (f.name == f.group && (i == 0 || shelf.folders[(size_t) i - 1].root != f.root) && (i + 1 >= (int) shelf.folders.size() || shelf.folders[(size_t) i + 1].root != f.root)); if (! alone && (i == 0 || shelf.folders[(size_t) i - 1].root != f.root)) rows.push_back ({ f.group, f.root, -1 });
        rows.push_back ({ f.name, alone ? f.root : File(), i });
    }
}
void DrumBrowser::open (int f) { if (! isPositiveAndBelow (f, (int) shelf.folders.size())) return; hover (-1); folder = f; wasName = shelf.folders[(size_t) f].name; wasGroup = shelf.folders[(size_t) f].group; if (rows.empty()) lay(); gridView.setViewPosition (0, 0); resized(); repaint(); }
void DrumBrowser::resized()
{
    nameView.setBounds (0, kTop, kList - 6, getHeight() - kTop); names.setSize (kList - 6 - 11, jmax (nameView.getHeight(), kRowH * (int) rows.size()));
    gridView.setBounds (kList, kTop, getWidth() - kList, getHeight() - kTop); grid.setSize (gridView.getWidth() - 11, jmax (gridView.getHeight(), kCardH * ((cards() + kCols - 1) / kCols)));
}
Rectangle<int> DrumBrowser::cardAt (int i) const { const int w = grid.getWidth() / kCols; return Rectangle<int> (w * (i % kCols), kCardH * (i / kCols), w, kCardH).reduced (3, 3); }
int DrumBrowser::Cards::at (Point<int> p) const { for (int i = 0; i < b.cards(); ++i) if (b.cardAt (i).contains (p)) return i; return -1; }
void DrumBrowser::hover (int i)
{
    if (i == heard) return; heard = i; waiting = false; grid.repaint(); if (i < 0) { proc.audition ({}); return; }
    const auto& c = shelf.clip (shelf.folders[(size_t) folder].items[(size_t) i]); if (c.waits && c.isEmpty()) { waiting = true; proc.audition ({}); return; } if (c.isEmpty()) { proc.audition ({}); if (say) say ("NO DRUMS IN THIS FILE"); return; }
    proc.audition (proc.patternsOf (c, times(), 4)); if (say) { String t = c.name.toUpperCase(); if (c.bpm > 0) t << "   " << roundToInt (c.bpm) << " BPM"; if (c.lost > 0) t << "   " << c.lost << " NOTES WITHOUT A PAD"; say (t); }
}
void DrumBrowser::setSpeed (int s) { fast = jlimit (0, 2, s); const int was = std::exchange (heard, -2); hover (jmax (-1, was)); repaint(); }
void DrumBrowser::load (int i)
{
    if (! isPositiveAndBelow (i, cards())) return; const auto& c = shelf.clip (shelf.folders[(size_t) folder].items[(size_t) i], true); if (c.isEmpty()) return; if (onLoad) onLoad (proc.patternsOf (c, times(), drum::kPatterns - proc.chosen()), c.name);
}
void DrumBrowser::refresh() 
{
    if (! isVisible()) return; if (shelf.take()) reopen(); if (pending) grid.repaint(); if (waiting && heard >= 0) { const int i = heard; if (auto& it = shelf.folders[(size_t) folder].items[(size_t) i]; shelf.clip (it).waits == false) { heard = -2; hover (i); } } const int s = heard >= 0 ? proc.nowStep.load() : -1; if (std::exchange (step, s) != s && heard >= 0) grid.repaint (cardAt (heard));
}

void DrumBrowser::mouseMove (const MouseEvent& e)
{
    int h = -1; for (int i = 0; i < 3; ++i) if (speedAt (i).contains (e.getPosition())) h = i; if (folderKey().contains (e.getPosition())) h = 3; if (std::exchange (hot, h) != h) repaint (0, 0, getWidth(), kTop);
    setMouseCursor (h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); setTooltip (h == 0 ? "At half speed: it lasts twice as long" : h == 1 ? "As it is" : h == 2 ? "Twice as fast: it lasts half as long" : h == 3 ? "A folder with MIDI files, or a pack of Ableton Live: its patterns are heard with this kit. As many as you like" : "");
}
void DrumBrowser::mouseExit (const MouseEvent&) { hot = -1; repaint (0, 0, getWidth(), kTop); }
void DrumBrowser::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 3; ++i) if (speedAt (i).contains (e.getPosition())) { setSpeed (i); return; }
    if (folderKey().contains (e.getPosition())) folderMenu();
}
// a folder with several packs is never taken whole: they are listed, to choose one by one
void DrumBrowser::folderMenu()
{
    PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addItem (1, "A folder, or a pack of Ableton Live..."); const File home (drum::kept ("packhome")); const auto packs = home.isDirectory() ? drum::livePacksIn (home) : std::vector<File>(); const auto now = shelf.roots();
    if (! packs.empty()) { m.addSectionHeader ("PACKS IN " + home.getFileName().toUpperCase()); for (size_t i = 0; i < packs.size(); ++i) m.addItem (100 + (int) i, drum::livePackName (packs[i]), true, std::find (now.begin(), now.end(), packs[i]) != now.end()); }
    m.showMenuAsync (PopupMenu::Options().withTargetScreenArea (localAreaToGlobal (folderKey())).withParentComponent (getTopLevelComponent()), [safe = SafePointer<DrumBrowser> (this), packs, now] (int r)
    {
        if (! safe || r <= 0) return; auto& b = *safe; if (r >= 100) { const auto f = packs[(size_t) (r - 100)]; if (std::find (now.begin(), now.end(), f) != now.end()) { b.shelf.remove (f); b.shelf.scan (b.fallback()); b.reopen(); } else b.addFolder (f); return; }
        auto from = File (drum::kept ("packhome")); if (! from.isDirectory()) from = File::getSpecialLocation (File::userMusicDirectory).getChildFile ("Ableton/Factory Packs"); if (! from.isDirectory()) from = b.proc.library.folder(); SafePointer<DrumBrowser> me = safe; b.chooser = std::make_unique<FileChooser> ("A folder with MIDI files, or a pack of Ableton Live", from);
        b.chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [me] (const FileChooser& c) { if (me && c.getResult().isDirectory()) me->addFolder (c.getResult()); });
    });
}
void DrumBrowser::addFolder (const File& f)
{
    const auto packs = drum::livePacksIn (f); if (! packs.empty() && packs[0] != f)      // the folder of the packs: which ones
    {
        drum::keep ("packhome", f.getFullPathName()); bool own = false; for (const auto& e : RangedDirectoryIterator (f, false, "*", File::findFiles | File::ignoreHiddenFiles)) own = own || drum::ClipShelf::isClip (e.getFile()); if (say) say (String ((int) packs.size()) + " PACKS THERE: CHOOSE THEM ONE BY ONE"); if (! own) { folderMenu(); return; }
    }
    else if (! packs.empty()) drum::keep ("packhome", f.getParentDirectory().getFullPathName());
    shelf.add (f); wasName = wasGroup = drum::ClipShelf::nameOf (f); wanted = f; shelf.scan (fallback()); reopen(); if (say) say (wasGroup.toUpperCase() + " IS IN THE LIST");
}
void DrumBrowser::cardMenu (int i)
{
    if (! isPositiveAndBelow (i, cards())) return; const auto f = shelf.folders[(size_t) folder].items[(size_t) i].file; if (f == File()) return; const bool mine = f.isAChildOf (drum::ClipShelf::myPatterns()); PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addItem (1, "Show the file"); if (mine) m.addItem (2, "Move it to the trash");
    m.showMenuAsync (PopupMenu::Options().withParentComponent (getTopLevelComponent()), [safe = SafePointer<DrumBrowser> (this), f] (int r) { if (! safe) return; if (r == 1) f.revealToUser(); else if (r == 2) { const bool ok = f.moveToTrash(); if (safe->say) safe->say (ok ? "IT IS IN THE TRASH" : "IT COULD NOT BE MOVED"); safe->shelf.scan (safe->fallback()); } });
}

void DrumBrowser::paint (Graphics& g)
{
    g.fillAll (Colour (0xff10110e)); auto key = [&] (Rectangle<int> r, const String& t, bool on, bool over) { const auto q = r.toFloat().reduced (1.0f); g.setColour (on ? kGreen : over ? kDeep : Colour (0xff1a1c16)); g.fillRoundedRectangle (q, 4.0f); if (! on) { g.setColour (kLine); g.drawRoundedRectangle (q, 4.0f, 1.0f); } g.setColour (on ? Colour (0xff141a05) : Colours::white); g.setFont (bold (11.5f)); g.drawText (t, q, Justification::centred, false); };
    key (folderKey(), "ADD FOLDER...", false, hot == 3); static const char* const t[] { "1/2", "x1", "x2" }; for (int i = 0; i < 3; ++i) key (speedAt (i), t[i], i == fast, hot == i);
    g.setColour (kInk); g.setFont (bold (11.5f)); const int p = proc.chosen(); g.drawText ("POINT AT ONE TO HEAR IT, DOUBLE CLICK TO LOAD IT INTO " + String (p < 8 ? "A" : "B") + String (p % 8 + 1), Rectangle<int> (kList + 176, 0, getWidth() - kList - 190, 24), Justification::centredLeft, false);
}
void DrumBrowser::Names::mouseDown (const MouseEvent& e)
{
    const int i = e.y / kRowH; if (! isPositiveAndBelow (i, (int) b.rows.size())) return; const auto r = b.rows[(size_t) i];
    if (r.root != File() && r.root != drum::ClipShelf::myPatterns() && e.x > getWidth() - 24) { b.shelf.remove (r.root); b.shelf.scan (b.fallback()); b.reopen(); if (b.say) b.say (r.title.toUpperCase() + " IS OUT OF THE LIST. ITS FILES STAY"); return; } if (r.folder >= 0) b.open (r.folder); else if (i + 1 < (int) b.rows.size()) b.open (b.rows[(size_t) i + 1].folder);
}
void DrumBrowser::Names::paint (Graphics& g)
{
    for (int i = 0; i < (int) b.rows.size(); ++i)
    {
        const auto& q = b.rows[(size_t) i]; const auto r = Rectangle<int> (0, kRowH * i, getWidth(), kRowH).toFloat().reduced (1.0f, 1.5f); const bool title = q.folder < 0, on = ! title && q.folder == b.folder, under = ! title && ! b.shelf.folders[(size_t) q.folder].own && q.root == File(), own = ! title && b.shelf.folders[(size_t) q.folder].own;
        if (! title) { g.setColour (on ? kGreen : i == over ? kDeep : kField); g.fillRoundedRectangle (under ? r.withTrimmedLeft (8) : r, 3.0f); } g.setColour (on ? Colours::black : title ? kGreen : own ? kInk : Colours::white); g.setFont (bold (title ? 10.5f : 11.5f)); g.drawText (q.title.toUpperCase(), r.withTrimmedLeft (under ? 15.0f : title ? 3.0f : 8.0f).withTrimmedRight (34), Justification::centredLeft, true);
        if (i == over && q.root != File() && q.root != drum::ClipShelf::myPatterns()) { const auto c = r.withTrimmedLeft (r.getWidth() - 20).getCentre(); g.setColour (on ? Colours::black : Colours::white); for (float d : { -1.0f, 1.0f }) g.drawLine (c.x - 4, c.y - 4 * d, c.x + 4, c.y + 4 * d, 1.8f); }
        else if (! title) { g.setColour (on ? Colours::black : kDim); g.setFont (bold (10.0f)); g.drawText (String ((int) b.shelf.folders[(size_t) q.folder].items.size()), r.reduced (8, 0), Justification::centredRight, false); }
    }
}
void DrumBrowser::Cards::paint (Graphics& g)
{
    const auto clip = g.getClipBounds(); if (! isPositiveAndBelow (b.folder, (int) b.shelf.folders.size())) return; auto& items = b.shelf.folders[(size_t) b.folder].items; b.pending = false;
    if (items.empty()) { g.setColour (kDim); g.setFont (bold (13.0f)); const auto& f = b.shelf.folders[(size_t) b.folder]; g.drawFittedText (b.shelf.isBusy() ? "LOOKING..." : f.root == drum::ClipShelf::myPatterns() ? "SAVE..., UP HERE, KEEPS THE PATTERN ON THE SCREEN IN THIS FOLDER" : "NO PATTERNS IN THIS FOLDER", getLocalBounds().withHeight (120).reduced (40, 0), Justification::centred, 2); return; }
    for (int i = 0; i < (int) items.size(); ++i)
    {
        const auto r = b.cardAt (i); if (! r.intersects (clip)) continue; const auto& c = b.shelf.clip (items[(size_t) i]); const bool on = i == b.heard, waits = c.waits && c.isEmpty(); b.pending = b.pending || waits; g.setColour (on ? Colour (0xff2b3314) : kField); g.fillRoundedRectangle (r.toFloat(), 4.0f); g.setColour (on ? kGreen : Colour (0xff343829)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 4.0f, on ? 1.6f : 1.0f);
        const auto head = r.reduced (7, 0).withHeight (17); const double beats = c.beats / b.times(); g.setColour (on ? kGreen : Colours::white); g.setFont (bold (11.0f)); g.drawText (waits || c.name.isEmpty() ? items[(size_t) i].name : c.name, head.withTrimmedRight (50), Justification::centredLeft, true);
        g.setColour (kDim); g.setFont (bold (9.5f)); g.drawText (waits ? String ("...") : c.isEmpty() ? String ("NO DRUMS") : String (beats, std::abs (beats - std::round (beats)) < 0.01 ? 0 : 1) + (beats == 1 ? " BEAT" : " BEATS"), head, Justification::centredRight, false);
        const auto in = r.toFloat().reduced (7, 0).withTrimmedTop (18).withTrimmedBottom (4); g.setColour (Colour (0xff2a2d22)); for (int q = 1; q < (int) std::ceil (c.beats); ++q) if (c.beats <= 32) g.fillRect (in.getX() + in.getWidth() * (float) (q / c.beats), in.getY(), 1.0f, in.getHeight());
        const float h = in.getHeight() / (float) drum::kPads; for (auto& n : c.notes) { if (n.beat >= c.beats) continue; g.setColour (kGreen.withAlpha (0.35f + 0.65f * (float) n.vel / 127.0f)); g.fillRect (in.getX() + in.getWidth() * (float) (n.beat / c.beats), in.getY() + h * (float) n.pad, jlimit (1.5f, 6.0f, in.getWidth() * (float) (0.2 / c.beats)), jmax (1.8f, h - 0.6f)); }
        if (on && b.step >= 0) { int len = 0; for (const auto& p : b.proc.patternsOf (c, b.times(), 4)) len += p.length; const int at = b.step + 64 * jmax (0, b.proc.nowPattern.load() - drum::kPatterns); if (len > 0 && at < len) { g.setColour (Colours::white); g.fillRect (in.getX() + in.getWidth() * (float) at / (float) len, in.getY(), 1.5f, in.getHeight()); } }
    }
}
