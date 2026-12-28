#include "Common.h"
#include "BinaryData.h"

using namespace juce;

// ============================================================ fonts
ui::Fonts& ui::Fonts::get() { static Fonts f; return f; }
ui::Fonts::Fonts()
{
    tAnton     = Typeface::createSystemTypefaceFor (BinaryData::AntonRegular_ttf, BinaryData::AntonRegular_ttfSize);
    tNarrow    = Typeface::createSystemTypefaceFor (BinaryData::ArchivoNarrowSemiBold_ttf, BinaryData::ArchivoNarrowSemiBold_ttfSize);
    tWide      = Typeface::createSystemTypefaceFor (BinaryData::MichromaRegular_ttf, BinaryData::MichromaRegular_ttfSize);
    tInterBold = Typeface::createSystemTypefaceFor (BinaryData::InterBold_ttf, BinaryData::InterBold_ttfSize);
    tInterMed  = Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize);
}
Font ui::Fonts::wide (float h) const      { return Font (FontOptions (tWide).withHeight (h)); }
Font ui::Fonts::anton (float h) const     { return Font (FontOptions (tAnton).withHeight (h)); }
Font ui::Fonts::narrow (float h) const    { return Font (FontOptions (tNarrow).withHeight (h)); }
Font ui::Fonts::interBold (float h) const { return Font (FontOptions (tInterBold).withHeight (h)); }
Font ui::Fonts::interMed (float h) const  { return Font (FontOptions (tInterMed).withHeight (h)); }

void drawTracked (Graphics& g, const String& s, Rectangle<float> r, Font f, float tracking, Justification j)
{
    g.setFont (f.withExtraKerningFactor (tracking));
    g.drawText (s, r, j, false);
}

// ============================================================ look and feel
DecadeLookAndFeel::DecadeLookAndFeel()
{
    setColour (PopupMenu::backgroundColourId, Colour (0xff1d1e21));
    setColour (PopupMenu::textColourId, ui::text);
    setColour (PopupMenu::highlightedBackgroundColourId, ui::accent.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ComboBox::textColourId, ui::text);
}

Font DecadeLookAndFeel::getComboBoxFont (ComboBox&) { return ui::Fonts::get().interBold (13.0f); }
Font DecadeLookAndFeel::getPopupMenuFont() { return ui::Fonts::get().interMed (14.0f); }
Font DecadeLookAndFeel::getTextButtonFont (TextButton&, int) { return ui::Fonts::get().interBold (10.5f); }

void DecadeLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (12, 1, box.getWidth() - 34, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centredLeft);
}

void DecadeLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (Colour (0xff1d1e21)); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (Colour (0xff2c2d31)); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    Path tri; const float cx = (float) w - 17.0f, cy = h * 0.5f;
    tri.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (ui::textFaint); g.fillPath (tri);
}

void DecadeLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    if (b.getProperties()["flat"])
    {
        if (highlighted) { g.setColour (Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 6.0f); }
        return;
    }
    g.setColour (Colour (0xff202124)); g.fillRoundedRectangle (r, 5.0f);
    const bool active = b.getProperties()["active"];
    g.setColour (active ? ui::accentFor (&b) : (highlighted ? ui::accentFor (&b).withAlpha (0.6f) : Colour (0xff34363a)));
    g.drawRoundedRectangle (r, 5.0f, active ? 1.5f : 1.0f);
}

void DecadeLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool highlighted, bool)
{
    const bool flat = b.getProperties()["flat"];
    g.setColour (flat ? (highlighted ? ui::text : ui::textDim) : Colour (0xffd6d7d9));
    auto f = flat ? ui::Fonts::get().interBold (16.0f) : getTextButtonFont (b, b.getHeight());
    drawTracked (g, b.getButtonText(), b.getLocalBounds().toFloat(), f, flat ? 0.0f : 0.08f, Justification::centred);
}

