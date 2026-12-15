#include "VrEditor.h"
#include "Tk46Data.h"

using namespace juce;

namespace vrui
{
// =================================================================== fonts
Fonts& Fonts::get() { static Fonts f; return f; }
Fonts::Fonts()
{
    tAnton = Typeface::createSystemTypefaceFor (Tk46Data::AntonRegular_ttf, Tk46Data::AntonRegular_ttfSize);
    tMed   = Typeface::createSystemTypefaceFor (Tk46Data::FiraSansMedium_ttf, Tk46Data::FiraSansMedium_ttfSize);
    tSemi  = Typeface::createSystemTypefaceFor (Tk46Data::FiraSansSemiBold_ttf, Tk46Data::FiraSansSemiBold_ttfSize);
}
Font Fonts::anton (float h) const { return Font (FontOptions().withTypeface (tAnton).withHeight (h)); }
Font Fonts::label (float h, float k) const { return Font (FontOptions().withTypeface (tSemi).withHeight (h)).withExtraKerningFactor (k); }
Font Fonts::value (float h) const { return Font (FontOptions().withTypeface (tMed).withHeight (h)); }

// =================================================================== rendered art
namespace
{
    // film strip with a soft round edge on every cell, so the square JPG frames sit on any background
    Image roundStrip (const void* data, int size)
    {
        auto src = ImageCache::getFromMemory (data, size);
        if (! src.isValid()) return {};
        Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
        { Graphics g (im); g.drawImageAt (src, 0, 0); }
        const int cell = im.getWidth();
        const float R = (float) cell * 0.5f, fade = jmax (4.0f, (float) cell * 0.07f);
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

Art& Art::get() { static Art a; return a; }
Art::Art()
{
    bigStrip = roundStrip (Tk46Data::knob_big_jpg, Tk46Data::knob_big_jpgSize);
    smallStrip = roundStrip (Tk46Data::knob_small_jpg, Tk46Data::knob_small_jpgSize);
}

void Art::drawFrame (Graphics& g, const Image& strip, float pos, Rectangle<float> dest)
{
    const int cell = strip.getWidth(), n = strip.getHeight() / jmax (1, cell);
    if (n < 2) return;
    const int f = jlimit (0, n - 1, roundToInt (jlimit (0.0f, 1.0f, pos) * (float) (n - 1)));
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (strip, dest.getX(), dest.getY(), dest.getWidth(), dest.getHeight(), 0, f * cell, cell, cell);
}

void text (Graphics& g, const String& t, Rectangle<float> r, const Font& f, float tracking, Justification j)
{
    g.setFont (f.withExtraKerningFactor (tracking));
    g.drawText (t, r, j, false);
}

void drawWordmark (Graphics& g, const Font& f, const String& text, Rectangle<float> area, float shear)
{
    GlyphArrangement ga;
    ga.addLineOfText (f, text, 0.0f, 0.0f);
    Path p;
    ga.createPath (p);
    p.applyTransform (AffineTransform::shear (-shear, 0.0f));
    auto pb = p.getBounds();
    const float s = jmin (area.getWidth() / pb.getWidth(), area.getHeight() / pb.getHeight());
    p.applyTransform (AffineTransform::translation (-pb.getX(), -pb.getY()).scaled (s));
    pb = p.getBounds();
    p.applyTransform (AffineTransform::translation (area.getCentreX() - pb.getWidth() * 0.5f, area.getCentreY() - pb.getHeight() * 0.5f));
    const float h = pb.getHeight(), off = h * 0.075f;
    Path sh (p);
    sh.applyTransform (AffineTransform::translation (off, off));
    g.setColour (Colour (0xff0a0a0a));
    g.fillPath (sh);
    g.setColour (Colours::white.withAlpha (0.92f));
    g.strokePath (sh, PathStrokeType (jmax (1.0f, h * 0.022f)));
    g.setColour (Colour (0xff0a0a0a));
    g.strokePath (p, PathStrokeType (h * 0.07f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (Colours::white);
    g.fillPath (p);
}

// =================================================================== look and feel
LookAndFeel::LookAndFeel()
{
    setDefaultSansSerifTypeface (Fonts::get().tMed);
    setColour (PopupMenu::backgroundColourId, Colour (0xff1d1f23));
    setColour (PopupMenu::textColourId, col::text);
    setColour (PopupMenu::highlightedBackgroundColourId, col::blue.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ComboBox::textColourId, col::text);
}

void LookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto area = Rectangle<int> (x, y, w, h).toFloat();
    const float size = jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float ang = a0 + pos * (a1 - a0);

    auto& art = Art::get();
    if ((bool) s.getProperties().getWithDefault ("big", false) && art.bigStrip.isValid())
    {
        Art::drawFrame (g, art.bigStrip, pos, Rectangle<float> (112.0f, 112.0f).withCentre (c));   // cell = 112 px around the knob
        return;
    }
    if ((bool) s.getProperties().getWithDefault ("big", false))
    {
        const float R = size * 0.285f / 0.5f * 0.5f;   // skirt radius (the slider is the knob only)
        Path skirt;
        for (int j = 0; j <= 720; ++j)
        {
            const float t = (float) j / 720.0f * MathConstants<float>::twoPi;
            const float rr = R * (1.0f + 0.035f * std::cos (26.0f * t));
            const Point<float> pt (c.x + rr * std::sin (t), c.y - rr * std::cos (t));
            if (j == 0) skirt.startNewSubPath (pt); else skirt.lineTo (pt);
        }
        skirt.closeSubPath();
        DropShadow (Colours::black.withAlpha (0.75f), (int) (R * 0.45f), { 0, (int) (R * 0.12f) }).drawForPath (g, skirt);
        g.setGradientFill (ColourGradient (Colour (0xff3b3b3b), c.x, c.y - R, Colour (0xff060606), c.x, c.y + R, false));
        g.fillPath (skirt);
        g.setColour (Colours::black);
        g.strokePath (skirt, PathStrokeType (1.0f));
        g.setColour (Colours::white);
        g.drawLine ({ c.getPointOnCircumference (R * 0.72f, ang), c.getPointOnCircumference (R * 0.92f, ang) }, R * 0.07f);
        const float cr = R * 0.60f;
        g.setGradientFill (ColourGradient (Colour (0xfff5f5f5), c.x - cr * 0.35f, c.y - cr * 0.35f, Colour (0xff8c8c8c), c.x + cr, c.y + cr, true));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
        for (int k = 0; k < 36; ++k)
        {
            const float a = (float) k / 36.0f * MathConstants<float>::twoPi;
            g.setColour ((k % 2 ? Colours::black : Colours::white).withAlpha (0.045f));
            g.drawLine ({ c, c.getPointOnCircumference (cr * 0.98f, a) }, cr * 0.09f);
        }
        g.setColour (Colour (0xff5e5e5e));
        g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 1.0f);
        g.setColour (Colour (0xff111111));
        Path ptr;
        ptr.startNewSubPath (c);
        ptr.lineTo (c.getPointOnCircumference (cr * 0.92f, ang));
        g.strokePath (ptr, PathStrokeType (R * 0.085f, PathStrokeType::curved, PathStrokeType::rounded));
        return;
    }

    const float R = size * 0.42f;
    const bool bip = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const float aMid = 0.5f * (a0 + a1);
    Path trackArc, valArc;
    trackArc.addCentredArc (c.x, c.y, R, R, 0.0f, a0, a1, true);
    if (bip) valArc.addCentredArc (c.x, c.y, R, R, 0.0f, jmin (aMid, ang), jmax (aMid, ang), true);
    else valArc.addCentredArc (c.x, c.y, R, R, 0.0f, a0, ang, true);
    if (art.smallStrip.isValid())   // rendered body first, the arc goes on top of its soft edge
    {
        const float d = size * 0.8232f;
        Art::drawFrame (g, art.smallStrip, pos, Rectangle<float> (d, d).withCentre (c));
    }
    const PathStrokeType st (size * 0.05f, PathStrokeType::curved, PathStrokeType::butt);
    g.setColour (col::track);
    g.strokePath (trackArc, st);
    if (std::abs (ang - (bip ? aMid : a0)) > 0.01f) { g.setColour (col::blue); g.strokePath (valArc, st); }
    if (art.smallStrip.isValid()) return;

    const float br = R * 0.84f;
    Path body;
    body.addEllipse (c.x - br, c.y - br, br * 2, br * 2);
    DropShadow (Colours::black.withAlpha (0.6f), (int) (br * 0.4f), { 0, (int) (br * 0.1f) }).drawForPath (g, body);
    g.setColour (Colour (0xff111214));
    g.fillPath (body);
    g.setColour (Colour (0xff3d4047));
    for (int k = 0; k < 48; ++k)
    {
        const float a = (float) k / 48.0f * MathConstants<float>::twoPi;
        g.drawLine ({ c.getPointOnCircumference (br * 0.80f, a), c.getPointOnCircumference (br * 0.97f, a) }, 1.1f);
    }
    const float fr = br * 0.74f;
    g.setGradientFill (ColourGradient (Colour (0xff383b42), c.x, c.y - fr, Colour (0xff141518), c.x, c.y + fr, false));
    g.fillEllipse (c.x - fr, c.y - fr, fr * 2, fr * 2);
    g.setColour (Colours::white);
    Path ptr;
    ptr.startNewSubPath (c.getPointOnCircumference (fr * 0.35f, ang));
    ptr.lineTo (c.getPointOnCircumference (fr * 0.90f, ang));
    g.strokePath (ptr, PathStrokeType (size * 0.045f, PathStrokeType::curved, PathStrokeType::rounded));
}

void LookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (col::segBg);
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (col::segBd);
    g.drawRoundedRectangle (r, 7.0f, 1.2f);
    g.setColour (col::amber);
    g.fillEllipse (19.5f, h * 0.5f - 4.5f, 9.0f, 9.0f);
    Path tri;
    const float cx = (float) w - 22.0f, cy = h * 0.5f;
    tri.addTriangle (cx - 6.0f, cy - 3.5f, cx + 6.0f, cy - 3.5f, cx, cy + 4.0f);
    g.setColour (col::dim);
    g.fillPath (tri);
}
Font LookAndFeel::getComboBoxFont (ComboBox&) { return Fonts::get().value (18.0f); }
void LookAndFeel::positionComboBoxText (ComboBox& b, Label& l)
{
    l.setBounds (38, 1, b.getWidth() - 76, b.getHeight() - 2);
    l.setFont (getComboBoxFont (b));
    l.setJustificationType (Justification::centredLeft);
}
Font LookAndFeel::getPopupMenuFont() { return Fonts::get().value (16.0f); }

void LookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool hi, bool down)
{
    if (b.getButtonText().length() == 1) return;   // preset arrows: just the glyph
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? col::blue.withAlpha (0.16f) : Colour (hi ? 0xff2a2d33 : 0xff22252a));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (on ? col::blue : Colour (hi ? 0xff50545c : 0xff3c4047));
    g.drawRoundedRectangle (r, 7.0f, 1.2f);
    if (down) { g.setColour (Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (r, 7.0f); }
}
void LookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    const bool arrow = b.getButtonText().length() == 1;
    g.setColour (b.getToggleState() ? col::blue : (arrow ? col::dim : col::text));
    text (g, arrow ? (b.getButtonText() == "<" ? String (CharPointer_UTF8 ("\xe2\x80\xb9")) : String (CharPointer_UTF8 ("\xe2\x80\xba"))) : b.getButtonText(),
                 b.getLocalBounds().toFloat(), arrow ? Fonts::get().value (24.0f) : Fonts::get().label (13.0f), arrow ? 0.0f : 0.22f, Justification::centred);
}

