#include "PignoseFace.h"
#include "PignoseImg.h"

using namespace juce;

namespace
{
    const Colour cream     (0xffeee3c8);
    const Colour creamDark (0xffb9a882);
    const Colour ink       (0xfff1e6cc);   // silkscreen on the dark panel
    const Colour leatherC  (0xff5a3a26);
    const Colour panelC    (0xff1d1714);

    Image makeLeather (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.setGradientFill (ColourGradient (leatherC.brighter (0.12f), 0, 0, leatherC.darker (0.35f), 0, (float) h, false));
        g.fillAll();
        Random rng (7);
        for (int i = 0; i < w * h / 7; ++i)   // pebbled grain
        {
            const float x = rng.nextFloat() * (float) w, y = rng.nextFloat() * (float) h, r = 0.6f + rng.nextFloat() * 1.6f;
            g.setColour ((rng.nextBool() ? Colours::black : Colours::white).withAlpha (0.05f + 0.06f * rng.nextFloat()));
            g.fillEllipse (x, y, r, r);
        }
        return img;
    }

    // a rendered film strip (JPEG, square cells stacked vertically), each cell's edge faded out in a circle
    // so the knob blends into the rendered panel behind it
    Image loadRoundStrip (const char* name)
    {
        int n = 0;
        auto* d = PignoseImg::getNamedResource (name, n);
        if (d == nullptr) return {};
        auto src = ImageCache::getFromMemory (d, n);
        if (! src.isValid()) return {};
        Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
        { Graphics g (im); g.drawImageAt (src, 0, 0); }
        const int cell = im.getWidth();
        const float R = (float) cell * 0.5f, fade = jmax (4.0f, (float) cell * 0.08f);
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
}

// ---------------------------------------------------------------------------------------------- PigKnob
void PigKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    if (film) return;   // PigKnob paints its rendered frame
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const auto c = area.getCentre();
    const float R = jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    const auto disc = Rectangle<float> (R * 2.0f, R * 2.0f).withCentre (c);

    g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (disc.translated (3.0f, 6.0f));

    // knurled skirt
    Path skirt;
    const int teeth = big ? 72 : 54;
    for (int i = 0; i < teeth * 2; ++i)
    {
        const float a = (float) i * MathConstants<float>::pi / (float) teeth + ang;
        const float rr = R * (i % 2 == 0 ? 1.0f : 0.955f);
        const Point<float> pt (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
        if (i == 0) skirt.startNewSubPath (pt); else skirt.lineTo (pt);
    }
    skirt.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xff4a4b4e), c.x - R, c.y - R, Colour (0xff050506), c.x + R * 0.7f, c.y + R, false));
    g.fillPath (skirt);
    g.setColour (Colours::black); g.strokePath (skirt, PathStrokeType (0.8f));

    // chrome ring
    const float rRing = R * 0.80f;
    auto ring = Rectangle<float> (rRing * 2.0f, rRing * 2.0f).withCentre (c);
    ColourGradient rg (Colour (0xfffdfdfd), c.x - rRing, c.y - rRing, Colour (0xff5e6369), c.x + rRing, c.y + rRing, false);
    rg.addColour (0.3, Colour (0xffcfd3d7));
    rg.addColour (0.55, Colour (0xff8b9096));
    rg.addColour (0.8, Colour (0xffe9ecee));
    g.setGradientFill (rg); g.fillEllipse (ring);
    g.setColour (Colour (0xff3d4045)); g.drawEllipse (ring, 0.8f);

    // black cap with machined rings
    const float rCap = rRing * 0.86f;
    auto capR = Rectangle<float> (rCap * 2.0f, rCap * 2.0f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xff2b2c2f), c.x - rCap, c.y - rCap, Colour (0xff0a0a0b), c.x + rCap, c.y + rCap, false));
    g.fillEllipse (capR);
    for (float rr = rCap * 0.12f; rr < rCap * 0.97f; rr += 2.2f)
    {
        g.setColour (Colours::white.withAlpha (0.045f + 0.03f * std::sin (rr * 0.9f)));
        g.drawEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), 0.7f);
    }
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.20f), c.x - rCap * 0.5f, c.y - rCap * 0.6f,
                                       Colours::transparentWhite, c.x + rCap * 0.1f, c.y + rCap * 0.1f, true));
    g.fillEllipse (capR);

    // white index dot
    g.setColour (Colour (0xfff2f0ea));
    g.fillEllipse (Rectangle<float> (R * 0.16f, R * 0.16f).withCentre (c.getPointOnCircumference (rCap * 0.72f, ang)));
}