// pill on/off switch
void DecadeLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto pill = Rectangle<float> (r.getRight() - 34.0f, r.getCentreY() - 9.0f, 34.0f, 18.0f);
    const bool on = b.getToggleState();
    auto textArea = r.withRight (pill.getX() - 8.0f);
    g.setColour (ui::text);
    drawTracked (g, b.getButtonText(), textArea, ui::Fonts::get().interBold (11.0f), 0.16f, Justification::centredLeft);
    g.setColour (on ? ui::accentFor (&b) : Colour (0xff3a3c40));
    g.fillRoundedRectangle (pill, 9.0f);
    if (highlighted) { g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (pill, 9.0f, 1.0f); }
    auto knob = Rectangle<float> (on ? pill.getRight() - 16.0f : pill.getX() + 2.0f, pill.getY() + 2.0f, 14.0f, 14.0f);
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (knob.translated (0, 1));
    g.setColour (Colours::white); g.fillEllipse (knob);
}

void DecadeLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                          float startAngle, float endAngle, Slider& s)
{
    auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size = jmin (bounds.getWidth(), bounds.getHeight());
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    if (s.getProperties()["film"]) return;   // the FaceKnob paints its rendered frame

    if (s.getProperties()["vintage"])
    {
        // ---- 70s knob: black fluted skirt, brushed-aluminium cap, painted pointer
        const float K = size - 14.0f;
        auto skirt = Rectangle<float> (K, K).withCentre (c);
        g.setColour (Colours::black.withAlpha (0.55f));
        g.fillEllipse (skirt.translated (2.5f, 5.0f).expanded (1.0f));
        // fluted outline: 16 scallops that turn with the knob
        Path flutes;
        static constexpr int nF = 16;
        const float ro = K * 0.5f, ri = K * 0.5f - 3.2f;
        for (int i = 0; i <= nF * 8; ++i)
        {
            const float a = angle + MathConstants<float>::twoPi * (float) i / (nF * 8.0f);
            const float ph = std::cos ((float) i / 8.0f * MathConstants<float>::twoPi);   // one bump per flute
            const float rr = ri + (ro - ri) * (0.5f + 0.5f * ph);
            auto pt = c.getPointOnCircumference (rr, a);
            if (i == 0) flutes.startNewSubPath (pt); else flutes.lineTo (pt);
        }
        flutes.closeSubPath();
        g.setGradientFill (ColourGradient (Colour (0xff3a3b3e), c.x - K * 0.3f, c.y - K * 0.4f, Colour (0xff050505), c.x + K * 0.3f, c.y + K * 0.45f, false));
        g.fillPath (flutes);
        g.setColour (Colour (0xff000000)); g.strokePath (flutes, PathStrokeType (1.0f));
        // skirt top bevel
        auto bevel = skirt.reduced (K * 0.09f);
        g.setGradientFill (ColourGradient (Colour (0xff2b2c2f), bevel.getX(), bevel.getY(), Colour (0xff0b0b0c), bevel.getRight(), bevel.getBottom(), false));
        g.fillEllipse (bevel);
        // brushed aluminium cap
        auto capR = skirt.reduced (K * 0.19f);
        g.setGradientFill (ColourGradient (Colour (0xffe9ebee), capR.getX(), capR.getY(), Colour (0xff8d9196), capR.getRight(), capR.getBottom(), false));
        g.fillEllipse (capR);
        for (float rr = capR.getWidth() * 0.5f - 1.0f; rr > 1.0f; rr -= 1.3f)       // concentric brushing
        {
            const float t = std::sin (rr * 1.7f) * 0.5f + 0.5f;
            g.setColour ((t > 0.5f ? Colours::white : Colours::black).withAlpha (0.035f + 0.03f * t));
            g.drawEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), 0.7f);
        }
        {   // conic sheen: two bright wedges fixed to the light, not the knob
            const float R = capR.getWidth() * 0.5f;
            for (float base : { -0.85f, 2.29f })
            {
                Path w; w.addPieSegment (capR, base - 0.28f, base + 0.28f, 0.0f);
                g.setColour (Colours::white.withAlpha (0.28f)); g.fillPath (w);
                Path w2; w2.addPieSegment (capR, base + 1.5f - 0.2f, base + 1.5f + 0.2f, 0.0f);
                g.setColour (Colours::black.withAlpha (0.10f)); g.fillPath (w2);
            }
            juce::ignoreUnused (R);
        }
        g.setColour (Colour (0xff1a1a1b)); g.drawEllipse (capR, 1.2f);
        g.setColour (Colours::white.withAlpha (0.5f)); g.drawEllipse (capR.reduced (1.2f), 0.8f);
        // pointer: black line on the cap, white tick on the skirt
        Path p; p.addRoundedRectangle (-1.6f, -capR.getHeight() * 0.5f + 2.0f, 3.2f, capR.getHeight() * 0.42f, 1.2f);
        g.setColour (Colour (0xff111111)); g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
        Path tick; tick.addRoundedRectangle (-1.4f, -K * 0.5f + 1.5f, 2.8f, K * 0.12f, 1.0f);
        g.setColour (Colour (0xfff2f2f2)); g.fillPath (tick, AffineTransform::rotation (angle).translated (c.x, c.y));
        return;
    }

    if (s.getProperties()["face"])
    {
        // ---- faceplate knob: ribbed black skirt, big flat coloured cap, painted pointer
        const Colour cap = Colour::fromString (s.getProperties()["cap"].toString());
        const float K = size - 20.0f;            // skirt diameter (margin keeps the shadow inside)
        auto skirt = Rectangle<float> (K, K).withCentre (c);
        g.setColour (Colours::black.withAlpha (0.7f));
        g.fillEllipse (skirt.translated (2.0f, 4.0f).expanded (1.5f));
        g.setColour (Colour (0xff0b0b0b)); g.fillEllipse (skirt);
        // ribs
        g.setColour (Colour (0xff2a2a2b));
        for (int i = 0; i < 60; ++i)
        {
            const float a = angle + MathConstants<float>::twoPi * (float) i / 60.0f;
            Line<float> l (c.getPointOnCircumference (K * 0.5f - 0.5f, a), c.getPointOnCircumference (K * 0.5f - 7.5f, a));
            g.drawLine (l, 1.6f);
        }
        g.setColour (Colours::black); g.drawEllipse (skirt, 1.0f);
        // cap
        auto capR = skirt.reduced (8.0f);
        ColourGradient grad (cap.brighter (0.35f), capR.getX() + capR.getWidth() * 0.42f, capR.getY() + capR.getHeight() * 0.35f,
                             cap.darker (0.35f), capR.getRight(), capR.getBottom(), true);
        g.setGradientFill (grad); g.fillEllipse (capR);
        g.setColour (Colours::white.withAlpha (0.45f)); g.drawEllipse (capR.reduced (1.0f), 1.0f);
        g.setColour (Colour (0xff050505)); g.drawEllipse (capR, 1.5f);
        // pointer (painted line from edge towards the centre)
        Path p; p.addRoundedRectangle (-2.0f, -capR.getHeight() * 0.5f + 1.0f, 4.0f, capR.getHeight() * 0.36f, 1.0f);
        g.setColour (cap.getPerceivedBrightness() < 0.4f ? Colour (0xfff4f4f4) : Colour (0xff0a0a0a));
        g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
        return;
    }

    // ---- control-strip knob: value arc + small ribbed knob
    const float r = size * 0.5f - 2.0f;
    Path track; track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (Colour (0xff2c2e32)); g.strokePath (track, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    if (pos > 0.005f)
    {
        Path val; val.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, angle, true);
        g.setColour (ui::accentFor (&s)); g.strokePath (val, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    auto body = Rectangle<float> (size, size).withCentre (c).reduced (7.0f);
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillEllipse (body.translated (0, 2.0f));
    g.setColour (Colour (0xff0a0a0b)); g.fillEllipse (body);
    g.setColour (Colour (0xff222326));
    for (int i = 0; i < 36; ++i)
    {
        const float a = angle + MathConstants<float>::twoPi * (float) i / 36.0f;
        g.drawLine (Line<float> (c.getPointOnCircumference (body.getWidth() * 0.5f - 0.5f, a), c.getPointOnCircumference (body.getWidth() * 0.5f - 4.5f, a)), 1.4f);
    }
    auto top = body.reduced (5.0f);
    g.setGradientFill (ColourGradient (Colour (0xff55575b), top.getX() + top.getWidth() * 0.38f, top.getY() + top.getHeight() * 0.28f,
                                       Colour (0xff1d1e20), top.getRight(), top.getBottom(), true));
    g.fillEllipse (top);
    Path p; p.addRoundedRectangle (-1.0f, -body.getHeight() * 0.5f + 3.0f, 2.0f, 10.0f, 1.0f);
    g.setColour (Colour (0xfff2f2f2)); g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
}

// ============================================================ MiniKnob
MiniKnob::MiniKnob (AudioProcessorValueTreeState& s, const String& id, const String& l)
    : label (l), param (s.getParameter (id)), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (180);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
void MiniKnob::resized()
{
    // label on top, value below; the knob takes what is left (44 px in a 58x76 box, ~58 px in 70x96)
    const int k = jmax (32, jmin (getWidth() - 8, getHeight() - 36));
    slider.setBounds (getLocalBounds().withTrimmedTop (17).withHeight (getHeight() - 35).withSizeKeepingCentre (k, k));
}
void MiniKnob::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (ui::textDim);
    const bool big = getHeight() >= 90;
    drawTracked (g, label, r.removeFromTop (14.0f), ui::Fonts::get().interBold (big ? 11.0f : 10.0f), 0.14f, Justification::centred);
    g.setColour (Colour (0xffd6d7d9));
    g.setFont (ui::Fonts::get().interMed (big ? 12.0f : 11.0f));
    String value = param != nullptr ? param->getCurrentValueAsText() : String();
    if (GlyphArrangement::getStringWidth (g.getCurrentFont(), value) > r.getWidth() - 2.0f)      // narrow (the EQ bands): the unit goes, not the end of the text
        value = value.replace (" kHz", "k").replace (" Hz", {}).replace (" dB", {});
    g.drawText (value, r.removeFromBottom (15.0f), Justification::centred, false);
}

