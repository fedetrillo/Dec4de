#include "RoomFace.h"

using namespace juce;

namespace
{
const Colour kAmber (0xffffb24a), kPrint (0xfff4ead4), kValue (0xffd9a35e);
const Rectangle<int> kGlass (44, 20, 754, 298), kMeter (1092, 22, 178, 112), kAdvanced (1248, 500, 34, 174);
const Point<float> kHotLamp (1104, 306), kGateLamp (1140, 546);
constexpr float kFaderFrom = 1108.0f, kFaderTo = 1254.0f, kFaderY = 242.0f;      // the ends of its travel
constexpr int kFrames = 11;               // rooms of each kind, every 1/20 of CHARACTER; at 1/2 there is one of each
constexpr float kMelt = 0.04f;            // around 1/2 one melts into the other
constexpr float kPieceScale = 367.5f;     // pixels per metre of the loose pieces
constexpr float kBack = 4.6f, kUp = 3.1f; // the camera behind the glass and over the floor, in metres, in a room 4.17 m deep

Font bold (float h) { return ui::Fonts::get().interBold (h); }
Font medium (float h) { return ui::Fonts::get().interMed (h); }
String metres (float a) { return String (a, 1); }
const char* const kTimes = " \xc3\x97 ";

void dashed (Graphics& g, Point<float> a, Point<float> b, Colour c)
{
    const float dashes[] { 5.0f, 5.0f }; g.setColour (c); g.drawDashedLine ({ a, b }, dashes, 2, 1.0f);
}
void shadow (Graphics& g, Point<float> c, float rx, float ry, float how)      // where something touches the floor
{
    Graphics::ScopedSaveState keep (g); g.addTransform (AffineTransform::scale (1.0f, ry / rx, c.x, c.y));
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (how), c, Colours::transparentBlack, c.translated (rx, 0), true)); g.fillEllipse (Rectangle<float> (2 * rx, 2 * rx).withCentre (c));
}
}

// ---------------------------------------------------------------------------------------------- RoomView
RoomView::Lens::Lens (const State& s) : Lx (s.Lx), far (s.Ly * (1.0f + kBack / 4.17f)), height (s.Ly * kUp / 4.17f), ww (s.Lx * 4.17f / (kBack * s.Ly)), hh (ww * (float) kGlass.getHeight() / (float) kGlass.getWidth()) {}
float RoomView::Lens::scale (float y) const { return (float) kGlass.getWidth() / (ww * (far - y)); }
float RoomView::Lens::top (float y) const { return height - (kUp / kBack - hh) * (far - y); }
Point<float> RoomView::Lens::at (float x, float y, float z) const
{
    const float d = far - y;
    return { ((x - 0.5f * Lx) / d / ww + 0.5f) * (float) kGlass.getWidth(), (1.0f - (kUp / kBack - (height - z) / d) / hh) * (float) kGlass.getHeight() };
}

RoomView::RoomView (ReverbSuiteProcessor& p) : proc (p)
{
    setOpaque (true); setInterceptsMouseClicks (false, false);
    cabs = {{ { reverbPicture ("room_monitor_png"), { 222.4f, 526.8f } }, { reverbPicture ("room_combo_png"), { 159.4f, 379.8f } }, { reverbPicture ("room_radio_png"), { 156.4f, 521.8f } } }};
    heads = {{ { reverbPicture ("room_dynamic_png"), { 1.8f, 106.9f } }, { reverbPicture ("room_condenser_png"), { 10.8f, 106.9f } }, { reverbPicture ("room_r121_png"), { 9.8f, 106.9f } }, { reverbPicture ("room_r4038_png"), { 16.8f, 106.9f } } }};
    feet = { reverbPicture ("room_feet_png"), { 85.9f, 113.8f } };
    now = read();
}