PigKnob::PigKnob (AudioProcessorValueTreeState& s, const String& id, const String& l, bool b)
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
PigKnob::~PigKnob() { slider.setLookAndFeel (nullptr); }

void PigKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (26);
    r.removeFromBottom (22);
    const int d = big ? jmin (r.getWidth(), r.getHeight()) : jmin (r.getWidth() - 50, r.getHeight() - 8);
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void PigKnob::setFilmStrip (Image strip, int frames)
{
    film = std::move (strip); filmFrames = frames;
    lnf.film = film.isValid();
    repaint();
}

void PigKnob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    if (filmFrames > 0 && film.isValid())
    {
        const int cell = film.getWidth();
        const int i = jlimit (0, filmFrames - 1, roundToInt ((float) slider.valueToProportionOfLength (slider.getValue()) * (float) (filmFrames - 1)));
        const float half = (float) cell * 0.25f;
        g.setOpacity (1.0f);
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (half * 2.0f, half * 2.0f).withCentre (slider.getBounds().toFloat().getCentre()));
        g.setFont (F.interMed (11.5f));
        g.setColour (ink.withAlpha (0.75f));
        g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 18.0f), Justification::centred);
        return;
    }
    g.setColour (ink);
    drawTracked (g, label, b.withHeight (22.0f), F.narrow (big ? 17.0f : 14.0f), 0.22f, Justification::centred);
    g.setFont (F.interMed (11.5f));
    g.setColour (ink.withAlpha (0.75f));
    g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 18.0f), Justification::centred);

    // scale dots, and the end legends
    auto sb = slider.getBounds().toFloat();
    const auto c = sb.getCentre();
    const float rr = jmin (sb.getWidth(), sb.getHeight()) * 0.5f + 6.0f;
    for (int i = 0; i <= 10; ++i)
    {
        const float a = MathConstants<float>::pi * (1.25f + 1.5f * (float) i / 10.0f);
        g.setColour (ink.withAlpha (0.7f));
        g.fillEllipse (Rectangle<float> (3.0f, 3.0f).withCentre (c.getPointOnCircumference (rr, a)));
    }
    if (ends.size() == 2)
    {
        g.setFont (F.narrow (11.0f));
        for (int e = 0; e < 2; ++e)
        {
            const float a = MathConstants<float>::pi * (e == 0 ? 1.25f : 2.75f);
            const auto p = c.getPointOnCircumference (rr + 12.0f, a).translated (0, 12.0f);
            g.drawText (ends[e], Rectangle<float> (60.0f, 14.0f).withCentre (p), Justification::centred);
        }
    }
}

// ---------------------------------------------------------------------------------------------- PigToggle
PigToggle::PigToggle (AudioProcessorValueTreeState& s, const String& id, StringArray l, const String& t)
    : labels (std::move (l)), title (t),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}

void PigToggle::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture ((float) (selected == 0 ? 1 : 0)); }

