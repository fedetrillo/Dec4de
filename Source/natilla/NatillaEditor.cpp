#include "NatillaEditor.h"
#include "NatillaImg.h"

using namespace juce;

namespace
{
const Colour kCustard (0xffffe08a), kCream (0xfff3ead2), kDim (0xffa99478), kChoc (0xff2b1710), kDeep (0xff1c0e09), kEdge (0xff6b4a35), kLcd (0xff25301f);
Image picture (const char* name) { int size = 0; auto* data = NatillaImg::getNamedResource (name, size); return data != nullptr ? ImageCache::getFromMemory (data, size) : Image(); }
Font bold (float h) { return ui::Fonts::get().interBold (h); }
steps::Ink ink()
{
    steps::Ink i; i.main = kCustard; i.hot = Colour (0xffff8a4c); i.deep = Colour (0xff8a6a34); i.onMain = Colour (0xff3a1d10); i.text = Colour (0xffd8c8a8); i.dim = Colour (0xff8a7358); i.line = Colour (0xff5a3d2c); i.field = kDeep; i.white = kCream; i.black = Colour (0xff3a2015); i.row = Colour (0xff3d251a); i.rowDark = Colour (0xff301b12); i.beat = Colour (0xff6b4a35); return i;
}
const char* const kNotes[] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
constexpr float kKeyW = 64.4f, kKeyX = 306.0f;      // as in blender/n4t1ll4/nat_front.py, like every other place here
}

// ------------------------------------------------------------------ the calculator
void NatillaWindow::Calculator::put (double v)
{
    if (! std::isfinite (v) || std::abs (v) > 99999999.0) { shown = "E"; return; }
    int places = 7; for (double a = std::abs (v); a >= 10.0 && places > 0; a /= 10.0) --places; shown = places > 0 ? String (v, places) : String (roundToInt (v)); if (shown.containsChar ('.')) shown = shown.trimCharactersAtEnd ("0").trimCharactersAtEnd ("."); if (shown == "-0") shown = "0";
}
void NatillaWindow::Calculator::press (juce_wchar c)
{
    if (c == 'C') { *this = {}; return; } if (shown == "E") return;
    if (CharacterFunctions::isDigit (c)) { if (fresh) { shown = {}; fresh = false; } if (shown.removeCharacters (".-").length() < 8) shown = (shown == "0" && c != '0' ? String() : shown) + String::charToString (c); return; }      // a zero in front stays: 00453200 is a sound
    if (c == '.') { if (fresh) { shown = "0"; fresh = false; } if (! shown.containsChar ('.')) shown << "."; return; }
    const double now = shown.getDoubleValue(); if (op != 0 && ! fresh) { const double a = stored; put (op == '+' ? a + now : op == '-' ? a - now : op == '*' ? a * now : now != 0.0 ? a / now : INFINITY); }
    if (shown == "E") { op = 0; return; } stored = shown.getDoubleValue(); op = c == '=' ? 0 : c; fresh = true;
}