RoomView::State RoomView::read() const
{
    auto v = [this] (const char* id) { return proc.apvts.getRawParameterValue ("vr_" + String (id))->load(); }; auto on = [&v] (const char* id) { return v (id) > 0.5f; };
    const auto& g = proc.roomEngine().geo; State s;
    s.character = v ("character"); s.Lx = g.Lx.load(); s.Ly = g.Ly.load(); s.Lz = g.Lz.load(); s.sx = g.sx.load(); s.sy = g.sy.load(); s.mx = g.mx.load(); s.my[0] = g.my0.load(); s.my[1] = g.my1.load(); s.mz = g.mz.load();
    s.cab = jlimit (0, 2, (int) v ("cab")); s.mic = jlimit (0, 3, (int) v ("mictype")); s.speaker = on ("spkon"); s.room = on ("roomon"); s.mics = on ("micon"); s.mono = on ("micmono");
    return s;
}
void RoomView::tick() { if (const auto s = read(); s.all() != now.all()) { now = s; repaint(); } }

void RoomView::paint (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    paintRoom (g);
    const Lens lens (now);
    // a high stand would leave the glass: from half way up, heights are drawn closer together
    auto shownHeight = [&] (float y) { const float limit = lens.top (y) - 0.26f, from = 0.55f * limit; return now.mz <= from ? now.mz : from + (now.mz - from) * jmin (1.0f, (limit - from) / jmax (0.1f, now.Lz - 0.2f - from)); };
    std::vector<float> depth { now.my[0], now.my[1] }; if (now.mono) depth = { 0.5f * (now.my[0] + now.my[1]) };
    paintSpeaker (g, lens);
    std::vector<Point<float>> heard; for (float y : depth) { const float z = shownHeight (y); paintMic (g, lens, y, z); heard.push_back (lens.at (now.mx, y, z)); }
    paintPaths (g, lens, heard, depth, shownHeight (depth[0]));
    paintWords (g);
}

void RoomView::paintRoom (Graphics& g)
{
    const float c = now.character, medium01 = jlimit (0.0f, 1.0f, (c - 0.5f + kMelt) / (2.0f * kMelt));
    auto frame = [&] (int kind, float alpha)
    {
        const int want = jlimit (0, kFrames - 1, roundToInt (20.0f * (kind == 0 ? c : c - 0.5f)));
        if (want != shown[kind]) { shown[kind] = want; frames[kind] = reverbPicture ((String (kind == 0 ? "room_small_" : "room_medium_") + String (want).paddedLeft ('0', 2) + "_jpg").toRawUTF8()); }
        g.setOpacity (alpha); g.drawImage (frames[kind], getLocalBounds().toFloat());
    };
    if (medium01 < 1.0f) frame (0, 1.0f);
    if (medium01 > 0.0f) frame (1, medium01);
    if (! now.room) g.fillAll (Colours::black.withAlpha (0.62f));      // ROOM off: the speaker and the microphones in the dark
}