// =================================================================== linear fader (WET / DRY)
void LookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&)
{
    const float cy = (float) y + (float) h * 0.5f;
    auto tr = Rectangle<float> ((float) x, cy - 4.0f, (float) w, 8.0f);
    g.setColour (Colour (0xff0e0f11));
    g.fillRoundedRectangle (tr, 4.0f);
    g.setColour (Colour (0xff3d4047));
    g.drawRoundedRectangle (tr, 4.0f, 1.0f);
    g.setColour (col::blue);
    g.fillRoundedRectangle (tr.withWidth (jmax (8.0f, pos - (float) x)), 4.0f);
    auto cap = Rectangle<float> (22.0f, 26.0f).withCentre ({ pos, cy });
    DropShadow (Colours::black.withAlpha (0.7f), 6, { 0, 2 }).drawForRectangle (g, cap.toNearestInt());
    g.setGradientFill (ColourGradient (Colour (0xffe6e6e6), cap.getX(), cap.getY(), Colour (0xff8e8e8e), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 4.0f);
    g.setColour (Colour (0xff3a3a3a));
    g.drawLine (cap.getCentreX(), cap.getY() + 5.0f, cap.getCentreX(), cap.getBottom() - 5.0f, 1.5f);
}

// =================================================================== knob
Knob::Knob (AudioProcessorValueTreeState& s, const String& id, const String& n, bool isBig, int knobSize)
    : apvts (s), name (n), big (isBig), size (knobSize)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseCursor (MouseCursor::PointingHandCursor);
    slider.setMouseDragSensitivity (big ? 260 : 200);
    slider.getProperties().set ("big", big);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
    param = apvts.getParameter (id);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
    if (param != nullptr)
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
}

void Knob::resized()
{
    if (big) knobCentre = { getWidth() / 2, 86 };
    else knobCentre = { getWidth() / 2, 26 + size / 2 };
    slider.setBounds (Rectangle<int> (size, size).withCentre (knobCentre));
}

void Knob::paint (Graphics& g)
{
    auto& F = Fonts::get();
    const auto c = knobCentre.toFloat();
    const String v = valueText ? valueText() : (param != nullptr ? param->getCurrentValueAsText() : String());
    if (big)
    {
        const float a0 = MathConstants<float>::pi * 1.25f, a1 = MathConstants<float>::pi * 2.75f;
        const float rNum = 80.0f, rT0 = 62.0f, rT1 = 69.0f;
        for (int i = 0; i <= 10; ++i)
        {
            const float a = a0 + (float) i / 10.0f * (a1 - a0);
            g.setColour (Colour (0xffbdbdbd));
            g.drawLine ({ c.getPointOnCircumference (rT0, a), c.getPointOnCircumference (rT1, a) }, 1.4f);
            String t = String (i);
            if (endLo.isNotEmpty()) t = i == 0 ? endLo : (i == 10 ? endHi : String());
            if (t.isEmpty()) continue;
            g.setColour (col::label);
            g.setFont (F.value (13.0f));
            g.drawText (t, Rectangle<float> (40.0f, 16.0f).withCentre (c.getPointOnCircumference (rNum + (t.length() > 2 ? 6.0f : 0.0f), a)), Justification::centred);
        }
        g.setColour (col::text);
        text (g, name, { 0.0f, c.y + 72.0f, (float) getWidth(), 22.0f }, F.label (17.0f), 0.16f, Justification::centred);
        g.setColour (col::dim);
        g.setFont (F.value (15.0f));
        g.drawText (v, Rectangle<float> (0.0f, c.y + 96.0f, (float) getWidth(), 18.0f), Justification::centred);
    }
    else
    {
        g.setColour (col::label);
        text (g, name, { 0.0f, 0.0f, (float) getWidth(), 16.0f }, F.label (12.0f), 0.16f, Justification::centred);
        g.setColour (col::text);
        g.setFont (F.value (15.0f));
        g.drawText (v, Rectangle<float> (0.0f, c.y + size * 0.5f + 10.0f, (float) getWidth(), 18.0f), Justification::centred);
    }
}

