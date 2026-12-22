#include "MahaffayFace.h"
#if __has_include("MahaffayImg.h")
 #include "MahaffayImg.h"
 #define MH_HAS_IMG 1
#else
 #define MH_HAS_IMG 0
#endif

using namespace juce;

namespace
{
    const Colour ink       (0xff17120c);   // black silkscreen on the gold plate
    const Colour gold      (0xffc9a24a);
    const Colour goldDark  (0xff8a6a26);

#if MH_HAS_IMG
    // a rendered film strip (JPEG, square cells stacked vertically), each cell's edge faded out in a circle
    Image loadRoundStrip (const char* name)
    {
        int n = 0;
        auto* d = MahaffayImg::getNamedResource (name, n);
        if (d == nullptr) return {};
        auto src = ImageCache::getFromMemory (d, n);
        if (! src.isValid()) return {};
        Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
        { Graphics g (im); g.drawImageAt (src, 0, 0); }
        const int cell = im.getWidth();
        const float R = (float) cell * 0.5f, fade = jmax (4.0f, (float) cell * 0.06f);
        Image::BitmapData bd (im, Image::BitmapData::readWrite);
        for (int y = 0; y < im.getHeight(); ++y)
            for (int x = 0; x < cell; ++x)
            {
                const float dx = (float) x + 0.5f - R, dy = (float) (y % cell) + 0.5f - R;
                const float t = jlimit (0.0f, 1.0f, (R - std::sqrt (dx * dx + dy * dy)) / fade);
                if (t < 1.0f) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (t * t * (3.0f - 2.0f * t)));
            }
        return im;
    }
#endif

    void dropText (Graphics& g, const String& s, Rectangle<float> r, Font f, float track, Justification j, Colour c)
    {
        g.setColour (Colours::white.withAlpha (0.25f)); drawTracked (g, s, r.translated (0, 1.0f), f, track, j);
        g.setColour (c); drawTracked (g, s, r, f, track, j);
    }
}

// ---------------------------------------------------------------------------------------------- MhKnob
void MhKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    if (film) return;
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const auto c = area.getCentre();
    const float R = jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillEllipse (Rectangle<float> (R * 2.0f, R * 2.0f).withCentre (c).translated (3.0f, 6.0f));

    // fluted black skirt
    Path skirt;
    const int flutes = 24;
    for (int i = 0; i <= flutes * 8; ++i)
    {
        const float a = (float) i * MathConstants<float>::twoPi / (float) (flutes * 8) + ang;
        const float rr = R * (0.955f + 0.045f * std::cos ((float) i * MathConstants<float>::twoPi / 8.0f));
        const Point<float> pt (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
        if (i == 0) skirt.startNewSubPath (pt); else skirt.lineTo (pt);
    }
    skirt.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xff444547), c.x - R, c.y - R, Colour (0xff060607), c.x + R * 0.7f, c.y + R, false));
    g.fillPath (skirt);
    g.setColour (Colours::black); g.strokePath (skirt, PathStrokeType (0.8f));

    // brushed gold cap
    const float rc = R * 0.62f;
    auto cap = Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c);
    ColourGradient cg (Colour (0xfff3dc96), c.x - rc, c.y - rc, Colour (0xff7a5a1c), c.x + rc, c.y + rc, false);
    cg.addColour (0.45, Colour (0xffd2ad58));
    g.setGradientFill (cg); g.fillEllipse (cap);
    for (float rr = rc * 0.1f; rr < rc * 0.98f; rr += 1.8f)
    {
        g.setColour (Colours::white.withAlpha (0.05f + 0.04f * std::sin (rr * 1.3f)));
        g.drawEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), 0.6f);
    }
    g.setColour (Colour (0xff4a3510)); g.drawEllipse (cap, 0.9f);
    // pointer: black line across the cap and the skirt
    g.setColour (Colour (0xff0d0b08));
    g.drawLine (Line<float> (c.getPointOnCircumference (rc * 0.15f, ang), c.getPointOnCircumference (R * 0.93f, ang)), big ? 3.2f : 2.6f);
}