void RoomView::place (Graphics& g, const Sprite& s, Point<float> to, float scale)
{
    g.drawImageTransformed (s.picture, AffineTransform::translation (-s.at.x, -s.at.y).scaled (scale / kPieceScale).translated (to.x, to.y));
}
void RoomView::paintSpeaker (Graphics& g, const Lens& lens) const
{
    const float k = lens.scale (now.sy); const auto floor = lens.at (now.sx + 0.06f, now.sy, 0);
    shadow (g, floor.translated (-0.24f * k, 0), 0.62f * k, 0.22f * k, now.cab == 1 ? 0.75f : 0.5f);
    g.setOpacity (now.speaker ? 1.0f : 0.4f); place (g, cabs[(size_t) now.cab], floor, k);
}
void RoomView::paintMic (Graphics& g, const Lens& lens, float y, float z) const
{
    constexpr float arm = 0.52f;       // from the microphone back to its stand
    const float k = lens.scale (y); const auto foot = lens.at (now.mx + arm, y, 0), head = lens.at (now.mx, y, z);
    shadow (g, foot, 0.34f * k, 0.12f * k, 0.45f);
    Path cable; cable.startNewSubPath (head.translated (0.27f * k, 0.02f * k)); cable.quadraticTo (head.translated (0.44f * k, 0.55f * z * k), foot.translated (0.02f * k, -0.05f * k));
    const Point<float> out (jmin (foot.x + 0.75f * k, (float) getWidth() - 10.0f), (float) getHeight() + 4.0f); cable.cubicTo (foot.translated (0.8f * k, 0.02f * k), { out.x, foot.y + 0.3f * k }, out);
    g.setColour (Colour (0xff120f0d)); g.strokePath (cable, PathStrokeType (0.018f * k, PathStrokeType::curved, PathStrokeType::rounded));
    place (g, feet, foot, k);
    const float w = 0.026f * k; const auto pole = Rectangle<float>::leftTopRightBottom (foot.x - 0.5f * w, foot.y - (z + 0.02f) * k, foot.x + 0.5f * w, foot.y - 0.28f * k);
    if (! pole.isEmpty()) { ColourGradient c (Colour (0xff4b4540), pole.getX(), 0, Colour (0xff3a3531), pole.getRight(), 0, false); c.addColour (0.4, Colour (0xffc9c0b4)); g.setGradientFill (c); g.fillRect (pole); }
    g.setOpacity (now.mics ? 1.0f : 0.5f); place (g, heads[(size_t) now.mic], head, k);
}

void RoomView::paintPaths (Graphics& g, const Lens& lens, const std::vector<Point<float>>& mics, const std::vector<float>& depths, float z) const
{
    const float tall[] { 1.0f, 0.45f, 1.1f }, sx = now.sx + 0.08f, sz = tall[now.cab], sy = now.sy; const auto from = lens.at (sx, sy, sz);
    if (now.room) for (size_t i = 0; i < mics.size(); ++i)
    {   // the first bounce on the far wall and on the one behind the microphones
        const float y = depths[i], far = y / jmax (0.01f, sy + y), right = (now.Lx - now.mx) / jmax (0.01f, 2.0f * now.Lx - sx - now.mx);
        for (const auto wall : { lens.at (now.mx + far * (sx - now.mx), 0, z + far * (sz - z)), lens.at (now.Lx, y + right * (sy - y), z + right * (sz - z)) })
        {
            dashed (g, from, wall, kAmber.withAlpha (0.45f)); dashed (g, wall, mics[i], kAmber.withAlpha (0.45f));
            g.setColour (kAmber.withAlpha (0.9f)); g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre (wall));
        }
    }
    g.setColour (kAmber.withAlpha (0.92f)); for (auto& m : mics) g.drawLine ({ from, m }, 1.7f);

    // how far, on the floor in front of them
    const float near = jmin (depths.back() + 0.25f, now.Ly - 0.1f); const auto a = lens.at (sx, near, 0), b = lens.at (now.mx, near, 0); const float y = jmin (a.y + 6.0f, (float) getHeight() - 16.0f);
    g.drawLine (a.x, y, b.x, y, 1.2f); for (float x : { a.x, b.x }) g.drawLine (x, y - 4.0f, x, y + 4.0f, 1.2f);
    const auto tag = Rectangle<float> (46.0f, 18.0f).withCentre ({ b.x - a.x > 60.0f ? 0.5f * (a.x + b.x) : a.x - 30.0f, y });
    g.setColour (Colour (0xe0180e08)); g.fillRoundedRectangle (tag, 4.0f); g.setColour (kAmber); g.setFont (bold (13.0f)); g.drawText (metres (now.mx - now.sx) + " m", tag, Justification::centred);
}

