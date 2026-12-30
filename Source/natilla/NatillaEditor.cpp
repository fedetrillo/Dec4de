#include "NatillaEditor.h"
#include "NatillaImg.h"

using namespace juce;

namespace
{
const Colour kCustard (0xffdcf02a), kCream (0xfff0f2e4), kDim (0xff969a84), kChoc (0xff161713), kDeep (0xff0c0d0a), kEdge (0xff4a4e38), kLcd (0xff25301f);
Image picture (const char* name) { int size = 0; auto* data = NatillaImg::getNamedResource (name, size); return data != nullptr ? ImageCache::getFromMemory (data, size) : Image(); }
Font bold (float h) { return ui::Fonts::get().interBold (h); }
steps::Ink ink()
{
    steps::Ink i; i.main = kCustard; i.hot = Colour (0xffff8a4c); i.deep = Colour (0xff66701c); i.onMain = Colour (0xff14160c); i.text = Colour (0xffc8ccb4); i.dim = Colour (0xff787c66); i.line = Colour (0xff3c4030); i.field = kDeep; i.white = kCream; i.black = Colour (0xff1c1e17); i.row = Colour (0xff282b22); i.rowDark = Colour (0xff1d1f18); i.beat = Colour (0xff4a4e38); return i;
}
const char* const kNotes[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
constexpr float kKeyW = 60.4f, kKeyX = 419.0f;      // as in blender/n4t1ll4/nat_front2.py, like every other place here
}

// ------------------------------------------------------------------ the calculator
void NatillaWindow::Calculator::put (double v)
{
    if (! std::isfinite (v) || std::abs (v) > 99999999.0) { shown = "E"; return; }
    int places = 7; for (double a = std::abs (v); a >= 10.0 && places > 0; a /= 10.0) --places; shown = places > 0 ? String (v, places) : String (roundToInt (v)); if (shown.containsChar ('.')) shown = shown.trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); if (shown == "-0") shown = "0";
}
void NatillaWindow::Calculator::press (juce_wchar c)
{
    if (c == 'A') { const double m = memory; *this = {}; memory = m; return; } if (c == 'C') { shown = "0"; fresh = true; return; } if (shown == "E") return;
    if (c == 'n') { shown = shown.startsWithChar ('-') ? shown.substring (1) : shown == "0" ? shown : "-" + shown; return; } if (c == 'r' || c == '%') { const double v = shown.getDoubleValue(); put (c == '%' ? v / 100.0 : v < 0.0 ? INFINITY : std::sqrt (v)); fresh = true; return; }
    if (c == 'm') { memory = 0.0; return; } if (c == 'R') { put (memory); fresh = false; return; } if (c == 'M' || c == 'N') { memory += (c == 'M' ? 1.0 : -1.0) * shown.getDoubleValue(); fresh = true; return; }
    if (CharacterFunctions::isDigit (c)) { if (fresh) { shown = {}; fresh = false; } if (shown.removeCharacters (".-").length() < 8) shown = (shown == "0" && c != '0' ? String() : shown) + String::charToString (c); return; }      // a zero in front stays: 00453200 is a sound
    if (c == '.') { if (fresh) { shown = "0"; fresh = false; } if (! shown.containsChar ('.')) shown << "."; return; }
    const double now = shown.getDoubleValue(); if (op != 0 && ! fresh) { const double a = stored; put (op == '+' ? a + now : op == '-' ? a - now : op == '*' ? a * now : now != 0.0 ? a / now : INFINITY); }
    if (shown == "E") { op = 0; return; } stored = shown.getDoubleValue(); op = c == '=' ? 0 : c; fresh = true;
}