MhKnob::MhKnob (AudioProcessorValueTreeState& s, const String& id, const String& l, bool b)
    : label (l), big (b), att (s, id, slider)
{
    lnf.big = b;
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
MhKnob::~MhKnob() { slider.setLookAndFeel (nullptr); }

void MhKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (24);
    r.removeFromBottom (18);
    const int d = jmin (r.getWidth() - 24, r.getHeight() - 6);
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void MhKnob::setFilmStrip (Image strip, int frames)
{
    film = std::move (strip); filmFrames = frames; lnf.film = film.isValid(); repaint();
}

void MhKnob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    g.setFont (F.interMed (11.0f));
    if (filmFrames > 0 && film.isValid())
    {
        const int cell = film.getWidth();
        const int i = jlimit (0, filmFrames - 1, roundToInt ((float) slider.valueToProportionOfLength (slider.getValue()) * (float) (filmFrames - 1)));
        const float half = (float) cell * 0.25f;
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (half * 2.0f, half * 2.0f).withCentre (slider.getBounds().toFloat().getCentre()));
        g.setColour (ink.withAlpha (0.7f));
        g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 16.0f), Justification::centred);
        return;
    }
    dropText (g, label, b.withHeight (22.0f), F.narrow (big ? 16.0f : 13.0f), 0.24f, Justification::centred, ink);
    g.setColour (ink.withAlpha (0.7f));
    g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 16.0f), Justification::centred);
    auto sb = slider.getBounds().toFloat();
    const auto c = sb.getCentre();
    const float rr = sb.getWidth() * 0.5f + 5.0f;
    g.setFont (F.narrow (10.0f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = MathConstants<float>::pi * (1.25f + 1.5f * (float) i / 10.0f);
        g.setColour (ink.withAlpha (0.85f));
        g.fillEllipse (Rectangle<float> (2.6f, 2.6f).withCentre (c.getPointOnCircumference (rr, a)));
        if (big && i % 2 == 0)
            g.drawText (String (i), Rectangle<float> (16.0f, 12.0f).withCentre (c.getPointOnCircumference (rr + 10.0f, a)), Justification::centred);
    }
}

// ---------------------------------------------------------------------------------------------- MhSelector
MhSelector::MhSelector (AudioProcessorValueTreeState& s, const String& id, StringArray l, const String& t)
    : labels (std::move (l)), title (t),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}

Point<float> MhSelector::centre() const { auto b = getLocalBounds().toFloat(); return { b.getCentreX(), b.getY() + 22.0f + (b.getHeight() - 22.0f) * 0.58f }; }

void MhSelector::mouseDown (const MouseEvent& e)
{
    // click a legend to go there; click the knob to step round
    const auto c = centre();
    int target = (selected + 1) % 3;
    if (e.position.getDistanceFrom (c) > 26.0f)
    {
        const float a = std::atan2 (e.position.x - c.x, c.y - e.position.y);
        target = a < -0.35f ? 0 : a > 0.35f ? 2 : 1;
    }
    att.setValueAsCompleteGesture ((float) target);
}

