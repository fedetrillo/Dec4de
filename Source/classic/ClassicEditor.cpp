#include "ClassicEditor.h"
#include "ClassicImg.h"

using namespace juce; using namespace decade;

namespace
{
const Colour kGreen (0xff62f531), kCream (0xfff0ede0), kDim (0xff979b8e), kDark (0xff141513), kDeep (0xff0b0c0a), kEdge (0xff43473e);
Image picture (const String& name) { int size = 0; auto* data = ClassicImg::getNamedResource ((name + "_jpg").toRawUTF8(), size); return data != nullptr ? ImageCache::getFromMemory (data, size) : Image(); }
Font bold (float h) { return ui::Fonts::get().interBold (h); }
steps::Ink ink()
{
    steps::Ink i; i.main = kGreen; i.hot = Colour (0xfff2ffb0); i.deep = Colour (0xff24601a); i.onMain = Colour (0xff07160a); i.text = Colour (0xffc2c7ba); i.dim = Colour (0xff767b6e); i.line = Colour (0xff383c34); i.field = kDeep; i.white = kCream; i.black = Colour (0xff1a1c18); i.row = Colour (0xff262923); i.rowDark = Colour (0xff1b1d19); i.beat = Colour (0xff464b41); return i;
}
// a piece of a picture made at twice the size; from: its corner there, in points
void piece (Graphics& g, const Image& im, Rectangle<int> to, Point<int> from) { g.setImageResamplingQuality (Graphics::highResamplingQuality); g.setOpacity (1.0f); g.drawImage (im, to.getX(), to.getY(), to.getWidth(), to.getHeight(), 2 * from.x, 2 * from.y, 2 * to.getWidth(), 2 * to.getHeight()); }

// Every place here is one of blender/cl4ssicb04rd/cb5.py, in points of the picture (the hundredths of its units, from the top)
constexpr int kStripY[] { 158, 422 }, kStripX = 200, kStripW = 1198, kStripH = 120, kSelX = 46, kSelW = 144;
struct Reg { bool bar; int x; }; struct Look { const char* file; int symbol; std::vector<Reg> regs; };      // in the order of the stops of the machine (ComboMachines.h); symbol: its place around the selector
const Look& look (int machine)
{
    static const Look all[combo::kMachines] {
        { "co", 0, { { false, 702 }, { false, 766 }, { false, 846 }, { false, 910 }, { false, 974 }, { false, 1038 }, { false, 1118 }, { false, 1182 }, { false, 1246 }, { false, 1326 } } },
        { "fm", 1, { { true, 795 }, { true, 839 }, { true, 883 }, { true, 927 }, { true, 971 }, { true, 1015 }, { true, 1130 }, { true, 1174 }, { true, 1218 } } },
        { "v", 2, { { true, 755 }, { true, 799 }, { true, 843 }, { true, 887 }, { true, 931 }, { true, 1030 }, { true, 1074 }, { false, 1236 }, { false, 1302 } } },
        { "ga", 3, { { false, 634 }, { false, 698 }, { false, 762 }, { false, 826 }, { false, 906 }, { false, 970 }, { false, 1050 }, { false, 1114 }, { false, 1178 }, { false, 1242 }, { false, 1322 } } },
        { "ac", 4, { { false, 730 }, { false, 794 }, { false, 874 }, { false, 938 }, { false, 1002 }, { false, 1066 }, { false, 1130 }, { false, 1210 }, { false, 1274 } } },
        { "w", 5, { { false, 632 }, { false, 696 }, { false, 760 }, { false, 832 }, { false, 896 }, { false, 960 }, { false, 1024 }, { false, 1096 }, { false, 1160 }, { false, 1224 }, { false, 1288 }, { false, 1352 } } },
        { "se", 6, { { false, 760 }, { false, 824 }, { false, 904 }, { false, 968 }, { false, 1048 }, { false, 1112 }, { true, 1252 }, { true, 1296 } } },
        { "mx", 7, { { false, 680 }, { false, 744 }, { false, 808 }, { false, 872 }, { false, 936 }, { false, 1000 }, { false, 1064 }, { true, 1170 }, { true, 1264 }, { true, 1308 } } } };
    return all[machine];
}
constexpr const char* kSymbols[] { "Co", "Fm", "V", "Ga", "Ac", "W", "Se", "Mx" };
int machineAt (int symbol) { for (int i = 0; i < combo::kMachines; ++i) if (look (i).symbol == symbol) return i; return -1; }
float turnOf (int symbol) { return degreesToRadians (-126.0f + 36.0f * (float) symbol); }

struct FxLook { const char *id, *knob, *other, *name; }; constexpr FxLook kFx[] { { "vib", "vibdepth", "SPEED", "VIBRATO" }, { "perc", "percdecay", "REPEAT", "PERCUSSION" }, { "sus", "suslength", "SOFT", "SUSTAIN" }, { "glide", "glidetime", "RANGE", "GLIDE" }, { "ens", "ensslow", "FAST and WIDTH", "ENSEMBLE" }, { "wah", "wahtune", "AUTO", "WAH" }, { "spring", "springlevel", "TONE", "SPRINGS" } };
}