// ------------------------------------------------------------------ pieces
void NatillaWindow::Slide::mouseDown (const MouseEvent& e) { if (gesture) gesture (true); const bool on = std::abs (e.position.x - x()) < 23.0f; grab = on ? e.position.x - x() : 0.0f; was = get(); if (! on) mouseDrag (e); }
void NatillaWindow::Slide::mouseDrag (const MouseEvent& e)
{
    float v = jlimit (0.0f, 1.0f, (e.position.x - grab - from) / (to - from)); if (places > 1) v = std::round (v * (float) (places - 1)) / (float) (places - 1); if (std::abs (v - get()) > 0.0001f) set (v); refresh();
}
void NatillaWindow::Slide::mouseUp (const MouseEvent& e) { if (places > 1 && ! e.mouseWasDraggedSinceMouseDown()) { grab = 0.0f; mouseDrag (e); } if (gesture) gesture (false); }      // a click on a place near the handle
void NatillaWindow::Slide::paint (Graphics& g)
{
    const auto r = Rectangle<float> (46.0f, 32.0f).withCentre ({ x(), 0.5f * (float) getHeight() }); for (int i = 4; --i >= 0;) { g.setColour (Colours::black.withAlpha (0.10f)); g.fillRoundedRectangle (r.reduced (1.0f).translated (2.0f, 3.0f).expanded ((float) i), 4.0f + (float) i); }
    Path p; p.addRoundedRectangle (r.reduced (1.0f), 3.5f); g.reduceClipRegion (p); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.setOpacity (1.0f); g.drawImage (cap, r); if (isMouseOver()) { g.setColour (Colours::white.withAlpha (0.10f)); g.fillRect (r); }
}
void NatillaWindow::Key::paint (Graphics& g) { const auto r = getLocalBounds().toFloat(); if (isMouseButtonDown()) { g.setColour (Colours::black.withAlpha (0.38f)); g.fillRoundedRectangle (r, 3.0f); } else if (isMouseOver()) { g.setColour (Colours::white.withAlpha (0.16f)); g.fillRoundedRectangle (r, 3.0f); } }
void NatillaWindow::Pad::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f); const bool down = isMouseButtonDown(); g.setColour (on ? (down ? kCustard.darker (0.2f) : kCustard) : down ? Colour (0xff4a4e38) : Colour (isMouseOver() ? 0xff34372a : 0xff24261e)); g.fillRoundedRectangle (r, 6.0f); if (! on) { g.setColour (kEdge); g.drawRoundedRectangle (r, 6.0f, 1.0f); }
    g.setColour (on ? kChoc : kCream); if (text.length() == 1 && String ("<>^v").contains (text)) { Path p; p.addTriangle (-3.5f, -4.5f, 4.5f, 0.0f, -3.5f, 4.5f); g.fillPath (p, AffineTransform::rotation (text == ">" ? 0.0f : text == "v" ? MathConstants<float>::halfPi : text == "<" ? MathConstants<float>::pi : -MathConstants<float>::halfPi).translated (r.getCentre())); return; }
    g.setFont (big ? ui::Fonts::get().anton (21.0f) : bold (11.5f)); g.drawText (text, r, Justification::centred, false);
}
// ---- the keys
bool NatillaWindow::Keys::black (int k) { const int n = (kLow + k) % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
Rectangle<int> NatillaWindow::Keys::cap (int k)
{
    int white = 0; for (int i = 0; i < k; ++i) white += ! black (i); const float x = kKeyX + kKeyW * (float) white; return black (k) ? Rectangle<float> (x - 0.5f * kKeyW - 14.0f, 180.0f, 28.0f, 78.0f).toNearestInt() : Rectangle<float> (x - 19.0f, 285.0f, 38.0f, 48.0f).toNearestInt();
}
juce_wchar NatillaWindow::Keys::sign (int k) { if (black (k)) return 0; int n = 0; for (int i = 0; i < k; ++i) n += ! black (i); return "n.0123456789/*-+="[n]; }
int NatillaWindow::Keys::at (Point<int> p) const { const auto q = p + getPosition().translated (0, -kHead); for (int k = 0; k < kKeys; ++k) if (cap (k).expanded (black (k) ? 5 : 8, black (k) ? 4 : 10).contains (q)) return k; return -1; }
float NatillaWindow::Keys::vel (const MouseEvent& e) const { const int k = at (e.getPosition()); if (k < 0) return 0.8f; const auto c = cap (k); return jlimit (0.3f, 1.0f, 0.4f + 0.6f * (float) (e.y + getY() - kHead - c.getY()) / (float) c.getHeight()); }
void NatillaWindow::Keys::go (int k, float v)
{
    if (k == down) return; const int was = std::exchange (down, k); auto& s = owner.proc.keyboardState;
    if (owner.calculating) { if (const auto c = k >= 0 ? sign (k) : 0; c != 0) owner.calc.press (c); owner.refresh(); repaint(); return; }
    if (owner.picking && k >= 0) { if (! black (k)) { int n = 0; for (int i = 0; i < k; ++i) n += ! black (i); if (n >= 2 && n < 12) { owner.pickRhythm (n - 2); return; } } owner.picking = false; }      // after RHYTHM: the names over the keys
    if (was >= 0) s.noteOff (1, kLow + was, 0.0f); if (k >= 0) s.noteOn (1, kLow + k, v); refresh();
}
void NatillaWindow::Keys::refresh()
{
    for (int k = 0; k < kKeys; ++k) { const bool on = owner.calculating ? k == down : k == down || owner.proc.keyboardState.isNoteOnForChannels (0xffff, kLow + k); if (std::exchange (lit[(size_t) k], on) != on) repaint (cap (k).translated (-getX(), kHead - getY()).expanded (6)); }
}
void NatillaWindow::Keys::paint (Graphics& g)
{
    for (int k = 0; k < kKeys; ++k) if (lit[(size_t) k])
    {
        const auto r = cap (k).translated (-getX(), kHead - getY()).toFloat(); g.setColour (black (k) ? Colour (0xffff8a3c).withAlpha (0.55f) : Colour (0xffff9a4a).withAlpha (0.55f)); g.fillRoundedRectangle (r.reduced (1.0f), 4.0f); g.setColour (Colour (0xff14160c).withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (1.5f), 4.0f, 2.0f);
    }
}
// ---- the screen
void NatillaWindow::Lcd::digit (Graphics& g, Rectangle<float> r, juce_wchar c)
{
    static constexpr int on[] { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f }; const int s = c >= '0' && c <= '9' ? on[c - '0'] : c == '-' ? 0x40 : c == 'E' ? 0x79 : c == 'A' ? 0x5c : 0;      // A, one's own: a small o
    const float w = r.getWidth(), h = r.getHeight(), t = 0.17f * w; auto seg = [&] (int i, float x0, float y0, float x1, float y1)
    {
        g.setColour (kLcd.withAlpha ((s >> i & 1) != 0 ? 0.92f : 0.055f)); Path p; const Point<float> a (r.getX() + x0 * w, r.getY() + y0 * h), b (r.getX() + x1 * w, r.getY() + y1 * h); const auto d = (b - a) / a.getDistanceFrom (b), n = Point<float> (-d.y, d.x) * (0.5f * t), e = d * (0.5f * t), q = d * 1.1f;
        p.startNewSubPath (a + q); p.lineTo (a + q + e + n); p.lineTo (b - q - e + n); p.lineTo (b - q); p.lineTo (b - q - e - n); p.lineTo (a + q + e - n); p.closeSubPath(); g.fillPath (p);
    };
    static constexpr float l = 0.09f, rr = 0.91f, u = 0.05f, m = 0.5f, b = 0.95f; seg (0, l, u, rr, u); seg (1, rr, u, rr, m); seg (2, rr, m, rr, b); seg (3, l, b, rr, b); seg (4, l, m, l, b); seg (5, l, u, l, m); seg (6, l, m, rr, m);
}
void NatillaWindow::Lcd::refresh()
{
    static const char* what[] { "SOUND", "ATTACK", "DECAY", "LEVEL", "TIME", "RELEASE", "VIBRATO", "TREMOLO" }; auto& p = owner.proc; String a, b, c; const int mode = owner.modePlace(); if (noteLeft > 0) --noteLeft;
    if (mode == 3) {}
    else if (mode == 2) { a = owner.calc.shown; b = "CAL"; if (owner.calc.memory != 0.0) b << "  M"; const auto o = owner.calc.op; c = o == 0 ? String() : String::charToString (o == '*' ? (juce_wchar) 0xd7 : o == '/' ? (juce_wchar) 0xf7 : o); }
    else
    {
        a = p.code(); const int n = p.lastNote.load(), beat = p.beatNow.load(), d = held >= 0 ? held : over; if (owner.picking) b = "RHYTHM: PRESS ITS KEY"; else if (noteLeft > 0) b = note; else if (d >= 0) b = what[d]; else if (mode == 1) b = "REC  " + String (p.bank.get (p.chosen()).length); else if (p.autoPlay.load()) b = "AUTO  " + steps::Bank::name (p.chosen()); else if (n >= 0) b = String (kNotes[n % 12]) + String (n / 12 - 2);
        if (beat >= 0) c = String::repeatedString (String::charToString (0x25cf), 1 + beat % 4); if (! owner.picking && b.length() < 9) c = p.apvts.getParameter ("rhythm")->getCurrentValueAsText() + (c.isEmpty() ? "" : " " + c);
    }
    if (a != big || b != small || c != right) { big = a; small = b; right = c; repaint(); }
}
void NatillaWindow::Lcd::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); g.setColour (kLcd); g.setFont (bold (10.0f)); g.drawText (small, r.withHeight (19).withTrimmedLeft (12), Justification::centredLeft, false); g.drawText (right, r.withHeight (19).withTrimmedRight (12), Justification::centredRight, false);
    const bool cal = owner.modePlace() == 2; const auto digits = cal ? big.removeCharacters (".").paddedLeft (' ', 8).getLastCharacters (8) : big; int dot = -1; if (cal) dot = 7 - (big.containsChar ('.') ? big.length() - 1 - big.indexOfChar ('.') : 0);
    for (int i = 0; i < 8; ++i)
    {
        const auto c = Rectangle<float> (17.5f, 32.0f).withCentre ({ 21.0f + 26.5f * (float) i, 40.0f }); if (! cal && (i == over || i == held)) { g.setColour (kLcd.withAlpha (0.13f)); g.fillRoundedRectangle (c.expanded (3.5f, 3.5f), 3.0f); }
        digit (g, c, i < digits.length() ? digits[i] : ' '); if (i == dot) { g.setColour (kLcd); g.fillEllipse (Rectangle<float> (3.8f, 3.8f).withCentre ({ c.getRight() + 4.5f, c.getBottom() - 1.0f })); }
    }
}
void NatillaWindow::Lcd::move (int i, int to) { const int top = i == 0 ? 10 : 9; to = jlimit (0, top, to); if (owner.choice (NatillaProcessor::kDigit[i]) != to) owner.choose (NatillaProcessor::kDigit[i], to, held < 0); refresh(); }
void NatillaWindow::Lcd::mouseMove (const MouseEvent& e) { const int i = owner.modePlace() >= 2 ? -1 : at (e.x); if (std::exchange (over, i) != i) repaint(); setMouseCursor (i >= 0 ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor); }
void NatillaWindow::Lcd::mouseDown (const MouseEvent& e) { held = owner.modePlace() >= 2 ? -1 : at (e.x); if (held < 0) return; start = owner.choice (NatillaProcessor::kDigit[held]); owner.proc.apvts.getParameter (NatillaProcessor::kDigit[held])->beginChangeGesture(); repaint(); }
void NatillaWindow::Lcd::mouseDrag (const MouseEvent& e) { if (held >= 0) move (held, start - roundToInt ((float) e.getDistanceFromDragStartY() / 9.0f)); }
void NatillaWindow::Lcd::mouseUp (const MouseEvent&) { if (held >= 0) owner.proc.apvts.getParameter (NatillaProcessor::kDigit[held])->endChangeGesture(); held = -1; repaint(); }
void NatillaWindow::Lcd::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { if (const int i = at (e.x); i >= 0 && held < 0 && owner.modePlace() < 2 && std::abs (w.deltaY) > 0.01f) move (i, owner.choice (NatillaProcessor::kDigit[i]) + (w.deltaY > 0 ? 1 : -1)); }
String NatillaWindow::Lcd::getTooltip()
{
    static const char* t[] { "SOUND: which of the waves. Drag any digit up or down", "ATTACK: 0 at once, 9 slow", "DECAY: how long it takes to fall to LEVEL", "LEVEL: where it stays", "TIME: how long LEVEL lasts. 9: as long as the key is down", "RELEASE: how long it goes on when you let go", "VIBRATO: the higher, the deeper and slower", "TREMOLO: the higher, the slower" };
    return owner.calculating ? "Type eight figures and move the slide of sounds to ADSR: they are a sound. 00453200 is the piano" : over >= 0 ? t[over] : "";
}
// ---- one's own wave
void NatillaWindow::Wave::mouseDown (const MouseEvent& e) { owner.proc.apvts.getParameter ("own")->beginChangeGesture(); held = true; last = -1; put (e); owner.choose ("wave", decade::toy::own); }
void NatillaWindow::Wave::mouseUp (const MouseEvent&) { if (std::exchange (held, false)) owner.proc.apvts.getParameter ("own")->endChangeGesture(); }
void NatillaWindow::Wave::put (const MouseEvent& e)
{
    const int c = jlimit (0, 15, e.x * 16 / jmax (1, getWidth())); int v = owner.choice ("own"); if (last < 0) last = c; for (int k = jmin (c, last); k <= jmax (c, last); ++k) v = e.y < getHeight() / 2 ? v | 1 << k : v & ~(1 << k); last = c; owner.choose ("own", v, false); refresh();
}
void NatillaWindow::Wave::paint (Graphics& g)
{
    const auto all = getLocalBounds().toFloat(); g.setColour (kDeep); g.fillRoundedRectangle (all, 5.0f); const float w = all.getWidth() / 16.0f, hi = 0.2f * all.getHeight(), lo = 0.8f * all.getHeight(); g.setColour (kEdge.withAlpha (0.5f)); for (int i = 1; i < 16; ++i) g.fillRect (w * (float) i, 6.0f, i % 4 ? 0.7f : 1.6f, all.getHeight() - 12.0f);
    Path p; for (int i = 0; i < 16; ++i) { const float y = (shown >> i & 1) != 0 ? hi : lo; g.setColour (kCustard.withAlpha (0.16f)); if (y == hi) g.fillRect (w * (float) i, hi, w, lo - hi); if (i == 0) p.startNewSubPath (0, y); else p.lineTo (w * (float) i, y); p.lineTo (w * (float) (i + 1), y); } g.setColour (kCustard); g.strokePath (p, PathStrokeType (3.0f, PathStrokeType::mitered));
}