void MhSelector::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    const auto c = centre();
    const float R = 22.0f;
    const float angs[3] { -0.9f, 0.0f, 0.9f };
    if (! printed)
    {
        dropText (g, title, b.withHeight (22.0f), F.narrow (13.0f), 0.24f, Justification::centred, ink);
        g.setFont (F.narrow (11.5f));
        for (int i = 0; i < 3; ++i)
        {
            const auto p = c.getPointOnCircumference (R + 22.0f, angs[i]);
            g.setColour (ink.withAlpha (i == selected ? 1.0f : 0.55f));
            g.drawText (labels[i], Rectangle<float> (50.0f, 14.0f).withCentre (p), Justification::centred);
            g.fillEllipse (Rectangle<float> (3.0f, 3.0f).withCentre (c.getPointOnCircumference (R + 8.0f, angs[i])));
        }
    }
    if (film.isValid())
    {
        const int cell = film.getWidth();
        const float half = (float) cell * 0.25f;
        g.drawImage (film.getClippedImage ({ 0, jlimit (0, 2, selected) * cell, cell, cell }), Rectangle<float> (half * 2.0f, half * 2.0f).withCentre (c));
        return;
    }
    // chicken-head pointer knob
    const float a = angs[jlimit (0, 2, selected)];
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (Rectangle<float> (R * 1.5f, R * 1.5f).withCentre (c).translated (2.0f, 5.0f));
    Path head;
    head.addEllipse (Rectangle<float> (R * 1.25f, R * 1.25f).withCentre ({ 0, 0 }));
    Path beak; beak.startNewSubPath (-R * 0.36f, 0); beak.lineTo (0, -R * 1.05f); beak.lineTo (R * 0.36f, 0); beak.closeSubPath();
    head.addPath (beak);
    Path tail; tail.addRoundedRectangle (-R * 0.28f, 0.0f, R * 0.56f, R * 0.85f, R * 0.25f);
    head.addPath (tail);
    head.applyTransform (AffineTransform::rotation (a).translated (c));
    g.setGradientFill (ColourGradient (Colour (0xff3d3e41), c.x - R, c.y - R, Colour (0xff050506), c.x + R, c.y + R, false));
    g.fillPath (head);
    g.setColour (Colours::black); g.strokePath (head, PathStrokeType (1.0f));
    g.setColour (Colour (0xfff0ece0));
    g.drawLine (Line<float> (c.getPointOnCircumference (R * 0.25f, a), c.getPointOnCircumference (R * 0.92f, a)), 2.2f);
}

// ---------------------------------------------------------------------------------------------- MhFoot
MhFoot::MhFoot (AudioProcessorValueTreeState& s, const String& id, const String& t)
    : title (t), att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void MhFoot::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void MhFoot::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    if (! printed) dropText (g, title, b.removeFromTop (22.0f), F.narrow (13.0f), 0.24f, Justification::centred, ink);
    else b.removeFromTop (22.0f);
    // LED
    auto led = Rectangle<float> (10.0f, 10.0f).withCentre ({ b.getCentreX(), b.getY() + 10.0f });
    const Colour red (0xffff3b26);
    if (on) { g.setColour (red.withAlpha (0.35f)); g.fillEllipse (led.expanded (5.0f)); }
    g.setGradientFill (ColourGradient (on ? red.brighter (0.5f) : Colour (0xff5a1a12), led.getX() + 2, led.getY() + 2, on ? red.darker (0.4f) : Colour (0xff250805), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colours::black.withAlpha (0.8f)); g.drawEllipse (led, 1.0f);
    const auto c = Point<float> (b.getCentreX(), b.getY() + 46.0f);
    if (film.isValid())
    {
        const int cell = film.getWidth();
        const float half = (float) cell * 0.25f;
        g.drawImage (film.getClippedImage ({ 0, on ? cell : 0, cell, cell }), Rectangle<float> (half * 2.0f, half * 2.0f).withCentre (c));
        return;
    }
    // chrome stomp: hex nut, then the plunger
    Path hex; for (int i = 0; i < 6; ++i) { const auto p = c.getPointOnCircumference (21.0f, MathConstants<float>::pi / 6.0f + (float) i * MathConstants<float>::pi / 3.0f); if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p); }
    hex.closeSubPath();
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillPath (hex, AffineTransform::translation (2.0f, 4.0f));
    g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), c.x - 20, c.y - 20, Colour (0xff6a6e73), c.x + 20, c.y + 20, false));
    g.fillPath (hex);
    g.setColour (Colour (0xff3a3d41)); g.strokePath (hex, PathStrokeType (0.8f));
    const float pr = on ? 12.0f : 13.0f;
    auto pl = Rectangle<float> (pr * 2.0f, pr * 2.0f).withCentre (c.translated (0, on ? 1.0f : 0.0f));
    g.setGradientFill (ColourGradient (Colour (0xffffffff), pl.getX(), pl.getY(), Colour (0xff8d9196), pl.getRight(), pl.getBottom(), false));
    g.fillEllipse (pl);
    g.setColour (Colour (0xff4a4d52)); g.drawEllipse (pl, 1.0f);
}