// ------------------------------------------------------------------ pieces
NatillaWindow::Control::Control (AudioProcessorValueTreeState& s, const String& id, const Image& im, const String& tip) : film (im), att (s, id, *this)
{
    setSliderStyle (RotaryHorizontalVerticalDrag); setTextBoxStyle (NoTextBox, false, 0, 0); setMouseDragSensitivity (240); setPopupDisplayEnabled (true, true, nullptr); setTooltip (tip); if (auto* p = s.getParameter (id)) setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
}
void NatillaWindow::Control::paint (Graphics& g)
{
    if (film.isNull()) return; g.setImageResamplingQuality (Graphics::highResamplingQuality); const int c = film.getWidth(), n = film.getHeight() / c, f = jlimit (0, n - 1, roundToInt (valueToProportionOfLength (getValue()) * (double) (n - 1)));
    Path p; p.addEllipse (getLocalBounds().toFloat().reduced (1.5f)); g.reduceClipRegion (p); g.drawImageTransformed (film.getClippedImage ({ 0, f * c, c, c }), AffineTransform::scale ((float) getWidth() / (float) c));
}
void NatillaWindow::Key::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(), body = r.withTop (r.getBottom() - (float) cap - 3.0f).reduced (3.0f, 0.0f).withTrimmedBottom (3.0f);
    if (shown) { Graphics::ScopedSaveState keep (g); const auto at = Point<float> (r.getCentreX(), body.getY() - 9.0f); Path p; p.addEllipse (Rectangle<float> (10.0f, 10.0f).withCentre (at)); g.reduceClipRegion (p); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (owner->lit, Rectangle<float> ((float) kW, (float) kFace).withPosition ((float) -getX(), (float) (kHead - getY()))); }
    if (shown) { const auto at = Point<float> (r.getCentreX(), body.getY() - 9.0f); g.setGradientFill ({ Colour (0x66ff5a1e), at, Colour (0x00ff5a1e), at.translated (9.0f, 0), true }); g.fillEllipse (Rectangle<float> (18.0f, 18.0f).withCentre (at)); }
    if (isMouseButtonDown()) { g.setColour (Colour (0xff3a1d10).withAlpha (0.38f)); g.fillRoundedRectangle (body, round); } else if (isMouseOver()) { g.setColour (Colours::white.withAlpha (0.22f)); g.fillRoundedRectangle (body, round); }
}
void NatillaWindow::Pad::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f); const bool down = isMouseButtonDown(); g.setColour (on ? (down ? kCustard.darker (0.2f) : kCustard) : down ? Colour (0xff6b4a35) : Colour (isMouseOver() ? 0xff4d3022 : 0xff3a2116)); g.fillRoundedRectangle (r, 6.0f); if (! on) { g.setColour (kEdge); g.drawRoundedRectangle (r, 6.0f, 1.0f); }
    g.setColour (on ? kChoc : kCream); if (text.length() == 1 && String ("<>^v").contains (text)) { Path p; p.addTriangle (-3.5f, -4.5f, 4.5f, 0.0f, -3.5f, 4.5f); g.fillPath (p, AffineTransform::rotation (text == ">" ? 0.0f : text == "v" ? MathConstants<float>::halfPi : text == "<" ? MathConstants<float>::pi : -MathConstants<float>::halfPi).translated (r.getCentre())); return; }
    g.setFont (big ? ui::Fonts::get().anton (21.0f) : bold (11.5f)); g.drawText (text, r, Justification::centred, false);
}
// ---- the keys
bool NatillaWindow::Keys::black (int k) { const int n = (kLow + k) % 12; return n == 1 || n == 3 || n == 6 || n == 8 || n == 10; }
Rectangle<int> NatillaWindow::Keys::cap (int k)
{
    int white = 0; for (int i = 0; i < k; ++i) white += ! black (i); const float x = kKeyX + kKeyW * (float) white; return black (k) ? Rectangle<float> (x - 23.0f, 315.0f, 46.0f, 54.0f).toNearestInt() : Rectangle<float> (x + 0.5f * kKeyW - 27.0f, 387.0f, 54.0f, 60.0f).toNearestInt();
}
juce_wchar NatillaWindow::Keys::sign (int k)
{
    int n = 0; for (int i = 0; i < k; ++i) n += black (i) == black (k); return black (k) ? (n < 4 ? "/*-+"[n] : 0) : n < 13 ? "0123456789.=C"[n] : n == 16 ? 'S' : 0;
}
int NatillaWindow::Keys::at (Point<int> p) const { const auto q = p + getPosition().translated (0, -kHead); for (int k = 0; k < kKeys; ++k) if (cap (k).expanded (4, 3).contains (q)) return k; return -1; }
float NatillaWindow::Keys::vel (const MouseEvent& e) const { const int k = at (e.getPosition()); if (k < 0) return 0.8f; const auto c = cap (k); return jlimit (0.3f, 1.0f, 0.4f + 0.6f * (float) (e.y + getY() - kHead - c.getY()) / (float) c.getHeight()); }
void NatillaWindow::Keys::go (int k, float v)
{
    if (k == down) return; const int was = std::exchange (down, k); auto& s = owner.proc.keyboardState;
    if (owner.calculating)
    {
        if (const auto c = k >= 0 ? sign (k) : 0; c == 'S') { auto t = owner.calc.shown.removeCharacters (".-E"); owner.proc.setCode (t.paddedRight ('0', 8)); owner.calculating = false; owner.calc = {}; } else if (c != 0) owner.calc.press (c); owner.refresh(); repaint(); return;
    }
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
        const auto r = cap (k).translated (-getX(), kHead - getY()).toFloat(); g.setColour (black (k) ? Colour (0xffff8a3c).withAlpha (0.55f) : Colour (0xffff9a4a).withAlpha (0.55f)); g.fillRoundedRectangle (r.reduced (1.0f), 11.0f); g.setColour (Colour (0xff3a1d10).withAlpha (0.35f)); g.drawRoundedRectangle (r.reduced (2.0f), 10.0f, 3.0f);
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
    auto& p = owner.proc; String a, b, c;
    if (owner.calculating) { a = owner.calc.shown; b = "CALCULATOR"; c = owner.calc.op != 0 ? String::charToString (owner.calc.op == '*' ? (juce_wchar) 0xd7 : owner.calc.op == '/' ? (juce_wchar) 0xf7 : owner.calc.op) : "SOUND MAKES A SOUND OF IT"; }
    else
    {
        a = p.code(); const int n = p.lastNote.load(), beat = p.beatNow.load(); if (p.isRecording()) b = "RECORDING"; else if (n >= 0) b = String (kNotes[n % 12]) + String (n / 12 - 2);
        c = p.apvts.getParameter ("rhythm")->getCurrentValueAsText(); if (beat >= 0) c << "  " << String::repeatedString (String::charToString (0x25cf), 1 + beat % 4);
    }
    if (a != big || b != small || c != right) { big = a; small = b; right = c; repaint(); }
}
void NatillaWindow::Lcd::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); g.setColour (kLcd); g.setFont (bold (13.0f)); g.drawText (small, r.withHeight (26).withTrimmedLeft (26), Justification::centredLeft, false); g.drawText (right, r.withHeight (26).withTrimmedRight (26), Justification::centredRight, false);
    const auto digits = owner.calculating ? big.removeCharacters (".").paddedLeft (' ', 8) : big; int dot = -1; if (owner.calculating) dot = 7 - (big.containsChar ('.') ? big.length() - 1 - big.indexOfChar ('.') : 0);
    for (int i = 0; i < 8; ++i)
    {
        const auto c = Rectangle<float> (31.0f, 50.0f).withCentre ({ 45.0f + 50.0f * (float) i, 59.0f }); if (! owner.calculating && (i == over || i == held)) { g.setColour (kLcd.withAlpha (0.13f)); g.fillRoundedRectangle (c.expanded (7.0f, 5.0f), 5.0f); }
        digit (g, c, digits[i]); if (i == dot) { g.setColour (kLcd); g.fillEllipse (Rectangle<float> (6, 6).withCentre ({ c.getRight() + 9.0f, c.getBottom() - 2.0f })); }
    }
    g.setGradientFill ({ Colours::white.withAlpha (0.10f), 0, 0, Colours::transparentWhite, 60, r.getBottom(), false }); g.fillRect (r);
}
void NatillaWindow::Lcd::move (int i, int to) { const int top = i == 0 ? 10 : 9; to = jlimit (0, top, to); if (owner.choice (NatillaProcessor::kDigit[i]) != to) owner.choose (NatillaProcessor::kDigit[i], to, held < 0); refresh(); }
void NatillaWindow::Lcd::mouseMove (const MouseEvent& e) { const int i = owner.calculating ? -1 : at (e.x); if (std::exchange (over, i) != i) repaint(); setMouseCursor (i >= 0 ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor); }
void NatillaWindow::Lcd::mouseDown (const MouseEvent& e) { held = owner.calculating ? -1 : at (e.x); if (held < 0) return; start = owner.choice (NatillaProcessor::kDigit[held]); owner.proc.apvts.getParameter (NatillaProcessor::kDigit[held])->beginChangeGesture(); repaint(); }
void NatillaWindow::Lcd::mouseDrag (const MouseEvent& e) { if (held >= 0) move (held, start - roundToInt ((float) e.getDistanceFromDragStartY() / 11.0f)); }
void NatillaWindow::Lcd::mouseUp (const MouseEvent&) { if (held >= 0) owner.proc.apvts.getParameter (NatillaProcessor::kDigit[held])->endChangeGesture(); held = -1; repaint(); }
void NatillaWindow::Lcd::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { if (const int i = at (e.x); i >= 0 && held < 0 && ! owner.calculating && std::abs (w.deltaY) > 0.01f) move (i, owner.choice (NatillaProcessor::kDigit[i]) + (w.deltaY > 0 ? 1 : -1)); }
String NatillaWindow::Lcd::getTooltip()
{
    static const char* t[] { "SOUND: which of the waves. Drag any digit up or down", "ATTACK: 0 at once, 9 slow", "DECAY: how long it takes to fall to LEVEL", "LEVEL: where it stays", "TIME: how long LEVEL lasts. 9: as long as the key is down", "RELEASE: how long it goes on when you let go", "VIBRATO: the higher, the deeper and slower", "TREMOLO: the higher, the slower" };
    return owner.calculating ? "Eight figures and SOUND: a sound. 00453200 is the piano" : over >= 0 ? t[over] : "";
}
// ---- one's own wave and rhythm
const char* NatillaWindow::Cells::id (int r) const { static const char* d[] { "ownpo", "ownpi", "ownsha" }; return wave ? "own" : d[r]; }
void NatillaWindow::Cells::put (const MouseEvent& e, bool first)
{
    const int c = jlimit (0, 15, e.x * 16 / jmax (1, getWidth())), rows = wave ? 2 : 3, r = jlimit (0, rows - 1, e.y * rows / jmax (1, getHeight())); if (first) { row = r; owner.proc.apvts.getParameter (id (row))->beginChangeGesture(); last = c; }
    int v = owner.choice (id (row)); if (first) sets = wave ? r == 0 : (v >> c & 1) == 0; if (wave && ! first) sets = r == 0;
    for (int k = jmin (c, last); k <= jmax (c, last); ++k) v = sets ? v | 1 << k : v & ~(1 << k); last = c; owner.choose (id (row), v, false); if (wave && first) owner.choose ("wave", decade::toy::own); if (! wave && first) owner.choose ("rhythm", (int) decade::toy::rhythms().size()); refresh();
}
void NatillaWindow::Cells::mouseUp (const MouseEvent&) { if (row >= 0) owner.proc.apvts.getParameter (id (row))->endChangeGesture(); row = -1; }
void NatillaWindow::Cells::refresh()
{
    std::array<int, 3> v {}; for (int r = 0; r < (wave ? 1 : 3); ++r) v[(size_t) r] = owner.choice (id (r)); const int n = wave ? 16 : owner.choice ("ownlen"), at = wave ? -1 : owner.proc.ownStep.load(); if (v != shown || n != length || at != now) { shown = v; length = n; now = at; repaint(); }
}
void NatillaWindow::Cells::paint (Graphics& g)
{
    const auto all = getLocalBounds().toFloat(); g.setColour (kDeep); g.fillRoundedRectangle (all, 6.0f); const float w = all.getWidth() / 16.0f; const int rows = wave ? 2 : 3; const float h = all.getHeight() / (float) rows;
    if (wave)
    {
        g.setColour (kEdge.withAlpha (0.5f)); for (int i = 1; i < 16; ++i) g.fillRect (w * (float) i, 6.0f, i % 4 ? 0.7f : 1.6f, all.getHeight() - 12.0f);
        Path p; const float hi = 0.2f * all.getHeight(), lo = 0.8f * all.getHeight(); for (int i = 0; i < 16; ++i) { const float y = (shown[0] >> i & 1) != 0 ? hi : lo; g.setColour (kCustard.withAlpha (0.16f)); if (y == hi) g.fillRect (w * (float) i, hi, w, lo - hi); if (i == 0) p.startNewSubPath (0, y); else p.lineTo (w * (float) i, y); p.lineTo (w * (float) (i + 1), y); }
        g.setColour (kCustard); g.strokePath (p, PathStrokeType (3.0f, PathStrokeType::mitered)); return;
    }
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 16; ++i)
    {
        const auto c = Rectangle<float> (w * (float) i, h * (float) r, w, h).reduced (2.0f); const bool on = (shown[(size_t) r] >> i & 1) != 0, in = i < length; g.setColour (on ? (i == now ? Colours::white : kCustard).withAlpha (in ? 1.0f : 0.3f) : Colour (i / 4 % 2 ? 0xff301b12 : 0xff3d251a).brighter (i == now ? 0.25f : 0.0f).withAlpha (in ? 1.0f : 0.35f)); g.fillRoundedRectangle (c, 4.0f);
    }
}