// =================================================================== segmented
Seg::Seg (AudioProcessorValueTreeState& s, const String& id, StringArray l, int w)
    : labels (std::move (l)), cellW (w),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void Seg::paint (Graphics& g)
{
    auto& F = Fonts::get();
    const float h = (float) kCellH;
    auto r = Rectangle<float> (0.5f, 0.5f, (float) (cellW * labels.size()) - 1.0f, h - 1.0f);
    g.setColour (col::segBg);
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (col::segBd);
    g.drawRoundedRectangle (r, 7.0f, 1.0f);
    const float fh = cellW < 60 ? 12.0f : 13.0f;
    for (int i = 0; i < labels.size(); ++i)
    {
        auto cell = Rectangle<float> ((float) (i * cellW), 0.0f, (float) cellW, h);
        if (i == selected)
        {
            g.setColour (col::blue);
            g.fillRoundedRectangle (cell.reduced (3.0f), 5.0f);
        }
        else if (i > 0 && i != selected + 1)
        {
            g.setColour (col::segBd);
            g.drawLine (cell.getX(), 8.0f, cell.getX(), h - 8.0f, 1.0f);
        }
        g.setColour (i == selected ? Colour (0xff0b1420) : col::label);
        text (g, labels[i], cell, F.label (fh), 0.08f, Justification::centred);
    }
}

void Seg::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, labels.size() - 1, e.x / cellW);
    att.setValueAsCompleteGesture ((float) i);
}

// =================================================================== ratio keys
RatioKeys::RatioKeys (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void RatioKeys::paint (Graphics& g)
{
    auto& F = Fonts::get();
    const char* names[] { "4", "8", "12", "20", "ALL" };
    for (int i = 0; i < 5; ++i)
    {
        // ALL lights every key, as all four buttons pushed in together
        const bool on = selected == 4 ? true : i == selected;
        auto k = Rectangle<float> ((float) (i * (kKeyW + kGap)), on ? 2.0f : 0.0f, (float) kKeyW, (float) getHeight() - 4.0f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (k.translated (0.0f, on ? 1.0f : 3.0f), 4.0f);
        if (on)
        {
            g.setColour (col::amber.withAlpha (0.25f));
            g.fillRoundedRectangle (k.expanded (3.0f), 6.0f);
            g.setGradientFill (ColourGradient (Colour (0xffffd889), k.getX(), k.getY(), Colour (0xffe9a43b), k.getX(), k.getBottom(), false));
        }
        else
            g.setGradientFill (ColourGradient (Colour (0xffeae6dd), k.getX(), k.getY(), Colour (0xffb9b3a6), k.getX(), k.getBottom(), false));
        g.fillRoundedRectangle (k, 4.0f);
        g.setColour (Colour (0xff1b1b1b));
        text (g, names[i], k, F.label (14.0f), 0.0f, Justification::centred);
    }
}

void RatioKeys::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, 4, e.x / (kKeyW + kGap));
    att.setValueAsCompleteGesture ((float) i);
}

// =================================================================== toggle
Toggle::Toggle (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void Toggle::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (on ? col::blue : Colour (0xff3a3d43));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    const float d = r.getHeight() - 6.0f;
    auto thumb = Rectangle<float> (on ? r.getRight() - d - 3.0f : r.getX() + 3.0f, r.getY() + 3.0f, d, d);
    Path tp; tp.addEllipse (thumb);
    DropShadow (Colours::black.withAlpha (0.35f), 4, { 0, 1 }).drawForPath (g, tp);
    g.setColour (Colours::white);
    g.fillPath (tp);
}

void Toggle::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
} // namespace vrui

// =================================================================== editor
namespace
{
    using namespace vrui;
    const Rectangle<int> plate (26, 120, 1388, 322);
    const Rectangle<int> roomScr (44, 134, 700, 294);
    const Rectangle<int> meterBox (1146, 150, 254, 132);
    const Rectangle<int> inMeter (358, 30, 7, 60), outMeter (1376, 30, 7, 60);
    const Rectangle<int> pSpk (26, 462, 316, 262), pRoom (356, 462, 540, 262), pMic (910, 462, 504, 262);
    const Rectangle<int> pPre (26, 738, 372, 262), pComp (412, 738, 628, 262), pGate (1054, 738, 360, 262);
    constexpr int kSmall = 64;

    String charName (float m)
    {
        if (m < 0.02f) return "SMALL STUDIO 70s";
        if (m > 0.98f) return "MEDIUM RECORDING ROOM";
        return String (m < 0.5f ? "SMALL STUDIO 70s" : "MEDIUM ROOM") + String (CharPointer_UTF8 (" \xc2\xb7 ")) + String (roundToInt (m * 100.0f)) + " %";
    }
}

VrView::VrView (VrProcessor& p)
    : proc (p),
      inKnob (p.apvts, "input", "INPUT", false, 48), outKnob (p.apvts, "output", "OUTPUT", false, 48),
      character (p.apvts, "character", "CHARACTER", true, 150), decay (p.apvts, "decay", "DECAY", true, 150),
      push (p.apvts, "push", "PUSH", false, kSmall), spkTone (p.apvts, "spktone", "TONE", false, kSmall), aim (p.apvts, "aim", "AIM", false, kSmall),
      size (p.apvts, "size", "SIZE", false, kSmall), early (p.apvts, "early", "EARLY", false, kSmall), diffusion (p.apvts, "diffusion", "DIFFUSION", false, kSmall),
      predelay (p.apvts, "predelay", "PRE-DLY", false, kSmall), loDecay (p.apvts, "lodecay", "LO DECAY", false, kSmall), hiDecay (p.apvts, "hidecay", "HI DECAY", false, kSmall),
      distance (p.apvts, "distance", "DISTANCE", false, kSmall), height (p.apvts, "height", "HEIGHT", false, kSmall), spread (p.apvts, "spread", "SPREAD", false, kSmall),
      closeMic (p.apvts, "closemic", "CLOSE MIC", false, kSmall),
      drive (p.apvts, "drive", "DRIVE", false, kSmall), tone (p.apvts, "tone", "TONE", false, kSmall), bias (p.apvts, "bias", "BIAS", false, kSmall), level (p.apvts, "level", "LEVEL", false, kSmall),
      compIn (p.apvts, "compin", "INPUT", false, kSmall), compOut (p.apvts, "compout", "OUTPUT", false, kSmall), attack (p.apvts, "attack", "ATTACK", false, kSmall),
      release (p.apvts, "release", "RELEASE", false, kSmall), knee (p.apvts, "knee", "KNEE", false, kSmall), grit (p.apvts, "grit", "GRIT", false, kSmall),
      compMix (p.apvts, "compmix", "MIX", false, kSmall), width (p.apvts, "width", "WIDTH", false, kSmall),
      gThresh (p.apvts, "gthresh", "THRESH", false, kSmall), gHold (p.apvts, "ghold", "HOLD", false, kSmall),
      gRelease (p.apvts, "grelease", "RELEASE", false, kSmall), gRange (p.apvts, "grange", "RANGE", false, kSmall),
      cabSeg (p.apvts, "cab", { "MONITOR", String (CharPointer_UTF8 ("1\xc3\x97" "12")), "RADIO" }, 88),
      micSeg (p.apvts, "mictype", { "DYNAMIC", "CONDENSER", "RIBBON 121", "RIBBON 4038" }, 112),
      monoSeg (p.apvts, "micmono", { "ST", "MONO" }, 58),
      inputSeg (p.apvts, "preinput", { "MIC", "RADIO" }, 64),
      orderSeg (p.apvts, "order", { "PRE > COMP", "COMP > PRE" }, 98),
      hpfSeg (p.apvts, "schpf", { "OFF", "60", "100", "150", "250" }, 48),
      posSeg (p.apvts, "comppos", { "SALA", "RETORNO" }, 76),
      meterSeg (p.apvts, "meter", { "GR", "OUT", "OFF" }, 56),
      keySeg (p.apvts, "gkey", { "SECO", "SALA" }, 70),
      ratio (p.apvts, "ratio"),
      spkToggle (p.apvts, "spkon"), roomToggle (p.apvts, "roomon"), micToggle (p.apvts, "micon"), preToggle (p.apvts, "preon"),
      compToggle (p.apvts, "compon"), limitToggle (p.apvts, "limiton"), gateToggle (p.apvts, "gateon"),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    character.setEndLabels ("70s", "MED");
    for (auto* k : { &inKnob, &outKnob, &character, &decay, &push, &spkTone, &aim, &size, &early, &diffusion, &predelay, &loDecay, &hiDecay,
                     &distance, &height, &spread, &closeMic, &drive, &tone, &bias, &level,
                     &compIn, &compOut, &attack, &release, &knee, &grit, &compMix, &width, &gThresh, &gHold, &gRelease, &gRange })
        addAndMakeVisible (k);
    for (auto* k : { &push, &spkTone, &early, &loDecay, &hiDecay, &tone, &bias, &level, &compOut, &width })
        k->slider.getProperties().set ("bipolar", true);
    for (auto* s : { &cabSeg, &micSeg, &monoSeg, &inputSeg, &orderSeg, &hpfSeg, &posSeg, &meterSeg, &keySeg }) addAndMakeVisible (s);
    addAndMakeVisible (ratio);
    for (auto* t : { &spkToggle, &roomToggle, &micToggle, &preToggle, &compToggle, &limitToggle, &gateToggle }) addAndMakeVisible (t);

    mixFader.setSliderStyle (Slider::LinearHorizontal);
    mixFader.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    mixFader.setMouseCursor (MouseCursor::PointingHandCursor);
    mixAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, "mix", mixFader);
    mixFader.setDoubleClickReturnValue (true, 0.35);
    mixFader.onValueChange = [this] { repaint (meterBox.getX(), 320, meterBox.getWidth(), 80); };
    addAndMakeVisible (mixFader);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx != proc.getCurrentProgram()) proc.setCurrentProgram (idx);
    };
    addAndMakeVisible (presetBox);
    prevBtn.onClick = [this] { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + n - 1) % n); refreshPresetBox(); };
    nextBtn.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % proc.getNumPrograms()); refreshPresetBox(); };
    addAndMakeVisible (prevBtn);
    addAndMakeVisible (nextBtn);
    refreshPresetBox();

    advButton.onClick = [this] { setAdvanced (! advOpen); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);
    addAndMakeVisible (sizeBtn);
    sizeBtn.getScale = [this] { return currentScale ? currentScale() : 1.0f; };
    sizeBtn.setScale = [this] (float sc) { if (onScaleRequest) onScaleRequest (sc); };

    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    timerCallback();
    startTimerHz (30);
}