// ---------------------------------------------------------------------------------------------- MhRocker
MhRocker::MhRocker (AudioProcessorValueTreeState& s, const String& id, StringArray l, const String& t)
    : labels (std::move (l)), title (t),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void MhRocker::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture ((float) (selected == 0 ? 1 : 0)); }
void MhRocker::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    if (! printed) dropText (g, title, b.removeFromTop (22.0f), F.narrow (13.0f), 0.24f, Justification::centred, ink);
    else b.removeFromTop (22.0f);
    auto r = Rectangle<float> (28.0f, 40.0f).withCentre ({ b.getX() + 24.0f, b.getCentreY() });
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (r.expanded (4.0f).translated (0, 2.0f), 4.0f);
    g.setColour (Colour (0xff0b0b0c)); g.fillRoundedRectangle (r.expanded (3.5f), 4.0f);
    const bool first = selected == 0;
    auto top = r.withHeight (r.getHeight() * 0.5f), bot = r.withTrimmedTop (r.getHeight() * 0.5f);
    const Colour ivory (0xfff0ece0), shade (0xffb9b3a3);
    g.setGradientFill (ColourGradient (first ? ivory : shade, 0, top.getY(), first ? ivory.darker (0.08f) : shade.darker (0.15f), 0, top.getBottom(), false));
    g.fillRoundedRectangle (top, 2.0f);
    g.setGradientFill (ColourGradient (first ? shade.darker (0.15f) : ivory.darker (0.05f), 0, bot.getY(), first ? shade : ivory, 0, bot.getBottom(), false));
    g.fillRoundedRectangle (bot, 2.0f);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawHorizontalLine ((int) top.getBottom(), r.getX() + 1.0f, r.getRight() - 1.0f);
    if (printed) return;
    g.setFont (F.narrow (12.0f));
    auto legend = Rectangle<float> (r.getRight() + 9.0f, 0.0f, b.getRight() - r.getRight() - 9.0f, 16.0f);
    g.setColour (first ? ink : ink.withAlpha (0.5f));
    g.drawText (labels[0], legend.withCentre ({ legend.getCentreX(), top.getCentreY() }), Justification::centredLeft);
    g.setColour (! first ? ink : ink.withAlpha (0.5f));
    g.drawText (labels[1], legend.withCentre ({ legend.getCentreX(), bot.getCentreY() }), Justification::centredLeft);
}