// ------------------------------------------------------------------ pieces
void ClassicWindow::Handle::tell() { owner.say (param.getName (40).toUpperCase() + "   " + param.getCurrentValueAsText()); }
void ClassicWindow::Handle::put (float v) { v = param.convertTo0to1 (param.convertFrom0to1 (jlimit (0.0f, 1.0f, v))); if (std::abs (v - value()) > 1.0e-5f) param.setValueNotifyingHost (v); refresh(); tell(); }
void ClassicWindow::Handle::mouseDown (const MouseEvent&) { start = value(); param.beginChangeGesture(); tell(); }
void ClassicWindow::Handle::mouseDrag (const MouseEvent& e) { const float d = (float) (downIsMore ? e.getDistanceFromDragStartY() : e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()); if (d != 0.0f || value() != start) put (start + d / (travel * (e.mods.isShiftDown() ? 6.0f : 1.0f))); }
void ClassicWindow::Handle::mouseUp (const MouseEvent&) { param.endChangeGesture(); }
void ClassicWindow::Handle::mouseDoubleClick (const MouseEvent&) { put (param.getDefaultValue()); }
void ClassicWindow::Handle::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) { if (w.deltaY == 0.0f) return; param.beginChangeGesture(); put (value() + (downIsMore ? -1.0f : 1.0f) * jlimit (-0.05f, 0.05f, 0.25f * w.deltaY)); param.endChangeGesture(); }
void ClassicWindow::Knob::paint (Graphics& g)      // 64 pictures of 60 points one over another; the front has its shadow
{
    const auto r = getLocalBounds().withSizeKeepingCentre (60, 60); Path p; p.addEllipse (r.toFloat().withSizeKeepingCentre (48.6f, 48.6f)); g.reduceClipRegion (p); piece (g, owner.knobs, r, { 0, 60 * roundToInt (63.0f * value()) });
}
void ClassicWindow::Bar::paint (Graphics& g)      // the drawbar all the way out, slid back under its plate
{
    const auto from = getPosition(); const int in = roundToInt (50.0f * (1.0f - value())); piece (g, empty, getLocalBounds(), from); piece (g, full, getLocalBounds().withTrimmedBottom (in), from.translated (0, in));
    if (isMouseOverOrDragging()) { g.setColour (Colours::white.withAlpha (0.07f)); g.fillRect (getLocalBounds().withTop (getHeight() - in - 34).withHeight (32).reduced (4, 0)); }
}
void ClassicWindow::Switch::paint (Graphics& g) { if (lit) piece (g, on, getLocalBounds(), from); if (isMouseOver()) { g.setColour (Colours::white.withAlpha (0.10f)); g.fillRoundedRectangle (getLocalBounds().toFloat().reduced (4.0f), 3.0f); } }
void ClassicWindow::Pad::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f); const bool down = isMouseButtonDown(); g.setColour (on ? (down ? kGreen.darker (0.2f) : kGreen) : down ? Colour (0xff43473e) : Colour (isMouseOver() ? 0xff31352d : 0xff222520)); g.fillRoundedRectangle (r, 6.0f); if (! on) { g.setColour (kEdge); g.drawRoundedRectangle (r, 6.0f, 1.0f); }
    g.setColour (on ? kDark : kCream); if (text.length() == 1 && String ("<>^v").contains (text)) { Path p; p.addTriangle (-3.5f, -4.5f, 4.5f, 0.0f, -3.5f, 4.5f); g.fillPath (p, AffineTransform::rotation (text == ">" ? 0.0f : text == "v" ? MathConstants<float>::halfPi : text == "<" ? MathConstants<float>::pi : -MathConstants<float>::halfPi).translated (r.getCentre())); return; }
    g.setFont (big ? ui::Fonts::get().anton (21.0f) : bold (11.5f)); g.drawText (text, r, Justification::centred, false);
}
void ClassicWindow::Deck::paint (Graphics& g) { g.fillAll (kDark); g.setColour (kGreen); g.fillRect (0, 0, getWidth(), 2); if (draw) draw (g); }

// ------------------------------------------------------------------ the machine of a manual
void ClassicWindow::Strip::show (int machine)
{
    shown = machine; bars.clear(); tabs.clear(); const auto& l = look (machine); const String file = String (l.file) + (manual == 0 ? "_u" : "_l"); off = picture (file + "0"); const auto on = picture (file + "1"); const auto& m = combo::machine (machine); jassert ((int) l.regs.size() == m.stopCount());
    for (int i = 0; i < (int) l.regs.size(); ++i)
    {
        const auto r = l.regs[(size_t) i]; const auto id = ClassicProcessor::stopId (manual, machine, i); const int x = r.x - kStripX; const String name = String (CharPointer_UTF8 (m.stop (i).name));
        if (r.bar) { auto* b = bars.add (new Bar (owner, id)); b->setBounds (x - 22, 22, 44, 88); b->empty = off; b->full = on; b->travel = 50.0f; b->downIsMore = true; b->setTooltip (name + (id.endsWith ("_sus") ? ": how long they go on when you let go. Pull it down for more" : ": pull it down for more of it")); b->setRepaintsOnMouseActivity (true); addAndMakeVisible (b); }
        else { auto* t = tabs.add (new Switch); owner.put (t, { x - 32, 6, 64, 102 }, { x - 32, 6 }, on, name, [this, id] { return owner.choice (id) != 0; }, [this, id] { owner.choose (id, owner.choice (id) == 0); }); addAndMakeVisible (t); }
    }
    repaint();
}
void ClassicWindow::Strip::refresh() { if (const int m = owner.selectors[manual].now(); m != shown) show (m); for (auto* b : bars) b->refresh(); for (auto* t : tabs) t->refresh(); }
void ClassicWindow::Strip::paint (Graphics& g) { piece (g, off, getLocalBounds(), {}); }