VrView::~VrView()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VrView::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kH + kDrawer : kH);
    if (onLayoutChange) onLayoutChange();
}

void VrView::refreshPresetBox() { presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification); }

void VrView::timerCallback()
{
    // VU ballistics (~300 ms) on gain reduction or output level
    // peaks since the last frame (the audio thread keeps the max until we take it)
    const float ni = proc.inLevel.exchange (0.0f), no = proc.outLevel.exchange (0.0f);
    const int mode = (int) pv ("meter");
    float target = -20.0f;
    if (mode == 0) target = -proc.compGR.load();
    else if (mode == 1) target = Decibels::gainToDecibels (no, -60.0f) + 14.0f;
    target = jlimit (-22.0f, 3.5f, target);
    needle += (target - needle) * 0.18f;
    // the lamp glows as the record amp is pushed (level at the EF86 grid times DRIVE)
    const float h = pv ("preon") > 0.5f ? proc.preLevel.load() * (0.25f + pv ("drive") / 10.0f) : 0.0f;
    hot = jmax (jlimit (0.0f, 1.0f, (h - 0.15f) * 3.0f), hot * 0.85f);
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) refreshPresetBox();
    repaint (roomScr);
    repaint (meterBox.expanded (4));
    repaint (Rectangle<int> (1146, 395, 200, 30));
    for (auto* r : { &pSpk, &pMic }) repaint (r->withHeight (60));
    {
        inLv = ni > inLv ? ni : inLv * 0.86f;
        outLv = no > outLv ? no : outLv * 0.86f;
        repaint (inMeter.expanded (3)); repaint (outMeter.expanded (3));
    }
    const float gl = proc.gateOpenFlag.load() ? 1.0f : 0.0f;
    const float ng = gl > gateLamp ? gl : gateLamp * 0.8f;
    if (std::abs (ng - gateLamp) > 0.005f) { gateLamp = ng; repaint (Rectangle<int> (1270, 800, 120, 50)); }
    else gateLamp = ng;
}

// ------------------------------------------------------------------- painting
void VrView::paint (Graphics& g)
{
    g.fillAll (Colour (0xff141518));
    paintTopBar (g);
    paintPlate (g);
    paintPanels (g);
}

void VrView::paintTopBar (Graphics& g)
{
    g.setColour (col::bar);
    g.fillRect (0, 0, kW, 104);
    g.setColour (col::barLine);
    g.fillRect (0, 103, kW, 1);
    drawWordmark (g, Fonts::get().anton (80.0f), "ZURR4", { 42.0f, 26.0f, 212.0f, 56.0f }, 0.0f);
    g.setColour (Colour (0xff2c2f35));
    for (int x : { 262, 1080, 1268 }) g.fillRoundedRectangle ((float) x, 26.0f, 4.0f, 54.0f, 2.0f);
    g.setColour (col::label);
    text (g, "LIMIT", { 1108.0f, 40.0f, 60.0f, 24.0f }, Fonts::get().label (12.5f), 0.22f, Justification::centredLeft);
    // input / output level bars beside the knobs (-60 .. 0 dBFS, red at clip)
    for (auto [r, lv] : { std::pair<Rectangle<int>, float> { inMeter, inLv }, { outMeter, outLv } })
    {
        g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (r.toFloat().expanded (1.5f), 3.0f);
        g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (r.toFloat(), 2.0f);
        const float db = Decibels::gainToDecibels (lv, -60.0f);
        const float f = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        auto lit = r.toFloat().withTop ((float) r.getBottom() - f * (float) r.getHeight());
        g.setGradientFill (ColourGradient (col::blue, 0.0f, (float) r.getBottom(), col::amber, 0.0f, (float) r.getY() + 6.0f, false));
        g.fillRoundedRectangle (lit, 2.0f);
        if (lv > 0.99f) { g.setColour (Colour (0xffe0463c)); g.fillRoundedRectangle (r.toFloat().withHeight (5.0f), 2.0f); }
        g.setColour (Colour (0x40ffffff));
        for (float mk : { -6.0f, -18.0f, -36.0f })
            g.fillRect ((float) r.getX(), (float) r.getBottom() - (mk + 60.0f) / 60.0f * (float) r.getHeight(), (float) r.getWidth(), 1.0f);
    }
}