// ============================================================ FaceKnob
FaceKnob::FaceKnob (AudioProcessorValueTreeState& s, const String& id, const String& l, Colour cap)
    : label (l), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (220);
    slider.getProperties().set ("face", true);
    slider.getProperties().set ("cap", cap.toString());
    addAndMakeVisible (slider);
}
void FaceKnob::resized()
{
    auto r = getLocalBounds();
    const int S = r.getWidth();
    slider.setBounds (Rectangle<int> (knobSize, knobSize).withCentre ({ S / 2, S / 2 + (labelTop ? roundToInt (labF * 1.3f) : 0) }));
}
void FaceKnob::setFilmStrip (Image strip, int frames)
{
    film = std::move (strip); filmFrames = frames;
    slider.getProperties().set ("film", true);
    slider.onValueChange = [this] { repaint(); };
    repaint();
}
void FaceKnob::paint (Graphics& g)
{
    if (filmFrames > 0 && film.isValid())
    {
        const int cell = film.getWidth();
        const int i = jlimit (0, filmFrames - 1, roundToInt ((float) slider.valueToProportionOfLength (slider.getValue()) * (float) (filmFrames - 1)));
        const float half = (float) cell * 0.25f;
        const auto c = slider.getBounds().toFloat().getCentre();
        g.setOpacity (1.0f);
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (half * 2.0f, half * 2.0f).withCentre (c));
        return;
    }
    const float S = (float) getWidth();
    const float top = labelTop ? labF * 1.3f : 0.0f;
    const Point<float> c (S * 0.5f, top + S * 0.5f);
    g.setColour (numInk);
    g.setFont (ui::Fonts::get().narrow (numF));
    const int n = scale.isEmpty() ? 11 : scale.size();
    for (int i = 0; i < n; ++i)
    {
        const float t = n > 1 ? (float) i / (float) (n - 1) : 0.5f;
        const float a = MathConstants<float>::pi * 1.25f + t * MathConstants<float>::pi * 1.5f;
        auto p = c.getPointOnCircumference (numR, a);
        g.drawText (scale.isEmpty() ? String (i) : scale[i], Rectangle<float> (30, 16).withCentre (p), Justification::centred, false);
    }
    g.setColour (labInk);
    if (labelTop)
        drawTracked (g, label, Rectangle<float> (0, 0, S, labF * 1.22f), ui::Fonts::get().narrow (labF), 0.04f, Justification::centred);
    else
        drawTracked (g, label, Rectangle<float> (0, S - labF * 0.66f, S, labF * 1.22f), ui::Fonts::get().narrow (labF), 0.04f, Justification::centred);
}