void RoomView::paintWords (Graphics& g) const
{
    const auto r = getLocalBounds().toFloat();
    // the glass: its shade under the frame and a little of the room on this side
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.62f), 0, 0, Colours::transparentBlack, 0, 36.0f, false)); g.fillRect (r.withHeight (36.0f));
    g.setGradientFill (ColourGradient (Colours::transparentBlack, 0, r.getBottom() - 24.0f, Colours::black.withAlpha (0.4f), 0, r.getBottom(), false)); g.fillRect (r.withTop (r.getBottom() - 24.0f));
    for (int side = 0; side < 2; ++side) { const float edge = side == 0 ? 0.0f : r.getRight(), in = side == 0 ? 9.0f : edge - 9.0f; g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.45f), edge, 0, Colours::transparentBlack, in, 0, false)); g.fillRect (Rectangle<float>::leftTopRightBottom (jmin (edge, in), 0, jmax (edge, in), r.getBottom())); }
    Path sheen; sheen.addQuadrilateral (560, 0, 680, 0, 560, r.getBottom(), 440, r.getBottom()); sheen.addQuadrilateral (700, 0, 722, 0, 602, r.getBottom(), 580, r.getBottom()); g.setColour (Colour (0x0bfffaf0)); g.fillPath (sheen);

    const float c = now.character; const String kind = c < 0.02f ? "SMALL STUDIO 70s" : c > 0.98f ? "MEDIUM RECORDING ROOM" : String (c < 0.5f ? "SMALL STUDIO 70s" : "MEDIUM ROOM") + String (CharPointer_UTF8 (" \xc2\xb7 ")) + String (roundToInt (100.0f * c)) + " %";
    const auto top = Rectangle<float> (12.0f, 6.0f, r.getWidth() - 24.0f, 18.0f), low = top.withY (r.getBottom() - 24.0f); const auto by = String (CharPointer_UTF8 (kTimes));
    g.setColour (kAmber); g.setFont (bold (13.0f)); g.drawText (kind, top, Justification::centredLeft);
    g.setColour (kPrint); g.setFont (medium (12.5f)); g.drawText (now.room ? metres (now.Lx) + by + metres (now.Ly) + String (CharPointer_UTF8 (" m \xc2\xb7 ceiling ")) + metres (now.Lz) + " m" : String ("Room off"), top, Justification::centredRight);
    const char* names[] { "Dynamic", "Condenser", "Ribbon 121", "Ribbon 4038" };
    g.drawText (now.mics ? String (names[now.mic]) + (now.mono ? String (", mono") : by + "2") : String ("Mics off: flat, all round"), low, Justification::centredLeft);
}

// ---------------------------------------------------------------------------------------------- RoomFace
void RoomFace::Pot::paint (Graphics& g)
{
    const int cell = film.getWidth(), n = film.getHeight() / jmax (1, cell); if (n < 2) return;
    const int at = roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (double) (n - 1)); g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (film.getClippedImage ({ 0, jlimit (0, n - 1, at) * cell, cell, cell }), getLocalBounds().toFloat());
}

RoomFace::Keys::Keys (RoomFace& f, const String& id, Rectangle<int> first, int n, bool lastIsAll)
    : face (f), origin (first.getPosition()), step (first.getWidth()), count (n), all (lastIsAll), att (*f.proc.apvts.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    setMouseCursor (MouseCursor::PointingHandCursor); setBounds (first.withWidth (n * step)); att.sendInitialUpdate();
}
void RoomFace::Keys::paint (Graphics& g)
{
    for (int i = 0; i < count; ++i)
        if (count == 1 ? selected == 1 : (i == selected || (all && selected == count - 1)))
            face.drawLit (g, Rectangle<int> (origin.x + i * step, origin.y, step - 1, getHeight()), { i * step, 0 });
}
void RoomFace::Keys::mouseDown (const MouseEvent& e) { att.setValueAsCompleteGesture ((float) (count == 1 ? 1 - selected : jlimit (0, count - 1, e.x / step))); }

void RoomFace::Fader::drawLinearSlider (Graphics& g, int, int y, int, int h, float pos, float, float, Slider::SliderStyle, Slider&)
{
    const auto r = Rectangle<float> (26.0f, 34.0f).withCentre ({ pos, (float) y + 0.5f * (float) h });
    DropShadow (Colours::black.withAlpha (0.55f), 7, { 1, 5 }).drawForRectangle (g, r.toNearestInt());
    Graphics::ScopedSaveState keep (g); Path p; p.addRoundedRectangle (r, 3.5f); g.reduceClipRegion (p); g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (cap, r);
}