void PigToggle::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    g.setColour (ink);
    drawTracked (g, title, b.removeFromTop (22.0f), F.narrow (13.0f), 0.22f, Justification::centred);
    // the rocker: 34 x 46, legends to its right
    auto r = Rectangle<float> (34.0f, 46.0f).withCentre ({ b.getX() + 30.0f, b.getCentreY() });
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (r.expanded (4.0f).translated (0, 2.0f), 4.0f);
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
    g.setColour (Colours::white.withAlpha (0.7f));
    g.drawHorizontalLine ((int) (first ? top.getY() + 1.0f : bot.getBottom() - 2.0f), r.getX() + 2.0f, r.getRight() - 2.0f);
    g.setFont (F.narrow (12.5f));
    auto legend = Rectangle<float> (r.getRight() + 10.0f, 0.0f, b.getRight() - r.getRight() - 10.0f, 16.0f);
    g.setColour (first ? ink : ink.withAlpha (0.45f));
    g.drawText (labels[0], legend.withCentre ({ legend.getCentreX(), top.getCentreY() }), Justification::centredLeft);
    g.setColour (! first ? ink : ink.withAlpha (0.45f));
    g.drawText (labels[1], legend.withCentre ({ legend.getCentreX(), bot.getCentreY() }), Justification::centredLeft);
}

// ---------------------------------------------------------------------------------------------- the front
PignoseFace::PignoseFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& v)
    : apvts (s), supply (v),
      volume (s, pre + "volume", "VOLUME", true), battery (s, pre + "battery", "BATTERY", false), lid (s, "lid", "LID", false), boostKnob (s, "boost", "BOOST", false),
      version (s, pre + "version", { "GE", "SI" }, {})   // CIRCUIT is printed on the rendered panel
{
    volume.slider.setTooltip ("Volume: the only control on the amp. It is also its gain: past half way the push-pull stage runs out of battery");
    battery.slider.setTooltip ("Battery: 10 = fresh cells, 0 = nearly flat (lower voltage, more internal resistance: earlier breakup and sag)");
    lid.slider.setTooltip ("Lid: 0 = shut in front of the speaker (muffled, boxy), 10 = wide open. Works on every cab, IR included");
    battery.ends = { "FLAT", "FRESH" };
    boostKnob.ends = { "OFF", "+24" };
    boostKnob.slider.setTooltip ("Boost: a one-transistor silicon booster pedal in front of the amp (LPB-1 circuit), 0 = bypassed, up to +24 dB. Hits the amp harder and adds a little grit of its own");
    lid.ends = { "SHUT", "OPEN" };
    {   // rendered amp front and knobs
        int n = 0;
        if (auto* d = PignoseImg::getNamedResource ("panel_jpg", n)) panelImg = ImageCache::getFromMemory (d, n);
        volume.setFilmStrip (loadRoundStrip ("knob_big_jpg"), 64);
        auto small = loadRoundStrip ("knob_small_jpg");
        for (auto* k : { &battery, &lid, &boostKnob }) k->setFilmStrip (small, 64);
    }
    version.setTooltip ("GE: the original all-germanium PNP circuit (A10k log volume, thermistor bias, 9 V pack). SI: the later silicon NPN circuit (2SC9014 / TIP41C, 50k linear volume, diode bias, 6 x AA)");
    for (Component* c : std::initializer_list<Component*> { &volume, &battery, &lid, &boostKnob, &version }) addAndMakeVisible (c);
}

void PignoseFace::tick()
{
    driveLv = jmax (drive != nullptr ? drive->load() : 0.0f, driveLv * 0.8f);
    repaint (ledRect.expanded (14).withTrimmedRight (-60));
    if (const float l = apvts.getRawParameterValue ("lid")->load(); l != lidShown) { lidShown = l; repaint (grille.expanded (8)); }
    lid.setAlpha (apvts.getRawParameterValue ("cabon")->load() > 0.5f ? 1.0f : 0.45f);
}