// ============================================================ Segmented
Segmented::Segmented (AudioProcessorValueTreeState& s, const String& id, StringArray l, int offset)
    : labels (std::move (l)), first (offset),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v) - first; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void Segmented::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (0xff34363a)); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    const float w = r.getWidth() / (float) labels.size();
    for (int i = 0; i < labels.size(); ++i)
    {
        auto cell = Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight());
        if (i == selected)
        {
            g.setColour (ui::accentFor (this));
            g.fillRoundedRectangle (cell.reduced (1.5f), 4.5f);
        }
        else if (i > 0 && i != selected + 1)
        {
            g.setColour (Colour (0xff2a2c30));
            g.drawVerticalLine ((int) cell.getX(), cell.getY() + 4.0f, cell.getBottom() - 4.0f);
        }
        g.setColour (i == selected ? Colour (0xff0b1a26) : ui::textDim);
        drawTracked (g, labels[i], cell, ui::Fonts::get().interBold (10.5f), 0.08f, Justification::centred);
    }
}
void Segmented::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, labels.size() - 1, (int) ((float) e.x / (float) getWidth() * (float) labels.size()));
    att.setValueAsCompleteGesture ((float) (i + first));
}

// ============================================================ editor
Image makeTolex (int w, int h)
{
    Image img (Image::RGB, w, h, false);
    Graphics g (img);
    g.fillAll (Colour (0xff121212));
    Random rnd (7);
    for (int y = 0; y < h; y += 3)
        for (int x = (y / 3) % 2 ? 1 : 0; x < w; x += 3)
        {
            const float v = rnd.nextFloat();
            g.setColour (v > 0.5f ? Colour (0xff262626).withAlpha (0.5f + 0.5f * v) : Colour (0xff070707));
            g.fillRect (x, y, 2, 2);
        }
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.05f), 0, 0, Colours::black.withAlpha (0.3f), 0, (float) h, false));
    g.fillAll();
    return img;
}