void VrView::paintPlate (Graphics& g)
{
    auto& F = Fonts::get();
    auto pr = plate.toFloat();
    DropShadow (Colours::black.withAlpha (0.8f), 24, { 0, 6 }).drawForRectangle (g, plate);
    g.setGradientFill (ColourGradient (Colour (0xff262626), 0, pr.getY(), Colour (0xff1c1c1c), 0, pr.getBottom(), false));
    g.fillRoundedRectangle (pr, 12.0f);
    g.setColour (col::plateBd);
    g.drawRoundedRectangle (pr.reduced (1.5f), 12.0f, 3.0f);
    g.setColour (Colour (0xff0d0d0d));
    g.drawRoundedRectangle (pr.reduced (4.5f), 10.0f, 2.0f);
    for (auto pt : { Point<float> (pr.getX() + 11, pr.getY() + 11), Point<float> (pr.getRight() - 11, pr.getY() + 11),
                     Point<float> (pr.getX() + 11, pr.getBottom() - 11), Point<float> (pr.getRight() - 11, pr.getBottom() - 11) })
    {
        g.setGradientFill (ColourGradient (Colour (0xffb5b5b5), pt.x - 3, pt.y - 3, Colour (0xff555555), pt.x + 3, pt.y + 3, false));
        g.fillEllipse (Rectangle<float> (8.0f, 8.0f).withCentre (pt));
    }

    paintRoom (g, roomScr.toFloat());

    // brand over the two big knobs
    drawWordmark (g, F.anton (46.0f), "V1NT4GE R00M", { 800.0f, 144.0f, 280.0f, 28.0f }, 0.0f);
    g.setColour (col::amber);
    text (g, String (CharPointer_UTF8 ("SPEAKER \xc2\xb7 ROOM \xc2\xb7 MIC \xc2\xb7 TK46 PREAMP")), { 756.0f, 178.0f, 370.0f, 12.0f }, F.label (9.5f), 0.35f, Justification::centred);
    g.setColour (Colour (0xff34363b));
    g.fillRect (1134.0f, 150.0f, 1.0f, 262.0f);

    paintMeter (g, meterBox.toFloat());
    g.setColour (col::label);
    text (g, "METER", { 1148.0f, 297.0f, 60.0f, 20.0f }, F.label (11.0f), 0.22f, Justification::centredLeft);
    g.setColour (col::amber);
    text (g, "WET / DRY", { 1146.0f, 326.0f, 254.0f, 16.0f }, F.label (11.5f), 0.35f, Justification::centred);
    g.setColour (col::dim);
    g.setFont (F.value (12.0f));
    g.drawText ("DRY", Rectangle<float> (1160.0f, 378.0f, 40.0f, 14.0f), Justification::centredLeft);
    g.drawText ("WET", Rectangle<float> (1346.0f, 378.0f, 40.0f, 14.0f), Justification::centredRight);
    g.setColour (col::text);
    g.setFont (F.value (14.0f));
    g.drawText (String (roundToInt (pv ("mix") * 100.0f)) + " %", Rectangle<float> (1220.0f, 376.0f, 106.0f, 18.0f), Justification::centred);

    // PREAMP HOT lamp
    const Point<float> lp (1158.0f, 410.0f);
    const float lr = 7.0f;
    g.setColour (Colour (0xff2e2e2e));
    g.fillEllipse (lp.x - lr - 3, lp.y - lr - 3, (lr + 3) * 2, (lr + 3) * 2);
    if (hot > 0.02f)
    {
        g.setGradientFill (ColourGradient (col::amber.withAlpha (0.5f * hot), lp.x, lp.y, col::amber.withAlpha (0.0f), lp.x + lr * 3.5f, lp.y, true));
        g.fillEllipse (lp.x - lr * 3.5f, lp.y - lr * 3.5f, lr * 7.0f, lr * 7.0f);
    }
    g.setGradientFill (ColourGradient (Colour (0xff3a2b14).interpolatedWith (Colour (0xffffe0a6), hot), lp.x - 2, lp.y - 2,
                                       Colour (0xff1c140a).interpolatedWith (Colour (0xffb9761d), hot), lp.x + lr, lp.y + lr, true));
    g.fillEllipse (lp.x - lr, lp.y - lr, lr * 2, lr * 2);
    g.setColour (col::label);
    text (g, "PREAMP HOT", { 1174.0f, 402.0f, 140.0f, 16.0f }, F.label (11.0f), 0.22f, Justification::centredLeft);
}