int ClassicWindow::Selector::now() const { return jlimit (0, combo::kMachines - 1, owner.choice (manual == 0 ? "umachine" : "lmachine")); }
void ClassicWindow::Selector::choose (int m) { if (! isPositiveAndBelow (m, (int) combo::kMachines) || m == now()) return; owner.choose (manual == 0 ? "umachine" : "lmachine", m); owner.say (String (manual == 0 ? "UPPER   " : "LOWER   ") + combo::machine (m).name()); owner.refresh(); }
int ClassicWindow::Selector::symbolAt (Point<float> p) const { const auto d = p - Point<float> (72.0f, 60.0f); if (d.getDistanceFromOrigin() < 43.0f) return -1; for (int i = 0; i < 8; ++i) if (Point<float> (54.5f * std::sin (turnOf (i)), -51.5f * std::cos (turnOf (i))).getDistanceFrom (d) < 13.0f) return i; return -1; }
void ClassicWindow::Selector::mouseDown (const MouseEvent&) { moved = false; start = look (now()).symbol; }
void ClassicWindow::Selector::mouseDrag (const MouseEvent& e)
{
    if (e.getDistanceFromDragStart() > 4) moved = true; if (! moved) return; const int want = jlimit (0, 7, start + roundToInt ((float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY()) / 18.0f)); int best = now(); for (int i = 0; i < combo::kMachines; ++i) if (std::abs (look (i).symbol - want) < std::abs (look (best).symbol - want)) best = i; choose (best);
}
void ClassicWindow::Selector::mouseUp (const MouseEvent& e)
{
    if (moved) return; if (const int s = symbolAt (e.position); s >= 0) { choose (machineAt (s)); return; }
    PopupMenu m; for (int s = 0; s < 8; ++s) if (const int i = machineAt (s); i >= 0) m.addItem (i + 1, String (kSymbols[s]) + "   " + combo::machine (i).name(), true, i == now()); m.setLookAndFeel (&owner.lnf);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (&owner), [safe = SafePointer<Selector> (this)] (int r) { if (safe && r > 0) safe->choose (r - 1); });
}
void ClassicWindow::Selector::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w) { if (std::abs (w.deltaY) < 0.02f) return; for (int s = look (now()).symbol + (w.deltaY > 0 ? 1 : -1); isPositiveAndBelow (s, 8); s += w.deltaY > 0 ? 1 : -1) if (const int m = machineAt (s); m >= 0) { choose (m); return; } }
void ClassicWindow::Selector::paint (Graphics& g) { piece (g, picture (manual == 0 ? "sel_u" : "sel_l"), getLocalBounds(), { 0, kStripH * look (now()).symbol }); }