// ------------------------------------------------------------------ putting them on the front
void NatillaWindow::knob (int x, int y, const char* id, const char* tip) { auto* k = controls.add (new Control (proc.apvts, id, strip, tip)); k->setBounds (Rectangle<int> (54, 54).withCentre ({ x, y + kHead })); addAndMakeVisible (k); }
NatillaWindow::Key& NatillaWindow::key (int x, int y, int w, int h, const char* tip, std::function<void()> press, std::function<bool()> on)
{
    auto* k = keys.add (new Key); k->owner = this; k->cap = h; k->setBounds (x - w / 2 - 3, y - h / 2 - 20 + kHead, w + 6, h + 23); k->setTooltip (tip); k->press = std::move (press); k->lit = std::move (on); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); addAndMakeVisible (k); return *k;
}
void NatillaWindow::choose (const char* id, int i, bool gesture) { if (auto* p = proc.apvts.getParameter (id)) { if (gesture) p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); if (gesture) p->endChangeGesture(); } }
void NatillaWindow::option (int x, int y, int w, const char* id, int v, const char* tip) { key (x, y, w, 19, tip, [this, id, v] { choose (id, v); }, [this, id, v] { return choice (id) == v; }); }
void NatillaWindow::toggle (int x, int y, int w, int h, const char* id, const char* tip) { key (x, y, w, h, tip, [this, id] { choose (id, choice (id) > 0 ? 0 : 1); }, [this, id] { return choice (id) > 0; }); }
ScreenField& NatillaWindow::field (Component& on, Rectangle<int> r, const char* id, const char* name, const char* tip) { auto* f = fields.add (new ScreenField (proc.apvts, id, name, tip)); f->setBounds (r); on.addAndMakeVisible (f); return *f; }
NatillaWindow::Pad& NatillaWindow::pad (Component& on, Rectangle<int> r, const String& text, const String& tip, std::function<void()> press, std::function<bool()> isOn)
{
    auto* k = pads.add (new Pad); k->setBounds (r); k->text = text; k->setTooltip (tip); k->press = std::move (press); k->isOn = std::move (isOn); k->setMouseCursor (MouseCursor::PointingHandCursor); k->setRepaintsOnMouseActivity (true); on.addAndMakeVisible (k); return *k;
}
void NatillaWindow::buildFront()
{
    static const char* tips[] { "The piano of 1981, with its envelope", "Fantasy: a square an octave up that takes its time to go", "Violin", "Flute", "Guitar 1", "Guitar 2", "English horn", "Electro 1: jumps an octave with the tempo", "Electro 2: jumps an octave with the tempo", "Electro 3: jumps an octave with the tempo" };
    for (int i = 0; i < 10; ++i) key (336 + 78 * (i % 6), 200 + 55 * (i / 6), 64, 19, tips[i], [this, i] { proc.setCode (NatillaProcessor::factoryCode (i)); }, [this, i] { return choice ("wave") == i; });
    key (336 + 78 * 4, 255, 64, 19, "A wave of your own: draw it in DRAW", [this] { choose ("wave", decade::toy::own); open (Draw, true); }, [this] { return choice ("wave") == decade::toy::own; }); toggle (336 + 78 * 5, 255, 64, 19, "smooth", "The envelope without its fifteen steps");
    static const std::tuple<const char*, const char*> k[] { { "volume", "Volume" }, { "balance", "Left: only the keys. Right: only the drums" }, { "tune", "Tune, a semitone each way" }, { "glide", "How long it takes from one note to the next" }, { "twin", "A second wave with every note" }, { "detune", "How far out of tune the second wave is. Its interval is in DRAW" },
        { "speaker", "From the line output to its small speaker, turned up" }, { "battery", "From new batteries to flat ones: it sinks with every note, and at the end cuts out" }, { "drumtune", "Pitch of the drums" }, { "drumlen", "How long the drums last" }, { "drumdrop", "The drums fall as they sound: a beep becomes a kick" }, { "tempo", "Tempo of the rhythm and the arpeggiator while SYNC is off" } };
    for (int i = 0; i < 12; ++i) knob (842 + 104 * (i % 6), 62 + 102 * (i / 6), std::get<0> (k[i]), std::get<1> (k[i]));
    static const char* oct[] { "An octave down", "As it is", "An octave up" }; for (int i = 0; i < 3; ++i) option (836 + 46 * i, 255, 36, "octave", i, oct[i]); static const char* voc[] { "One note at a time, as the original", "Two notes at once", "Four notes at once", "Eight notes at once" }; for (int i = 0; i < 4; ++i) option (1004 + 46 * i, 255, 36, "voices", i, voc[i]);
    toggle (1262, 255, 64, 19, "sync", "Rhythm and arpeggiator follow the tempo of your DAW"); toggle (1352, 255, 88, 19, "drumfx", "The drums go through the pedals too");
    key (82, 348, 92, 34, "The rhythm starts and stops. While your song plays it keeps in step with it", [this] { proc.pressStart(); }, [this] { return proc.rhythmGoes(); });
    const int n = (int) decade::toy::rhythms().size() + 1; key (184, 348, 44, 34, "Previous rhythm", [this, n] { choose ("rhythm", (choice ("rhythm") + n - 1) % n); }, {}); key (238, 348, 44, 34, "Next rhythm. After BEGUINE comes your own, which is in DRAW", [this, n] { choose ("rhythm", (choice ("rhythm") + 1) % n); }, {});
    key (66, 421, 60, 24, "The keyboard becomes a calculator. Type eight figures, press SOUND, and they are a sound", [this] { board.go (-1, 0); calculating = ! calculating; }, [this] { return calculating; });
    key (145, 421, 60, 24, "Every key plays the next note of the pattern: play a tune with one finger", [this] { choose ("arpmode", choice ("arpmode") == steps::oneKey ? steps::off : steps::oneKey); }, [this] { return choice ("arpmode") == steps::oneKey; });
    key (224, 421, 60, 24, "What you play goes into the pattern, a step for each note", [this] { if (! proc.isRecording()) grid.remember(); proc.record (! proc.isRecording()); }, [this] { return proc.isRecording(); });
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
void NatillaWindow::buildDraw()
{
    waveCells.setBounds (16, 34, 420, 140); waveCells.setTooltip ("Draw one cycle of your wave: up or down, there is nothing else"); drawBox.addAndMakeVisible (waveCells);
    { const std::tuple<const char*, int, const char*> w[] { { "50 %", 0x00ff, "A square" }, { "25 %", 0x000f, "A narrow pulse" }, { "12 %", 0x0003, "Narrower" }, { "OCTAVE", 0x0f0f, "An octave up" }, { "RANDOM", -1, "Whatever comes out" } }; for (int i = 0; i < 5; ++i) { const auto [t, v, tip] = w[i]; pad (drawBox, { 442, 34 + 28 * i, 84, 26 }, t, tip, [this, v = v] { choose ("own", v >= 0 ? v : 1 + Random::getSystemRandom().nextInt (65534)); choose ("wave", decade::toy::own); }); } }
    drumCells.setBounds (596, 34, 520, 140); drumCells.setTooltip ("Your rhythm, in sixteenths: click, or drag across"); drawBox.addAndMakeVisible (drumCells);
    pad (drawBox, { 1122, 34, 84, 26 }, "PLAY OWN", "Chooses your rhythm", [this] { choose ("rhythm", (int) decade::toy::rhythms().size()); if (! proc.rhythmGoes()) proc.pressStart(); }, [this] { return choice ("rhythm") == (int) decade::toy::rhythms().size(); }); field (drawBox, { 1122, 64, 84, 30 }, "ownlen", "STEPS", "How long your rhythm is");
    pad (drawBox, { 1122, 98, 84, 26 }, "CLEAR", "Empty the rhythm", [this] { for (auto* id : { "ownpo", "ownpi", "ownsha" }) choose (id, 0); }); pad (drawBox, { 1122, 128, 84, 26 }, "RANDOM", "Whatever comes out", [this] { auto& r = Random::getSystemRandom(); int a = 0x0101, b = 0x1010, c = 0; for (int i = 0; i < 16; ++i) { if (r.nextInt (7) == 0) a |= 1 << i; if (r.nextInt (10) == 0) b |= 1 << i; if (r.nextInt (i % 2 ? 4 : 2) == 0) c |= 1 << i; } choose ("ownpo", a); choose ("ownpi", b); choose ("ownsha", c); });
    field (drawBox, { 1236, 34, 188, 32 }, "twinint", "TWIN INTERVAL", "How many semitones the second wave is from the first"); field (drawBox, { 1236, 70, 188, 32 }, "velocity", "VELOCITY", "How much the force of the keys counts. The original did not know about it"); field (drawBox, { 1236, 106, 188, 32 }, "bendrange", "BEND RANGE", "How many semitones the pitch wheel bends"); field (drawBox, { 1236, 142, 188, 32 }, "keylevel", "KEYS LEVEL", "How loud the keys are, after the pedals. VOLUME moves the drums too");
    drawBox.draw = [] (Graphics& g)
    {
        g.setColour (kDim); g.setFont (bold (11.5f)); g.drawText ("OWN WAVE", 18, 10, 300, 18, Justification::centredLeft); g.drawText ("OWN RHYTHM", 598, 10, 300, 18, Justification::centredLeft); g.drawText ("PLAYING", 1238, 10, 180, 18, Justification::centredLeft); g.setColour (kCream); static const char* n[] { "PO", "PI", "SHA" }; for (int i = 0; i < 3; ++i) g.drawText (n[i], 540, 34 + 140 * i / 3, 48, 46, Justification::centredRight);
    };
}

// ------------------------------------------------------------------ the window
NatillaWindow::NatillaWindow (NatillaProcessor& p) : proc (p), grid (p.apvts, p.bank, ink()), pedals (p.apvts, p.row, kCustard), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf); getProperties().set ("accent", kCustard.toString()); face = picture ("face_jpg"); lit = picture ("lit_jpg"); strip = picture ("knob_jpg");
    addAndMakeVisible (presets); addAndMakeVisible (compare); addAndMakeVisible (sizeBtn); for (auto* c : std::initializer_list<Component*> { &stepBox, &drawBox, &advPanel }) addChildComponent (c); addAndMakeVisible (pedals); advPanel.setWaveView (true);
    presets.onStep = [this] (int d) { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n); showPreset(); }; presets.onOpen = [this] { presetMenu(); };
    { const std::tuple<const char*, const char*, int> d[kDrawers] { { "STEPS", "The arpeggiator and the patterns of steps", 72 }, { "DRAW", "Your own wave and your own rhythm", 66 }, { "PEDALS", "The pedals. Hidden, they keep working", 78 }, { "ADVANCED", "Analyser, six-band EQ and limiter", 98 } }; int x = 1048; for (int i = 0; i < kDrawers; ++i) { auto [t, tip, w] = d[i]; pad (*this, { x, 10, w, 30 }, t, tip, [this, i] { open ((Drawer) i, ! isOpen (i)); }, [this, i] { return isOpen (i); }); x += w + 3; } }
    buildFront(); buildSteps(); buildDraw(); lcd.setBounds (311, 40 + kHead, 440, 96); addAndMakeVisible (lcd); board.setBounds (300, 308 + kHead, 1108, 146); addAndMakeVisible (board);
    const int was = proc.apvts.state.getProperty ("drawers", 0); for (int i = 0; i < kDrawers; ++i) shownDrawer[(size_t) i] = (was >> i & 1) != 0;
    showPreset(); pedals.onSize = [this] { lay(); if (changedSize) changedSize(); }; lay(); refresh(); startTimerHz (30);
}
NatillaWindow::~NatillaWindow() { board.go (-1, 0); proc.record (false); setLookAndFeel (nullptr); }
void NatillaWindow::lay()
{
    int y = kHead + kFace, flags = 0; Component* const boxes[kDrawers] { &stepBox, &drawBox, &pedals, &advPanel };
    for (int d = 0; d < kDrawers; ++d)
    {
        auto* c = boxes[d]; if (d == Fx) { c->setTopLeftPosition ((kW - c->getWidth()) / 2, y + 6); y += c->getHeight() + 14; continue; }      // hidden, their names stay
        c->setVisible (isOpen (d)); if (! isOpen (d)) continue; c->setBounds (0, y, kW, kTall[d]); y += kTall[d]; flags |= 1 << d;
    }
    proc.apvts.state.setProperty ("drawers", flags, nullptr); setSize (kW, y); repaint();
}
void NatillaWindow::open (Drawer d, bool now) { if (isOpen (d) == now) return; if (d == Fx) { pedals.setOpen (now); return; } shownDrawer[(size_t) d] = now; lay(); if (changedSize) changedSize(); }
void NatillaWindow::resized() { sizeBtn.setBounds (1396, 16, 18, 18); compare.setBounds (Rectangle<int> (872, 0, compare.width(), kHead).withSizeKeepingCentre (compare.width(), compare.kHeight)); presets.setBounds (Rectangle<int> (420, 0, 440, kHead).withSizeKeepingCentre (440, 36)); }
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
    for (auto* k : keys) if (const bool l = k->lit && k->lit(); std::exchange (k->shown, l) != l) k->repaint(); for (auto* f : fields) f->refresh(); for (auto* k : pads) k->refresh();
    if (const int m = choice ("arpmode"); std::exchange (shownMode, m) != m) grid.setAlpha (m >= steps::pattern ? 1.0f : 0.5f); if (isOpen (Steps)) grid.refresh(); if (isOpen (Draw)) { waveCells.refresh(); drumCells.refresh(); } pedals.refresh();
}