void VrView::paintRoom (Graphics& g, Rectangle<float> b)
{
    auto& F = Fonts::get();
    g.setColour (col::screen);
    g.fillRoundedRectangle (b, 8.0f);
    Graphics::ScopedSaveState screenClip (g);
    g.reduceClipRegion (b.reduced (1.0f).toNearestInt());

    const float m = pv ("character"), sz = pv ("size");
    const bool roomOn = pv ("roomon") > 0.5f, micOn = pv ("micon") > 0.5f, mono = pv ("micmono") > 0.5f;
    const int cab = (int) pv ("cab"), micType = micOn ? (int) pv ("mictype") : decade::vr::omniFlat;
    auto& G = proc.geo;
    const float Lx = G.Lx.load(), Ly = G.Ly.load(), Lz = G.Lz.load();

    // the plan is stretched to the screen: x and y have their own scales (the drawing is a map, not to scale)
    auto A = b.reduced (14.0f, 8.0f).withTrimmedTop (34.0f).withTrimmedBottom (14.0f);
    // scaled so the medium room at the current SIZE (the dashed outline the morph grows towards, and the
    // biggest the room can be) fills the screen: the room never leaves it
    const float scl = 0.8f + 0.45f * sz;
    const float maxX = 8.4f * scl, maxY = 6.2f * scl;
    const float kx = (A.getWidth() - 4.0f) / maxX, ky = (A.getHeight() - 4.0f) / maxY;
    const float gx = 8.4f * scl * kx, gy = 6.2f * scl * ky;
    auto ghost = Rectangle<float> (gx, gy).withCentre (A.getCentre());
    const float rw = Lx * kx, rh = Ly * ky;
    auto room = Rectangle<float> (rw, rh).withCentre (A.getCentre()).withX (ghost.getX() + 0.5f * (gx - rw));
    auto P = [&] (float x, float y) { return Point<float> (room.getX() + x * kx, room.getY() + y * ky); };

    {
        Path gp; gp.addRectangle (ghost);
        Path dashed; const float dl[] { 6.0f, 5.0f };
        PathStrokeType (1.4f).createDashedStroke (dashed, gp, dl, 2);
        g.setColour (col::blue.withAlpha (0.4f));
        g.fillPath (dashed);
        g.setColour (col::blue.withAlpha (0.8f));
        g.setFont (F.value (11.0f));
        g.drawText ("- - -  MEDIUM " + String (8.4f * scl, 1) + String (CharPointer_UTF8 (" \xc3\x97 ")) + String (6.2f * scl, 1) + " m",
                    Rectangle<float> (b.getX() + 16.0f, b.getY() + 24.0f, 300.0f, 14.0f), Justification::centredLeft);
    }

    // floor: warm boards, a rug, a lamp; the small 70s room keeps its foam on the walls
    const float alpha = roomOn ? 1.0f : 0.35f;
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (room.toNearestInt());
        g.setColour (Colour (0xff2b2219).withMultipliedAlpha (alpha));
        g.fillRect (room);
        Random rnd (77);
        for (float y = room.getY(); y < room.getBottom(); y += 15.0f)
        {
            g.setColour (Colour (0xff1b1510).withMultipliedAlpha (alpha));
            g.fillRect (room.getX(), y + 14.0f, room.getWidth(), 1.0f);
            float x = room.getX() + rnd.nextFloat() * 120.0f;
            while (x < room.getRight()) { g.fillRect (x, y, 1.0f, 14.0f); x += 150.0f + rnd.nextFloat() * 120.0f; }
        }
        g.setGradientFill (ColourGradient (Colour (0x2effcf8a), room.getX() + room.getWidth() * 0.35f, room.getCentreY(), Colour (0x00ffcf8a),
                                           room.getRight(), room.getCentreY(), true));
        g.fillRect (room);
        auto rug = Rectangle<float> (room.getWidth() * 0.36f, room.getHeight() * 0.34f).withCentre ({ room.getX() + room.getWidth() * 0.5f, room.getY() + room.getHeight() * 0.72f });
        g.setColour (Colour (0xff5a2c22).withAlpha (0.7f * alpha));
        g.fillRoundedRectangle (rug, 4.0f);
        g.setColour (Colour (0xff8a5235).withAlpha (0.7f * alpha));
        g.drawRoundedRectangle (rug.reduced (6.0f), 3.0f, 1.0f);
        auto couch = Rectangle<float> (30.0f, room.getHeight() * 0.36f).withPosition (room.getRight() - 40.0f, room.getY() + room.getHeight() * 0.56f);
        g.setColour (Colour (0xff6b3d22).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (couch, 6.0f);
        g.setColour (Colour (0xff58301a).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (couch.withWidth (10.0f), 4.0f);
        const Point<float> lamp (room.getRight() - 24.0f, room.getY() + 24.0f);
        g.setColour (Colour (0x1affcf8a));
        g.fillEllipse (Rectangle<float> (44.0f, 44.0f).withCentre (lamp));
        g.setColour (Colour (0xffe9c27a).withAlpha (0.85f * alpha));
        g.fillEllipse (Rectangle<float> (16.0f, 16.0f).withCentre (lamp));
        // foam panels (fade out as the room turns into the live room)
        const float foam = (1.0f - m) * alpha;
        if (foam > 0.02f)
        {
            g.setColour (Colour (0xff6f5e47).withAlpha (foam));
            for (float fx : { 0.18f, 0.42f, 0.66f })
                g.fillRect (room.getX() + room.getWidth() * fx, room.getY(), room.getWidth() * 0.14f, 6.0f);
            g.fillRect (room.getRight() - 6.0f, room.getY() + room.getHeight() * 0.18f, 6.0f, room.getHeight() * 0.3f);
        }
    }
    g.setColour (Colour (0xffd9d2c3).withMultipliedAlpha (roomOn ? 1.0f : 0.5f));
    g.drawRect (room, 5.0f);
    // door and the control-room window
    g.setColour (col::screen);
    g.fillRect (room.getX() - 4.0f, room.getBottom() - 62.0f, 8.0f, 44.0f);
    g.setColour (Colour (0x59d9d2c3));
    {
        Path arc; arc.addCentredArc (room.getX(), room.getBottom() - 18.0f, 44.0f, 44.0f, 0.0f, 0.0f, MathConstants<float>::halfPi, true);
        Path dashed; const float dl[] { 3.0f, 3.0f };
        PathStrokeType (1.0f).createDashedStroke (dashed, arc, dl, 2);
        g.fillPath (dashed);
    }
    auto win = Rectangle<float> (room.getWidth() * 0.2f, 8.0f).withCentre ({ room.getCentreX(), room.getBottom() });
    g.setColour (col::screen);
    g.fillRect (win);
    g.setColour (Colour (0xff8fb4d9));
    g.fillRect (win.withSizeKeepingCentre (win.getWidth(), 2.0f));
    g.setColour (col::dim);
    g.setFont (F.value (10.0f));
    g.drawText ("CONTROL", Rectangle<float> (win.getCentreX() - 50.0f, room.getBottom() + 6.0f, 100.0f, 12.0f), Justification::centred);

    // speaker, rays, mics
    const auto spk = P (G.sx.load(), G.sy.load());
    const auto front = spk.translated (18.0f, 0.0f);
    Point<float> mic[2] { P (G.mx.load(), G.my0.load()), P (G.mx.load(), G.my1.load()) };
    if (mono) { const float cy = 0.5f * (mic[0].y + mic[1].y); mic[0].y = cy - 0.1f; mic[1].y = cy + 0.1f; }
    if (roomOn)
    {
        // first-order reflections in plan: side walls, back wall, the wall behind the speaker
        const float sx = G.sx.load(), sy = G.sy.load(), mxm = G.mx.load();
        const float myv[2] { G.my0.load(), G.my1.load() };
        struct Ray { float ix, iy; int mi; };
        const Ray rays[] { { sx, -sy, 0 }, { sx, 2 * Ly - sy, 1 }, { 2 * Lx - sx, sy, 0 }, { 2 * Lx - sx, sy, 1 }, { -sx, sy, 0 } };
        for (auto& r : rays)
        {
            const float mx = mxm, my = myv[r.mi];
            float t, wx, wy;
            if (r.iy < 0.0f)            { t = (0.0f - my) / (r.iy - my); wx = mx + t * (r.ix - mx); wy = 0.0f; }
            else if (r.iy > Ly)         { t = (Ly - my) / (r.iy - my); wx = mx + t * (r.ix - mx); wy = Ly; }
            else if (r.ix > Lx)         { t = (Lx - mx) / (r.ix - mx); wy = my + t * (r.iy - my); wx = Lx; }
            else                        { t = (0.0f - mx) / (r.ix - mx); wy = my + t * (r.iy - my); wx = 0.0f; }
            const auto wp = P (wx, wy);
            Path ray; ray.startNewSubPath (spk); ray.lineTo (wp); ray.lineTo (mic[r.mi]);
            Path dashed; const float dl[] { 5.0f, 4.0f };
            PathStrokeType (1.3f).createDashedStroke (dashed, ray, dl, 2);
            g.setColour (col::amber.withAlpha (0.5f));
            g.fillPath (dashed);
            g.setColour (col::amber.withAlpha (0.85f));
            g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (wp));
        }
    }
    for (auto& mc : mic)
    {
        g.setColour (col::amber);
        g.drawLine ({ front, mc }, 1.8f);
    }
    {
    Graphics::ScopedSaveState clipWaves (g);
    g.reduceClipRegion (room.toNearestInt());
    for (int k = 0; k < 4; ++k)
    {
        const float rr = 46.0f + 28.0f * (float) k;
        Path arc; arc.addCentredArc (front.x - 10.0f, front.y, rr, rr, 0.0f, MathConstants<float>::pi * 0.18f, MathConstants<float>::pi * 0.82f, true);
        g.setColour (col::amber.withAlpha (0.5f - 0.11f * (float) k));
        g.strokePath (arc, PathStrokeType (1.5f));
    }
    }
    {
        const Rectangle<float> sb = cab == 2 ? Rectangle<float> (30.0f, 46.0f) : (cab == 1 ? Rectangle<float> (40.0f, 62.0f) : Rectangle<float> (36.0f, 66.0f));
        auto box = sb.withCentre (spk);
        g.setColour (Colour (0xff1a1a1a));
        g.fillRoundedRectangle (box, 4.0f);
        g.setColour (Colour (0xff9a927f));
        g.drawRoundedRectangle (box, 4.0f, 1.8f);
        g.setColour (Colour (0xff4a4038));
        g.fillRect (box.withTrimmedLeft (box.getWidth() - 8.0f).reduced (0.0f, 5.0f));
        g.setColour (Colour (0xff24211f));
        g.fillRect (box.withTrimmedRight (10.0f).reduced (3.0f, 5.0f));
        g.setColour (Colour (0xffcfc8b8));
        g.setFont (F.label (10.0f).withExtraKerningFactor (0.15f));
        const char* cn[] { "MONITOR", "1x12", "RADIO" };
        g.drawText (cn[jlimit (0, 2, cab)], Rectangle<float> (box.getCentreX() - 50.0f, box.getBottom() + 6.0f, 100.0f, 12.0f), Justification::centred);
    }
    const auto spec = decade::vr::micSpec (micType);
    for (int c = 0; c < 2; ++c)
    {
        if (mono && c == 1) break;
        const auto mc = mono ? Point<float> (mic[0].x, 0.5f * (mic[0].y + mic[1].y)) : mic[c];
        const float ang = std::atan2 (front.y - mc.y, front.x - mc.x);
        Path pol, rear;
        bool rearUsed = false;
        for (int i = 0; i <= 96; ++i)
        {
            const float th = MathConstants<float>::twoPi * (float) i / 96.0f;
            const float v = (float) (spec.a + spec.b * std::cos (th));
            const auto p = mc.getPointOnCircumference (28.0f * std::abs (v), ang + th + MathConstants<float>::halfPi);
            if (i == 0) pol.startNewSubPath (p); else pol.lineTo (p);
            if (v < 0.0f) rearUsed = true;
        }
        pol.closeSubPath();
        g.setColour (col::blue.withAlpha (rearUsed ? 0.12f : 0.16f));
        g.fillPath (pol);
        g.setColour (col::blue.withAlpha (0.85f));
        g.strokePath (pol, PathStrokeType (1.3f));
        // capsule and body, pointing at the speaker
        Graphics::ScopedSaveState ss (g);
        g.addTransform (AffineTransform::rotation (ang + MathConstants<float>::pi, mc.x, mc.y));
        g.setColour (Colour (0xff555555));
        g.drawLine (mc.x + 25.0f, mc.y, mc.x + 52.0f, mc.y, 2.5f);
        g.setColour (Colour (0xff2b2d31));
        g.fillRoundedRectangle (mc.x - 3.0f, mc.y - 6.0f, 28.0f, 12.0f, 5.0f);
        g.setColour (Colour (0xffc9c9c9));
        g.drawRoundedRectangle (mc.x - 3.0f, mc.y - 6.0f, 28.0f, 12.0f, 5.0f, 1.0f);
        g.setColour (Colour (0xffb9bcc2));
        g.fillRoundedRectangle (mc.x - 8.0f, mc.y - 7.0f, 11.0f, 14.0f, 6.0f);
    }
    const char* mn[] { "DYNAMIC", "CONDENSER", "RIBBON 121", "RIBBON 4038", "OMNI (MICS OFF)" };
    g.setColour (col::blue);
    g.setFont (F.label (11.0f).withExtraKerningFactor (0.12f));
    {
        const String micName = String (mn[jlimit (0, 4, micType)]) + (mono ? String (" MONO") : String (CharPointer_UTF8 (" \xc3\x97 2")));
        const float ly = 0.5f * (mic[0].y + mic[1].y) - 7.0f;
        if (mic[0].x + 62.0f + 150.0f < A.getRight())
            g.drawText (micName, Rectangle<float> (mic[0].x + 62.0f, ly, 160.0f, 14.0f), Justification::centredLeft);
        else
            g.drawText (micName, Rectangle<float> (mic[0].x - 222.0f, ly, 160.0f, 14.0f), Justification::centredRight);
    }
    // distance
    {
        const float y = room.getBottom() - 20.0f;
        g.setColour (col::amber.withAlpha (0.7f));
        g.drawLine (front.x, y, mic[0].x, y, 1.0f);
        g.drawLine (front.x, y - 4, front.x, y + 4, 1.0f);
        g.drawLine (mic[0].x, y - 4, mic[0].x, y + 4, 1.0f);
        g.setColour (col::amber);
        g.setFont (F.value (11.0f));
        g.drawText (String (G.mx.load() - G.sx.load(), 1) + " m", Rectangle<float> (0.5f * (front.x + mic[0].x) - 40.0f, y - 18.0f, 80.0f, 14.0f), Justification::centred);
    }
    g.setColour (Colour (0xffd9d2c3));
    g.setFont (F.value (11.5f));
    g.drawText (String (Lx, 1) + String (CharPointer_UTF8 (" \xc3\x97 ")) + String (Ly, 1) + String (CharPointer_UTF8 (" m \xc2\xb7 TECHO ")) + String (Lz, 1) + " m"
                + (roomOn ? String() : String ("  (ROOM OFF)")),
                Rectangle<float> (b.getX() + 16.0f, b.getY() + 8.0f, 320.0f, 14.0f), Justification::centredLeft);

    g.setColour (Colour (0xff33363d));
    g.drawRoundedRectangle (b.reduced (1.0f), 8.0f, 1.0f);
    auto tag = Rectangle<float> (290.0f, 24.0f).withPosition (b.getRight() - 304.0f, b.getY() + 10.0f);
    g.setColour (col::amber);
    g.fillRoundedRectangle (tag, 4.0f);
    g.setColour (Colour (0xff1a1206));
    text (g, charName (m), tag, F.label (12.5f), 0.12f, Justification::centred);
}