void PignoseFace::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();

    if (panelImg.isValid())
    {
        // the whole amp front is one Blender render (covering, chrome corners, plate, printing, grille, pilot bezel);
        // the knobs are film strips. Live on top: the lid's shadow, the brand, the pilot and the rocker
        g.setOpacity (1.0f);
        g.drawImage (panelImg, getLocalBounds().toFloat());
        auto gr = grille.toFloat().expanded (6.0f);
        const float shut = 1.0f - (float) apvts.getRawParameterValue ("lid")->load() / 10.0f;
        if (shut > 0.0f)
        {
            Graphics::ScopedSaveState ss (g);
            Path cl; cl.addEllipse (gr); g.reduceClipRegion (cl);
            g.setColour (Colours::black.withAlpha (0.55f * shut));
            g.fillRect (gr.withHeight (gr.getHeight() * (0.15f + 0.85f * shut)));
        }
        paintBrand (g, brandRect.toFloat().withHeight (50.0f), "P1GNO1SE", 38.0f);   // PORTABLE BATTERY AMPLIFIER is printed
        paintPilot (g);
        return;
    }

    auto cr = caseRect.toFloat();

    // the case: pebbled leatherette, rounded corners, cream piping
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (cr.translated (0, 9).expanded (3), 22.0f);
    {
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (cr, 20.0f);
        g.reduceClipRegion (clip);
        g.drawImageAt (leather, caseRect.getX(), caseRect.getY());
    }
    g.setColour (cream.withAlpha (0.85f)); g.drawRoundedRectangle (cr.reduced (7.0f), 15.0f, 2.0f);
    g.setColour (Colours::black.withAlpha (0.4f)); g.drawRoundedRectangle (cr.reduced (9.5f), 13.0f, 1.0f);
    // stitching
    {
        Path st; st.addRoundedRectangle (cr.reduced (13.0f), 11.0f);
        Path dashed; const float dl[] { 5.0f, 4.0f };
        PathStrokeType (1.2f).createDashedStroke (dashed, st, dl, 2);
        g.setColour (cream.withAlpha (0.45f)); g.fillPath (dashed);
    }

    // grille: round speaker opening behind cloth, the lid hinge above it
    auto gr = grille.toFloat();
    g.setColour (Colour (0xff0d0a08)); g.fillEllipse (gr.expanded (8.0f));
    g.setColour (cream.withAlpha (0.8f)); g.drawEllipse (gr.expanded (8.0f), 2.0f);
    g.setGradientFill (ColourGradient (Colour (0xff3b2f27), gr.getCentreX(), gr.getCentreY(), Colour (0xff1a1410), gr.getRight(), gr.getBottom(), true));
    g.fillEllipse (gr);
    {
        Graphics::ScopedSaveState ss (g);
        Path cl; cl.addEllipse (gr); g.reduceClipRegion (cl);
        g.setColour (Colours::black.withAlpha (0.28f));
        for (float y = gr.getY(); y < gr.getBottom(); y += 3.0f) g.drawHorizontalLine ((int) y, gr.getX(), gr.getRight());
        for (float x = gr.getX(); x < gr.getRight(); x += 3.0f) g.drawVerticalLine ((int) x, gr.getY(), gr.getBottom());
        // the lid's shadow over the cone when it is shut
        const float shut = 1.0f - (float) apvts.getRawParameterValue ("lid")->load() / 10.0f;
        g.setColour (Colours::black.withAlpha (0.55f * shut));
        g.fillRect (gr.withHeight (gr.getHeight() * (0.15f + 0.85f * shut)));
    }

    // control panel: dark plate with cream silkscreen
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (pf.translated (0, 4), 10.0f);
    g.setGradientFill (ColourGradient (panelC.brighter (0.15f), pf.getX(), pf.getY(), panelC.darker (0.4f), pf.getX(), pf.getBottom(), false));
    g.fillRoundedRectangle (pf, 10.0f);
    g.setColour (cream.withAlpha (0.55f)); g.drawRoundedRectangle (pf.reduced (5.0f), 7.0f, 1.0f);
    for (auto corner : { pf.getTopLeft() + Point<float> (14, 14), pf.getTopRight() + Point<float> (-14, 14),
                         pf.getBottomLeft() + Point<float> (14, -14), pf.getBottomRight() + Point<float> (-14, -14) })
    {
        auto sc = Rectangle<float> (9.0f, 9.0f).withCentre (corner);
        g.setGradientFill (ColourGradient (Colour (0xffdcdfe2), sc.getX(), sc.getY(), Colour (0xff6a6e72), sc.getRight(), sc.getBottom(), false));
        g.fillEllipse (sc);
        g.setColour (Colours::black.withAlpha (0.6f)); g.drawLine (sc.getX() + 2, sc.getCentreY(), sc.getRight() - 2, sc.getCentreY(), 1.2f);
    }

    // brand
    auto br = brandRect.toFloat();
    paintBrand (g, br.withHeight (50.0f), "P1GNO1SE", 38.0f);
    g.setColour (ink);
    drawTracked (g, "PORTABLE BATTERY AMPLIFIER", br.withTrimmedTop (54.0f).withHeight (16.0f), F.narrow (12.0f), 0.26f, Justification::centred);

    paintPilot (g);
}

