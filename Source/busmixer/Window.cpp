#include "Window.h"
#include "BusMixerData.h"
#include <set>
using namespace mix;
using juce::String;

juce::AudioProcessorEditor* MixerProcessor::createEditor() { return new Window (*this); }

namespace
{
constexpr float HY = -468, FY = 830, wall = Place::wall;
float scaleAt (float z) { return 1.0f / (1.0f + 1.1f * z); }
const char* const iBus = "M10 3A7 7 0 1 0 10 17A7 7 0 1 0 10 3M10 10L10 5"; const char* const iGo = "M3 10H16M11.5 5.5L16 10L11.5 14.5"; const char* const iMix = "M5 4V16M10 4V16M15 4V16M3 12H7M8 7H12M13 11H17"; const char* const iTab = "M3 4H17V16H3ZM3 8H17M3 12H17M8 4V16";
const char* const iUndo = "M7 4L3 8L7 12M3 8H12A5 5 0 0 1 12 17H9"; const char* const iRedo = "M13 4L17 8L13 12M17 8H8A5 5 0 0 0 8 17H11"; const char* const iAgain = "M16 10A6 6 0 1 1 14 5.5M14 2V6H10"; const char* const iLock = "M5 9H15V17H5ZM7 9V6.5A3 3 0 0 1 13 6.5V9";
const char* const iStar = "M10 2.6L12.3 7.4L17.6 8L13.7 11.6L14.7 16.8L10 14.2L5.3 16.8L6.3 11.6L2.4 8L7.7 7.4Z"; const char* const iChain = "M8 12L12 8M9 5.5L10.5 4A3.5 3.5 0 0 1 16 9L14.5 10.5M11 14.5L9.5 16A3.5 3.5 0 0 1 4 11L5.5 9.5"; const char* const iPlus = "M10 4V16M4 10H16"; const char* const iCross = "M5 5L15 15M15 5L5 15"; const char* const iWarn = "M10 3L18 17H2ZM10 8V11.5M10 14.3V14.4"; const char* const iDown = "M5 8L10 13L15 8"; const char* const iUp = "M5 12L10 7L15 12";
const juce::uint32 daws[] { 0xffe8604c, 0xffeea33b, 0xffe9d64a, 0xff9fd36a, 0xff5fd08a, 0xff58d0d8, 0xff4fb3e8, 0xff2f6fe0, 0xff7a5cf0, 0xffb183f0, 0xffec8fc4, 0xff8a5a3c, 0xff9aa1aa, 0xffffffff, 0xff202226 };
const char* const rank[] { "vox", "kick", "snare", "drums", "toms", "amp", "acoustic", "bass", "piano", "organ", "keys", "brass", "strings", "perc", "cymbals", "vox2", "bvs", "room", "fx", "delay", "verb", "other" };
int rankOf (int k) { int n = 0; for (auto* r : rank) { if (String (kindId (k)) == r) return n; ++n; } return n; }
const String minus = String::charToString (0x2212);
String db (float v) { return (std::abs (v) < 0.05f ? String ("0.0") : (v > 0 ? String ("+") : minus) + String (std::abs (v), 1)) + " dB"; }
String hz (float o) { const float f = std::exp2 (o); return f < 100 ? String (juce::roundToInt (f)) + " Hz" : f < 1000 ? String (juce::roundToInt (f / 10) * 10) + " Hz" : String (f / 1000, 1) + " kHz"; }
String ms (float v) { const float t = std::exp2 (v); return (t < 10 ? String (t, 1) : String (juce::roundToInt (t))) + " ms"; }
String panName (float x) { const int v = juce::roundToInt (x / wall * 100); return v == 0 ? "C" : (v < 0 ? "L " : "R ") + String (std::abs (v)); }
float energy (int kind, float o) { float e = 0; for (auto& b : scene::kinds[kind].bumps) if (b.height > 0) e += b.height * std::exp (-(o - b.octave) * (o - b.octave) / (2 * b.width * b.width)); return std::min (1.0f, e); }
float alike (int a, int b) { float m = 0, x = 0, y = 0; for (float o = 4.3f; o < 14.3f; o += 0.2f) { const float p = energy (a, o), q = energy (b, o); m += std::min (p, q); x += p; y += q; } return m / std::min (x, y); }
juce::Path polar (float cx, float cy, float r, float from, float to) { juce::Path p; if (to - from > 0.5f) p.addCentredArc (cx, cy, r, r, 0, juce::degreesToRadians (from), juce::degreesToRadians (to), true); return p; }
struct Step { int module; std::vector<int> open; const char* title; const char* text; };
const std::vector<Step>& steps()
{
    static const std::vector<Step> s {
        { -1, { 0, 1 }, "The room", "Put a copy of L4 S4L4 at the end of each bus: every copy is a disc here. Left and right is pan. Closer to you is louder and brighter. Drag the discs." },
        { -1, { 0, 1 }, "Width", "The colored band is how wide a bus opens. Pull its grey tags. The brackets are its limit, 85 % for the drums, so the guitars keep the sides." },
        { -1, { 0, 1 }, "Who gives way", "An arrow means one bus ducks under another. Drag the round arrow button onto a bus to make one. Dotted ones act only on hits." },
        { 0, { 0, 1 }, "Bus", "The settings of the bus you picked. Click its icon to change the color. Punch lifts the hits. The padlock keeps the level when you move it back. The star makes everyone give way to it." },
        { 1, { 0, 1 }, "Yields", "White is what the bus loses, and where. Pick who it yields to at the top. Listen plays what triggers the cut, Cut plays what is taken away." },
        { 2, { 2, 3 }, "Mixer", "Every bus at once: the space it takes from left to right, level, solo and mute. Leave the pan of the DAW centered." },
        { 3, { 2, 3 }, "Table", "Each row gives way to the column, in dB. A dot means only on hits. Press an empty cell to make a new one." } };
    return s;
}
}

// ---------------------------------------------------------------- window
Window::Window (MixerProcessor& p) : AudioProcessorEditor (p), mine (p)
{
    bold = juce::Typeface::createSystemTypefaceFor (BusMixerData::InterBold_ttf, (size_t) BusMixerData::InterBold_ttfSize); medium = juce::Typeface::createSystemTypefaceFor (BusMixerData::InterMedium_ttf, (size_t) BusMixerData::InterMedium_ttfSize);
    for (auto& k : scene::kinds) { lines.push_back (juce::Drawable::parseSVGPath (k.line)); solids.push_back (juce::Drawable::parseSVGPath (k.solid)); }
    auto& hub = Hub::get(); ++hub.windows; hub.touch(); sel = p.uid(); look = &scene::looks[hub.look];
    setOpaque (true); setResizable (true, true);
    const int w = hub.width; setResizeLimits (960, 540, 2400, 1350); getConstrainer()->setFixedAspectRatio (16.0 / 9.0); setSize (w, juce::roundToInt (w * 9.0 / 16.0)); startTimerHz (24);
}
Window::~Window()
{
    stopTimer(); if (held != nullptr && held->up) held->up (pointer);
    auto& hub = Hub::get(); hub.width = getWidth(); hub.savePrefs(); if (--hub.windows <= 0) hub.stopListening(); hub.touch();
}
void Window::resized() { if (name != nullptr) { const float s = (float) getWidth() / 1600.0f; name->setBounds ((nameArea * s).toNearestInt()); } }
MixerProcessor* Window::chosen() { if (auto* c = Hub::get().find (sel)) return c; sel = mine.uid(); return &mine; }
int Window::chosenIndex() const { for (size_t i = 0; i < buses.size(); ++i) if (buses[i]->uid() == sel) return (int) i; return 0; }
void Window::choose (MixerProcessor* p) { if (p->uid() != sel) { Hub::get().stopListening(); picking = false; endRename (true); } sel = p->uid(); repaint(); }

std::vector<Window::Give> Window::givesOf (MixerProcessor& p) const
{
    std::vector<Give> out;
    for (auto t : p.state.state.getChildWithName ("YIELDS")) if (auto* c = Hub::get().find (t["to"].toString())) { const auto d = p.duckOf (t); out.push_back ({ c, d.amount, d.hits, false }); }
    for (auto* c : Hub::get().copies) if (c != &p && c->isLead() && ! p.linkTo (c->uid()).isValid()) out.push_back ({ c, c->get ("leadamt"), false, true });
    return out;
}
Window::Give* Window::pairOf (std::vector<Give>& v) const { for (auto& q : v) if (q.to->uid() == focus) return &q; return v.empty() ? nullptr : &v.front(); }
Duck Window::duckOf (MixerProcessor& me, const Give& y) const { return y.lead ? y.to->leadDuck() : me.duckOf (me.linkTo (y.to->uid())); }
void Window::setDuck (MixerProcessor& me, const Give& y, const Duck& d) { if (y.lead) y.to->setDuck (y.to->leadTree(), d); else me.setDuck (me.linkTo (y.to->uid()), d); }
void Window::link (MixerProcessor& a, MixerProcessor& b) { if (&a == &b) return; Hub::get().save(); a.makeLink (b, Duck::forHits (isHits (b.kind()))); sel = a.uid(); focus = b.uid(); if (! has (1)) toggle (1); }

float Window::curve (const std::array<float, kBands>& v, float o) const
{
    const float p = juce::jlimit (0.0f, (float) (kBands - 1), (o - 4.977f) * 2.0f); const int i = std::min (kBands - 2, (int) p); float f = p - (float) i; f = f * f * (3 - 2 * f);
    return v[(size_t) i] + (v[(size_t) i + 1] - v[(size_t) i]) * f;
}
float Window::usual (int seat, float o) const
{
    // what it has sounded like so far; before that, what its kind usually sounds like
    std::array<float, kBands> v; float top = 0; auto& u = buses[(size_t) seat]->slot->usual;
    for (size_t b = 0; b < kBands; ++b) { v[b] = std::max (u[left][b].load(), u[right][b].load()); top = std::max (top, v[b]); }
    return top > 0.2f ? curve (v, o) / top : energy (seats[(size_t) seat].kind, o);
}
void Window::listenTo (Listen l) { auto& hub = Hub::get(); if (hub.listen == l) hub.stopListening(); else { hub.stopListening(); auto v = givesOf (*chosen()); if (auto* y = pairOf (v)) { hub.ear = chosen()->slot; hub.source = y->to->slot; hub.listen = l; } } refreshListening(); repaint(); }
void Window::refreshListening()
{
    auto& hub = Hub::get(); if (hub.listen == Listen::off || hub.ear != chosen()->slot) return;
    auto v = givesOf (*chosen()); auto* y = pairOf (v); if (y == nullptr) { hub.stopListening(); return; }
    const auto d = duckOf (*chosen(), *y); hub.source = y->to->slot; hub.earLow = d.low; hub.earHigh = d.high;
}