Image loadRoundFilmStrip (const void* data, int size)
{
    auto src = ImageCache::getFromMemory (data, size);
    if (! src.isValid()) return {};
    Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
    {
        Graphics g (im); g.drawImageAt (src, 0, 0);
    }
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

// ============================================================ meters, cards, brand
bool meterMoved (float& shown, float level)
{
    const float next = jmax (level, shown * 0.85f), was = std::exchange (shown, next < 0.0005f ? 0.0f : next); auto height = [] (float v) { return roundToInt (2.0f * jmax (-60.0f, Decibels::gainToDecibels (v, -60.0f))); };
    return height (shown) != height (was) || (shown > 0.99f) != (was > 0.99f);
}
void paintMeter (Graphics& g, Rectangle<int> r, float level)
{
    g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (r.toFloat(), 2.0f);
    const float db = Decibels::gainToDecibels (level, -60.0f);
    const float f = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    auto lit = r.toFloat().withTop ((float) r.getBottom() - f * (float) r.getHeight());
    g.setColour (level > 0.99f ? ui::led : Colours::white);
    g.fillRoundedRectangle (lit, 2.0f);
}

void paintCard (Graphics& g, Rectangle<int> r, const String& title, bool active, bool accentEdge)
{
    auto rf = r.toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff1b1c1f), 0, rf.getY(), Colour (0xff151618), 0, rf.getBottom(), false));
    g.fillRoundedRectangle (rf, 10.0f);
    g.setColour (accentEdge ? ui::accent : ui::cardEdge);
    g.drawRoundedRectangle (rf.reduced (0.5f), 10.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.04f));
    g.drawHorizontalLine (r.getY() + 1, rf.getX() + 10.0f, rf.getRight() - 10.0f);
    if (title.isNotEmpty())
    {
        g.setColour (ui::text.withAlpha (active ? 1.0f : 0.45f));
        drawTracked (g, title, rf.reduced (14.0f, 10.0f).removeFromTop (26.0f), ui::Fonts::get().interBold (12.5f), 0.16f, Justification::centredLeft);
    }
}