// ---------------------------------------------------------------------------------------------- the front
MahaffayFace::MahaffayFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& hv)
    : apvts (s), prefix (pre), supply (hv),
      gain (s, pre + "gain", "GAIN", true), volume (s, pre + "volume", "VOLUME", true), tone (s, pre + "tone", "TONE", false),
      gainSw (s, pre + "gainmode", { "BRITE", "FULL", "HI" }, "GAIN SWITCH"),
      foot (s, pre + "foot", "FOOT"),
      outSel (s, pre + "outsel", { "SPEAKER", "LINE" }, "OUTPUT")
{
    gain.slider.setTooltip ("Gain: the 100k pot between the two ECC83 stages and the ECC82");
    volume.slider.setTooltip ("Volume: how hard the ECC82 power stage is driven. Past half way the quarter-watt output stage and its transformer saturate and the supply sags");
    tone.slider.setTooltip ("Tone: LINE OUT only (10k + cap to ground on the line output). Higher = brighter");
    gainSw.setTooltip ("Gain switch: BRITE puts 22k from the GAIN wiper to ground, HI puts 8k2, FULL leaves it alone. FOOT must be on for it to act");
    foot.setTooltip ("FOOT: the amp's footswitch as a button. On (LED lit) = the gain switch acts; off = full gain whatever the switch says");
    outSel.setTooltip ("SPEAKER: the 8 ohm secondary of the output transformer. LINE: the hi-level line out from the power valve's plate, with TONE");
#if MH_HAS_IMG
    {
        int n = 0;
        if (auto* d = MahaffayImg::getNamedResource ("panel_jpg", n)) panelImg = ImageCache::getFromMemory (d, n);
        if (panelImg.isValid())
        {
            // the whole front is one Blender render (blender/mahaffay/mh_front.py); knobs are film strips,
            // the chicken head, footswitch, rocker, pilot and logo stay live on top of the printed plate
            auto big = loadRoundStrip ("knob_big_jpg");
            gain.setFilmStrip (big, 64);
            volume.setFilmStrip (big, 64);
            tone.setFilmStrip (loadRoundStrip ("knob_small_jpg"), 64);
            gainSw.film = loadRoundStrip ("selector_jpg");
            foot.film = loadRoundStrip ("button_jpg");
            gainSw.printed = foot.printed = outSel.printed = true;
        }
    }
#endif
    for (Component* c : std::initializer_list<Component*> { &gain, &volume, &tone, &gainSw, &foot, &outSel }) addAndMakeVisible (c);
}

void MahaffayFace::tick()
{
    driveLv = jmax (drive != nullptr ? drive->load() : 0.0f, driveLv * 0.8f);
    repaint (ledRect.expanded (60, 14));
    tone.setAlpha (apvts.getRawParameterValue (prefix + "outsel")->load() > 0.5f ? 1.0f : 0.55f);
    gainSw.setAlpha (apvts.getRawParameterValue (prefix + "foot")->load() > 0.5f ? 1.0f : 0.55f);
}

void MahaffayFace::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    if (panelImg.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (panelImg, getLocalBounds().toFloat());
        paintBrand (g, brandRect.toFloat(), "M4H4FF4Y", 40.0f);
        paintPilot (g);
        return;
    }
    // gold control plate
    auto pf = getLocalBounds().reduced (14, 10).toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (pf.translated (0, 3).expanded (2));
    ColourGradient pg (Colour (0xffe5c777), pf.getX(), pf.getY(), goldDark, pf.getX(), pf.getBottom(), false);
    pg.addColour (0.35, gold.brighter (0.1f));
    pg.addColour (0.7, gold.darker (0.1f));
    g.setGradientFill (pg); g.fillRect (pf);
    for (float y = pf.getY() + 1.0f; y < pf.getBottom(); y += 1.5f)   // brushed lines
    {
        g.setColour ((((int) y) % 3 == 0 ? Colours::white : Colours::black).withAlpha (0.035f));
        g.drawHorizontalLine ((int) y, pf.getX(), pf.getRight());
    }
    g.setColour (ink.withAlpha (0.65f)); g.drawRect (pf.reduced (7.0f), 1.0f);
    for (auto corner : { pf.getTopLeft() + Point<float> (14, 14), pf.getTopRight() + Point<float> (-14, 14),
                         pf.getBottomLeft() + Point<float> (14, -14), pf.getBottomRight() + Point<float> (-14, -14) })
    {
        auto sc = Rectangle<float> (8.0f, 8.0f).withCentre (corner);
        g.setGradientFill (ColourGradient (Colour (0xfff2e2b0), sc.getX(), sc.getY(), Colour (0xff6e5520), sc.getRight(), sc.getBottom(), false));
        g.fillEllipse (sc);
        g.setColour (Colours::black.withAlpha (0.55f)); g.drawLine (sc.getX() + 1.5f, sc.getY() + 1.5f, sc.getRight() - 1.5f, sc.getBottom() - 1.5f, 1.1f);
    }
    // input jack
    {
        auto j = jackRect.toFloat();
        dropText (g, "INPUT", j.withHeight (22.0f), F.narrow (13.0f), 0.24f, Justification::centred, ink);
        const auto c = Point<float> (j.getCentreX(), j.getY() + 58.0f);
        g.setColour (Colours::black.withAlpha (0.4f)); g.fillEllipse (Rectangle<float> (40, 40).withCentre (c).translated (1, 3));
        g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), c.x - 18, c.y - 18, Colour (0xff6a6e73), c.x + 18, c.y + 18, false));
        g.fillEllipse (Rectangle<float> (36, 36).withCentre (c));
        g.setColour (Colour (0xff111111)); g.fillEllipse (Rectangle<float> (16, 16).withCentre (c));
    }

    paintBrand (g, brandRect.toFloat(), "M4H4FF4Y", 40.0f);
    g.setColour (ink);
    drawTracked (g, "QUARTER WATT  .  ECC83 / ECC82", brandRect.toFloat().translated (0, 40.0f).withHeight (14.0f), F.narrow (11.0f), 0.3f, Justification::centred);

    paintPilot (g);
}