void Window::timerCallback()
{
    auto& hub = Hub::get(); const juce::ScopedLock sl (hub.lock);
    if (seen != hub.version.load() || look != &scene::looks[hub.look]) { seen = hub.version.load(); look = &scene::looks[hub.look]; refreshListening(); repaint(); }
    // the spectra of the pair on the graph
    auto* me = chosen(); auto v = givesOf (*me); auto* y = pairOf (v); const bool was = live; live = false; bool moving = false;
    if (y != nullptr)
    {
        std::array<float, kBands> cut {}; for (auto& s : me->shown) if (s.key.load() == y->to->slot) { for (size_t b = 0; b < kBands; ++b) cut[b] = s.cut[b].load(); break; }
        const bool on = me->running && hub.windows > 0;
        for (size_t b = 0; b < kBands; ++b)
        {
            const auto go = [&moving] (float& x, float to) { const float d = to - x; x += d * (d > 0 ? 0.7f : 0.25f); if (std::abs (d) > 0.004f) moving = true; };
            go (leadNow[b], on ? y->to->slot->level[b].load() : 0); go (meNow[b], on ? me->slot->level[b].load() : 0); go (cutNow[b], on ? cut[b] : 0);
            live = live || leadNow[b] > 0.05f || meNow[b] > 0.05f;
        }
    }
    if ((moving || was != live) && has (1) && ! graphArea.isEmpty()) { const float s = (float) getWidth() / 1600.0f; repaint ((graphArea * s).getSmallestIntegerContainer()); }
}

// ---------------------------------------------------------------- mouse
Window::Hit& Window::hit (R r, const String& n, std::function<void (P)> down) { Hit h; h.area = r; h.name = n; h.down = std::move (down); hits.push_back (std::move (h)); return hits.back(); }
static juce::Point<float> toRoom (const juce::Component& c, const juce::MouseEvent& e) { return e.position * (1600.0f / (float) c.getWidth()); }
void Window::mouseDown (const juce::MouseEvent& e)
{
    pointer = toRoom (*this, e); endRename (true);
    held = nullptr; for (size_t i = hits.size(); i-- > 0;) if (hits[i].area.contains (pointer) && (! hits[i].inside || hits[i].inside (pointer))) { held = std::make_unique<Hit> (hits[i]); break; }
    if (held != nullptr && held->down) { held->down (pointer); Hub::get().touch(); repaint(); }
}
void Window::mouseDrag (const juce::MouseEvent& e) { pointer = toRoom (*this, e); if (held != nullptr && held->drag) { auto p = pointer; turned = e.mods.isShiftDown() ? 0.19f : 1.0f; held->drag (p); repaint(); } }
void Window::mouseUp (const juce::MouseEvent& e) { pointer = toRoom (*this, e); if (auto h = std::move (held)) if (h->up) { h->up (pointer); repaint(); } }
void Window::mouseDoubleClick (const juce::MouseEvent& e) { const auto p = toRoom (*this, e); for (size_t i = hits.size(); i-- > 0;) if (hits[i].area.contains (p) && (! hits[i].inside || hits[i].inside (p))) { if (auto f = hits[i].twice) { f(); repaint(); } return; } }
void Window::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) { const auto p = toRoom (*this, e); for (size_t i = hits.size(); i-- > 0;) if (hits[i].area.contains (p) && (! hits[i].inside || hits[i].inside (p))) { if (auto f = hits[i].wheel) { f (w.isReversed ? -w.deltaY : w.deltaY); repaint(); } return; } }
void Window::mouseMove (const juce::MouseEvent& e)
{
    pointer = toRoom (*this, e); auto cur = juce::MouseCursor::NormalCursor; for (size_t i = hits.size(); i-- > 0;) if (hits[i].area.contains (pointer) && (! hits[i].inside || hits[i].inside (pointer))) { cur = hits[i].cursor; break; }
    setMouseCursor (cur); const float h = has (1) && graphArea.contains (pointer) ? pointer.x : -1.0f; if (h != hover) { hover = h; repaint(); }
}
void Window::mouseExit (const juce::MouseEvent&) { if (hover >= 0) { hover = -1; repaint(); } }
String Window::getTooltip() { const auto p = getMouseXYRelative().toFloat() * (1600.0f / (float) getWidth()); for (size_t i = hits.size(); i-- > 0;) if (hits[i].area.contains (p) && (! hits[i].inside || hits[i].inside (p))) return hits[i].tip ? hits[i].name : String(); return {}; }
juce::Point<int> Window::find (const String& n) const { for (size_t i = hits.size(); i-- > 0;) if (hits[i].name == n) return (hits[i].area.getCentre() * ((float) getWidth() / 1600.0f)).toInt(); return { -1, -1 }; }