// ------------------------------------------------------------------ the keys
Rectangle<int> ClassicWindow::Keys::cap (int k) const
{
    int w = 0; for (int i = 0; i < k; ++i) w += ! black (i); const float x = 62.0f + 36.5556f * (float) w - (float) getX(); if (black (k)) return Rectangle<float>::leftTopRightBottom (x - 13.0f, 3.0f, x + 13.0f, manual == 0 ? 82.0f : 98.0f).toNearestInt(); return Rectangle<float>::leftTopRightBottom (x, 0.0f, x + 36.5556f, (float) getHeight()).toNearestInt();
}
int ClassicWindow::Keys::at (Point<int> p) const { for (int pass = 0; pass < 2; ++pass) for (int k = 0; k < kKeys; ++k) if (black (k) == (pass == 0) && cap (k).contains (p)) return k; return -1; }
bool ClassicWindow::Keys::plays (int k) const { if (owner.choice ("channels") != 0) return true; const int mode = owner.choice ("keys"); return mode == classic::both || (mode == classic::split ? (k + kLow >= owner.choice ("split")) == (manual == 0) : mode == (manual == 0 ? classic::upper : classic::lower)); }
float ClassicWindow::Keys::boundary() const { const int k = owner.choice ("split") - kLow; if (k < 0) return 0.0f; if (k >= kKeys) return (float) getWidth(); const auto c = cap (k); return black (k) ? (float) c.getCentreX() : (float) c.getX(); }
bool ClassicWindow::Keys::onSplit (Point<int> p) const { return owner.choice ("keys") == classic::split && owner.choice ("channels") == 0 && std::abs ((float) p.x - boundary()) < 9.0f && p.y < 20; }
void ClassicWindow::Keys::moveSplit (int x) { int best = 60; float near = 1.0e6f; for (int k = 0; k < kKeys; ++k) if (! black (k)) if (const float d = std::abs ((float) (cap (k).getX() - x)); d < near) { near = d; best = k + kLow; } owner.choose ("split", jlimit (24, 96, best)); owner.say ("SPLIT   " + owner.proc.apvts.getParameter ("split")->getCurrentValueAsText()); }
float ClassicWindow::Keys::vel (const MouseEvent& e) const { const int k = at (e.getPosition()); if (k < 0) return 0.8f; const auto c = cap (k); return jlimit (0.3f, 1.0f, 0.4f + 0.6f * (float) (e.y - c.getY()) / (float) c.getHeight()); }
void ClassicWindow::Keys::go (int k, float v) { if (k == held) return; const int was = std::exchange (held, k); if (was >= 0) owner.proc.press (manual, kLow + was, 0.0f); if (k >= 0) owner.proc.press (manual, kLow + k, v); refresh(); }
void ClassicWindow::Keys::mouseDown (const MouseEvent& e) { dragsSplit = onSplit (e.getPosition()); if (! dragsSplit) go (at (e.getPosition()), vel (e)); }
void ClassicWindow::Keys::mouseDrag (const MouseEvent& e) { if (dragsSplit) moveSplit (e.x); else go (at (e.getPosition()), vel (e)); }
void ClassicWindow::Keys::mouseUp (const MouseEvent&) { go (-1, 0.0f); dragsSplit = false; }
void ClassicWindow::Keys::mouseMove (const MouseEvent& e) { setMouseCursor (onSplit (e.getPosition()) ? MouseCursor::LeftRightResizeCursor : MouseCursor::PointingHandCursor); }
String ClassicWindow::Keys::getTooltip() { return onSplit (getMouseXYRelative()) ? "Where the keyboard splits: drag it" : ""; }
void ClassicWindow::Keys::refresh()
{
    const int mode = owner.choice ("channels") != 0 ? 9 : owner.choice ("keys"), at = owner.choice ("split"); if (std::exchange (modeShown, mode) != mode || std::exchange (splitShown, at) != at) { splitShown = at; repaint(); }
    for (int k = 0; k < kKeys; ++k) { const bool on = k == held || owner.proc.isDown (manual, kLow + k); if (std::exchange (lit[(size_t) k], on) != on) repaint (cap (k)); }
}
void ClassicWindow::Keys::paint (Graphics& g)
{
    for (int pass = 0; pass < 2; ++pass) for (int k = 0; k < kKeys; ++k) if (lit[(size_t) k] && black (k) == (pass == 1))
    {
        const auto c = cap (k); if (! g.getClipBounds().intersects (c)) continue; Graphics::ScopedSaveState s (g); piece (g, pass == 0 ? whites : blacks, c, c.getPosition());
        if (pass == 0) { for (int q : { k - 1, k + 1 }) if (isPositiveAndBelow (q, kKeys) && black (q)) { const auto o = cap (q); g.excludeClipRegion (o.reduced (3, 0).withTrimmedBottom (17)); g.excludeClipRegion (o.reduced (2, 0).withTrimmedTop (o.getHeight() - 17).withTrimmedBottom (2)); } g.setGradientFill ({ kGreen.withAlpha (0.25f), 0.0f, 0.0f, kGreen.withAlpha (0.62f), 0.0f, (float) c.getBottom(), false }); g.fillRect (c.reduced (1, 0).withTrimmedTop (14).withTrimmedBottom (manual == 0 ? 3 : 4)); }
        else { const bool green = manual == 0 && k >= 24; g.setColour (green ? Colour (0xfff4ffc0).withAlpha (0.55f) : kGreen.withAlpha (0.55f)); g.fillRoundedRectangle (c.toFloat().reduced (4.5f, 3.0f).withTrimmedBottom (4.0f), 3.0f); }
    }
    // the keys that a controller does not reach in this manual, in the shade
    if (const int mode = modeShown; mode == classic::split || mode == classic::upper || mode == classic::lower)
    {
        const float b = mode != classic::split ? (plays (0) ? 0.0f : (float) getWidth()) : jlimit (0.0f, (float) getWidth(), boundary()); auto r = getLocalBounds().toFloat(); g.setColour (Colours::black.withAlpha (0.30f)); g.fillRect (manual == 0 || mode != classic::split ? r.withRight (b) : r.withLeft (b));
        if (mode == classic::split) { g.setColour (Colour (0xff10120e)); g.fillRect (b - 1.5f, 0.0f, 3.0f, r.getHeight()); Path p; p.addTriangle (b - 9.0f, 0.0f, b + 9.0f, 0.0f, b, 15.0f); g.setColour (kGreen); g.fillPath (p); g.setColour (Colour (0xff10120e)); g.strokePath (p, PathStrokeType (1.5f)); }
    }
}