RoomFace::RoomFace (ReverbSuiteProcessor& p)
    : ReverbFace (p), panel (reverbPicture ("room_panel_jpg")), lit (reverbPicture ("room_lit_jpg")), mixAtt (p.apvts, "vr_mix", mix), view (p)
{
    setSize (kW, kH); setOpaque (true);
    view.setBounds (kGlass); addAndMakeVisible (view);
    auto film = [] (const char* name) { const auto src = reverbPicture (name); return fadeCells (src, src.getWidth(), true); };
    const auto large = film ("room_knob_big_jpg");
    pot ("character", large, 874, 184, 88, 102, 16, "From a small studio of the seventies to a medium recording room: size, walls and echoes together");
    pot ("decay", large, 1005, 184, 88, 102, 16, "How long the room rings, in the mids");

    row (40, 312, 421, film ("room_knob_amber_jpg"), { { "push", "How hard the speaker is driven" }, { "spktone", "Darker or brighter speaker" }, { "aim", "Turns the speaker away from the microphones" } });
    row (366, 404, 421, film ("room_knob_cream_jpg"), { { "size", "Size of the room, without changing its character" }, { "early", "Level of the first reflections" }, { "diffusion", "How soon the echoes blur into a tail" }, { "predelay", "Time before the tail" },
        { "lodecay", "Decay of the lows, against the mids. 1.00 = the room's own" }, { "hidecay", "Decay of the highs, against the mids. 1.00 = the room's own" } });
    row (784, 496, 421, film ("room_knob_blue_jpg"), { { "distance", "From the speaker to the microphones" }, { "height", "Height of the microphones" }, { "spread", "Between the two microphones" }, { "width", "Width of the stereo reverb. 0 % = mono" }, { "closemic", "Adds a third microphone right at the speaker" } });
    row (40, 308, 615, film ("room_knob_red_jpg"), { { "drive", "How hard the tape recorder's preamp is driven" }, { "tone", "Darker or brighter preamp" }, { "bias", "Bias of the valves, cold to hot" }, { "level", "Level after the preamp" } });
    row (362, 572, 615, film ("room_knob_grey_jpg"), { { "compin", "Into the compressor: more input, more compression" }, { "compout", "Level after the compressor" }, { "attack", "How fast it clamps down" }, { "release", "How fast it lets go" }, { "knee", "Hard or soft knee" }, { "grit", "Distortion of its transistor" }, { "compmix", "Compressed against uncompressed" } });
    row (948, 286, 615, film ("room_knob_green_jpg"), { { "gthresh", "The gate opens above this level" }, { "ghold", "How long it stays open" }, { "grelease", "How fast it closes" }, { "grange", "How far down it closes" } });

    keys ("cab", 140, 342, 54, 3, "Studio monitor, guitar combo or kitchen radio"); keys ("spkon", 306, 342, 34, 1, "Speaker on or off");
    keys ("roomon", 722, 342, 34, 1, "Room on or off"); keys ("mictype", 852, 342, 66, 4, "The microphones in the room"); keys ("micmono", 1130, 342, 46, 2, "A pair, or a single microphone"); keys ("micon", 1234, 342, 34, 1, "Off = flat microphones that hear all round");
    keys ("meter", 1146, 148, 42, 3, "The needle shows gain reduction, output, or rests");
    keys ("preon", 302, 500, 34, 1, "Preamp on or off"); keys ("preinput", 54, 534, 52, 2, "Its microphone or its radio input"); keys ("order", 166, 534, 84, 2, "Preamp before or after the compressor");
    keys ("comppos", 716, 500, 68, 2, "Compress what goes into the room, or what comes back"); keys ("compon", 886, 500, 34, 1, "Compressor on or off");
    keys ("ratio", 426, 534, 42, 5, "Ratio. ALL = the four buttons in at once", true); keys ("schpf", 714, 534, 41, 5, "Keeps the lows from driving the compressor, Hz");
    keys ("gateon", 1188, 500, 34, 1, "Gate on or off"); keys ("gkey", 996, 534, 56, 2, "What opens the gate: your dry sound or the room");

    faderLook.cap = reverbPicture ("room_cap_jpg"); mix.setLookAndFeel (&faderLook); mix.setSliderStyle (Slider::LinearHorizontal); mix.setTextBoxStyle (Slider::NoTextBox, false, 0, 0); mix.setMouseCursor (MouseCursor::PointingHandCursor);
    mix.setTooltip ("Your dry sound against the room"); mix.setDoubleClickReturnValue (true, 0.35); mix.onValueChange = [this] { repaint (1130, 262, 100, 24); };
    const int margin = faderLook.getSliderThumbRadius (mix); mix.setBounds (Rectangle<float>::leftTopRightBottom (kFaderFrom - (float) margin, kFaderY - 26.0f, kFaderTo + (float) margin, kFaderY + 26.0f).toNearestInt()); addAndMakeVisible (mix);
    values.push_back ({ proc.apvts.getParameter ("vr_mix"), { 1131, 264, 100, 20 }, 16.0f });

    advanced.setBounds (kAdvanced); advanced.setMouseCursor (MouseCursor::PointingHandCursor); advanced.setTooltip ("Equaliser and limiter on the way out"); advanced.act = [this] { if (onAdvanced) onAdvanced(); }; addAndMakeVisible (advanced);
}
RoomFace::~RoomFace() { mix.setLookAndFeel (nullptr); }