// ---------------------------------------------------------------- drawing tools
#define COL(x) juce::Colour (look->x)
juce::Font Window::font (float size, int weight) const { return juce::Font (juce::FontOptions (weight >= 600 ? bold : medium).withPointHeight (size)); }
float Window::textWidth (const String& s, float size, int weight) const { return juce::GlyphArrangement::getStringWidth (font (size, weight), s); }
void Window::text (const String& s0, float x, float base, float size, C c, int weight, float align, float most, C halo)
{
    if (s0.isEmpty()) return; auto s = s0; const auto f = font (size, weight); float w = juce::GlyphArrangement::getStringWidth (f, s);
    if (most > 0 && w > most) { while (s.length() > 1 && w > most) { s = s.dropLastCharacters (1).trimEnd(); w = juce::GlyphArrangement::getStringWidth (f, s + String::charToString (0x2026)); } s << String::charToString (0x2026); }
    juce::GlyphArrangement a; a.addLineOfText (f, s, x - w * align, base);
    if (! halo.isTransparent()) { juce::Path p; a.createPath (p); g->setColour (halo); g->strokePath (p, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved)); }
    g->setColour (c); a.draw (*g);
}
void Window::box (R r, float corner, C fill, C edge, float width) { if (! fill.isTransparent()) { g->setColour (fill); g->fillRoundedRectangle (r, corner); } if (! edge.isTransparent()) { g->setColour (edge); g->drawRoundedRectangle (r.reduced (width * 0.5f), corner, width); } }
void Window::line (const char* d, float x, float y, C c, float size) { auto p = juce::Drawable::parseSVGPath (d); g->setColour (c); g->strokePath (p, juce::PathStrokeType (1.9f * size / 20.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::scale (size / 20.0f).translated (x - size * 0.5f, y - size * 0.5f)); }
void Window::icon (int k, C c, float x, float y, float size)
{
    const float s = size / 160.0f; const auto t = juce::AffineTransform::translation (0, 70).scaled (s).translated (x, y);
    g->setColour (c); g->strokePath (lines[(size_t) k], juce::PathStrokeType (8.2f * s, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), t); if (! solids[(size_t) k].isEmpty()) g->fillPath (solids[(size_t) k], t);
}
void Window::square (R r, const char* i, const String& n, std::function<void()> f, bool on) { box (r, 7, on ? COL (ac) : COL (btn), COL (ln)); line (i, r.getCentreX(), r.getCentreY(), on ? COL (ona) : COL (tx2)); hit (r, n, [f] (P) { f(); }); }
juce::Colour Window::reads (C c) const
{
    if (look == &scene::looks[1]) for (auto& d : scene::deep) if (d[0] == c.getARGB()) c = C (d[1]);
    const auto lum = [] (C v) { const auto f = [] (float x) { return x <= 0.03928f ? x / 12.92f : std::pow ((x + 0.055f) / 1.055f, 2.4f); }; return 0.2126f * f (v.getFloatRed()) + 0.7152f * f (v.getFloatGreen()) + 0.0722f * f (v.getFloatBlue()); };
    const float back = lum (COL (disc)); const C to = back > 0.4f ? juce::Colours::black : juce::Colours::white;
    for (float t = 0; t <= 1; t += 0.05f) { const auto v = c.interpolatedWith (to, t); const float l = lum (v); if ((std::max (l, back) + 0.05f) / (std::min (l, back) + 0.05f) >= 3.6f) return v; } return to;
}
void Window::knob (float cx, float top, const Knob& k)
{
    const float f = juce::jlimit (0.0f, 1.0f, (k.value - k.min) / (k.max - k.min)), a = -135 + 270 * f, cy = top + 33 * 0.935f, u = 0.935f;
    const juce::PathStrokeType round (3.5f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g->setColour (COL (trk)); g->strokePath (polar (cx, cy, 28 * u, -135, 135), round); g->setColour (COL (ac)); g->strokePath (polar (cx, cy, 28 * u, -135, a), round);
    const auto dot = [&] (float r, C c) { g->setColour (c); g->fillEllipse (cx - r * u, cy - r * u, 2 * r * u, 2 * r * u); }; dot (22, COL (rim)); dot (20.5f, COL (cap)); dot (15, COL (top));
    const float t = juce::degreesToRadians (a); juce::Path m; m.startNewSubPath (cx + std::sin (t) * 9 * u, cy - std::cos (t) * 9 * u); m.lineTo (cx + std::sin (t) * 17 * u, cy - std::cos (t) * 17 * u);
    g->setColour (COL (kp)); g->strokePath (m, juce::PathStrokeType (2.6f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    text (k.label, cx, top + 73, 13, COL (mu), 500, 0.5f); text (k.text, cx, top + 92, 14, COL (tx), 600, 0.5f);
    auto& h = hit ({ cx - 31, top, 62, 58 }, k.label); h.cursor = juce::MouseCursor::UpDownResizeCursor; h.tip = false;
    auto val = std::make_shared<float> (k.value); auto y = std::make_shared<float> (0.0f); const auto snap = [k] (float v) { return juce::jlimit (k.min, k.max, std::round (v / k.step) * k.step); };
    h.down = [k, y] (P p) { Hub::get().save(); *y = p.y; if (k.begin) k.begin(); };
    h.drag = [this, k, val, y, snap] (P p) { *val = juce::jlimit (k.min, k.max, *val + (*y - p.y) / 190.0f * turned * (k.max - k.min)); *y = p.y; k.put (snap (*val)); }; h.up = [k] (P) { if (k.end) k.end(); };
    h.twice = [k] { Hub::get().save(); if (k.begin) k.begin(); k.put (k.rest); if (k.end) k.end(); };
    h.wheel = [k, snap] (float d) { const float s = std::max (k.step, (k.max - k.min) * std::abs (d) * 0.12f); if (k.begin) k.begin(); k.put (snap (k.value + (d > 0 ? s : -s))); if (k.end) k.end(); };
}

// ---------------------------------------------------------------- the room
void Window::sit()
{
    buses = Hub::get().copies; seats.clear(); bool solo = false; for (auto* b : buses) solo = solo || b->get ("solo") > 0.5f;
    for (auto* b : buses)
    {
        Seat q; q.p = b->place(); q.s = scaleAt (q.p.z); q.x = 450 + 430 * q.s * q.p.x; q.y = HY + (FY - HY) * q.s; q.r = 22 + 17 * q.s; q.low = 450 + 430 * q.s * q.p.lowEdge(); q.high = 450 + 430 * q.s * q.p.highEdge(); q.sx = q.x; q.sy = q.y;
        q.kind = b->kind(); q.colour = reads (b->busColour()); q.name = b->busName(); q.dim = b->get ("mute") > 0.5f || (solo && b->get ("solo") < 0.5f);
        for (auto* o : b->owners()) for (size_t i = 0; i < buses.size(); ++i) if (buses[i] == o) q.own.push_back ((int) i);
        seats.push_back (q);
    }
    // reverbs and delays stay centred in the panorama but are drawn at the ends of their band, so they don't hide behind the band
    int n = 0; for (size_t i = 0; i < seats.size(); ++i)
    {
        auto& q = seats[i]; if (! q.own.empty()) { auto& o = seats[(size_t) q.own[0]]; q.sx = o.x - o.r * 1.5f; q.sy = o.y - o.r; continue; }
        if (isAir (q.kind) && ! (bool) buses[i]->state.state["loose"]) { const float half = (q.high - q.low) / 2 * (1 - 0.3f * (float) (n / 2)); if (half > 60) q.sx = (q.low + q.high) / 2 + (n % 2 ? half : -half); ++n; }
    }
}
void Window::arrow (P p, float rp, P q, float rq, float amount, C c, bool dots, float alpha, std::function<void()> pick)
{
    const float dx = q.x - p.x, dy = q.y - p.y, L = std::max (1.0f, std::hypot (dx, dy)), bend = L < 90 ? 0.55f : 0.16f, sg = dx < -1 ? -1.0f : 1.0f; const P m { (p.x + q.x) / 2 - sg * dy * bend, (p.y + q.y) / 2 + sg * dx * bend };
    const auto end = [m] (P o, float r) { const float l = std::max (1.0f, m.getDistanceFrom (o)); return std::make_pair (P (o.x + (m.x - o.x) / l * r, o.y + (m.y - o.y) / l * r), P ((o.x - m.x) / l, (o.y - m.y) / l)); };
    const auto a = end (p, rp + 5), t = end (q, rq + 5); const float h = 9 + amount * 0.3f; const P u = t.second, b = t.first - u * h; juce::Path s, k; s.startNewSubPath (a.first); s.quadraticTo (m, b);
    const float w = 1.4f + amount * 0.32f; juce::PathStrokeType st (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); g->setColour (c.withMultipliedAlpha (alpha));
    if (dots) { const float d[2] { 0.1f, 8.0f }; juce::Path z; st.createDashedStroke (z, s, d, 2); g->fillPath (z); } else g->strokePath (s, st);
    k.addTriangle (t.first, { b.x - u.y * h * 0.5f, b.y + u.x * h * 0.5f }, { b.x + u.y * h * 0.5f, b.y - u.x * h * 0.5f }); g->fillPath (k);
    if (pick) { auto& i = hit (roomIn (s.getBounds().expanded (10)), "", [pick] (P) { pick(); }); i.tip = false; i.inside = [this, s] (P z) { P near; s.getNearestPoint (roomOut (z), near); return near.getDistanceFrom (roomOut (z)) < 10; }; }
}
void Window::drawRoom()
{
    box ({ 12, 62, 1008, 826 }, 10, COL (pan), COL (pln)); box ({ 20, 70, 992, 810 }, 6, COL (graph));
    auto& hub = Hub::get(); const int me = chosenIndex(); auto* mp = buses[(size_t) me]; const auto& ms = seats[(size_t) me]; const bool yields = mine.get ("yield") > 0.5f;
    std::vector<size_t> deep (seats.size()); for (size_t i = 0; i < deep.size(); ++i) deep[i] = i; std::stable_sort (deep.begin(), deep.end(), [this] (size_t a, size_t b) { return seats[a].p.z > seats[b].p.z; });
    auto gives = givesOf (*mp); auto* pair = pairOf (gives); const auto listen = hub.ear == mp->slot ? hub.listen.load() : Listen::off;
    std::vector<Clash> clash;
    {
        juce::Graphics::ScopedSaveState ss (*g); g->reduceClipRegion (juce::Rectangle<int> (20, 70, 992, 810)); g->addTransform (juce::AffineTransform::translation (20, -100).scaled (1.0547f).translated (20.33f, 70));
        const auto seg = [this] (float x, float y, float u, float v, float w = 1) { g->drawLine (x, y, u, v, w); };
        juce::Path fl; fl.addQuadrilateral (245, 150, 655, 150, 880, 830, 20, 830); g->setColour (COL (floor)); g->fillPath (fl);
        g->setColour (COL (rg)); for (int i = 0; i <= 8; ++i) { const float s = scaleAt ((float) i / 8), y = HY + (FY - HY) * s; seg (450 - 430 * s, y, 450 + 430 * s, y); }
        const float s1 = scaleAt (1), y1 = HY + (FY - HY) * s1; for (int v = -100; v <= 100; v += 25) { const float x = (float) v * 0.01f * wall * 430; g->setColour (COL (rg)); seg (450 + x, FY, 450 + x * s1, y1); if (v % 100 == 0) text (v == 0 ? "C" : v < 0 ? "L" : "R", 450 + x, 855, 16, COL (mu), 600, 0.5f); }
        g->setColour (COL (ctr)); seg (450, 150, 450, 830); g->setColour (COL (ac)); seg (20, 830, 880, 830, 1.5f);
        const auto oval = [this] (float x, float y, float rx, float ry, C f, float fa, C s, float sa, float w, bool dash = false) { juce::Path p; p.addEllipse (x - rx, y - ry, 2 * rx, 2 * ry); g->setColour (f.withMultipliedAlpha (fa)); g->fillPath (p); g->setColour (s.withMultipliedAlpha (sa)); if (dash) { const float d[2] { 5, 5 }; juce::Path q; juce::PathStrokeType (w).createDashedStroke (q, p, d, 2); g->fillPath (q); } else g->strokePath (p, juce::PathStrokeType (w)); };
        if (yields) for (size_t i = 0; i < seats.size(); ++i) if (buses[i]->isLead()) { auto& q = seats[i]; oval (q.x, q.y, 122 * q.s, 53 * q.s, COL (tx), .05f, COL (tx), .25f, 1); oval (q.x, q.y, 92 * q.s, 40 * q.s, COL (tx), .08f, COL (tx), .45f, 1); }
        for (size_t i : deep) { auto& q = seats[i]; const bool on = (int) i == me; if (! q.own.empty() && ! on) continue; oval ((q.low + q.high) / 2, q.y, std::max (q.r + 6, (q.high - q.low) / 2), 22 * q.s, q.colour, on ? .34f : .13f, q.colour, on ? 1.0f : .6f, on ? 2.5f : 1.5f, ! q.own.empty()); }
        for (size_t i = 0; i < seats.size(); ++i) { auto& q = seats[i]; if (q.p.limit >= 100 || ! q.own.empty()) continue; const bool on = (int) i == me; for (float d : { -1.0f, 1.0f }) { const float x = 450 + d * 430 * q.s * q.p.limit * 0.01f * wall, y = q.y, w = on ? 3.0f : 2.0f; g->setColour (q.colour); seg (x, y - 24, x, y + 24, w); seg (x - d * 6, y - 24, x, y - 24, w); seg (x - d * 6, y + 24, x, y + 24, w); if (on) text (String (juce::roundToInt (q.p.limit)) + " %", x + d * 2, y - 28, 12.5f, COL (tx2), 600, d < 0 ? 1.0f : 0.0f); } }

        // same plane, same part of the panorama and a similar spectrum, with nobody giving way
        std::vector<size_t> ranked (seats.size()); for (size_t i = 0; i < ranked.size(); ++i) ranked[i] = i; std::stable_sort (ranked.begin(), ranked.end(), [this] (size_t a, size_t b) { return rankOf (seats[a].kind) < rankOf (seats[b].kind); });
        for (size_t n = 0; n < ranked.size(); ++n) for (size_t k = n + 1; k < ranked.size(); ++k)
        {
            const size_t a = ranked[n], b = ranked[k]; auto &A = seats[a], &B = seats[b]; if (String (kindId (A.kind)) == "other" || String (kindId (B.kind)) == "other") continue; if ((isKit (A.kind) && isKit (B.kind)) || isAir (A.kind) || isAir (B.kind)) continue; const String ka (kindId (A.kind));
            if ((ka == "drums" || ka == "kick") && String (kindId (B.kind)) == "bass") { if (std::abs (A.p.z - B.p.z) < 0.1f && std::abs (A.p.levelDb() - B.p.levelDb()) < 1.5f) clash.push_back ({ (int) a, (int) b, B.p.lowEdge(), B.p.highEdge(), (A.p.z + B.p.z) / 2, true }); continue; }
            if (std::abs (A.p.z - B.p.z) > 0.14f || alike (A.kind, B.kind) < 0.45f) continue; const float l = std::max (A.p.lowEdge(), B.p.lowEdge()), h = std::min (A.p.highEdge(), B.p.highEdge()); if (h - l < 0.1f) continue;
            const auto amt = [this] (size_t x, size_t y) { auto t = buses[x]->linkTo (buses[y]->uid()); return t.isValid() && buses[x]->duckOf (t).amount > 0; };
            if (! (yields && ((buses[a]->isLead() && buses[a]->get ("leadamt") > 0) || (buses[b]->isLead() && buses[b]->get ("leadamt") > 0) || amt (a, b) || amt (b, a)))) clash.push_back ({ (int) a, (int) b, l, h, (A.p.z + B.p.z) / 2, false });
        }
        const C amber (0xffffb020); for (auto& k : clash) { const float s = scaleAt (k.z), l = 450 + 430 * s * k.l, h = 450 + 430 * s * k.h; oval ((l + h) / 2, HY + (FY - HY) * s, std::max (30.0f, (h - l) / 2), 20 * s, amber, .4f, amber, 1, 2, true); }

        if (yields) for (size_t i = 0; i < buses.size(); ++i) for (auto& y : givesOf (*buses[i])) if (! y.lead) for (size_t k = 0; k < buses.size(); ++k) if (buses[k] == y.to)
            arrow ({ seats[i].sx, seats[i].sy }, seats[i].r, { seats[k].sx, seats[k].sy }, seats[k].r, y.amount, seats[i].colour, y.hits, (int) i == me ? 1.0f : .55f, [this, a = buses[i]->uid(), b = y.to->uid()] { if (auto* p = Hub::get().find (a)) choose (p); focus = b; if (! has (1)) toggle (1); });

        const auto drag = [this] (size_t i, bool halo) {
            // where it was grabbed, so it doesn't jump under the pointer
            auto h = [this, id = buses[i]->uid(), q = seats[i], halo, off = std::make_shared<P>(), from = std::make_shared<P>(), stuck = std::make_shared<bool> (halo)] (int what, P z) {
                auto* b = Hub::get().find (id); if (b == nullptr) return; const P p = roomOut (z);
                if (what == 0) { Hub::get().save(); choose (b); *from = p; *off = halo ? P() : P (p.x - q.x, p.y - q.y); b->begin ("pan"); b->begin ("distance"); }
                else if (what == 2) { b->end ("pan"); b->end ("distance"); }
                else { if (*stuck) { if (p.getDistanceFrom (*from) < 30) return; b->note ("loose", true); *stuck = false; } else if (p.getDistanceFrom (*from) < 2) return;
                    const float s = juce::jlimit (scaleAt (1), 1.0f, (p.y - off->y - HY) / (FY - HY)); b->setPlace (juce::jlimit (-wall, wall, (p.x - off->x - 450) / (430 * s)), (1 / s - 1) / 1.1f); } };
            return h; };
        const auto grab = [this] (R r, const String& n, auto f) { auto& h = hit (roomIn (r), n); h.cursor = juce::MouseCursor::DraggingHandCursor; h.tip = false; h.down = [f] (P p) { f (0, p); }; h.drag = [f] (P p) { f (1, p); }; h.up = [f] (P p) { f (2, p); }; };
        const auto shade = [&] (size_t i) { const auto it = listen == Listen::cut ? mp : pair != nullptr ? pair->to : nullptr; return listen != Listen::off ? (buses[i] == it ? 1.0f : .3f) : seats[i].dim ? .3f : 1.0f; };
        for (size_t i : deep)
        {
            auto& q = seats[i]; if (! q.own.empty()) continue; int n = 0;
            for (size_t v = 0; v < seats.size(); ++v) if (std::find (seats[v].own.begin(), seats[v].own.end(), (int) i) != seats[v].own.end())
            {
                auto& h = seats[v]; const bool on = (int) v == me; const float k = juce::jlimit (.75f, 1.4f, 1 + h.p.trim / 24) + .3f * (float) n++, rr = q.r * k, al = shade (v); const auto ring = [&] (float f, float w, float a) { g->setColour (h.colour.withMultipliedAlpha (a * al)); g->drawEllipse (q.x - rr * f, q.y - rr * f, 2 * rr * f, 2 * rr * f, w); };
                g->setColour (h.colour.withMultipliedAlpha (.16f * al)); g->fillEllipse (q.x - rr * 1.95f, q.y - rr * 1.95f, rr * 3.9f, rr * 3.9f); ring (1.95f, on ? 2.0f : 1.2f, on ? .8f : .4f); ring (1.65f, on ? 2.0f : 1.4f, on ? .95f : .6f); ring (1.36f, on ? 2.4f : 1.6f, on ? 1.0f : .8f);
                if (h.own[0] == (int) i) text (h.name, q.x - rr * 1.45f, q.y + rr * 1.75f, 17, (on ? COL (tx) : COL (mid)).withMultipliedAlpha (al), 600, 1, 150, COL (graph));
                grab ({ q.x - rr * 1.95f, q.y - rr * 1.95f, rr * 3.9f, rr * 3.9f }, "disc " + h.name, drag (v, true));
            }
            const bool on = (int) i == me; const float al = shade (i), x = q.sx, y = q.y, r = q.r; g->saveState(); if (al < 1) g->beginTransparencyLayer (al);
            const auto disc = [&] (float rr, C c) { g->setColour (c); g->fillEllipse (x - rr, y - rr, 2 * rr, 2 * rr); }; if (on) disc (r + 11, q.colour.withAlpha (.28f)); disc (r, COL (disc)); g->setColour (q.colour); g->drawEllipse (x - r, y - r, 2 * r, 2 * r, on ? 3.0f : 2.0f);
            if (const float pu = buses[i]->get ("punch"); pu > 0.05f) { g->setColour (COL (tx)); g->strokePath (polar (x, y, r + 5, -135, -135 + 270 * pu / 9), juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); }
            icon (q.kind, q.colour, x, y - 0.04f * r, r * 1.6f); const float sd = q.x < 400 ? -1.0f : 1.0f; text (q.name, x + sd * (r * .86f + 4), y - r * .72f, 17, on ? COL (tx) : COL (mid), 600, sd < 0 ? 1.0f : 0.0f, 170, COL (graph));
            if (al < 1) g->endTransparencyLayer(); g->restoreState(); grab ({ x - r - 4, y - r - 4, 2 * r + 8, 2 * r + 8 }, "disc " + q.name, drag (i, false));
        }
        // the tags that open and close the band
        for (int n = 0; n < 2; ++n)
        {
            const float e = n ? ms.high : ms.low, far = ms.r + 28, gx = juce::jlimit (26.0f, 874.0f, ! ms.own.empty() ? e : n ? std::max (e, ms.x + far) : std::min (e, ms.x - far)); box ({ gx - 23, ms.y - 10, 46, 20 }, 4, COL (tag)); text (panName (n ? ms.p.highEdge() : ms.p.lowEdge()), gx, ms.y + 4.5f, 12.5f, COL (tagi), 700, .5f);
            auto& h = hit (roomIn (R (gx - 26, ms.y - 20, 52, 40)), n ? "right edge" : "left edge"); h.tip = false; h.cursor = juce::MouseCursor::LeftRightResizeCursor; const auto id = sel; h.down = [id] (P) { Hub::get().save(); if (auto* b = Hub::get().find (id)) b->begin ("width"); };
            h.drag = [this, id] (P z) { if (auto* b = Hub::get().find (id)) { const auto q = b->place(); b->move ("width", std::round (juce::jlimit (0.0f, q.limit, std::abs ((roomOut (z).x - 450) / (430 * scaleAt (q.z)) - q.x) / wall * 100))); } }; h.up = [id] (P) { if (auto* b = Hub::get().find (id)) b->end ("width"); };
        }
        // the button that makes arrows
        // on the side where the name isn't
        const P from { ms.sx + (ms.x < 400 ? 1.0f : -1.0f) * ms.r * .85f, ms.sy - ms.r * .95f }; if (linking) arrow (from, 0, roomOut (pointer), 0, 4, COL (ac), true, 1, {});
        if (buses.size() > 1)
        {
            g->setColour (COL (graph)); g->fillEllipse (from.x - 11, from.y - 11, 22, 22); g->setColour (COL (ac)); g->fillEllipse (from.x - 9, from.y - 9, 18, 18); juce::Path p; p.startNewSubPath (from.x - 4, from.y); p.lineTo (from.x + 4, from.y); p.startNewSubPath (from.x + .5f, from.y - 3.5f); p.lineTo (from.x + 4, from.y); p.lineTo (from.x + .5f, from.y + 3.5f); g->setColour (COL (ona)); g->strokePath (p, juce::PathStrokeType (2, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            auto& h = hit (roomIn (R (from.x - 16, from.y - 16, 32, 32)), "Drag onto the bus it yields to"); h.cursor = juce::MouseCursor::CrosshairCursor; h.down = [this] (P) { linking = true; }; h.drag = [] (P) {};
            h.up = [this] (P z) { linking = false; const P p = roomOut (z); size_t best = seats.size(); float bd = 80; for (size_t i = 0; i < seats.size(); ++i) if ((int) i != chosenIndex()) { const float d = p.getDistanceFrom ({ seats[i].sx, seats[i].sy }); if (d < bd) { bd = d; best = i; } } if (best < seats.size()) link (*chosen(), *buses[best]); };
        }
        else text ("Put a copy of L4 S4L4 at the end of each bus: they all meet here", 450, 128, 18, COL (mu), 600, .5f);
    }
    // what falls on top of each other, with the way out
    float y = 80; std::set<int> done;
    for (int pass = 0; pass < 2; ++pass) for (auto& k : clash)
    {
        if (k.low != (pass == 0) || (! k.low && ! done.insert (k.b).second)) continue; std::vector<String> who; String names; for (auto& c : clash) if (c.low == k.low && c.b == k.b && (! k.low || c.a == k.a)) { names << (names.isEmpty() ? "" : ", ") << seats[(size_t) c.a].name; who.push_back (buses[(size_t) c.a]->uid()); }
        const String t = seats[(size_t) k.b].name + " " + String::charToString (0xb7) + " " + names; const float w = textWidth (t, 14) + 38 + 52; const R r (32, y, w, 36); box (r, 7, C (0xff1f1b12), C (0xffffb020)); line (iWarn, r.getX() + 20, r.getCentreY(), C (0xffffb020)); text (t, r.getX() + 38, r.getCentreY() + 5, 14, C (0xffffd48a)); box ({ r.getRight() - 48, y + 6, 42, 24 }, 5, C (0xffffb020)); text ("Fix", r.getRight() - 27, r.getCentreY() + 5, 14, C (0xff101113), 700, .5f);
        hit (r, k.low ? "Put " + seats[(size_t) k.b].name + " behind" : "Make " + seats[(size_t) k.b].name + " yield", [this, low = k.low, id = buses[(size_t) k.b]->uid(), who] (P) {
            auto& h = Hub::get(); auto* b = h.find (id); if (b == nullptr) return; h.save(); choose (b);
            for (auto& w2 : who) if (auto* a = h.find (w2)) { if (low) { const auto q = a->place(); b->set ("distance", std::min (100.0f, (q.z + .14f) * 100)); b->set ("keep", 1); b->set ("trim", juce::jlimit (-12.0f, 12.0f, q.levelDb() - 3)); } else b->makeLink (*a, Duck::forHits (isHits (a->kind()))); } if (! low) focus = who[0]; }); y += 42;
    }
}

// ---------------------------------------------------------------- the bar on top
void Window::drawTop()
{
    text ("L4 S4L4", 12, 41, 25, COL (tx), 800); float x = 12 + textWidth ("L4 S4L4", 25, 800) + 18; auto& hub = Hub::get();
    for (int i = 0; i < 4; ++i, x += 44) { auto& k = scene::looks[i]; const float cx = x + 20, cy = 32; g->setColour (C (k.pan)); g->fillEllipse (cx - 15, cy - 15, 30, 30); g->setColour (COL (ln)); g->drawEllipse (cx - 14.5f, cy - 14.5f, 29, 29, 1); g->setColour (C (k.ac)); g->fillEllipse (cx - 6.5f, cy - 6.5f, 13, 13); if (hub.look == i) { g->setColour (COL (tx)); g->drawEllipse (cx - 19, cy - 19, 38, 38, 2); } hit ({ x, 12, 40, 40 }, "Color " + String (i + 1), [i] (P) { Hub::get().look = i; Hub::get().savePrefs(); }); }
    square ({ 1548, 12, 40, 40 }, "", "Guide", [this] { tour = 0; menu = picking = false; }); text ("?", 1568, 38.5f, 18, COL (tx2), 700, .5f);
    square ({ 1502, 12, 40, 40 }, iAgain, "Start again", [this] { menu = ! menu; }); square ({ 1456, 12, 40, 40 }, iRedo, "Redo", [] { Hub::get().redo(); }); square ({ 1410, 12, 40, 40 }, iUndo, "Undo", [] { Hub::get().undo(); });
    const bool on = mine.get ("yield") > .5f; const float w = textWidth ("Yield", 14); text ("Yield", 1392 - w, 37, 14, COL (tx2)); const float sx = 1392 - w - 45; box ({ sx, 22, 36, 20 }, 10, on ? COL (ac) : COL (tog)); g->setColour (COL (disc)); g->fillEllipse (sx + (on ? 18.0f : 2.0f), 24, 16, 16);
    hit ({ sx, 12, 45 + w, 40 }, on ? "Turn every yield off" : "Turn the yields on", [on] (P) { const juce::ScopedLock sl (Hub::get().lock); for (auto* c : Hub::get().copies) c->set ("yield", on ? 0.0f : 1.0f); });
}

// ---------------------------------------------------------------- modules
float Window::moduleHeight (int m) const { const float n = (float) std::max ((size_t) 1, buses.size()); return m == 0 ? 178.0f : m == 1 ? 428.0f : m == 2 ? n * std::min (34.0f, 400 / n) + 12 : n * std::min (30.0f, 400 / n) + 46; }
std::vector<int> Window::fits (std::vector<int> o) const { const auto sum = [this, &o] { float s = 0; for (int m : o) s += moduleHeight (m); return s; }; while (o.size() > 1 && sum() > 618) { size_t big = 0; for (size_t i = 1; i + 1 < o.size(); ++i) if (moduleHeight (o[i]) > moduleHeight (o[big])) big = i; o.erase (o.begin() + (int) big); } return o; }
bool Window::has (int m) const { const auto o = tour >= 0 ? steps()[(size_t) tour].open : fits (open); return std::find (o.begin(), o.end(), m) != o.end(); }
void Window::toggle (int m) { open = fits (open); auto i = std::find (open.begin(), open.end(), m); if (i != open.end()) open.erase (i); else open.push_back (m); open = fits (open); picking = false; endRename (true); repaint(); }
void Window::header (float y, float h, int m, const char* n, const char* i, const String& note)
{
    box ({ 1032, y, 556, h }, 10, COL (pan), COL (pln)); line (i, 1057, y + 23, COL (ac)); text (n, 1077, y + 28.5f, 16, COL (tx), 700); const float x = 1087 + textWidth (n, 16, 700); if (note.isNotEmpty()) text (note, 1544, y + 28, 14, COL (mu), 600, 1, 1540 - x);
    line (has (m) ? iUp : iDown, 1564, y + 23, COL (mu)); auto& k = hit ({ 1032, y, 556, 45 }, String (n) + " module", [this, m] (P) { toggle (m); }); k.tip = false;
}
void Window::drawModules()
{
    float y = 62; auto gives = givesOf (*chosen()); String yn; if (! has (1)) for (auto& q : gives) yn << (yn.isEmpty() ? "" : ", ") << q.to->busName() << " " << (q.amount > 0 ? minus + String (q.amount, 1) : String ("off"));
    const char* const names[] { "Bus", "Yields", "Mixer", "Table" }; const char* const icons[] { iBus, iGo, iMix, iTab }; graphArea = {};
    for (int m = 0; m < 4; ++m) { const float h = 46 + (has (m) ? moduleHeight (m) : 0); header (y, h, m, names[m], icons[m], m == 0 && ! has (0) ? chosen()->busName() : m == 1 ? yn : String()); if (has (m)) { if (m == 0) drawBus (y + 45); if (m == 1) drawYields (y + 45); if (m == 2) drawMixer (y + 45); if (m == 3) drawTable (y + 45); } y += h + 8; }
    if (picking) drawPicker();
}
void Window::drawBus (float y)
{
    auto* p = chosen(); const auto& q = seats[(size_t) chosenIndex()]; const float cy = y + 32; const auto id = p->uid();
    g->setColour (COL (well)); g->fillEllipse (1046, cy - 30, 60, 60); g->setColour (q.colour); g->drawEllipse (1046, cy - 30, 60, 60, 2.5f); icon (q.kind, q.colour, 1076, cy, 42); { auto& h = hit ({ 1046, cy - 30, 60, 60 }, "Change icon or color", [this] (P) { picking = ! picking; menu = false; }); h.tip = true; }
    float x = 1574 - 40; const auto on = [id] (auto f) { return [id, f] { if (auto* b = Hub::get().find (id)) { Hub::get().save(); f (*b); } }; };
    square ({ x, cy - 20, 40, 40 }, iStar, "Everyone yields to " + q.name, on ([] (MixerProcessor& b) { b.set ("lead", b.isLead() ? 0.0f : 1.0f); }), p->isLead()); x -= 48;
    square ({ x, cy - 20, 40, 40 }, iLock, "Keep level at any distance", on ([] (MixerProcessor& b) { b.set ("keep", b.get ("keep") > .5f ? 0.0f : 1.0f); }), q.p.keepLevel); x -= 48;
    const bool loose = p->state.state["loose"]; bool could = false; String owner; if (loose) { p->state.state.setProperty ("loose", false, nullptr); for (auto* o : p->owners()) { owner << (owner.isEmpty() ? "" : " and ") << o->busName(); could = true; } p->state.state.setProperty ("loose", true, nullptr); }
    if (! q.own.empty() || could) { square ({ x, cy - 20, 40, 40 }, iChain, could ? "Back to " + owner : "Set loose", on ([loose] (MixerProcessor& b) { if (loose) b.note ("loose", {}); else { const auto z = b.place(); b.setPlace (z.x, z.z); b.note ("loose", true); } })); x -= 48; }
    nameArea = { 1118, cy - 22, x + 30 - 1118, 44 }; if (name == nullptr) text (q.name, 1128, cy + 9, 26, COL (tx), 700, 0, nameArea.getWidth() - 14); { auto& h = hit (nameArea, "Rename", [this] (P) { rename(); }); h.cursor = juce::MouseCursor::IBeamCursor; }
    const auto edit = [id] (const char* w) { return [id, w] (float v) { if (auto* b = Hub::get().find (id)) b->move (w, v); }; }; const auto beg = [id] (const char* w) { return [id, w] { if (auto* b = Hub::get().find (id)) b->begin (w); }; }; const auto fin = [id] (const char* w) { return [id, w] { if (auto* b = Hub::get().find (id)) b->end (w); }; };
    // turning Pan or Distance pulls a halo away from its instrument
    const auto free = [id] (bool pan) { return [id, pan] (float v) { if (auto* b = Hub::get().find (id)) { auto z = b->place(); if (! b->owners().empty()) { b->setPlace (z.x, z.z); b->note ("loose", true); } b->move (pan ? "pan" : "distance", v); } }; };
    const float top = y + 68, w = 105.2f, x0 = 1046 + w / 2;
    knob (x0, top, { "Pan", panName (q.p.x), -q.p.limit, q.p.limit, 1, q.p.x / wall * 100, 0, free (true), beg ("pan"), fin ("pan") }); knob (x0 + w, top, { "Distance", String (juce::roundToInt (q.p.z * 100)) + " %", 0, 100, 1, q.p.z * 100, 0, free (false), beg ("distance"), fin ("distance") });
    knob (x0 + 2 * w, top, { "Width", q.p.width < 3 ? String ("Mono") : String (juce::roundToInt (q.p.width)) + " %", 0, 100, 1, q.p.width, 100, edit ("width"), beg ("width"), fin ("width") }); knob (x0 + 3 * w, top, { "Limit", q.p.limit >= 100 ? String ("Off") : String (juce::roundToInt (q.p.limit)) + " %", 20, 100, 1, q.p.limit, 100, edit ("limit"), beg ("limit"), fin ("limit") });
    const float pu = p->get ("punch"); knob (x0 + 4 * w, top, { "Punch", pu > .05f ? db (pu) : String ("Off"), 0, 9, .5f, pu, 0, edit ("punch"), beg ("punch"), fin ("punch") });
}
void Window::rename()
{
    name = std::make_unique<juce::TextEditor>(); auto& t = *name; const float s = (float) getWidth() / 1600.0f; t.setFont (font (26 * s, 700)); t.setColour (juce::TextEditor::backgroundColourId, COL (well)); t.setColour (juce::TextEditor::textColourId, COL (tx)); t.setColour (juce::TextEditor::outlineColourId, COL (ln)); t.setColour (juce::TextEditor::focusedOutlineColourId, COL (ac)); t.setColour (juce::TextEditor::highlightColourId, COL (ac).withAlpha (.4f)); t.setColour (juce::TextEditor::highlightedTextColourId, COL (tx)); t.setColour (juce::CaretComponent::caretColourId, COL (tx));
    t.setText (chosen()->busName(), false); t.setInputRestrictions (24); t.setIndents (juce::roundToInt (10 * s), 0); t.setJustification (juce::Justification::centredLeft); addAndMakeVisible (t); resized(); t.selectAll(); t.grabKeyboardFocus();
    // the editor can't delete itself from its own callback
    const auto close = [this] (bool keep) { return [w = juce::Component::SafePointer<Window> (this), keep] { juce::MessageManager::callAsync ([w, keep] { if (w != nullptr) w->endRename (keep); }); }; };
    t.onReturnKey = close (true); t.onFocusLost = close (true); t.onEscapeKey = close (false);
}
void Window::endRename (bool keep)
{
    if (name == nullptr) return; auto t = std::move (name); t->onReturnKey = t->onFocusLost = t->onEscapeKey = nullptr; const auto n = t->getText().trim(); t = nullptr;
    if (keep && n != chosen()->busName()) { Hub::get().save(); chosen()->note ("name", n); chosen()->note ("loose", {}); } repaint();
}
void Window::drawYields (float y)
{
    auto* p = chosen(); const auto id = p->uid(); const int mi = chosenIndex(); const auto& q = seats[(size_t) mi]; auto gives = givesOf (*p); auto* pair = pairOf (gives); auto& hub = Hub::get(); const float cy = y + 22;
    if (! graphOnly || pair == nullptr) {
    g->setColour (COL (well)); g->fillEllipse (1047, cy - 18, 36, 36); g->setColour (q.colour); g->drawEllipse (1047, cy - 18, 36, 36, 2); icon (q.kind, q.colour, 1065, cy, 26); line (iGo, 1099, cy, COL (mu));
    float x = 1115; const float stop = pair != nullptr ? 1482.0f : 1528.0f;
    // no room for every tab: the chosen one stays in view
    size_t first = 0; if (pair != nullptr) { const auto wide = [&] (const Give& a) { return 34 + 17 + textWidth (a.amount > 0 ? minus + String (a.amount, 1) : String ("off"), 14, 700); }; float used = 0; size_t at = (size_t) (pair - gives.data()); for (size_t i = at + 1; i-- > 0;) { used += wide (gives[i]) + 6; if (used > stop - 1115) { first = i + 1; break; } } }
    for (size_t i = first; i < gives.size(); ++i)
    {
        auto& v = gives[i]; int k = 0; for (size_t n = 0; n < buses.size(); ++n) if (buses[n] == v.to) k = (int) n; const auto& o = seats[(size_t) k]; const String t = v.amount > 0 ? minus + String (v.amount, 1) : String ("off"); const float w = 51 + textWidth (t, 14, 700); if (x + w > stop) break; const bool on = &v == pair;
        box ({ x, cy - 20, w, 40 }, 20, on ? COL (cap) : C(), on ? o.colour : COL (ln), 1.5f); icon (o.kind, o.colour, x + 21, cy, 28); text (t, x + 41, cy + 5, 14, COL (tx), 700); hit ({ x, cy - 20, w, 40 }, q.name + " yields to " + o.name, [this, f = v.to->uid()] (P) { focus = f; Hub::get().touch(); }); x += w + 6;
    }
    square ({ pair != nullptr ? 1488.0f : 1534.0f, cy - 20, 40, 40 }, iPlus, "Yield to another bus", [this, id] {
        juce::PopupMenu m; auto ids = std::make_shared<juce::StringArray>(); auto* b = Hub::get().find (id); if (b == nullptr) return; for (auto* c : Hub::get().copies) if (c != b && ! b->linkTo (c->uid()).isValid()) { ids->add (c->uid()); m.addItem (ids->size(), c->busName()); } if (ids->isEmpty()) m.addItem (99, "Put a copy on another bus first", false);
        const float s = (float) getWidth() / 1600.0f; m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal ((R (1488, 130, 40, 40) * s).toNearestInt()).withPosition (juce::Desktop::getMousePosition())), [w = juce::Component::SafePointer<Window> (this), id, ids] (int r) { auto &h = Hub::get(); if (w != nullptr && r > 0 && r <= ids->size()) if (auto *a = h.find (id), *c = h.find ((*ids)[r - 1]); a != nullptr && c != nullptr) { w->link (*a, *c); w->repaint(); } }); });
    if (pair == nullptr) { text (buses.size() > 1 ? "This bus doesn't give way to anyone yet. Press + to choose." : "Put a copy of L4 S4L4 on another bus to make them give way.", 1310, y + 200, 15, COL (mu), 500, .5f); return; }
    }
    const auto other = pair->to->uid(); const bool lead = pair->lead; int oi = 0; for (size_t n = 0; n < buses.size(); ++n) if (buses[n] == pair->to) oi = (int) n; const auto& o = seats[(size_t) oi]; const Give gv = *pair;
    if (! graphOnly) square ({ 1534, cy - 20, 40, 40 }, iCross, lead ? "Nobody yields to " + o.name + " any more" : "Remove " + o.name, [id, other, lead] { auto &h = Hub::get(); h.save(); if (lead) { if (auto* c = h.find (other)) c->set ("lead", 0); } else if (auto* b = h.find (id)) b->dropLink (other); });

    const auto d = duckOf (*p, *pair); const float most = p->get ("sum"); const bool yon = mine.get ("yield") > .5f;
    const auto change = [this, id, other, lead] (auto f) { auto *a = Hub::get().find (id), *b = Hub::get().find (other); if (a == nullptr || b == nullptr) return; const Give v { b, 0, false, lead }; if (! lead && ! a->linkTo (other).isValid()) return; auto k = duckOf (*a, v); f (k); setDuck (*a, v, k); refreshListening(); };
    // graph
    const float gy = y + 53, k = 538.0f / 540.0f; graphArea = { 1041, gy, 538, 210 * k }; constexpr float GW = 540, FL = 188; const auto yDb = [] (float v) { return 22 + v * 12.6f; }; const auto cx = [] (float o2) { return (o2 - kLow) / (kHigh - kLow) * 540.0f; };
    {
        juce::Graphics::ScopedSaveState ss (*g); box (graphArea, 6, COL (graph)); g->reduceClipRegion (graphArea.getSmallestIntegerContainer()); g->addTransform (juce::AffineTransform::scale (k).translated (1041, gy));
        const std::pair<float, const char*> ticks[] { { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" }, { 1000, "1k" }, { 2000, "2k" }, { 5000, "5k" }, { 10000, "10k" } }; for (auto& t : ticks) { const float tx = cx (std::log2 (t.first)); g->setColour (COL (gr)); g->fillRect (tx, 0.0f, 1.0f, FL); text (t.second, tx, 204, 12.5f, COL (mu), 500, .5f); }
        for (int v = 0; v <= 12; v += 3) { g->setColour (COL (gr)); g->fillRect (0.0f, yDb ((float) v), GW, 1.0f); }
        juce::Path L, A, E, F; const auto expect = [&] (float oc) { float s = 0; if (d.freeze) { std::array<float, kBands> h; for (size_t b = 0; b < kBands; ++b) h[b] = std::max (d.held[b], d.held[kBands + b]); s = curve (h, oc); } else s = usual (oi, oc); return yon ? std::min (most, d.amount * s * inside (d, oc)) : 0.0f; };
        const auto shape = [&] (int seat, const std::array<float, kBands>& now, float oc) { return FL - 130 * (live ? curve (now, oc) : usual (seat, oc)); }; const auto cutAt = [&] (float oc) { return live ? std::min (most, curve (cutNow, oc)) : expect (oc); };
        for (int i = 0; i <= 180; ++i) { const float oc = kLow + (float) i / 180 * (kHigh - kLow), px = (float) i * 3; const auto to = [i, px] (juce::Path& s, float v) { if (i == 0) s.startNewSubPath (px, v); else s.lineTo (px, v); }; to (L, shape (oi, leadNow, oc)); to (A, shape (mi, meNow, oc)); to (E, yDb (expect (oc))); to (F, yDb (cutAt (oc))); }
        auto fill = L; fill.lineTo (GW, FL); fill.lineTo (0, FL); fill.closeSubPath(); g->setColour (o.colour.withAlpha (live ? .2f : .1f)); g->fillPath (fill); g->setColour (o.colour.withAlpha (live ? .75f : .4f)); g->strokePath (L, juce::PathStrokeType (1.5f)); g->setColour (q.colour.withAlpha (live ? 1.0f : .55f)); g->strokePath (A, juce::PathStrokeType (1.8f));
        fill = F; fill.lineTo (GW, yDb (0)); fill.lineTo (0, yDb (0)); fill.closeSubPath(); g->setColour (COL (ac).withAlpha (.28f)); g->fillPath (fill); g->setColour (COL (graph).withAlpha (.7f)); g->fillRect (0.0f, 0.0f, cx (d.low), FL); g->fillRect (cx (d.high), 0.0f, GW - cx (d.high), FL);
        if (live) { g->setColour (COL (tx).withAlpha (.35f)); g->strokePath (E, juce::PathStrokeType (1.2f)); } g->setColour (COL (tx)); g->strokePath (F, juce::PathStrokeType (2.8f, juce::PathStrokeType::curved));
        for (int v = 0; v <= 12; v += 3) text (v ? minus + String (v) : String ("0"), 42, yDb ((float) v) - 4, 12.5f, COL (mu), 500, 0, 0, COL (graph));
        if (hover >= 0) { const float hx = juce::jlimit (0.0f, GW, (hover - 1041) / k), oc = kLow + hx / GW * (kHigh - kLow); g->setColour (COL (mu)); g->fillRect (hx, 0.0f, 1.0f, FL); text (hz (oc) + "   " + db (-cutAt (oc)), juce::jlimit (80.0f, GW - 80, hx), 17, 13.5f, COL (tx), 700, .5f, 0, COL (graph)); }
        for (int n = 0; n < 2; ++n) { const float ex = juce::jlimit (17.0f, GW - 17, cx (n ? d.high : d.low)); box ({ ex - 16, 11, 32, 22 }, 4, COL (tag)); text (n ? "HC" : "LC", ex, 26.5f, 12.5f, COL (tagi), 700, .5f);
            auto& h = hit ({ 1041 + (ex - 18) * k, gy, 36 * k, FL * k }, n ? "High cut" : "Low cut"); h.cursor = juce::MouseCursor::LeftRightResizeCursor; h.tip = false; h.down = [] (P) { Hub::get().save(); }; h.drag = [this, change, n, k] (P z) { hover = z.x; const float oc = kLow + juce::jlimit (0.0f, 540.0f, (z.x - 1041) / k) / 540 * (kHigh - kLow); change ([n, oc] (Duck& e) { if (n) e.high = std::max (oc, e.low + .5f); else e.low = std::min (oc, e.high - .5f); }); };
            h.twice = [change, n] { Hub::get().save(); change ([n] (Duck& e) { if (n) e.high = kHigh; else e.low = kLow; }); }; }
    }
    if (graphOnly) return;
    // switches
    const float my = gy + 218; box ({ 1047, my, 122, 40 }, 8, C(), COL (ln)); for (int n = 0; n < 2; ++n) { const R r (1051 + (float) n * 57, my + 4, 57, 32); const bool on = d.ms == (n == 1); if (on) box (r, 5, COL (ac)); text (n ? "M/S" : "L/R", r.getCentreX(), my + 25, 14, on ? COL (ona) : COL (mu), 700, .5f); hit (r, n ? "Mid and sides" : "Left and right", [change, n] (P) { Hub::get().save(); change ([n] (Duck& e) { e.ms = n == 1; }); }); }
    float bx = 1574; const auto flip = [&] (const char* t, const char* tip, bool on, std::function<void()> f) { const float w = textWidth (t, 14, 700) + 28; bx -= w; const R r (bx, my + 1, w, 38); box (r, 7, on ? COL (ac) : COL (btn), COL (ln)); text (t, r.getCentreX(), my + 25, 14, on ? COL (ona) : COL (mid), 700, .5f); hit (r, tip, [f] (P) { f(); }); bx -= 6; }; const auto ear = hub.ear == p->slot ? hub.listen.load() : Listen::off;
    flip ("Cut", "Hear what is taken away", ear == Listen::cut, [this] { listenTo (Listen::cut); }); flip ("Listen", "Hear what triggers the cut", ear == Listen::key, [this] { listenTo (Listen::key); });
    flip ("Freeze", "Hold the cut still, like a fixed EQ", d.freeze, [change, ok = o.kind, os = pair->to->slot] {
        Hub::get().save(); change ([&] (Duck& e) { e.freeze = ! e.freeze; if (! e.freeze) return; const size_t f = e.ms ? (size_t) mid : (size_t) left; float top = 0; for (size_t c = 0; c < 2; ++c) for (size_t b = 0; b < kBands; ++b) top = std::max (top, os->usual[f + c][b].load());
            for (size_t c = 0; c < 2; ++c) for (size_t b = 0; b < kBands; ++b) e.held[c * kBands + b] = top > .2f ? os->usual[f + c][b].load() / top : energy (ok, 4.977f + (float) b * .5f); }); });
    if (! lead) flip ("Hits", "Give way only on the hits", d.hits, [change] { Hub::get().save(); change ([] (Duck& e) { const auto n = Duck::forHits (! e.hits), was = Duck::forHits (e.hits); if (std::abs (e.attack - was.attack) < .01f) e.attack = n.attack; if (std::abs (e.release - was.release) < .01f) e.release = n.release; e.hits = ! e.hits; }); });
    // knobs
    const float top = y + 319, w = 538.0f / 7, x0 = 1041 + w / 2; const auto def = Duck::forHits (d.hits);
    const auto kn = [&] (int n, const char* l, const String& t, float a, float b, float st, float v, float rest, std::function<void (Duck&, float)> f) { knob (x0 + (float) n * w, top, { l, t, a, b, st, v, rest, [change, f] (float z) { change ([&] (Duck& e) { f (e, z); }); }, {}, {} }); };
    if (lead) knob (x0, top, { "Amount", gv.amount > 0 ? db (-gv.amount) : String ("Off"), 0, 12, .5f, gv.amount, 4, [other] (float z) { if (auto* b = Hub::get().find (other)) b->move ("leadamt", z); }, [other] { if (auto* b = Hub::get().find (other)) b->begin ("leadamt"); }, [other] { if (auto* b = Hub::get().find (other)) b->end ("leadamt"); } });
    else kn (0, "Amount", d.amount > 0 ? db (-d.amount) : String ("Off"), 0, 12, .5f, d.amount, 4, [] (Duck& e, float z) { e.amount = z; });
    kn (1, "Low", d.low <= kLow + .001f ? String ("Off") : hz (d.low), kLow, kHigh, .01f, d.low, kLow, [] (Duck& e, float z) { e.low = std::min (z, e.high - .5f); }); kn (2, "High", d.high >= kHigh - .02f ? String ("Off") : hz (d.high), kLow, kHigh, .01f, d.high, kHigh, [] (Duck& e, float z) { e.high = std::max (z, e.low + .5f); });
    kn (3, "Attack", ms (d.attack), -1, 8, .05f, d.attack, def.attack, [] (Duck& e, float z) { e.attack = z; }); kn (4, "Release", ms (d.release), 3.4f, 10, .05f, d.release, def.release, [] (Duck& e, float z) { e.release = z; });
    kn (5, d.ms ? "M / S" : "Side", std::abs (d.side) < .5f ? String ("Both") : String (d.side < 0 ? (d.ms ? "Mid " : "L ") : (d.ms ? "Side " : "R ")) + String (juce::roundToInt (std::abs (d.side))), -100, 100, 5, d.side, 0, [] (Duck& e, float z) { e.side = z; });
    knob (x0 + 6 * w, top, { "Max sum", db (-most), 1, 18, .5f, most, 8, [id] (float z) { if (auto* b = Hub::get().find (id)) b->move ("sum", z); }, [id] { if (auto* b = Hub::get().find (id)) b->begin ("sum"); }, [id] { if (auto* b = Hub::get().find (id)) b->end ("sum"); } });
}
void Window::drawMixer (float y)
{
    const float rh = std::min (34.0f, 400.0f / (float) buses.size()); const int me = chosenIndex(); y += 2;
    for (size_t i = 0; i < buses.size(); ++i, y += rh)
    {
        const auto& q = seats[i]; const auto id = buses[i]->uid(); const float cy = y + rh / 2; const R row (1041, y, 538, rh); if ((int) i == me) box (row, 6, q.colour.withAlpha (.16f));
        icon (q.kind, q.colour, 1061, cy, std::min (24.0f, rh)); text (q.name, 1081, cy + 5, 14, COL (tx), 700, 0, 84); const float bx = 1173, bw = 170; box ({ bx, cy - 4, bw, 8 }, 4, COL (graph)); g->setColour (COL (ctr)); g->fillRect (bx + bw / 2, cy - 6, 1.0f, 12.0f);
        const auto at = [bx, bw] (float v) { return bx + (v / wall + 1) * .5f * bw; }; const float l = at (q.p.lowEdge()), h2 = at (q.p.highEdge()), w = std::max (5.0f, h2 - l); box ({ std::min (l, bx + bw - w), cy - 4, w, 8 }, 4, q.colour); if (q.p.limit < 100) { g->setColour (COL (tx)); const float m = q.p.limit * .005f * bw; g->fillRect (bx + bw / 2 - m, cy - 8, 2.0f, 16.0f); g->fillRect (bx + bw / 2 + m - 2, cy - 8, 2.0f, 16.0f); }
        { auto& h = hit (row, "row " + q.name, [this, id] (P) { if (auto* b = Hub::get().find (id)) choose (b); }); h.tip = false; }
        // level
        const float fx = 1353, fw = 88, t = (q.p.trim + 12) / 24, px = fx + 8 + t * (fw - 16); box ({ fx, cy - 2.5f, fw, 5 }, 2.5f, COL (trk)); box ({ fx, cy - 2.5f, px - fx, 5 }, 2.5f, COL (ac)); g->setColour (COL (ac)); g->fillEllipse (px - 8, cy - 8, 16, 16); g->setColour (COL (cap)); g->fillEllipse (px - 5, cy - 5, 10, 10);
        { auto& h = hit ({ fx - 4, y, fw + 8, rh }, "Level of " + q.name); const auto put = [id, fx, fw] (float z) { if (auto* b = Hub::get().find (id)) b->move ("trim", juce::jlimit (-12.0f, 12.0f, std::round (((z - fx - 8) / (fw - 16) * 24 - 12) * 2) / 2)); }; h.down = [id, put] (P z) { Hub::get().save(); if (auto* b = Hub::get().find (id)) b->begin ("trim"); put (z.x); }; h.drag = [put] (P z) { put (z.x); }; h.up = [id] (P) { if (auto* b = Hub::get().find (id)) b->end ("trim"); }; h.twice = [id] { if (auto* b = Hub::get().find (id)) b->set ("trim", 0); }; h.wheel = [id, v = q.p.trim] (float d2) { if (auto* b = Hub::get().find (id)) b->set ("trim", juce::jlimit (-12.0f, 12.0f, v + (d2 > 0 ? .5f : -.5f))); }; }
        text (db (q.p.levelDb()), 1507, cy + 5, 14, COL (tx), 600, 1);
        for (int n = 0; n < 2; ++n) { const char* w2 = n ? "mute" : "solo"; const bool on = buses[i]->get (w2) > .5f; const R r (1513 + (float) n * 33, cy - std::min (13.0f, rh / 2 - 1), 30, std::min (26.0f, rh - 2)); box (r, 4, on ? C (n ? 0xffe8604c : 0xffe9d64a) : COL (win)); text (n ? "M" : "S", r.getCentreX(), cy + 5, 14, on ? C (0xff101113) : COL (mu), 700, .5f); hit (r, String (n ? "Mute " : "Solo ") + q.name, [id, w2, on] (P) { if (auto* b = Hub::get().find (id)) b->set (w2, on ? 0.0f : 1.0f); }); }
    }
}
void Window::drawTable (float y)
{
    const size_t n = buses.size(); const float ch = std::min (30.0f, 400.0f / (float) n), x0 = 1041 + 80, cw = (538.0f - 80) / (float) n; line (iGo, 1104, y + 14, COL (mu), 16); auto mygives = givesOf (*chosen()); auto* pair = pairOf (mygives);
    for (size_t b = 0; b < n; ++b) { const float cx = x0 + ((float) b + .5f) * cw; icon (seats[b].kind, seats[b].colour, cx, y + 14, std::min (26.0f, cw)); auto& h = hit ({ x0 + (float) b * cw, y, cw, 28 }, seats[b].name); h.cursor = juce::MouseCursor::NormalCursor; } y += 28;
    for (size_t a = 0; a < n; ++a, y += ch)
    {
        const bool mineRow = (int) a == chosenIndex(); if (mineRow) box ({ 1041, y, 538, ch }, 5, COL (sel)); text (seats[a].name, 1047, y + ch / 2 + 4.5f, 13, COL (tx), 700, 0, 68); auto gives = givesOf (*buses[a]);
        for (size_t b = 0; b < n; ++b)
        {
            const R r (x0 + (float) b * cw, y + 1, cw - 2, ch - 2); if (a == b) { box (r, 4, COL (win).withAlpha (.4f)); continue; } const Give* v = nullptr; for (auto& t : gives) if (t.to == buses[b]) v = &t; box (r, 4, COL (win)); if (v != nullptr && v->amount > 0) box (r, 3, seats[b].colour.withAlpha (.14f + v->amount / 24)); if (mineRow && pair != nullptr && pair->to == buses[b]) box (r, 4, C(), COL (ac), 1.5f);
            String t = v == nullptr ? String ("+") : v->amount > 0 ? minus + (v->amount == std::floor (v->amount) ? String ((int) v->amount) : String (v->amount, 1)) : String ("off"); const float tw = textWidth (t, 13, 700); text (t, r.getCentreX() - (v != nullptr && v->hits ? 4.0f : 0.0f), r.getCentreY() + 4.5f, 13, v == nullptr ? COL (dim) : COL (tx), 700, .5f); if (v != nullptr && v->hits) { g->setColour (COL (tx)); g->fillEllipse (r.getCentreX() + tw / 2, r.getCentreY() - 2, 4, 4); }
            hit (r, v == nullptr ? "Make " + seats[a].name + " yield to " + seats[b].name : seats[a].name + " yields to " + seats[b].name, [this, ia = buses[a]->uid(), ib = buses[b]->uid(), make = v == nullptr] (P) { auto *p = Hub::get().find (ia), *o = Hub::get().find (ib); if (p == nullptr || o == nullptr) return; choose (p); if (make) { Hub::get().save(); p->makeLink (*o, Duck::forHits (isHits (o->kind()))); } focus = ib; });
        }
    }
}

// ---------------------------------------------------------------- what opens on top
void Window::drawPicker()
{
    { auto& h = hit ({ 0, 0, 1600, 900 }, "", [this] (P) { picking = false; }); h.cursor = juce::MouseCursor::NormalCursor; h.tip = false; }
    const R r (1032, 184, 556, 383); g->setColour (juce::Colours::black.withAlpha (.35f)); g->fillRoundedRectangle (r.expanded (6).translated (0, 6), 14); box (r, 10, COL (btn), COL (pln)); { auto& h = hit (r, "", [] (P) {}); h.cursor = juce::MouseCursor::NormalCursor; h.tip = false; }
    auto* p = chosen(); const auto id = p->uid(); const auto by = p->state.state["colour"].toString(); const float cw = 540.0f / 6; const auto& q = seats[(size_t) chosenIndex()];
    text ("Track color", 1046, 215, 13, COL (mu), 500); { const R d (1122, 194, 50, 30); const bool on = by.isEmpty(); box (d, 6, on ? COL (ac) : C(), COL (ln)); text ("DAW", d.getCentreX(), 214, 13, on ? COL (ona) : COL (tx2), 700, .5f); hit (d, "Take the color of the track in the DAW", [id] (P) { if (auto* b = Hub::get().find (id)) { Hub::get().save(); b->note ("colour", {}); } }); }
    for (int i = 0; i < 15; ++i) { const float cx = 1196 + (float) i * 26.3f; const C c (daws[i]); g->setColour (c); g->fillEllipse (cx - 9, 200, 18, 18); g->setColour (COL (ln)); g->drawEllipse (cx - 9, 200, 18, 18, 1); if (by == c.toString()) { g->setColour (COL (tx)); g->drawEllipse (cx - 12, 197, 24, 24, 2); } hit ({ cx - 13, 194, 26, 30 }, "Track color " + String (i + 1), [id, c] (P) { if (auto* b = Hub::get().find (id)) { Hub::get().save(); b->note ("colour", c.toString()); } }); }
    g->setColour (COL (ln)); g->fillRect (1040.0f, 230.0f, 540.0f, 1.0f); const auto now = p->iconId();
    for (int i = 0; i <= scene::numKinds; ++i)
    {
        // same order as in the drawing: what a band has first
        static const char* const order[] { "", "drums", "bass", "amp", "keys", "vox", "bvs", "kick", "snare", "toms", "cymbals", "room", "perc", "acoustic", "piano", "organ", "strings", "brass", "vox2", "fx", "verb", "delay", "other" };
        const String w (order[i]); int k = kindOf (p->busName()); for (int n = 0; n < scene::numKinds; ++n) if (w == kindId (n)) k = n; const bool on = now == w; const R c (1040 + (float) (i % 6) * cw, 237 + (float) (i / 6) * 81.5f, cw - 5, 77); if (on) box (c, 6, COL (ac));
        g->setColour (COL (well)); g->fillEllipse (c.getCentreX() - 22, c.getY() + 6, 44, 44); icon (k, q.colour, c.getCentreX(), c.getY() + 28, 34); text (i == 0 ? "From name" : scene::kinds[k].label, c.getCentreX(), c.getY() + 67, 13, on ? COL (ona) : COL (mu), 500, .5f, cw - 6);
        auto& h = hit (c, i == 0 ? "From name" : scene::kinds[k].label, [id, w] (P) { if (auto* b = Hub::get().find (id)) { Hub::get().save(); b->note ("icon", w); } }); h.tip = false;
    }
}
void Window::drawMenu()
{
    { auto& h = hit ({ 0, 0, 1600, 900 }, "", [this] (P) { menu = false; }); h.cursor = juce::MouseCursor::NormalCursor; h.tip = false; }
    const R r (1332, 58, 210, 266); g->setColour (juce::Colours::black.withAlpha (.35f)); g->fillRoundedRectangle (r.expanded (5).translated (0, 5), 13); box (r, 10, COL (pan), COL (ln)); text ("Start again from", 1352, 85, 13, COL (mu), 500); float y = 96; auto& hub = Hub::get();
    for (auto* s : { "Rock", "Pop", "Indie", "Punk" }) { const bool on = hub.style == s; const R b (1341, y, 192, 40); if (on) { box (b, 6, COL (sel)); g->setColour (COL (ac)); g->fillEllipse (1353, y + 16, 8, 8); } text (s, 1371, y + 25, 14, COL (tx)); auto& h = hit (b, s, [this, s] (P) { menu = false; startRoom (s, false); }); h.tip = false; y += 40; }
    g->setColour (COL (ln)); g->fillRect (1345.0f, y + 8, 184.0f, 1.0f); text ("Reset everything", 1371, y + 42, 14, COL (tx)); auto& h = hit ({ 1341, y + 17, 192, 40 }, "Reset everything", [this] (P) { menu = false; startRoom (Hub::get().style, true); }); h.tip = false;
}
void Window::drawTour()
{
    const auto& s = steps()[(size_t) tour]; R f (8, 58, 1016, 834); P c (1040, 250); if (s.module >= 0) { float y = 58; for (int m = 0; m < s.module; ++m) y += 54 + (has (m) ? moduleHeight (m) : 0); f = { 1028, y, 564, 54 + moduleHeight (s.module) }; c = { 610, std::min (y + 30, 600.0f) }; }
    juce::Path d; d.addRectangle (0, 0, 1600, 900); d.addRoundedRectangle (f, 13); d.setUsingNonZeroWinding (false); g->setColour (C (0xb8050607)); g->fillPath (d); g->setColour (COL (ac)); g->drawRoundedRectangle (f, 13, 2.5f); { auto& h = hit ({ 0, 0, 1600, 900 }, "", [] (P) {}); h.cursor = juce::MouseCursor::NormalCursor; h.tip = false; }
    const C ink (0xff17191c); juce::AttributedString a (s.text); a.setFont (font (17, 500)); a.setColour (ink); a.setLineSpacing (4); juce::TextLayout t; t.createLayout (a, 360); const float th = t.getHeight(), H = 20 + 28 + 8 + th + 16 + 40 + 20; box ({ c.x, c.y, 400, H }, 12, C (0xfff1f2f4)); text (s.title, c.x + 20, c.y + 41, 21, ink, 800); text (String (tour + 1) + " / " + String (steps().size()), c.x + 380, c.y + 40, 14, C (0xff565b63), 500, 1); t.draw (*g, { c.x + 20, c.y + 56, 360, th + 10 });
    const float by = c.y + H - 60; const bool last = tour + 1 == (int) steps().size(); text ("Close", c.x + 34, by + 25, 14, ink); hit ({ c.x + 20, by, 66, 40 }, "Close", [this] (P) { tour = -1; }).tip = false; box ({ c.x + 224, by, 66, 40 }, 7, C(), C (0xffa5aab2)); text ("Back", c.x + 257, by + 25, 14, ink, 600, .5f); hit ({ c.x + 224, by, 66, 40 }, "Back", [this] (P) { tour = std::max (0, tour - 1); }).tip = false;
    box ({ c.x + 298, by, 82, 40 }, 7, ink); text (last ? "Done" : "Next", c.x + 339, by + 25, 14, juce::Colours::white, 700, .5f); hit ({ c.x + 298, by, 82, 40 }, "Next", [this, last] (P) { tour = last ? -1 : tour + 1; }).tip = false;
}
void Window::paint (juce::Graphics& gr)
{
    g = &gr; const juce::ScopedLock sl (Hub::get().lock); auto before = std::move (hits); hits.clear(); chosen(); sit(); g->fillAll (COL (win)); g->addTransform (juce::AffineTransform::scale ((float) getWidth() / 1600.0f));
    // while it plays only the graph moves, so only the graph is drawn
    if (! picking && ! menu && tour < 0 && has (1) && ! graphArea.isEmpty() && ! before.empty() && graphArea.expanded (3).contains (g->getClipBounds().toFloat().reduced (2)))
    { const float y = 116 + (has (0) ? moduleHeight (0) : 0); g->setColour (COL (pan)); g->fillRect (graphArea.expanded (3)); graphOnly = true; drawYields (y + 45); graphOnly = false; hits = std::move (before); g = nullptr; return; }
    drawTop(); drawRoom(); drawModules(); if (menu) drawMenu(); if (tour >= 0) drawTour(); g = nullptr;
}