// ------------------------------------------------------------------ putting them on the front
ClassicWindow::Switch& ClassicWindow::put (Switch* s, Rectangle<int> where, Point<int> from, Image on, const String& tip, std::function<bool()> isOn, std::function<void()> press)
{
    s->setBounds (where); s->from = from; s->on = on; s->setTooltip (tip); s->isOn = std::move (isOn); s->press = std::move (press); s->setMouseCursor (MouseCursor::PointingHandCursor); s->setRepaintsOnMouseActivity (true); return *s;
}
ClassicWindow::Switch& ClassicWindow::lampOf (Point<int> c, Image on, Point<int> origin, const String& tip, std::function<bool()> isOn, std::function<void()> press)
{
    auto* s = switches.add (new Switch); const auto r = Rectangle<int> (18, 18).withCentre (c); put (s, r.translated (0, kHead), r.getPosition() - origin, on, tip, std::move (isOn), std::move (press)); addAndMakeVisible (s); return *s;
}
void ClassicWindow::choose (const String& id, int i) { if (auto* p = proc.apvts.getParameter (id)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); p->endChangeGesture(); } }
ScreenField& ClassicWindow::field (Component& on, Rectangle<int> r, const String& id, const char* name, const char* tip) { auto* f = fields.add (new ScreenField (proc.apvts, id, name, tip)); f->setBounds (r); on.addAndMakeVisible (f); return *f; }
ClassicWindow::Pad& ClassicWindow::pad (Component& on, Rectangle<int> r, const String& text, const String& tip, std::function<void()> press, std::function<bool()> isOn)
{
    auto* k = pads.add (new Pad); k->setBounds (r); k->text = text; k->setTooltip (tip); k->press = std::move (press); k->isOn = std::move (isOn); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); on.addAndMakeVisible (k); return *k;
}
void ClassicWindow::buildFront()
{
    const Point<int> hood { 520, 100 };      // the corner of hood_on.jpg
    for (int i = 0; i < 8; ++i)
    {
        const bool bal = i == 7; auto* k = dials.add (new Knob (*this, bal ? "balance" : kFx[i].knob)); k->setBounds (Rectangle<int> (60, 60).withCentre ({ roundToInt (955.0f + 54.5f * (float) i), kHead + 68 })); k->setTooltip (bal ? String ("BALANCE: left, more of the upper manual; right, more of the lower") : k->param.getName (40) + ". " + kFx[i].other + (i == 4 ? " are" : " is") + " in SOUND"); addAndMakeVisible (k);
        if (! bal) for (int m = 0; m < 2; ++m) { const String id = String (kFx[i].id) + (m == 0 ? "u" : "l"); lampOf ({ roundToInt (955.0f + 54.5f * (float) i) + (m == 0 ? -9 : 9), 118 }, hoodOn, hood, String (kFx[i].name) + (m == 0 ? " on the UPPER manual" : " on the LOWER manual"), [this, id] { return choice (id) != 0; }, [this, id, i, m] { choose (id, choice (id) == 0); say (String (kFx[i].name) + (m == 0 ? "   UPPER " : "   LOWER ") + (choice (id) != 0 ? "ON" : "OFF")); }); }
    }
    static const char* tip[] { "Every key plays the two manuals", "The left of your keyboard plays the lower manual and the right the upper. The green mark over the keys says where: drag it", "Your keyboard plays the upper manual", "Your keyboard plays the lower manual", "The lower manual keeps its last chord. With BOTH, chords of three keys or more go to the lower and stay, and what you play over them is the upper alone" };
    for (int i = 0; i < 5; ++i)
    {
        const auto r = Rectangle<int> (60, 34).withCentre ({ 551 + 62 * i, 121 }); auto* s = switches.add (new Switch); put (s, r.translated (0, kHead), r.getPosition() - hood, hoodOn, tip[i], [this, i] { return i == 4 ? choice ("hold") != 0 : choice ("keys") == i; }, [this, i] { if (i == 4) choose ("hold", choice ("hold") == 0); else choose ("keys", i); }); addAndMakeVisible (s);
    }
    for (int m = 0; m < 2; ++m)
    {
        const int y = kHead + kStripY[m]; strips[m].setBounds (kStripX, y, kStripW, kStripH); addAndMakeVisible (strips[m]); selectors[m].setBounds (kSelX, y, kSelW, kStripH); selectors[m].setTooltip ("The machine of this manual: click its symbol, turn the knob, or click it for the list"); selectors[m].setMouseCursor (MouseCursor::PointingHandCursor); addAndMakeVisible (selectors[m]);
        auto& k = manuals[m]; const String c (m == 0 ? "u" : "l"); k.setBounds (54, kHead + (m == 0 ? 278 : 542), 1332, m == 0 ? 142 : 168); k.whites = picture ("keys_" + c + "1"); k.blacks = picture ("keys_" + c + "2"); addAndMakeVisible (k);
        for (int o = 0; o < 5; ++o) lampOf ({ 502 + 22 * o, kStripY[m] + 54 }, picture (c + "_oct"), { 480, kStripY[m] + 40 }, o == 2 ? String ("At its own pitch") : String (std::abs (o - 2)) + (o == 1 || o == 3 ? " octave " : " octaves ") + (o < 2 ? "down" : "up"), [this, c, o] { return choice (c + "oct") == o - 2; }, [this, c, o] { choose (c + "oct", o - 2); });
    }
}
void ClassicWindow::buildSteps()
{
    static const char* modes[] { "OFF", "UP", "DOWN", "UP DOWN", "RANDOM", "AS PLAYED", "STEPS", "ONE KEY" }; int x = 16;
    for (int i = 0; i < 8; ++i) { pad (stepBox, { x, 10, 80, 34 }, modes[i], i == 0 ? "The keys play it" : i < 6 ? "Arpeggiator: the order in which it plays the keys you hold" : i == 6 ? "The pattern below, from the key you hold" : "Every key you press plays the next note of the pattern", [this, i] { choose ("arpmode", i); }, [this, i] { return choice ("arpmode") == i; }); x += i == 0 || i == 5 ? 90 : 82; }
    { const std::tuple<const char*, const char*, const char*> f[] { { "stepsto", "PLAYS", "Which manual the arpeggiator and the steps play. The keys of that one feed them, and the other stays free" }, { "arprate", "STEP", "How long a step is" }, { "arpgate", "GATE", "How long its notes are held" }, { "arpswing", "SWING", "Every other step comes later" }, { "arpoct", "OCTAVES", "How many octaves the arpeggio covers" }, { "arplatch", "HOLD", "It goes on when you let go of the keys" } }; x += 10; for (auto& [id, name, tip] : f) { field (stepBox, { x, 10, 118, 34 }, id, name, tip); x += 120; } }
    // ---- left: the pattern, and what writes one by itself
    const int w = 226, h = 29; int y = 54; auto half = [&] (int i) { return Rectangle<int> (16 + i * w / 2, y, w / 2, h); };
    field (stepBox, half (0), "pattern", "PATTERN", "The pattern in the grid. While one plays, another waits for its end"); { auto* f = fields.add (new ScreenField ("STEPS", "How many steps it has: drag", [this] { return grid.length(); }, [this] (int n) { grid.setLength (n); }, 1, acid::kSteps)); f->setBounds (half (1)); stepBox.addAndMakeVisible (f); } y += h + 2;
    { const std::tuple<const char*, const char*, int, int> m[] { { "<", "Everything a step earlier", -1, 0 }, { ">", "Everything a step later", 1, 0 }, { "v", "Everything a semitone down", 0, -1 }, { "^", "Everything a semitone up", 0, 1 } }; for (int i = 0; i < 4; ++i) { const auto [t, tip, st, no] = m[i]; pad (stepBox, { 16 + i * w / 4, y, w / 4, h }, t, tip, [this, st = st, no = no] { grid.shift (st, no); }); } } y += h + 12;
    pad (stepBox, { 16, y, w, 52 }, "RANDOM", "A new pattern out of nowhere, with what is set below. UNDO brings the old one back", [this] { grid.remember(); proc.bank.randomise (proc.chosen(), proc.dice()); }).big = true; y += 56;
    field (stepBox, { 16, y, w, h }, "scale", "SCALE", "The notes RANDOM and MUTATE choose from"); y += h; field (stepBox, { 16, y, w, h }, "density", "DENSITY", "How many of the steps have a note"); y += h;
    field (stepBox, half (0), "rndacc", "ACCENTS", "How many of the new notes have an accent"); field (stepBox, half (1), "rndslide", "SLIDES", "How many of them slide"); y += h + 5;
    pad (stepBox, { 16, y, w, 34 }, "MUTATE", "Changes a few steps and leaves the rest: press it again and again", [this] { grid.remember(); proc.bank.mutate (proc.chosen(), proc.dice()); });
    // ---- right: what is done to it, and the grid
    { const std::tuple<const char*, const char*, std::function<void()>> acts[] { { "UNDO", "Undo the last change to a pattern", [this] { grid.undo(); } }, { "REDO", "Redo it", [this] { grid.redo(); } }, { "COPY", "Copy this pattern", [this] { grid.copy(); } }, { "PASTE", "Paste it into this one", [this] { grid.paste(); } }, { "DOUBLE", "Twice as long: the second half repeats the first", [this] { grid.twice(); } }, { "REVERSE", "The notes in the opposite order", [this] { grid.reverse(); } }, { "CLEAR", "Empty the pattern", [this] { grid.clear(); } }, { "DRAG AS MIDI", "Drag it to a track of your DAW", {} } };
      for (int i = 0; i < 8; ++i) { auto& k = pad (stepBox, { 256 + 62 + 92 * i, 54, i == 7 ? 116 : 88, 26 }, std::get<0> (acts[i]), std::get<1> (acts[i]), std::get<2> (acts[i])); if (i == 7) k.drag = [this] { DragAndDropContainer::performExternalDragDropOfFiles ({ proc.exportMidi (proc.chosen()).getFullPathName() }, false, this); }; } }
    grid.setBounds (256, 84, kW - 272, 288); stepBox.addAndMakeVisible (grid);
}
void ClassicWindow::buildSound()
{
    struct Column { const char *a, *aName, *aTip, *b, *bName, *bTip; }; static const Column c[] {
        { "vibspeed", "SPEED", "How fast it goes", "vibdepth", "DEPTH", "How far. The modulation wheel adds more" }, { "percdecay", "DECAY", "How long each key takes to die away", "percrepeat", "REPEAT", "The keys strike again by themselves, faster and faster" }, { "suslength", "LENGTH", "How long a key goes on after you let go", "sussoft", "SOFT", "The keys take longer to come in" }, { "gliderange", "RANGE", "How far from the note it starts, in semitones", "glidetime", "TIME", "How long it takes to arrive" }, { "ensslow", "SLOW", "The wide, slow part of the ensemble of the string machine", "ensfast", "FAST", "The quick shimmer" }, { "wahtune", "TUNE", "Where it is", "wahauto", "AUTO", "It moves by itself, faster and faster" }, { "springlevel", "LEVEL", "How much of them", "springtone", "TONE", "Darker or brighter" } };
    const int w = 146; for (int i = 0; i < 7; ++i)
    {
        const int x = 16 + i * w; field (soundBox, { x, 48, w - 8, 32 }, c[i].a, c[i].aName, c[i].aTip); field (soundBox, { x, 82, w - 8, 32 }, c[i].b, c[i].bName, c[i].bTip); if (i == 4) field (soundBox, { x, 116, w - 8, 32 }, "enswidth", "WIDTH", "How far apart left and right are");
        for (int m = 0; m < 2; ++m) { const String id = String (kFx[i].id) + (m == 0 ? "u" : "l"); pad (soundBox, { x + m * (w - 8) / 2, 158, (w - 8) / 2, 30 }, m == 0 ? "UPPER" : "LOWER", String (kFx[i].name) + (m == 0 ? " on the upper manual" : " on the lower manual"), [this, id] { choose (id, choice (id) == 0); }, [this, id] { return choice (id) != 0; }); }
    }
    static const std::tuple<const char*, const char*, const char*> f[] { { "split", "SPLIT AT", "The first key of the upper manual, with SPLIT" }, { "sync", "SYNC", "ON: the steps and the pedals follow the tempo of your DAW" }, { "channels", "MIDI", "One keyboard for both, shared out by KEYS, or two: channel 1 the upper manual and channel 2 the lower" }, { "tempo", "TEMPO", "While SYNC is off" }, { "velocity", "VELOCITY", "How much the force of the keys counts. None of the originals knew about it" }, { "tune", "TUNE", "A semitone each way" }, { "bendrange", "BEND", "How many semitones the pitch wheel bends" } };
    for (int i = 0; i < 7; ++i) field (soundBox, i == 2 ? Rectangle<int> (1048, 82, 376, 32) : i < 2 ? Rectangle<int> (1048 + 190 * i, 48, 186, 32) : Rectangle<int> (1048 + 190 * ((i - 3) % 2), 116 + 38 * ((i - 3) / 2), 186, 32), std::get<0> (f[i]), std::get<1> (f[i]), std::get<2> (f[i]));
    soundBox.draw = [w] (Graphics& g) { g.setFont (ui::Fonts::get().anton (18.0f)); g.setColour (kGreen); for (int i = 0; i < 7; ++i) g.drawText (kFx[i].name, 20 + i * w, 14, w, 28, Justification::centredLeft); g.drawText ("KEYBOARD", 1052, 14, 200, 28, Justification::centredLeft); };
}