void VrView::paintMeter (Graphics& g, Rectangle<float> b)
{
    auto& F = Fonts::get();
    g.setColour (Colour (0xff0f0f10));
    g.fillRoundedRectangle (b, 8.0f);
    g.setColour (Colour (0xff444444));
    g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
    auto face = b.reduced (3.0f);
    g.setGradientFill (ColourGradient (Colour (0xffffe3a3), face.getCentreX(), face.getBottom(), Colour (0xffc79a4a), face.getCentreX(), face.getY() - 30.0f, true));
    g.fillRoundedRectangle (face, 6.0f);
    const Point<float> pivot (face.getCentreX(), face.getBottom() + 30.0f);
    const float R = 120.0f;
    auto ang = [] (float db)
    {
        const float v = std::pow (10.0f, db / 20.0f);
        return (-48.0f + 96.0f * (v - 0.1f) / (std::pow (10.0f, 3.0f / 20.0f) - 0.1f)) * MathConstants<float>::pi / 180.0f;
    };
    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (face.toNearestInt());
    {
        Path scale; scale.addCentredArc (pivot.x, pivot.y, R, R, 0.0f, ang (-20.0f), ang (0.0f), true);
        g.setColour (Colour (0xff2a2217));
        g.strokePath (scale, PathStrokeType (1.4f));
        Path red; red.addCentredArc (pivot.x, pivot.y, R, R, 0.0f, ang (0.0f), ang (3.0f), true);
        g.setColour (Colour (0xffb3261e));
        g.strokePath (red, PathStrokeType (5.0f));
    }
    const std::pair<float, const char*> marks[] { { -20.f, "20" }, { -10.f, "10" }, { -7.f, "7" }, { -5.f, "5" }, { -3.f, "3" }, { -2.f, "2" }, { -1.f, "1" },
                                                  { 0.f, "0" }, { 1.f, "+1" }, { 2.f, "+2" }, { 3.f, "+3" } };
    for (auto& [db, t] : marks)
    {
        const float a = ang (db);
        const Colour c = db > 0.0f ? Colour (0xffb3261e) : Colour (0xff2a2217);
        g.setColour (c);
        g.drawLine ({ pivot.getPointOnCircumference (R, a), pivot.getPointOnCircumference (R + 8.0f, a) }, 1.5f);
        g.setFont (F.label (10.5f));
        g.drawText (t, Rectangle<float> (26.0f, 12.0f).withCentre (pivot.getPointOnCircumference (R + 18.0f, a)), Justification::centred);
    }
    const int mode = (int) pv ("meter");
    g.setColour (Colour (0xff2a2217));
    text (g, "VU", { face.getX(), face.getBottom() - 54.0f, face.getWidth(), 22.0f }, F.anton (20.0f), 0.1f, Justification::centred);
    text (g, mode == 0 ? "GAIN REDUCTION" : (mode == 1 ? "OUTPUT" : "OFF"), { face.getX(), face.getBottom() - 28.0f, face.getWidth(), 14.0f },
          F.label (9.5f), 0.25f, Justification::centred);
    const float a = ang (jlimit (-21.0f, 3.4f, needle));
    g.setColour (Colour (0xff111111));
    g.drawLine ({ pivot, pivot.getPointOnCircumference (R + 6.0f, a) }, 1.8f);
}