void MahaffayFace::paintPilot (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto led = ledRect.toFloat();
    const float vA = supply.load();
    // the red jewel glows with the supply and flares when the output stage clips
    const auto* power = apvts.getRawParameterValue ("power");       // only the suite has it
    const float lv = power != nullptr && power->load() < 0.5f ? 0.12f : jlimit (0.0f, 1.0f, 0.55f + 0.45f * jlimit (0.0f, 1.0f, (vA - 110.0f) / 25.0f) + 0.3f * jlimit (0.0f, 1.0f, (driveLv - 0.6f) * 3.0f));
    const Colour c (0xffff3320);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (led.expanded (7.0f).translated (1, 3));
    g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), led.getX() - 6, led.getY() - 6, Colour (0xff5d6166), led.getRight() + 6, led.getBottom() + 6, false));
    g.fillEllipse (led.expanded (6.0f));
    g.setColour (c.withAlpha (0.35f * lv)); g.fillEllipse (led.expanded (10.0f * lv));
    g.setGradientFill (ColourGradient (c.brighter (0.6f).withMultipliedBrightness (lv), led.getX() + 3, led.getY() + 3, c.darker (1.4f), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    for (int i = 0; i < 6; ++i)   // jewel facets
    {
        g.setColour (Colours::white.withAlpha (0.12f));
        g.drawLine (Line<float> (led.getCentre(), led.getCentre().getPointOnCircumference (led.getWidth() * 0.5f, (float) i * MathConstants<float>::pi / 3.0f)), 0.8f);
    }
    if (panelImg.isNull())
    {
        g.setFont (F.narrow (11.5f));
        g.setColour (ink);
        g.drawText (String (vA, 0) + " V", led.withSizeKeepingCentre (80.0f, 14.0f).translated (0, led.getHeight() * 0.5f + 20.0f), Justification::centred);
    }
}

// Blender: blender/mahaffay/mh_front.py, same px
void MahaffayFace::resized()
{
    brandRect = Rectangle<int> (53, 72, 300, 44);
    jackRect = Rectangle<int> (360, 30, 80, 120);
    gain.setBounds (438, 40, 140, 160);
    volume.setBounds (610, 40, 140, 160);
    gainSw.setBounds (758, 40, 140, 160);
    foot.setBounds (898, 50, 90, 110);
    tone.setBounds (998, 50, 110, 140);
    outSel.setBounds (1098, 60, 110, 100);
    ledRect = Rectangle<int> (26, 26).withCentre ({ 1262, 114 });
}