// ------------------------------------------------------------------ the guide: numbers on the front, and what they are below it
namespace
{
struct Help { juce::Point<int> at; const char *title, *text; };      // at: where its number goes in the window; nowhere at 0, 0
const Help kHelp[] {
    { { 376, 14 }, "SOUNDS", "The arrows go from one to the next, and the name opens the list. A and B keep two versions of a sound, to compare them." },
    { { 508, 171 }, "ONE KEYBOARD, TWO MANUALS", "BOTH plays the two at once. SPLIT shares your keyboard out: drag the green mark over the keys. UP and LO play one alone. HOLD keeps the chord of the lower." },
    { { 187, 216 }, "THE MACHINE", "Each manual has its own: click a symbol, or the knob for the list. Se is the string machine, and Mx takes registers from them all." },
    { { 1400, 268 }, "REGISTERS", "They make the sound, and with none there is silence. Click a tab to put it in or take it out. Pull a drawbar down for more of it." },
    { { 922, 100 }, "EFFECTS", "A knob for how much, and two lamps for where: the left one is the upper manual and the right one the lower. SOUND has the rest of their controls." },
    { { 1336, 84 }, "BALANCE", "To the left, more of the upper manual. To the right, more of the lower. VOLUME, at the top, moves both." },
    { { 1188, 60 }, "MORE, INSIDE", "SEQ: arpeggiator and step sequencer. SOUND: every effect, and how the keys behave. PEDALS: a row of them. ADVANCED: EQ, with a SOLO for each band, analyser and limiter." },
    { {}, "IT GOES ON WHEN YOU LET GO?", "Look at the drawbar SU of the string machine, at the lamps of SUSTAIN and SPRINGS, and at HOLD, here and in SEQ." } };
void badge (Graphics& g, Point<int> c, const String& t, bool rim) { const auto r = Rectangle<float> (22.0f, 22.0f).withCentre (c.toFloat()); if (rim) { g.setColour (kCream); g.fillEllipse (r.expanded (2.0f)); } g.setColour (rim ? kDark : kGreen); g.fillEllipse (r); g.setColour (rim ? kGreen : kDark); g.setFont (bold (13.0f)); g.drawText (t, r, Justification::centred, false); }
}
void ClassicWindow::buildGuide()
{
    guideBox.draw = [] (Graphics& g)
    {
        for (int i = 0; i < 8; ++i)
        {
            const auto& h = kHelp[i]; const int x = 24 + 352 * (i % 4), y = 20 + 154 * (i / 4); badge (g, { x + 11, y + 13 }, i == 7 ? String ("?") : String (i + 1), false); g.setColour (kGreen); g.setFont (ui::Fonts::get().anton (18.0f)); g.drawText (h.title, x + 32, y, 300, 26, Justification::centredLeft);
            AttributedString s; s.setLineSpacing (3.0f); s.append (h.text, ui::Fonts::get().interBold (13.5f), Colour (0xffd6d9ce)); s.draw (g, Rectangle<float> ((float) x + 32.0f, (float) y + 32.0f, 292.0f, 116.0f));
        }
    };
}