// ------------------------------------------------------------------ putting them on the front
NatillaWindow::Slide& NatillaWindow::slide (int a, int b, int places, const char* tip, std::function<float()> get, std::function<void (float)> set, std::function<void (bool)> gesture, std::function<void()> home)
{
    auto* s = slides.add (new Slide); s->setBounds (a - 30, kHead + 66 - 22, b - a + 60, 44); s->from = 30.0f; s->to = (float) (b - a) + 30.0f; s->places = places; s->cap = cap; s->get = std::move (get); s->set = std::move (set); s->gesture = std::move (gesture); s->home = std::move (home); s->setTooltip (tip); s->setMouseCursor (MouseCursor::LeftRightResizeCursor); s->setRepaintsOnMouseActivity (true); addAndMakeVisible (s); return *s;
}
NatillaWindow::Slide& NatillaWindow::slide (int a, int b, int places, const char* id, const char* tip)
{
    auto* p = proc.apvts.getParameter (id); return slide (a, b, places, tip, [p] { return p->getValue(); }, [this, p] (float v) { p->setValueNotifyingHost (v); lcd.say (p->getName (20).toUpperCase() + "  " + p->getCurrentValueAsText()); }, [p] (bool on) { if (on) p->beginChangeGesture(); else p->endChangeGesture(); }, [p] { p->setValueNotifyingHost (p->getDefaultValue()); });
}
NatillaWindow::Key& NatillaWindow::key (int x, int y, int w, int h, const char* tip, std::function<void (bool)> press)
{
    auto* k = keys.add (new Key); k->setBounds (Rectangle<int> (w, h).withCentre ({ x, y + kHead })); k->setTooltip (tip); k->press = std::move (press); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); addAndMakeVisible (k); return *k;
}
void NatillaWindow::choose (const char* id, int i, bool gesture) { if (auto* p = proc.apvts.getParameter (id)) { if (gesture) p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); if (gesture) p->endChangeGesture(); } }
ScreenField& NatillaWindow::field (Component& on, Rectangle<int> r, const char* id, const char* name, const char* tip) { auto* f = fields.add (new ScreenField (proc.apvts, id, name, tip)); f->setBounds (r); on.addAndMakeVisible (f); return *f; }
NatillaWindow::Pad& NatillaWindow::pad (Component& on, Rectangle<int> r, const String& text, const String& tip, std::function<void()> press, std::function<bool()> isOn)
{
    auto* k = pads.add (new Pad); k->setBounds (r); k->text = text; k->setTooltip (tip); k->press = std::move (press); k->isOn = std::move (isOn); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); on.addAndMakeVisible (k); return *k;
}
// PIANO, FANTASY, VIOLIN, FLUTE and GUITAR while they are as they were made; anything else is ADSR
int NatillaWindow::soundPlace() const { const auto c = proc.code(); for (int i = 0; i < 5; ++i) if (c == NatillaProcessor::factoryCode (i)) return i; return 5; }
int NatillaWindow::modePlace() const { return choice ("power") == 0 ? 3 : calculating ? 2 : proc.isRecording() ? 1 : 0; }
void NatillaWindow::setMode (int m)
{
    board.go (-1, 0); picking = false; if (m == 1 && ! proc.isRecording()) grid.remember(); calculating = m == 2; proc.record (m == 1); if (m == 1) proc.autoPlay.store (false); if ((m != 3) != (choice ("power") != 0)) choose ("power", m != 3); refresh();
}
void NatillaWindow::pickRhythm (int i) { picking = false; choose ("rhythm", i); if (! proc.rhythmGoes()) proc.pressStart(); refresh(); }
void NatillaWindow::buildFront()
{
    slide (712, 804, 0, "volume", "Volume"); slide (890, 982, 0, "balance", "Left: only the rhythm. Right: only the melody"); slide (1070, 1118, 3, "octave", "Octave of the keys");
    slide (1194, 1270, 6, "Five of its sounds, and ADSR: yours. Drag the figures on the screen to make it. The rest of its sounds are in SOUND", [this] { return (float) soundPlace() / 5.0f; }, [this] (float v)
    {
        const int i = roundToInt (5.0f * v); if (i < 5) { proc.setCode (NatillaProcessor::factoryCode (i)); return; } if (calculating) { proc.setCode (calc.shown.removeCharacters (".-E").paddedRight ('0', 8)); setMode (0); return; } proc.setCode (proc.apvts.state.getProperty ("mine", "30099900").toString());
    });
    slide (1340, 1390, 4, "PLAY. REC: what you play goes into the pattern, a step for each note. CAL: a calculator. OFF: silence", [this] { return (float) modePlace() / 3.0f; }, [this] (float v) { setMode (roundToInt (3.0f * v)); });
    auto both = [this] (juce_wchar sum, std::function<void()> f) { return [this, sum, f] (bool down) { if (! down) return; if (calculating) calc.press (sum); else if (choice ("power") != 0) f(); refresh(); }; };
    key (755, 128, 17, 40, "RESET: the sound as it was stored. AC: the sum from the start", both ('A', [this] { proc.setCurrentProgram (proc.getCurrentProgram()); lcd.say ("RESET"); }));
    key (815, 128, 17, 40, "DEL: takes the last note of the pattern away. C: the figure", both ('C', [this] { grid.change ([] (acid::Pattern& p) { if (p.length > 1) { p.steps[(size_t) --p.length] = {}; } else p.steps[0] = {}; }); lcd.say ("DEL  " + String (proc.bank.get (proc.chosen()).length)); }));
    auto tempo = [this] (int by) { choose ("sync", 0); choose ("tempo", jlimit (40, 400, choice ("tempo") + by)); lcd.say ("TEMPO  " + String (choice ("tempo"))); };
    key (876, 128, 17, 40, "Faster, and no longer with your DAW: SYNC is in SOUND", both ('r', [tempo] { tempo (4); })); key (936, 128, 17, 40, "Slower, and no longer with your DAW: SYNC is in SOUND", both ('%', [tempo] { tempo (-4); }));
    key (996, 128, 17, 40, "Starts and stops the rhythm. Just after starting it, a white key chooses which: their names are over them", [this] (bool down) { if (! down || calculating || choice ("power") == 0) return; proc.pressStart(); picking = proc.rhythmGoes(); pickedAt = Time::getMillisecondCounter(); refresh(); });
    key (1057, 128, 17, 40, "ML-C: empties the pattern. UNDO in SYNTH SEQ brings it back. MC: the memory", both ('m', [this] { grid.clear(); lcd.say ("CLEAR  " + steps::Bank::name (proc.chosen())); }));
    key (1117, 128, 17, 40, "MUSIC: the next of the sixteen patterns. MR: what is in the memory", both ('R', [this] { choose ("pattern", (proc.chosen() + 1) % acid::kPatterns); lcd.say ("MUSIC  " + steps::Bank::name (proc.chosen())); }));
    key (1178, 128, 17, 40, "The pattern plays by itself, and the keys are free to play over it. Again: it stops", both ('N', [this] { proc.autoPlay.store (! proc.autoPlay.load()); }));
    for (int x : { 1306, 1380 }) key (x, 131, 42, 50, "Each press plays the next note of the pattern: a tune with two fingers", [this] (bool down) { if (calculating) { if (down) calc.press ('M'); } else if (choice ("power") != 0) proc.oneKey (down); refresh(); });
}
void NatillaWindow::buildSteps()
{
    static const char* modes[] { "OFF", "UP", "DOWN", "UP DOWN", "RANDOM", "AS PLAYED", "STEPS", "ONE KEY" }; int x = 16;
    for (int i = 0; i < 8; ++i) { pad (stepBox, { x, 8, 92, 34 }, modes[i], i == 0 ? "The keys play it" : i < 6 ? "Arpeggiator: the order in which it plays the keys you hold" : i == 6 ? "The pattern below, from the key you hold" : "Every key you press plays the next note of the pattern", [this, i] { choose ("arpmode", i); }, [this, i] { return choice ("arpmode") == i; }); x += i == 0 || i == 5 ? 102 : 94; }
    { const std::tuple<const char*, const char*, const char*> f[] { { "arprate", "STEP", "How long a step is" }, { "arpgate", "GATE", "How long its notes are held" }, { "arpswing", "SWING", "Every other step comes later" }, { "arpoct", "OCTAVES", "How many octaves the arpeggio covers" }, { "arplatch", "HOLD", "It goes on when you let go of the keys" } }; x += 10; for (auto& [id, name, tip] : f) { field (stepBox, { x, 8, 125, 34 }, id, name, tip); x += 127; } }
    // ---- left: the pattern, and what writes one by itself
    const int w = 226, h = 29; int y = 52; auto half = [&] (int i) { return Rectangle<int> (16 + i * w / 2, y, w / 2, h); };
    field (stepBox, half (0), "pattern", "PATTERN", "The pattern in the grid. While one plays, another waits for its end"); { auto* f = fields.add (new ScreenField ("STEPS", "How many steps it has: drag", [this] { return grid.length(); }, [this] (int n) { grid.setLength (n); }, 1, acid::kSteps)); f->setBounds (half (1)); stepBox.addAndMakeVisible (f); } y += h + 2;
    { const std::tuple<const char*, const char*, int, int> m[] { { "<", "Everything a step earlier", -1, 0 }, { ">", "Everything a step later", 1, 0 }, { "v", "Everything a semitone down", 0, -1 }, { "^", "Everything a semitone up", 0, 1 } }; for (int i = 0; i < 4; ++i) { const auto [t, tip, st, no] = m[i]; pad (stepBox, { 16 + i * w / 4, y, w / 4, h }, t, tip, [this, st = st, no = no] { grid.shift (st, no); }); } } y += h + 12;
    pad (stepBox, { 16, y, w, 52 }, "RANDOM", "A new pattern out of nowhere, with what is set below. UNDO brings the old one back", [this] { grid.remember(); proc.bank.randomise (proc.chosen(), proc.dice()); }).big = true; y += 56;
    field (stepBox, { 16, y, w, h }, "scale", "SCALE", "The notes RANDOM and MUTATE choose from"); y += h; field (stepBox, { 16, y, w, h }, "density", "DENSITY", "How many of the steps have a note"); y += h;
    field (stepBox, half (0), "rndacc", "ACCENTS", "How many of the new notes have an accent"); field (stepBox, half (1), "rndslide", "SLIDES", "How many of them slide"); y += h + 5;
    pad (stepBox, { 16, y, w, 34 }, "MUTATE", "Changes a few steps and leaves the rest: press it again and again", [this] { grid.remember(); proc.bank.mutate (proc.chosen(), proc.dice()); });
    // ---- right: what is done to it, and the grid
    { const std::tuple<const char*, const char*, std::function<void()>> acts[] { { "UNDO", "Undo the last change to a pattern", [this] { grid.undo(); } }, { "REDO", "Redo it", [this] { grid.redo(); } }, { "COPY", "Copy this pattern", [this] { grid.copy(); } }, { "PASTE", "Paste it into this one", [this] { grid.paste(); } }, { "DOUBLE", "Twice as long: the second half repeats the first", [this] { grid.twice(); } }, { "REVERSE", "The notes in the opposite order", [this] { grid.reverse(); } }, { "CLEAR", "Empty the pattern", [this] { grid.clear(); } }, { "DRAG AS MIDI", "Drag it to a track of your DAW", {} } };
      for (int i = 0; i < 8; ++i) { auto& k = pad (stepBox, { 256 + 62 + 92 * i, 52, i == 7 ? 116 : 88, 26 }, std::get<0> (acts[i]), std::get<1> (acts[i]), std::get<2> (acts[i])); if (i == 7) k.drag = [this] { DragAndDropContainer::performExternalDragDropOfFiles ({ proc.exportMidi (proc.chosen()).getFullPathName() }, false, this); }; } }
    grid.setBounds (256, 82, kW - 272, 284); stepBox.addAndMakeVisible (grid);
}
// ---- the second sequencer: only the drums, each with its own sound and its own way out
void NatillaWindow::buildDrums()
{
    const int w = 226; int y = 8; auto& f = field (drumBox, { 16, y, w, 30 }, "rhythm", "RHYTHM", "The ten of 1981 and six more. All of them can be changed"); ignoreUnused (f); y += 34;
    pad (drumBox, { 16, y, w, 38 }, "START", "Starts and stops the rhythm. While your song plays it keeps in step with it", [this] { proc.pressStart(); }, [this] { return proc.rhythmGoes(); }).big = true; y += 42;
    { auto* s = fields.add (new ScreenField ("STEPS", "How many steps it has: drag", [this] { return beatGrid.length(); }, [this] (int n) { beatGrid.setLength (n); }, 1, steps::kBeatSteps)); s->setBounds (16, y, w / 2, 30); drumBox.addAndMakeVisible (s); } field (drumBox, { 16 + w / 2, y, w / 2, 30 }, "drumrate", "STEP", "How long a step is"); y += 32;
    field (drumBox, { 16, y, w / 2, 30 }, "drumswing", "SWING", "Every other step comes later"); field (drumBox, { 16 + w / 2, y, w / 2, 30 }, "drumfx", "PEDALS", "ON: the drums go through the pedals with the keys. Not those with an output of their own"); y += 36;
    field (drumBox, { 16, 226, w, 30 }, "drummidi", "MIDI IN", "Which notes play the drums and never the keys: those on channel 10, or also the octave of C1 on any channel. A rhythm dragged to a track of your DAW plays them"); pad (drumBox, { 16, y, w / 2, 40 }, "RANDOM", "A new rhythm out of nowhere", [this] { beatGrid.change ([this] (steps::Beat& b) { steps::BeatBank::randomise (b, 0.1 * proc.apvts.getRawParameterValue ("density")->load()); }); }); pad (drumBox, { 16 + w / 2, y, w / 2, 40 }, "MUTATE", "Changes a few hits and leaves the rest", [this] { beatGrid.change ([] (steps::Beat& b) { steps::BeatBank::mutate (b); }); });
    { const std::tuple<const char*, const char*, std::function<void()>> acts[] { { "UNDO", "Undo the last change to a rhythm", [this] { beatGrid.undo(); } }, { "REDO", "Redo it", [this] { beatGrid.redo(); } }, { "COPY", "Copy this rhythm", [this] { beatGrid.copy(); } }, { "PASTE", "Paste it into this one", [this] { beatGrid.paste(); } }, { "DOUBLE", "Twice as long: the second half repeats the first", [this] { beatGrid.twice(); } }, { "<", "Everything a step earlier", [this] { beatGrid.shift (-1); } }, { ">", "Everything a step later", [this] { beatGrid.shift (1); } }, { "CLEAR", "Empty the rhythm", [this] { beatGrid.clear(); } }, { "RESTORE", "This rhythm as it came", [this] { beatGrid.change ([this] (steps::Beat& b) { b = NatillaProcessor::factoryBeat (beatGrid.chosen()); }); } }, { "DRAG AS MIDI", "Drag it to a track of your DAW and send that track here: it plays only the drums. MIDI IN says how. Stop the rhythm here, or both will sound", {} } };
      int x = 318; for (int i = 0; i < 10; ++i) { const int wide = i == 5 || i == 6 ? 34 : i == 9 ? 104 : 74; auto& k = pad (drumBox, { x, 8, wide, 26 }, std::get<0> (acts[i]), std::get<1> (acts[i]), std::get<2> (acts[i])); x += wide + 4; if (i == 9) k.drag = [this] { DragAndDropContainer::performExternalDragDropOfFiles ({ proc.exportBeat (beatGrid.chosen()).getFullPathName() }, false, this); }; } }
    beatGrid.setBounds (318, 40, 700, 290); beatGrid.setTooltip ("Click: a hit, or none; drag for more. The wheel, or shift and click: soft, as it is, accent. Right click: repeats and chance. Numbers: how long it is"); drumBox.addAndMakeVisible (beatGrid);
    static const char* id[] { "po", "pi", "sha", "dum", "ka", "tss", "clap", "bell" }; static const std::tuple<const char*, const char*, const char*, int> c[] { { "level", "LEVEL", "How loud", 92 }, { "tune", "TUNE", "Its pitch", 82 }, { "len", "LEN", "How long it lasts", 72 }, { "drop", "DROP", "It falls as it sounds: a beep becomes a kick", 66 }, { "out", "OUT", "OWN: it leaves by its own output of the plugin (it has its name), out of the main one. Without pedals or ADVANCED", 86 } };
    for (int l = 0; l < steps::kLanes; ++l) { int x = 1026; for (auto& [what, name, tip, wide] : c) { field (drumBox, { x, 60 + l * 34, wide, 30 }, (String (id[l]) + what).toRawUTF8(), name, tip); x += wide; } }
    drumBox.draw = [] (Graphics& g) { g.setFont (ui::Fonts::get().anton (19.0f)); static const char* n[] { "PO", "PI", "SHA", "DUM", "KA", "TSS", "CLAP", "BELL" }; for (int i = 0; i < steps::kLanes; ++i) { g.setColour (i < 3 ? kCustard : kCream); g.drawText (n[i], 250, 58 + i * 34, 58, 34, Justification::centredRight); } };      // the three of 1981 in yellow
}
void NatillaWindow::buildSound()
{
    static const char* waves[] { "PIANO", "FANTASY", "VIOLIN", "FLUTE", "GUITAR 1", "GUITAR 2", "HORN", "ELECTRO 1", "ELECTRO 2", "ELECTRO 3", "OWN" }; for (int i = 0; i < 11; ++i) pad (soundBox, { 16 + 86 * i, 8, 84, 28 }, waves[i], i == 10 ? "The wave drawn below" : i > 6 ? "Jumps an octave with the tempo" : "As it was in 1981", [this, i] { if (i < 10) proc.setCode (NatillaProcessor::factoryCode (i)); else choose ("wave", i); }, [this, i] { return choice ("wave") == i; });
    wave.setBounds (16, 46, 420, 116); wave.setTooltip ("Draw one cycle of your wave: up or down, there is nothing else"); soundBox.addAndMakeVisible (wave);
    { const std::tuple<const char*, int, const char*> w[] { { "50 %", 0x00ff, "A square" }, { "25 %", 0x000f, "A narrow pulse" }, { "12 %", 0x0003, "Narrower" }, { "OCTAVE", 0x0f0f, "An octave up" }, { "RANDOM", -1, "Whatever comes out" } }; for (int i = 0; i < 5; ++i) { const auto [t, v, tip] = w[i]; pad (soundBox, { 16 + 84 * i, 166, 82, 26 }, t, tip, [this, v = v] { choose ("own", v >= 0 ? v : 1 + Random::getSystemRandom().nextInt (65534)); choose ("wave", decade::toy::own); }); } }
    static const std::tuple<const char*, const char*, const char*> f[] {
        { "voices", "VOICES", "1, as the original, or up to eight notes at once" }, { "twin", "TWIN", "A second wave with every note" }, { "speaker", "SPEAKER", "From the line output to its small speaker, turned up" }, { "sync", "SYNC", "ON: rhythm and sequencers follow the tempo of your DAW" },
        { "glide", "GLIDE", "How long it takes from one note to the next" }, { "detune", "DETUNE", "How far out of tune the second wave is" }, { "battery", "BATTERY", "From new batteries to flat ones: it sinks with every note, and at the end cuts out" }, { "tempo", "TEMPO", "While SYNC is off" },
        { "smooth", "SMOOTH", "The envelope without its fifteen steps" }, { "twinint", "INTERVAL", "How many semitones the second wave is from the first" }, { "velocity", "VELOCITY", "How much the force of the keys counts. The original did not know about it" }, { "keylevel", "KEYS LEVEL", "How loud the keys are, after the pedals. VOLUME moves the drums too" },
        { "tune", "TUNE", "A semitone each way" }, { "bendrange", "BEND", "How many semitones the pitch wheel bends" }, { "keysout", "KEYS OUT", "OWN: the keys, with their pedals, leave by their own output of the plugin (Keys), out of the main one. Without ADVANCED" }, {} };
    for (int i = 0; i < 15; ++i) field (soundBox, { 456 + 242 * (i % 4), 46 + 37 * (i / 4), 236, 33 }, std::get<0> (f[i]), std::get<1> (f[i]), std::get<2> (f[i]));
}