void RoomFace::pot (const char* id, const Image& film, float x, float y, float cell, float below, float height, const char* tip)
{
    const String full = "vr_" + String (id); auto* k = pots.add (new Pot (proc.apvts, full)); k->film = film; k->slider.setTooltip (tip); k->slider.setMouseCursor (MouseCursor::PointingHandCursor);
    k->setBounds (Rectangle<float> (cell, cell).withCentre ({ x, y }).toNearestInt()); addAndMakeVisible (k);
    const auto at = Rectangle<float> (cell > 80 ? 128.0f : 78.0f, height + 4.0f).withCentre ({ x, y + below }); values.push_back ({ proc.apvts.getParameter (full), at, height });
    k->slider.onValueChange = [this, k, at] { k->repaint(); repaint (at.getSmallestIntegerContainer()); };
}
void RoomFace::row (float x, float width, float y, const Image& film, std::initializer_list<std::pair<const char*, const char*>> all)
{
    float i = 0.5f; for (auto& [id, tip] : all) { pot (id, film, x + width * i / (float) all.size(), y, 52, 45, 14.5f, tip); i += 1.0f; }
}
void RoomFace::keys (const char* id, int x, int y, int width, int count, const char* tip, bool lastIsAll)
{
    auto* k = rows.add (new Keys (*this, "vr_" + String (id), { x, y, width, 24 }, count, lastIsAll)); k->setTooltip (tip); addAndMakeVisible (k);
}

void RoomFace::drawLit (Graphics& g, Rectangle<int> piece, Point<int> to) const
{
    // the picture of the lit keys keeps only the three strips where there are any, one under the other
    struct Strip { Rectangle<int> of; int y; }; static const Strip strips[] { { { 34, 340, 1256, 30 }, 0 }, { { 34, 498, 1256, 62 }, 30 }, { { 1140, 144, 140, 32 }, 92 } };
    for (auto& s : strips) if (s.of.contains (piece))
    {
        const auto from = (piece - s.of.getPosition()).translated (0, s.y) * 2; g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (lit.getClippedImage (from), piece.withPosition (to).toFloat());
    }
}