// ------------------------------------------------------------------ the window
ClassicWindow::ClassicWindow (ClassicProcessor& p) : proc (p), grid (p.apvts, p.bank, ink()), pedals (p.apvts, p.row, kGreen), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf); getProperties().set ("accent", kGreen.toString()); face = picture ("face"); hoodOn = picture ("hood_on"); knobs = picture ("knob");
    addAndMakeVisible (presets); addAndMakeVisible (compare); addAndMakeVisible (sizeBtn); presets.onStep = [this] (int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n); showPreset(); }; presets.onOpen = [this] { presetMenu(); };
    field (*this, { 146, 9, 168, 32 }, "volume", "VOLUME", "Volume");
    { const std::tuple<const char*, const char*, int> d[Guide] { { "SEQ", "The arpeggiator and the sequencer", 72 }, { "SOUND", "All of the effects, and how the keys behave", 84 }, { "PEDALS", "The pedals. Hidden, they keep working", 88 }, { "ADVANCED", "Analyser, six-band EQ and limiter", 104 } }; int x = 1004; for (int i = 0; i < Guide; ++i) { auto [t, tip, w] = d[i]; pad (*this, { x, 10, w, 30 }, t, tip, [this, i] { open (drawer == i ? -1 : i); }, [this, i] { return drawer == i; }); x += w + 4; } pad (*this, { x, 12, 26, 26 }, "?", "What everything is, in short", [this] { open (drawer == Guide ? -1 : Guide); }, [this] { return drawer == Guide; }); }
    buildFront(); buildSteps(); buildSound(); buildGuide(); advPanel.setWaveView (true); fxBox.addAndMakeVisible (pedals); advBox.addAndMakeVisible (advPanel);
    Component* const boxes[kDrawers] { &stepBox, &soundBox, &fxBox, &advBox, &guideBox }; for (int d = 0; d < kDrawers; ++d) { addChildComponent (boxes[d]); boxes[d]->setBounds (0, kH - kTall[d], kW, kTall[d]); } advPanel.setBounds (0, 4, kW, 480);
    pedals.onSize = [this] { pedals.setTopLeftPosition ((kW - pedals.getWidth()) / 2, 10); }; pedals.setOpen (true); pedals.onSize();
    setSize (kW, kH); showPreset(); open (jlimit (-1, kDrawers - 1, (int) proc.apvts.state.getProperty ("drawer", -1))); refresh(); startTimerHz (30);
}
ClassicWindow::~ClassicWindow() { for (auto& k : manuals) k.go (-1, 0.0f); setLookAndFeel (nullptr); }
void ClassicWindow::open (int d)
{
    drawer = d; repaint(); proc.apvts.state.setProperty ("drawer", d == Guide ? -1 : d, nullptr); if (d == Fx && ! pedals.isOpen()) pedals.setOpen (true); advPanel.setVisible (d == Advanced); Component* const boxes[kDrawers] { &stepBox, &soundBox, &fxBox, &advBox, &guideBox }; for (int i = 0; i < kDrawers; ++i) { boxes[i]->setVisible (i == d); if (i == d) boxes[i]->toFront (false); } refresh();
}
void ClassicWindow::resized() { sizeBtn.setBounds (1396, 16, 18, 18); compare.setBounds (Rectangle<int> (830, 0, compare.width(), kHead).withSizeKeepingCentre (compare.width(), compare.kHeight)); presets.setBounds (Rectangle<int> (330, 0, 484, kHead).withSizeKeepingCentre (484, 36)); }
void ClassicWindow::paint (Graphics& g)
{
    g.fillAll (kDark); g.setImageResamplingQuality (Graphics::highResamplingQuality); paintMakerLogo (g, { 10, 3, 122, (float) kHead - 6 }); paintMeter (g, { kW - 16, 9, 4, kHead - 18 }, outLv); g.setOpacity (1.0f); g.drawImage (face, Rectangle<float> (0, (float) kHead, (float) kW, (float) kFace));
}
void ClassicWindow::paintOverChildren (Graphics& g) { if (drawer < 0) return; const float y = (float) (kH - kTall[drawer]); g.setGradientFill ({ Colours::black.withAlpha (0.45f), 0.0f, y, Colours::transparentBlack, 0.0f, y - 14.0f, false }); g.fillRect (0.0f, y - 14.0f, (float) kW, 14.0f); if (drawer == Guide) for (int i = 0; i < 7; ++i) badge (g, kHelp[i].at, String (i + 1), true); }
void ClassicWindow::say (const String& s) { saying = true; saidAt = Time::getMillisecondCounter(); presets.show (s, false); }
void ClassicWindow::showPreset() { saying = false; shownPreset = proc.getCurrentProgram(); presets.show (proc.getProgramName (shownPreset), false); }
void ClassicWindow::presetMenu()
{
    PopupMenu m; for (int i = 0; i < proc.getNumPrograms(); ++i) m.addItem (i + 1, proc.getProgramName (i), true, i == proc.getCurrentProgram()); m.setLookAndFeel (&lnf); saying = false; presets.show (proc.getProgramName (proc.getCurrentProgram()), true);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presets).withParentComponent (this), [safe = SafePointer<ClassicWindow> (this)] (int r) { if (! safe) return; if (r > 0) safe->proc.setCurrentProgram (r - 1); safe->showPreset(); });
}
void ClassicWindow::refresh()
{
    if (meterMoved (outLv, proc.outLevel.load())) repaint (kW - 18, 7, 8, kHead - 14); if (shownPreset != proc.getCurrentProgram() || (saying && Time::getMillisecondCounter() - saidAt > 1400)) showPreset();
    for (auto& s : selectors) s.refresh(); for (auto& s : strips) s.refresh(); for (auto& k : manuals) k.refresh(); for (auto* k : dials) k->refresh(); for (auto* s : switches) s->refresh(); for (auto* f : fields) f->refresh(); for (auto* k : pads) k->refresh();
    if (drawer == Steps) grid.refresh(); if (drawer == Fx) pedals.refresh();
}