// ------------------------------------------------------------------ the window
NatillaWindow::NatillaWindow (NatillaProcessor& p) : proc (p), grid (p.apvts, p.bank, ink()), beatGrid (p.apvts, "rhythm", p.beats, ink()), pedals (p.apvts, p.row, kCustard), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf); getProperties().set ("accent", kCustard.toString()); face = picture ("face_jpg"); cap = picture ("handle_png");
    addAndMakeVisible (presets); addAndMakeVisible (compare); addAndMakeVisible (sizeBtn); for (auto* c : std::initializer_list<Component*> { &stepBox, &drumBox, &soundBox, &advPanel }) addChildComponent (c); addAndMakeVisible (pedals); advPanel.setWaveView (true);
    presets.onStep = [this] (int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n); showPreset(); }; presets.onOpen = [this] { presetMenu(); };
    { const std::tuple<const char*, const char*, int> d[kDrawers] { { "SYNTH SEQ", "The arpeggiator and the sequencer of the keys", 88 }, { "DRUM SEQ", "The sequencer of the drums, and their outputs", 84 }, { "SOUND", "All its sounds, your own wave, and what the original did not have", 66 }, { "PEDALS", "The pedals. Hidden, they keep working", 70 }, { "ADVANCED", "Analyser, six-band EQ and limiter", 88 } }; int x = 980; for (int i = 0; i < kDrawers; ++i) { auto [t, tip, w] = d[i]; pad (*this, { x, 10, w, 30 }, t, tip, [this, i] { open ((Drawer) i, ! isOpen (i)); }, [this, i] { return isOpen (i); }); x += w + 3; } }
    buildFront(); buildSteps(); buildDrums(); buildSound(); lcd.setBounds (394, 58 + kHead, 228, 64); addAndMakeVisible (lcd); board.setBounds (366, 176 + kHead, 1062, 180); addAndMakeVisible (board);
    const int was = proc.apvts.state.getProperty ("drawers", 0); for (int i = 0; i < kDrawers; ++i) shownDrawer[(size_t) i] = (was >> i & 1) != 0;
    showPreset(); pedals.onSize = [this] { lay(); if (changedSize) changedSize(); }; lay(); refresh(); startTimerHz (30);
}
NatillaWindow::~NatillaWindow() { calculating = false; board.go (-1, 0); proc.record (false); setLookAndFeel (nullptr); }
void NatillaWindow::lay()
{
    int y = kHead + kFace, flags = 0; Component* const boxes[kDrawers] { &stepBox, &drumBox, &soundBox, &pedals, &advPanel };
    for (int d = 0; d < kDrawers; ++d)
    {
        auto* c = boxes[d]; if (d == Fx) { c->setTopLeftPosition ((kW - c->getWidth()) / 2, y + 6); y += c->getHeight() + 14; continue; }      // hidden, their names stay
        c->setVisible (isOpen (d)); if (! isOpen (d)) continue; c->setBounds (0, y, kW, kTall[d]); y += kTall[d]; flags |= 1 << d;
    }
    proc.apvts.state.setProperty ("drawers", flags, nullptr); setSize (kW, y); repaint();
}
void NatillaWindow::open (Drawer d, bool now) { if (isOpen (d) == now) return; if (d == Fx) { pedals.setOpen (now); return; } shownDrawer[(size_t) d] = now; lay(); if (changedSize) changedSize(); }
void NatillaWindow::resized() { sizeBtn.setBounds (1396, 16, 18, 18); compare.setBounds (Rectangle<int> (798, 0, compare.width(), kHead).withSizeKeepingCentre (compare.width(), compare.kHeight)); presets.setBounds (Rectangle<int> (330, 0, 440, kHead).withSizeKeepingCentre (440, 36)); }
void NatillaWindow::paint (Graphics& g)
{
    g.fillAll (kChoc); g.setImageResamplingQuality (Graphics::highResamplingQuality); paintMakerLogo (g, { 10, 3, 122, (float) kHead - 6 }); paintMeter (g, { kW - 16, 9, 4, kHead - 18 }, outLv); g.setOpacity (1.0f); g.drawImage (face, Rectangle<float> (0, (float) kHead, (float) kW, (float) kFace));
}
void NatillaWindow::showPreset() { shownPreset = proc.getCurrentProgram(); presets.show (proc.getProgramName (shownPreset), false); }
void NatillaWindow::presetMenu()
{
    PopupMenu m; for (int i = 0; i < proc.getNumPrograms(); ++i) m.addItem (i + 1, proc.getProgramName (i), true, i == proc.getCurrentProgram()); m.setLookAndFeel (&lnf); presets.show (proc.getProgramName (proc.getCurrentProgram()), true);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&presets).withParentComponent (this), [safe = SafePointer<NatillaWindow> (this)] (int r) { if (! safe) return; if (r > 0) safe->proc.setCurrentProgram (r - 1); safe->showPreset(); });
}
void NatillaWindow::refresh()
{
    if (meterMoved (outLv, proc.outLevel.load())) repaint (kW - 18, 7, 8, kHead - 14); if (shownPreset != proc.getCurrentProgram()) showPreset(); proc.collect(); lcd.refresh(); board.refresh();
    if (picking && Time::getMillisecondCounter() - pickedAt > 5000) picking = false; if (soundPlace() == 5) if (const auto c = proc.code(); proc.apvts.state.getProperty ("mine").toString() != c) proc.apvts.state.setProperty ("mine", c, nullptr);
    for (auto* s : slides) s->refresh(); for (auto* f : fields) f->refresh(); for (auto* k : pads) k->refresh();
    if (isOpen (Steps)) grid.refresh(); if (isOpen (Drums)) beatGrid.refresh(); if (isOpen (Sound)) wave.refresh(); pedals.refresh();
}
