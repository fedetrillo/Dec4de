#include "SoundBrowser.h"
#include "Settings.h"

using namespace juce;

namespace
{
const Colour kGreen (0xffb9d63c), kDeep (0xff47551a), kInk (0xffb4bba4), kDim (0xff6c7262), kField (0xff181a15), kLine (0xff6f7f31);
Font bold (float h) { return ui::Fonts::get().interBold (h); }
void drawStar (Graphics& g, Rectangle<float> r, bool on, Colour c) { Path p; p.addStar (r.getCentre(), 5, 2.6f, 6.2f); g.setColour (c); if (on) g.fillPath (p); else g.strokePath (p, PathStrokeType (1.0f)); }
String padName (int k) { return String::charToString ((juce_wchar) ('A' + k)) + ", " + drum::kPadNames[k]; }
}

SoundBrowser::SoundBrowser (DrumProcessor& p) : shelf (p.library), proc (p)
{
    for (auto [v, c] : { std::pair<Viewport*, Component*> { &tableView, &table }, std::pair<Viewport*, Component*> { &nameView, &names } }) { v->setViewedComponent (c, false); v->setScrollBarsShown (true, false); v->setScrollBarThickness (9); v->getVerticalScrollBar().setColour (ScrollBar::thumbColourId, kLine); addAndMakeVisible (v); }
    names.setMouseCursor (MouseCursor::PointingHandCursor); plays = drum::kept ("autoplay", "1") != "0"; by = jlimit (0, 3, drum::kept ("soundorder", "0").getIntValue());
    search.setFont (bold (12.5f)); search.setTextToShowWhenEmpty ("SEARCH: NAME, KIND OR FOLDER", kDim); search.setColour (TextEditor::backgroundColourId, kField); search.setColour (TextEditor::textColourId, Colours::white); search.setColour (TextEditor::outlineColourId, kLine); search.setColour (TextEditor::focusedOutlineColourId, kGreen); search.setColour (TextEditor::highlightColourId, kDeep); search.setColour (CaretComponent::caretColourId, kGreen); search.setIndents (7, 5);
    search.onTextChange = [this] { renew(); tableView.setViewPosition (0, 0); }; search.onEscapeKey = [this] { search.clear(); renew(); table.grabKeyboardFocus(); }; search.onReturnKey = [this] { table.grabKeyboardFocus(); }; addAndMakeVisible (search);
}
Rectangle<int> SoundBrowser::keyAt (int i) const { static constexpr int x[] { 0, kList + 262, kList + 380, kList + 480, kList + 548 }, w[] { kList - 6, 112, 94, 64, 64 }; return { x[i], 0, w[i], 24 }; }
Range<int> SoundBrowser::column (int i) const { const int a = kStar + kPlay, w = table.getWidth() - a; const int x[] { a, a + w * 42 / 100, a + w * 53 / 100, a + w * 91 / 100, a + w }; return { x[i], x[i + 1] }; }
int SoundBrowser::columnAt (int x) const { for (int i = 0; i < 4; ++i) if (column (i).contains (x)) return i; return -1; }
void SoundBrowser::visibilityChanged() { if (! isVisible()) { proc.hear (0, 0, {}); return; } shelf.scan(); shownPad = -1; if (! isPositiveAndBelow (source, (int) shelf.sources.size())) source = 0; renew(); resized(); }
void SoundBrowser::resized()
{
    nameView.setBounds (0, kTop, kList - 6, getHeight() - kTop); names.setSize (kList - 6 - 11, jmax (nameView.getHeight(), 24 * (int) shelf.sources.size())); search.setBounds (kList, 0, 254, 24);
    tableView.setBounds (kList, kTop + kHead, getWidth() - kList, getHeight() - kTop - kHead); table.setSize (tableView.getWidth() - 11, jmax (tableView.getHeight(), kRowH * rows()));
}
void SoundBrowser::renew() { list = shelf.list (source, search.getText(), forPad ? proc.pad.load() : -1, (drum::SoundShelf::Column) by, down); resized(); repaint(); }
void SoundBrowser::refresh()
{
    if (! isVisible()) return; const int k = proc.pad.load(); const bool other = std::exchange (shownPad, k) != k; if (shelf.take() || (other && forPad)) renew(); else if (other) repaint();
}
void SoundBrowser::open (int s) { if (! isPositiveAndBelow (s, (int) shelf.sources.size())) return; source = s; renew(); tableView.setViewPosition (0, 0); }
void SoundBrowser::sortBy (int c) { down = c == by ? ! down : false; by = c; drum::keep ("soundorder", String (by)); renew(); }
void SoundBrowser::find (const String& t) { search.setText (t, dontSendNotification); renew(); }
void SoundBrowser::setAutoplay (bool o) { plays = o; drum::keep ("autoplay", o ? "1" : "0"); repaint(); }
void SoundBrowser::setForPad (bool o) { forPad = o; renew(); tableView.setViewPosition (0, 0); }
int SoundBrowser::chosenRow() const { for (int i = 0; i < rows(); ++i) if (sound (i).key == chosen) return i; return -1; }
void SoundBrowser::choose (int i, bool sounds)
{
    if (! isPositiveAndBelow (i, rows())) return; chosen = sound (i).key; const int y = i * kRowH, top = tableView.getViewPositionY(), tall = tableView.getMaximumVisibleHeight(); if (y < top) tableView.setViewPosition (0, y); else if (y + kRowH > top + tall) tableView.setViewPosition (0, y + kRowH - tall); table.repaint(); if (sounds) hear (i);
}
void SoundBrowser::hear (int i)
{
    if (! isPositiveAndBelow (i, rows())) return; const auto& s = sound (i); auto w = proc.library.load (s.key); if (w == nullptr) { if (say) say ("THIS FILE COULD NOT BE READ"); return; } proc.hear (proc.pad.load(), part, w); if (say) say (s.name.toUpperCase());
}
void SoundBrowser::load (int i)
{
    if (! isPositiveAndBelow (i, rows())) return; const int k = proc.pad.load(); const auto s = sound (i); proc.setWave (k, part, s.key); const bool ok = ! proc.isMissing (k, part); if (ok && ! proc.running.load()) proc.tap (k, 0.8f); if (say) say (ok ? s.name.toUpperCase() + " IS IN PAD " + padName (k) : String ("THIS FILE COULD NOT BE READ")); repaint();
}
void SoundBrowser::addFolder (const File& f)
{
    if (! f.isDirectory()) return; if (proc.library.folder().isDirectory()) { if (f != proc.library.folder()) shelf.add (f); } else proc.setFolder (f);      // the first one is the folder of the pads
    shelf.scan(); for (int i = 0; i < (int) shelf.sources.size(); ++i) if (shelf.sources[(size_t) i].folder == f) source = i; renew(); if (say) say (f.getFileName().toUpperCase() + " IS IN THE LIST");
}