void RoomFace::paint (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
    g.setColour (kValue); for (auto& v : values) { g.setFont (bold (v.height)); g.drawText (v.param->getCurrentValueAsText(), v.at, Justification::centred, false); }
    paintMeter (g); paintLamp (g, kHotLamp, kAmber, hot); paintLamp (g, kGateLamp, Colour (0xff8df078), open);
    if (drawer) { g.setColour (kAmber.withAlpha (0.85f)); g.drawRoundedRectangle (kAdvanced.toFloat().reduced (1.5f), 3.0f, 1.8f); }
}

void RoomFace::paintMeter (Graphics& g) const
{
    // the needle's scale is the printed one: see console.py
    auto angle = [] (float db) { auto lin = [] (float v) { return std::pow (10.0f, v / 20.0f); }; return degreesToRadians (-45.0f + 90.0f * (lin (db) - 0.1f) / (lin (3.0f) - 0.1f)); };
    const auto face = kMeter.toFloat(); const Point<float> pivot (face.getCentreX(), face.getBottom() + 24.0f); const int mode = (int) pv ("meter");
    Graphics::ScopedSaveState keep (g); g.reduceClipRegion (kMeter);
    g.setColour (Colour (0xff2a2217)); drawTracked (g, mode == 0 ? "GAIN REDUCTION" : mode == 1 ? "OUTPUT" : "OFF", face.withTop (face.getY() + 87.0f).withHeight (14.0f), bold (8.5f), 0.12f, Justification::centred);
    const float a = angle (needle); g.setColour (Colours::black.withAlpha (0.22f)); g.drawLine ({ pivot.translated (2.5f, 3.0f), pivot.getPointOnCircumference (102.0f, a).translated (2.5f, 3.0f) }, 2.0f);
    g.setColour (Colour (0xff111111)); g.drawLine ({ pivot, pivot.getPointOnCircumference (102.0f, a) }, 1.6f);
}
void RoomFace::paintLamp (Graphics& g, Point<float> c, Colour colour, float how) const
{
    if (how < 0.02f) return;
    g.setGradientFill (ColourGradient (colour.withAlpha (0.55f * how), c, colour.withAlpha (0.0f), c.translated (20.0f, 0), true)); g.fillEllipse (Rectangle<float> (40.0f, 40.0f).withCentre (c));
    g.setGradientFill (ColourGradient (Colours::white.interpolatedWith (colour, 0.35f).withAlpha (how), c.translated (-1.5f, -2.0f), colour.withAlpha (0.9f * how), c.translated (6.5f, 0), true)); g.fillEllipse (Rectangle<float> (14.0f, 14.0f).withCentre (c));
}

void RoomFace::tick()
{
    view.tick();
    auto& e = proc.roomEngine(); const int mode = (int) pv ("meter");
    const float target = mode == 0 ? -e.compGR.load() : mode == 1 ? Decibels::gainToDecibels (proc.outLevel.load(), -60.0f) + 14.0f : -20.0f;
    const float next = needle + 0.18f * (jlimit (-22.0f, 3.5f, target) - needle); if (std::abs (next - needle) > 0.005f) { needle = next; repaint (kMeter); }      // some 300 ms, as a VU
    auto glow = [this] (float& lamp, float to, Point<float> at) { if (std::abs (to - lamp) > 0.004f) { lamp = to; repaint (Rectangle<float> (42.0f, 42.0f).withCentre (at).toNearestInt()); } };
    const float driven = pv ("preon") > 0.5f ? e.preLevel.load() * (0.25f + pv ("drive") / 10.0f) : 0.0f;
    glow (hot, jmax (jlimit (0.0f, 1.0f, 3.0f * (driven - 0.15f)), 0.85f * hot), kHotLamp);
    glow (open, pv ("gateon") > 0.5f && e.gateOpenFlag.load() ? 1.0f : 0.8f * open, kGateLamp);
    if (const bool d = (bool) proc.apvts.state.getProperty ("advOpen", false); d != drawer) { drawer = d; repaint (kAdvanced); }
}