void paintBrand (Graphics& g, Rectangle<float> word, const String& brand, float height)
{
    // same treatment as the ZURR4 wordmark: white Anton, black outline, offset black shadow with a thin white rim
    GlyphArrangement ga;
    ga.addLineOfText (ui::Fonts::get().anton (height).withExtraKerningFactor (0.02f), brand, 0.0f, 0.0f);
    Path p; ga.createPath (p);
    auto pb = p.getBounds();
    p.applyTransform (AffineTransform::translation (word.getCentreX() - pb.getCentreX(), word.getCentreY() - pb.getCentreY()));
    const float h = pb.getHeight(), off = h * 0.075f;
    Path sh (p);
    sh.applyTransform (AffineTransform::translation (off, off));
    g.setColour (Colour (0xff0a0a0a)); g.fillPath (sh);
    g.setColour (Colours::white.withAlpha (0.92f)); g.strokePath (sh, PathStrokeType (jmax (1.0f, h * 0.022f)));
    g.setColour (Colour (0xff0a0a0a)); g.strokePath (p, PathStrokeType (h * 0.07f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colours::white); g.fillPath (p);
}

void layoutRow (Rectangle<int> row, std::initializer_list<Component*> items, int itemW, int itemH)
{
    if (items.size() == 0) return;
    const int slot = row.getWidth() / (int) items.size();
    for (auto* c : items) c->setBounds (row.removeFromLeft (slot).withSizeKeepingCentre (jmin (itemW, slot), itemH));
}

Rectangle<int> layoutCardHeader (Rectangle<int> card, Component* toggle, int toggleW, Component* selector, int selectorW)
{
    auto in = card.reduced (14, 10);
    auto head = in.removeFromTop (26);
    if (toggle != nullptr) toggle->setBounds (head.removeFromLeft (toggleW).withSizeKeepingCentre (toggleW, 24));
    if (selector != nullptr) selector->setBounds (head.removeFromRight (selectorW));
    in.removeFromTop (6);
    return in;   // body area under the header
}

void paintMakerLogo (Graphics& g, Rectangle<float> area)
{
    // ZURR4 wordmark (as on Denoise): white Anton, black outline, offset black shadow with a thin white rim
    GlyphArrangement ga;
    ga.addLineOfText (ui::Fonts::get().anton (80.0f), "ZURR4", 0.0f, 0.0f);
    Path p; ga.createPath (p);
    auto box = area.reduced (4.0f, area.getHeight() * 0.14f);
    auto pb = p.getBounds();
    const float sc = jmin (box.getWidth() / pb.getWidth(), box.getHeight() / pb.getHeight());
    p.applyTransform (AffineTransform::translation (-pb.getX(), -pb.getY()).scaled (sc));
    pb = p.getBounds();
    p.applyTransform (AffineTransform::translation (box.getCentreX() - pb.getWidth() * 0.5f, box.getCentreY() - pb.getHeight() * 0.5f));
    const float h = pb.getHeight(), off = h * 0.075f;
    Path sh (p);
    sh.applyTransform (AffineTransform::translation (off, off));
    g.setColour (Colour (0xff0a0a0a)); g.fillPath (sh);
    g.setColour (Colours::white.withAlpha (0.92f)); g.strokePath (sh, PathStrokeType (jmax (1.0f, h * 0.022f)));
    g.setColour (Colour (0xff0a0a0a)); g.strokePath (p, PathStrokeType (h * 0.07f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colours::white); g.fillPath (p);
}

// ============================================================ SizeButton
void SizeButton::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const auto c = r.getCentre();
    const float R = jmin (r.getWidth(), r.getHeight()) * 0.5f;
    Path gear;
    const int teeth = 8;
    for (int i = 0; i < teeth * 2; ++i)
    {
        const float a0 = (float) i / (float) (teeth * 2) * MathConstants<float>::twoPi;
        const float a1 = (float) (i + 1) / (float) (teeth * 2) * MathConstants<float>::twoPi;
        const float rr = (i % 2 == 0) ? R : R * 0.74f;
        auto p0 = c.getPointOnCircumference (rr, a0), p1 = c.getPointOnCircumference (rr, a1);
        if (i == 0) gear.startNewSubPath (p0); else gear.lineTo (p0);
        gear.lineTo (p1);
    }
    gear.closeSubPath();
    gear.addEllipse (Rectangle<float> (R * 0.7f, R * 0.7f).withCentre (c));
    gear.setUsingNonZeroWinding (false);
    g.setColour (down ? ui::accent : (over ? ui::text : ui::textDim));
    g.fillPath (gear);
}

void SizeButton::clicked()
{
    PopupMenu m;
    const float cur = getScale ? getScale() : 1.0f;
    m.addSectionHeader ("WINDOW SIZE");
    for (int i = 0; i < (int) sizes.size(); ++i)
        m.addItem (i + 1, String (roundToInt (sizes[(size_t) i] * 100.0f)) + " %", true, std::abs (cur - sizes[(size_t) i]) < 0.01f);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this), [this] (int r)
    {
        if (r > 0 && setScale) setScale (sizes[(size_t) (r - 1)]);
    });
}