void SoundBrowser::mouseMove (const MouseEvent& e)
{
    int h = -1; for (int i = 0; i < kKeys; ++i) if (keyAt (i).contains (e.getPosition())) h = i; if (e.y >= kTop && e.y < kTop + kHead && e.x >= kList) if (const int c = columnAt (e.x - kList); c >= 0) h = kKeys + c; if (std::exchange (hot, h) != h) repaint (0, 0, getWidth(), kTop + kHead);
    setMouseCursor (h >= 0 ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); static const char* const tips[] { "Another folder with sounds: WAV, AIFF or FLAC. As many as you like; they stay where they are", "Only what goes with the chosen pad: kicks for the kick, snares for the snare", "Each sound is heard when you choose it. Without it, click on its triangle", "The double click fills the first wave of the pad", "The double click fills the second wave of the pad, which sounds with the first" };
    setTooltip (h < 0 ? "" : h < kKeys ? tips[h] : "In this order. Again, the other way round");
}
void SoundBrowser::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < kKeys; ++i) if (keyAt (i).contains (e.getPosition())) switch (i)
    {
        case AddFolder: chooser = std::make_unique<FileChooser> ("A folder with sounds", proc.library.folder().isDirectory() ? proc.library.folder() : File::getSpecialLocation (File::userMusicDirectory)); chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectDirectories, [safe = SafePointer<SoundBrowser> (this)] (const FileChooser& c) { if (safe) safe->addFolder (c.getResult()); }); return;
        case ForPad: setForPad (! forPad); return; case Autoplay: setAutoplay (! plays); return; default: setPart (i - Wave1); return;
    }
    if (e.y >= kTop && e.y < kTop + kHead && e.x >= kList) if (const int c = columnAt (e.x - kList); c >= 0) sortBy (c);
}
void SoundBrowser::paint (Graphics& g)
{
    g.fillAll (Colour (0xff10110e)); static const char* const t[] { "ADD FOLDER...", "FOR THIS PAD", "AUTOPLAY", "WAVE 1", "WAVE 2" }; const bool on[] { false, forPad, plays, part == 0, part == 1 };
    for (int i = 0; i < kKeys; ++i) { const auto q = keyAt (i).toFloat().reduced (1.0f); g.setColour (on[i] ? kGreen : hot == i ? kDeep : Colour (0xff1a1c16)); g.fillRoundedRectangle (q, 4.0f); if (! on[i]) { g.setColour (kLine); g.drawRoundedRectangle (q, 4.0f, 1.0f); } g.setColour (on[i] ? Colour (0xff141a05) : Colours::white); g.setFont (bold (11.5f)); g.drawText (t[i], q, Justification::centred, false); }
    g.setColour (kInk); g.setFont (bold (11.5f)); g.drawText ("DOUBLE CLICK: INTO PAD " + padName (proc.pad.load()), Rectangle<int> (kList + 626, 0, getWidth() - kList - 628, 24), Justification::centredLeft, true);
    static const char* const head[] { "NAME", "KIND", "FOLDER", "LENGTH" }; g.setColour (Colour (0xff24271d)); g.fillRect (kList, kTop, getWidth() - kList - 11, kHead - 2); g.setFont (bold (10.5f));
    for (int i = 0; i < 4; ++i) { const auto c = column (i); const auto r = Rectangle<int> (kList + c.getStart() + 4, kTop, c.getLength() - 8, kHead - 2); g.setColour (i == by ? kGreen : hot == kKeys + i ? Colours::white : kInk); g.drawText (head[i], r, Justification::centredLeft, false); if (i == by) { const float x = (float) r.getX() + GlyphArrangement::getStringWidth (bold (10.5f), head[i]) + 9.0f, y = (float) r.getCentreY(), d = down ? -1.0f : 1.0f; Path p; p.addTriangle (x - 4, y + 2.5f * d, x + 4, y + 2.5f * d, x, y - 3.0f * d); g.fillPath (p); } }
}
void SoundBrowser::Names::mouseMove (const MouseEvent& e) { const int o = e.y / 24; const bool c = o > drum::SoundShelf::FirstFolder && e.x > getWidth() - 24; if (o != over || c != cross) { over = o; cross = c; repaint(); } }
void SoundBrowser::Names::mouseDown (const MouseEvent& e)
{
    const int i = e.y / 24; if (! isPositiveAndBelow (i, (int) b.shelf.sources.size())) return; const auto f = b.shelf.sources[(size_t) i].folder;
    if (f != File() && f != b.proc.library.folder() && e.x > getWidth() - 24) { b.shelf.remove (f); b.source = 0; b.shelf.scan(); b.renew(); if (b.say) b.say (f.getFileName().toUpperCase() + " IS OUT OF THE LIST. ITS FILES STAY"); return; } b.open (i);
}
void SoundBrowser::Names::paint (Graphics& g)
{
    for (int i = 0; i < (int) b.shelf.sources.size(); ++i)
    {
        const auto& s = b.shelf.sources[(size_t) i]; const auto r = Rectangle<int> (0, 24 * i, getWidth(), 24).toFloat().reduced (1.0f, 1.5f); const bool on = i == b.source, mine = s.folder != File(); g.setColour (on ? kGreen : i == over ? kDeep : kField); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (on ? Colours::black : mine ? Colours::white : kInk); g.setFont (bold (11.5f)); g.drawText (s.name.toUpperCase(), r.reduced (8, 0).withTrimmedRight (34), Justification::centredLeft, true); g.setColour (on ? Colours::black : kDim); g.setFont (bold (10.0f));
        if (i == over && mine && s.folder != b.proc.library.folder()) { const auto c = r.withTrimmedLeft (r.getWidth() - 20).getCentre(); g.setColour (on ? Colours::black : cross ? Colours::white : kInk); for (float d : { -1.0f, 1.0f }) g.drawLine (c.x - 4, c.y - 4 * d, c.x + 4, c.y + 4 * d, 1.8f); }
        else g.drawText (String (s.count), r.reduced (8, 0), Justification::centredRight, false);
    }
}
void SoundBrowser::Table::mouseMove (const MouseEvent& e) { const int o = e.y / kRowH; if (std::exchange (over, o) != o) repaint(); setMouseCursor (isPositiveAndBelow (o, b.rows()) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }
void SoundBrowser::Table::mouseDown (const MouseEvent& e)
{
    grabKeyboardFocus(); carries = false; const int i = e.y / kRowH; if (! isPositiveAndBelow (i, b.rows())) return; const auto s = b.sound (i);
    if (e.mods.isPopupMenu())
    {
        b.choose (i, false); PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); m.addItem (1, "Hear it"); m.addItem (2, "Into wave 1 of the pad"); m.addItem (3, "Into wave 2 of the pad"); m.addItem (4, b.shelf.isStarred (s.key) ? "No longer a favourite" : "A favourite"); if (s.file != File()) m.addItem (5, "Show the file");
        m.showMenuAsync (PopupMenu::Options().withParentComponent (getTopLevelComponent()), [safe = SafePointer<SoundBrowser> (&b), s] (int r) { if (! safe) return; auto& w = *safe; const int row = w.chosenRow(); if (r == 1) w.hear (row); else if (r == 2 || r == 3) { w.setPart (r - 2); w.load (row); } else if (r == 4) { w.shelf.star (s.key); w.renew(); } else if (r == 5) s.file.revealToUser(); }); return;
    }
    if (e.x < kStar) { b.shelf.star (s.key); if (b.source == drum::SoundShelf::Starred) b.renew(); else b.repaint(); return; } if (e.getNumberOfClicks() > 1) return; b.choose (i, b.plays || e.x < kStar + kPlay);
}
void SoundBrowser::Table::mouseDrag (const MouseEvent& e) { if (e.getMouseDownX() < kStar || e.mods.isPopupMenu() || b.chosenRow() < 0) return; if (! carries && e.getDistanceFromDragStart() < 6) return; carries = true; setMouseCursor (MouseCursor::DraggingHandCursor); if (b.onCarry) b.onCarry (b.chosen, e, false); }
void SoundBrowser::Table::mouseUp (const MouseEvent& e) { if (std::exchange (carries, false) && b.onCarry) b.onCarry (b.chosen, e, true); setMouseCursor (MouseCursor::NormalCursor); }
void SoundBrowser::Table::mouseDoubleClick (const MouseEvent& e) { if (e.x >= kStar + kPlay) b.load (e.y / kRowH); }
bool SoundBrowser::Table::keyPressed (const KeyPress& k)
{
    const int now = b.chosenRow(); const bool up = k == KeyPress::upKey, dn = k == KeyPress::downKey; if (up || dn) { b.choose (jlimit (0, jmax (0, b.rows() - 1), now < 0 ? 0 : now + (dn ? 1 : -1)), b.plays); return true; } if (k == KeyPress::returnKey && now >= 0) { b.load (now); return true; } return false;      // space stays the DAW's
}
void SoundBrowser::Table::paint (Graphics& g)
{
    if (b.rows() == 0) { g.setColour (kDim); g.setFont (bold (13.0f)); const int shut = b.shelf.locked(); g.drawFittedText (b.shelf.isBusy() ? "LOOKING..." : b.source == drum::SoundShelf::Starred && b.search.isEmpty() ? "CLICK ON THE STAR OF A SOUND AND IT WILL BE HERE" : "NOTHING HERE" + (shut > 0 ? ". " + String (shut) + " FILES OF YOUR FOLDERS CANNOT BE OPENED: THE ONES IN ABLETON'S PACKS, ONLY LIVE CAN" : String()), getLocalBounds().withHeight (120).reduced (60, 0), Justification::centred, 3); return; }
    const auto clip = g.getClipBounds(); const int k = b.proc.pad.load(); const auto a = b.proc.waveKey (k, 0), c = b.proc.waveKey (k, 1);
    for (int i = jmax (0, clip.getY() / kRowH); i < b.rows() && i * kRowH < clip.getBottom(); ++i)
    {
        const auto& s = b.sound (i); const Rectangle<int> r (0, i * kRowH, getWidth(), kRowH); const bool on = s.key == b.chosen, used = s.key == a || s.key == c; g.setColour (on ? Colour (0xff3a4620) : i == over ? Colour (0xff262a1c) : i & 1 ? Colour (0xff141510) : kField); g.fillRect (r.withTrimmedBottom (1)); if (on) { g.setColour (kGreen); g.fillRect (r.withWidth (2).withTrimmedBottom (1)); }
        const bool star = b.shelf.isStarred (s.key); drawStar (g, Rectangle<float> (2, (float) r.getY(), (float) kStar - 2, (float) kRowH), star, star ? kGreen : kDim); { Path p; const float x = (float) kStar + 9, y = (float) r.getCentreY() - 0.5f; p.addTriangle (x - 4, y - 5, x - 4, y + 5, x + 5, y); g.setColour (i == over || on ? Colours::white : kDim); g.fillPath (p); }
        const String text[] { s.name, s.kind.toUpperCase(), s.where, s.seconds > 0 ? String (s.seconds, 2) + " s" : s.seconds < 0 ? "..." : "" }; g.setFont (bold (12.0f)); for (int q = 0; q < 4; ++q) { const auto m = b.column (q); g.setColour (q == 0 ? used ? kGreen : Colours::white : kInk); g.drawText (text[q], m.getStart() + 4, r.getY(), m.getLength() - 8, kRowH - 1, Justification::centredLeft, true); }
    }
}