void VrView::paintPanels (Graphics& g)
{
    auto& F = Fonts::get();
    auto panel = [&] (Rectangle<int> r, const String& title, const String& sub, bool on)
    {
        g.setColour (col::panel);
        g.fillRoundedRectangle (r.toFloat().reduced (0.5f), 12.0f);
        g.setColour (col::panelBd);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 12.0f, 1.2f);
        auto f = F.label (18.0f).withExtraKerningFactor (0.28f);
        g.setColour (on ? col::text : col::dim);
        g.setFont (f);
        const float tw = GlyphArrangement::getStringWidth (f, title);
        g.drawText (title, Rectangle<float> ((float) r.getX() + 26.0f, (float) r.getY() + 22.0f, tw + 10.0f, 24.0f), Justification::centredLeft);
        if (sub.isNotEmpty())
        {
            g.setColour (col::amber.withAlpha (on ? 1.0f : 0.45f));
            text (g, sub, { (float) r.getX() + 26.0f + tw + 16.0f, (float) r.getY() + 25.0f, 260.0f, 18.0f }, F.label (11.5f), 0.18f, Justification::centredLeft);
        }
    };
    const String cabs[] { "70s MONITOR", String (CharPointer_UTF8 ("1\xc3\x97" "12 COMBO")), "RADIO" };
    panel (pSpk, "SPEAKER", cabs[jlimit (0, 2, (int) pv ("cab"))], pv ("spkon") > 0.5f);
    panel (pRoom, "ROOM", {}, pv ("roomon") > 0.5f);
    panel (pMic, "MICS", "PAR", pv ("micon") > 0.5f);
    panel (pPre, "TK46 PREAMP", String (CharPointer_UTF8 ("EF86 \xe2\x86\x92 ECC81")), pv ("preon") > 0.5f);
    panel (pComp, "FET COMP", "TIPO 1176", pv ("compon") > 0.5f);
    panel (pGate, "GATE", "TRAS EL COMP", pv ("gateon") > 0.5f);

    g.setColour (col::dim);
    g.setFont (F.value (12.5f));
    g.drawText (String (CharPointer_UTF8 ("DECAY = medios \xc2\xb7 LO / HI DECAY: \xc3\x97 sobre la sala (1.0 = tal cual)")),
                Rectangle<float> (382.0f, 538.0f, 500.0f, 18.0f), Justification::centredLeft);
    g.setColour (col::dim);
    text (g, "SC HPF", { 714.0f, 808.0f, 60.0f, 34.0f }, F.label (11.0f), 0.22f, Justification::centredLeft);
    text (g, "KEY", { 1080.0f, 808.0f, 40.0f, 34.0f }, F.label (11.0f), 0.22f, Justification::centredLeft);
    // gate lamp: lit while the gate is open
    {
        const Point<float> lp (1300.0f, 825.0f);
        const float lr = 6.0f;
        g.setColour (Colour (0xff2e2e2e));
        g.fillEllipse (lp.x - lr - 3, lp.y - lr - 3, (lr + 3) * 2, (lr + 3) * 2);
        if (gateLamp > 0.02f)
        {
            g.setGradientFill (ColourGradient (Colour (0xff7fd46a).withAlpha (0.45f * gateLamp), lp.x, lp.y, Colour (0x007fd46a), lp.x + lr * 3.5f, lp.y, true));
            g.fillEllipse (lp.x - lr * 3.5f, lp.y - lr * 3.5f, lr * 7.0f, lr * 7.0f);
        }
        g.setColour (Colour (0xff1f2a1c).interpolatedWith (Colour (0xffb8f5a2), gateLamp));
        g.fillEllipse (lp.x - lr, lp.y - lr, lr * 2, lr * 2);
        g.setColour (col::label);
        text (g, "OPEN", { lp.x + 14.0f, lp.y - 8.0f, 60.0f, 16.0f }, F.label (11.0f), 0.22f, Justification::centredLeft);
    }
}

void VrView::resized()
{
    inKnob.setBounds (Rectangle<int> (100, 100).withCentre ({ 322, 66 }).withY (12));
    outKnob.setBounds (Rectangle<int> (100, 100).withCentre ({ 1340, 66 }).withY (12));
    prevBtn.setBounds (378, 32, 28, 42);
    presetBox.setBounds (410, 30, 440, 46);
    nextBtn.setBounds (854, 32, 28, 42);
    advButton.setBounds (908, 32, 140, 41);
    limitToggle.setBounds (1176, 39, 58, 28);
    sizeBtn.setBounds (1408, 44, 18, 18);

    auto big = [] (vrui::Knob& k, int cx, int cy) { k.setBounds (cx - 95, cy - 86, 190, 216); };
    big (character, 842, 302);
    big (decay, 1040, 302);

    meterSeg.setBounds (1212, 290, 3 * 56, vrui::Seg::kCellH);
    mixFader.setBounds (1160, 345, 226, 30);

    auto small = [] (vrui::Knob& k, int cx, int top, int w) { k.setBounds (cx - w / 2, top - 26, w, kSmall + 56); };
    const int K1 = pSpk.getY() + 152, K2 = pPre.getY() + 152;
    small (push, 89, K1, 92); small (spkTone, 183, K1, 92); small (aim, 277, K1, 92);
    int x = 417;
    for (auto* k : { &size, &early, &diffusion, &predelay, &loDecay, &hiDecay }) { small (*k, x, K1, 86); x += 84; }
    x = 974;
    for (auto* k : { &distance, &height, &spread, &width, &closeMic }) { small (*k, x, K1, 94); x += 94; }
    x = 83;
    for (auto* k : { &drive, &tone, &bias, &level }) { small (*k, x, K2, 88); x += 86; }
    x = 468;
    for (auto* k : { &compIn, &compOut, &attack, &release, &knee, &grit, &compMix }) { small (*k, x, K2, 88); x += 86; }
    x = 1105;
    for (auto* k : { &gThresh, &gHold, &gRelease, &gRange }) { small (*k, x, K2, 88); x += 86; }

    cabSeg.setBounds (52, pSpk.getY() + 70, 3 * 88, vrui::Seg::kCellH);
    micSeg.setBounds (936, pMic.getY() + 70, 4 * 112, vrui::Seg::kCellH);
    monoSeg.setBounds (1206, pMic.getY() + 17, 2 * 58, vrui::Seg::kCellH);
    inputSeg.setBounds (50, pPre.getY() + 70, 2 * 64, vrui::Seg::kCellH);
    orderSeg.setBounds (190, pPre.getY() + 70, 2 * 98, vrui::Seg::kCellH);
    ratio.setBounds (438, pComp.getY() + 68, 5 * vrui::RatioKeys::kKeyW + 4 * vrui::RatioKeys::kGap, 38);
    hpfSeg.setBounds (pComp.getRight() - 26 - 5 * 48, pComp.getY() + 70, 5 * 48, vrui::Seg::kCellH);
    posSeg.setBounds (pComp.getRight() - 84 - 14 - 2 * 76, pComp.getY() + 17, 2 * 76, vrui::Seg::kCellH);
    keySeg.setBounds (1124, pGate.getY() + 70, 2 * 70, vrui::Seg::kCellH);

    for (auto [t, r] : { std::pair<vrui::Toggle*, Rectangle<int>> { &spkToggle, pSpk }, { &roomToggle, pRoom }, { &micToggle, pMic }, { &preToggle, pPre },
                         { &compToggle, pComp }, { &gateToggle, pGate } })
        t->setBounds (r.getRight() - 84, r.getY() + 20, 58, 28);

    advPanel.setBounds (0, kH, kW, kDrawer);
}

// =================================================================== window (scaled view)
VrEditor::VrEditor (VrProcessor& p) : AudioProcessorEditor (&p), proc (p), view (p)
{
    addAndMakeVisible (view);
    view.currentScale = [this] { return scale(); };
    view.onScaleRequest = [this] (float s) { applyScale (s); };
    view.onLayoutChange = [this]
    {
        if (getWidth() <= 0) return;
        updateLimits();
        float sc = scale();
        // opening the drawer: shrink if the taller window would run off the screen
        if (auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
            sc = jmin (sc, ((float) d->userArea.getHeight() - 60.0f) / (float) view.getHeight());
        applyScale (sc);
    };

    // first time: as big as fits the screen (a 1440 x 900 laptop gets ~80 %), then what the user left
    float s = (float) proc.apvts.state.getProperty ("uiScale", -1.0f);
    if (s <= 0.0f)
    {
        s = 1.0f;
        if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
            s = jmin (1.0f, ((float) d->userArea.getHeight() - 90.0f) / (float) VrView::kH,
                            ((float) d->userArea.getWidth() - 40.0f) / (float) VrView::kW);
    }
    setResizable (true, true);
    updateLimits();
    applyScale (jlimit (0.4f, 1.6f, s));
}

void VrEditor::updateLimits()
{
    const int h = view.getHeight() > 0 ? view.getHeight() : VrView::kH;
    setResizeLimits ((int) (VrView::kW * 0.4f), (int) (h * 0.4f), (int) (VrView::kW * 1.6f), (int) (h * 1.6f));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) VrView::kW / (double) h);
}

void VrEditor::applyScale (float s)
{
    s = jlimit (0.4f, 1.6f, s);
    const int h = view.getHeight() > 0 ? view.getHeight() : VrView::kH;
    setSize (roundToInt (VrView::kW * s), roundToInt ((float) h * s));
    resized();
}

void VrEditor::resized()
{
    const float s = scale();
    view.setTransform (AffineTransform::scale (s));
    view.setTopLeftPosition (0, 0);
    if (s > 0.0f) proc.apvts.state.setProperty ("uiScale", s, nullptr);
}