void PignoseFace::paintPilot (Graphics& g)
{
    auto& F = ui::Fonts::get();
    // pilot: glows with the supply, flickers brighter as the output stage clips
    {
        auto led = ledRect.toFloat();
        const auto* power = apvts.getRawParameterValue ("power");       // only the suite has it
        const bool off = power != nullptr && power->load() < 0.5f;
        const float vcc = supply.load(), on = jlimit (0.0f, 1.0f, (vcc - 4.0f) / 5.0f);
        const float lv = off ? 0.1f : jlimit (0.0f, 1.0f, 0.45f + 0.55f * on + 0.25f * jlimit (0.0f, 1.0f, (driveLv - 0.6f) * 3.0f));
        const Colour c (0xffff4a2e);
        g.setColour (c.withAlpha (0.35f * lv)); g.fillEllipse (led.expanded (7.0f * lv));
        g.setGradientFill (ColourGradient (c.brighter (0.4f).withMultipliedBrightness (lv), led.getX() + 2, led.getY() + 2,
                                           c.darker (1.5f), led.getRight(), led.getBottom(), true));
        g.fillEllipse (led);
        g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.2f);
        g.setColour (ink);
        g.setFont (F.narrow (11.5f));
        g.drawText (String (vcc, 1) + " V", led.withWidth (70.0f).translated (led.getWidth() + 8.0f, 0).withSizeKeepingCentre (70.0f, 14.0f), Justification::centredLeft);
    }

}

void PignoseFace::resized()
{
    // leatherette case, control plate on the left, round grille on the right
    caseRect = getLocalBounds().reduced (26, 18);
    auto inner = caseRect.reduced (30, 28);
    const int gd = jmin (inner.getHeight(), 340);
    grille = inner.removeFromRight (gd + 30).withSizeKeepingCentre (gd, gd);
    inner.removeFromRight (20);
    panel = inner;

    if (leather.getWidth() != caseRect.getWidth() || leather.getHeight() != caseRect.getHeight())
        leather = makeLeather (caseRect.getWidth(), caseRect.getHeight());

    // plate: brand on top, then VOLUME | BATTERY | LID | BOOST | CIRCUIT in one row (CAB off = PREAMP OUT)
    auto pnl = panel.reduced (24, 20);
    brandRect = pnl.removeFromTop (78).withSizeKeepingCentre (420, 78);
    ledRect = Rectangle<int> (14, 14).withCentre ({ pnl.getX() + 22, brandRect.getY() + 24 });
    pnl.removeFromTop (8);
    auto row = pnl;
    volume.setBounds (row.removeFromLeft (230).withSizeKeepingCentre (220, jmin (row.getHeight(), 246)));
    const int w = row.getWidth() / 4;
    battery.setBounds (row.removeFromLeft (w).withSizeKeepingCentre (jmin (w, 150), 150).translated (0, -14));
    lid.setBounds (row.removeFromLeft (w).withSizeKeepingCentre (jmin (w, 150), 150).translated (0, -14));
    boostKnob.setBounds (row.removeFromLeft (w).withSizeKeepingCentre (jmin (w, 150), 150).translated (0, -14));
    version.setBounds (row.withSizeKeepingCentre (jmin (w, 140), 130).translated (0, -14));
}
