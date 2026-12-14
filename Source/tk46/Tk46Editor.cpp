#include "Tk46Editor.h"
#include "Tk46Data.h"

using namespace juce;

namespace tk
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
    stage = ImageCache::getFromMemory (Tk46Data::stage_jpg, Tk46Data::stage_jpgSize);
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

void tkText (Graphics& g, const String& t, Rectangle<float> r, const Font& f, float tracking, Justification j)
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
    tkText (g, arrow ? (b.getButtonText() == "<" ? String (CharPointer_UTF8 ("\xe2\x80\xb9")) : String (CharPointer_UTF8 ("\xe2\x80\xba"))) : b.getButtonText(),
                 b.getLocalBounds().toFloat(), arrow ? Fonts::get().value (24.0f) : Fonts::get().label (13.0f), arrow ? 0.0f : 0.22f, Justification::centred);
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
    bind (id);
}

void Knob::bind (const String& id)
{
    att.reset();
    param = apvts.getParameter (id);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (apvts, id, slider);
    if (param != nullptr)
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    repaint();
}

void Knob::resized()
{
    // big: 0-10 ring around a knob of `size`, caption below; small: name above, value below
    if (big) knobCentre = { getWidth() / 2, 86 };
    else knobCentre = { getWidth() / 2, 26 + size / 2 };
    slider.setBounds (Rectangle<int> (size, size).withCentre (knobCentre));
}

void Knob::paint (Graphics& g)
{
    auto& F = Fonts::get();
    const auto c = knobCentre.toFloat();
    const String v = valueText ? valueText() : (param != nullptr ? param->getCurrentValueAsText() : String());
    if (big && Art::get().stage.isValid())   // scale and name are printed on the rendered plate
    {
        g.setColour (col::dim);
        g.setFont (F.value (14.0f));
        g.drawText (v, Rectangle<float> (0.0f, c.y + size * 0.5f + 22.0f, (float) getWidth(), 18.0f), Justification::centred);
    }
    else if (big)
    {
        g.setColour (col::label);
        g.setFont (F.value (12.5f));
        const float a0 = MathConstants<float>::pi * 1.25f, a1 = MathConstants<float>::pi * 2.75f;
        for (int i = 0; i <= 10; ++i)
        {
            const auto p = c.getPointOnCircumference ((float) size * 0.44f / 0.5f * 0.5f + 0.0f, a0 + (float) i / 10.0f * (a1 - a0));
            g.drawText (String (i), Rectangle<float> (24.0f, 16.0f).withCentre (p), Justification::centred);
        }
        g.setColour (col::text);
        tkText (g, name, { 0.0f, c.y + size * 0.5f + 0.0f, (float) getWidth(), 22.0f }, F.label (17.0f), 0.12f, Justification::centred);
        g.setColour (col::dim);
        g.setFont (F.value (14.0f));
        g.drawText (v, Rectangle<float> (0.0f, c.y + size * 0.5f + 22.0f, (float) getWidth(), 18.0f), Justification::centred);
    }
    else
    {
        g.setColour (col::label);
        tkText (g, name, { 0.0f, 0.0f, (float) getWidth(), 16.0f }, F.label (12.5f), 0.22f, Justification::centred);
        g.setColour (col::text);
        g.setFont (F.value (15.0f));
        g.drawText (v, Rectangle<float> (0.0f, c.y + size * 0.5f + 6.0f, (float) getWidth(), 18.0f), Justification::centred);
    }
}

// =================================================================== segmented
Seg::Seg (AudioProcessorValueTreeState& s, const String& id, StringArray l, const String& cap, int w)
    : labels (std::move (l)), caption (cap), cellW (w),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void Seg::paint (Graphics& g)
{
    auto& F = Fonts::get();
    if (caption.isNotEmpty())
    {
        g.setColour (col::dim);
        tkText (g, caption, { 0.0f, 0.0f, (float) getWidth(), 14.0f }, F.label (11.5f), 0.22f, Justification::centredLeft);
    }
    const float y = (float) kCapH, h = (float) kCellH;
    auto r = Rectangle<float> (0.5f, y + 0.5f, (float) (cellW * labels.size()) - 1.0f, h - 1.0f);
    g.setColour (col::segBg);
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (col::segBd);
    g.drawRoundedRectangle (r, 7.0f, 1.0f);
    const float fh = cellW < 60 ? 12.0f : 13.5f;
    for (int i = 0; i < labels.size(); ++i)
    {
        auto cell = Rectangle<float> ((float) (i * cellW), y, (float) cellW, h);
        if (i == selected)
        {
            g.setColour (col::blue);
            g.fillRoundedRectangle (cell.reduced (3.0f), 5.0f);
        }
        else if (i > 0 && i != selected + 1)
        {
            g.setColour (col::segBd);
            g.drawLine (cell.getX(), y + 8.0f, cell.getX(), y + h - 8.0f, 1.0f);
        }
        g.setColour (i == selected ? Colour (0xff0b1420) : col::label);
        tkText (g, labels[i], cell, F.label (fh), 0.06f, Justification::centred);
    }
}

void Seg::mouseDown (const MouseEvent& e)
{
    if (e.y < kCapH) return;
    const int i = jlimit (0, labels.size() - 1, e.x / cellW);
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
} // namespace tk

// =================================================================== editor
namespace
{
    using tk::col::amber;
    const Rectangle<int> plate (26, 124, 1388, 316);
    const Rectangle<int> curveScr (52, 148, 214, 268), echoScr (1174, 148, 214, 268);
    const Rectangle<int> pPre (26, 470, 334, 252), pTape (376, 470, 334, 252), pEcho (730, 470, 684, 252);
    constexpr int K1 = 344, K2 = 494, K3 = 946, K4 = 1096, KY = 264, D1 = 578, D2 = 862;
    constexpr int brandX = (D1 + D2) / 2;
    const Point<float> ledPos ((float) brandX, 352.0f);

    juce::Image makeTolexTk (int w, int h)
    {
        Image img (Image::RGB, w, h, false);
        Random rnd (1234);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                int v = 25 + rnd.nextInt (9) - 4;
                if (rnd.nextFloat() < 0.18f) v -= 9;
                if (rnd.nextFloat() < 0.06f) v += 10;
                img.setPixelAt (x, y, Colour::greyLevel ((float) jlimit (0, 255, v) / 255.0f));
            }
        return img;
    }
}

Tk46Editor::Tk46Editor (Tk46Processor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT", false, 48), outKnob (p.apvts, "output", "OUTPUT", false, 48),
      drive (p.apvts, "drive", "DRIVE", true, 150), tone (p.apvts, "tone", "TONE", true, 150),
      time (p.apvts, "echodiv", "TIME", true, 150), feedback (p.apvts, "feedback", "FEEDBACK", true, 150),
      boost (p.apvts, "boost", "BOOST", false, 60), bias (p.apvts, "bias", "BIAS", false, 60), level (p.apvts, "level", "LEVEL", false, 60),
      tapeBias (p.apvts, "tapebias", "BIAS", false, 54), wow (p.apvts, "wow", "WOW", false, 54), flutter (p.apvts, "flutter", "FLUTTER", false, 54), hiss (p.apvts, "hiss", "HISS", false, 54),
      spread (p.apvts, "spread", "SPREAD", false, 58), wear (p.apvts, "wear", "WEAR", false, 58), echoLow (p.apvts, "echolow", "LOW CUT", false, 58),
      echoHigh (p.apvts, "echohigh", "HIGH CUT", false, 58), mix (p.apvts, "echomix", "MIX", false, 58),
      inputSeg (p.apvts, "preinput", { "MIC", "RADIO" }, "INPUT", 72),
      speedSeg (p.apvts, "speed", { String (CharPointer_UTF8 ("4\xc2\xbe")), String (CharPointer_UTF8 ("9\xc2\xbd")), "19" }, "SPEED  cm/s", 50),
      headSeg (p.apvts, "head", { "REPRO", "SYNC" }, "HEAD", 64),
      divSeg (p.apvts, "echodiv", { "1/1", "1/2", "1/4", String (CharPointer_UTF8 ("1/8\xc2\xb7")), "1/8", "1/8T", "1/16" }, "DIVISION", 46),
      modeSeg (p.apvts, "echomode", { "SYNC", "MS" }, "MODE", 56),
      outSeg (p.apvts, "echoout", { "MONO", "STEREO", "PING" }, "OUTPUT", 56),
      preToggle (p.apvts, "preon"), tapeToggle (p.apvts, "tapeon"), echoToggle (p.apvts, "echoon"), limitToggle (p.apvts, "limiton"),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    tolex = makeTolexTk (192, 192);

    for (auto* k : { &inKnob, &outKnob, &drive, &tone, &time, &feedback, &boost, &bias, &level, &tapeBias, &wow, &flutter, &hiss,
                     &spread, &wear, &echoLow, &echoHigh, &mix })
        addAndMakeVisible (k);
    for (auto* k : { &bias, &tapeBias, &spread, &level }) k->slider.getProperties().set ("bipolar", true);
    tone.setValueText ([this]
    {
        const float d = (float) decade::Tk46Tone::tiltDb (pv ("tone") / 10.0);
        return (d > 0.05f ? "+" : "") + String (d, 1) + " dB";
    });
    drive.setValueText ([this] { return String (pv ("drive"), 1); });
    time.setValueText ([this]
    {
        if (pv ("echomode") < 0.5f) return Tk46Processor::divisionNames()[(int) pv ("echodiv")];
        return String (roundToInt (pv ("echoms"))) + " ms";
    });
    for (auto* s : { &inputSeg, &speedSeg, &headSeg, &divSeg, &modeSeg, &outSeg }) addAndMakeVisible (s);
    for (auto* t : { &preToggle, &tapeToggle, &echoToggle, &limitToggle }) addAndMakeVisible (t);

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
    sizeBtn.getScale = [this] { return (float) proc.apvts.state.getProperty ("uiScale", 1.0f); };
    sizeBtn.setScale = [this] (float sc) { proc.apvts.state.setProperty ("uiScale", sc, nullptr); setScaleFactor (sc); };

    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    setScaleFactor ((float) proc.apvts.state.getProperty ("uiScale", 1.0f));
    startTimerHz (30);
}

Tk46Editor::~Tk46Editor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Tk46Editor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kH + kDrawer : kH);
}

void Tk46Editor::refreshPresetBox() { presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification); }

void Tk46Editor::timerCallback()
{
    const int mode = (int) pv ("echomode");
    if (mode != lastMode)
    {
        lastMode = mode;
        time.bind (mode == 0 ? "echodiv" : "echoms");
        divSeg.setAlpha (mode == 0 ? 1.0f : 0.4f);
    }
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    recLv = jmax (proc.recLevel.load(), recLv * 0.85f);
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) refreshPresetBox();
    for (auto* k : { &drive, &tone, &time, &feedback }) k->repaint();
    repaint (curveScr); repaint (echoScr);
    repaint (Rectangle<int> (brandX - 50, 320, 100, 80));
    for (auto* c : { &pPre, &pTape, &pEcho }) repaint (*c);
}

// ------------------------------------------------------------------- painting
void Tk46Editor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff141518));
    const auto& stage = tk::Art::get().stage;
    if (stage.isValid())   // tolex band, plate and the three lower panels, rendered in Blender at 2x
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (stage, 0, 104, kW, kH - 104, 0, 0, stage.getWidth(), stage.getHeight());
    }
    else
    {
        g.setTiledImageFill (tolex, 0, 0, 1.0f);
        g.fillRect (0, 104, kW, 346);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRect (0, 104, kW, 2);
    }
    paintTopBar (g);
    paintPlate (g);
    paintPanels (g);
}

void Tk46Editor::paintTopBar (Graphics& g)
{
    using namespace tk;
    g.setColour (col::bar);
    g.fillRect (0, 0, kW, 104);
    g.setColour (col::barLine);
    g.fillRect (0, 103, kW, 1);
    drawWordmark (g, Fonts::get().anton (80.0f), "ZURR4", { 42.0f, 26.0f, 212.0f, 56.0f }, 0.0f);
    g.setColour (Colour (0xff2c2f35));
    for (int x : { 262, 1080, 1268 }) g.fillRoundedRectangle ((float) x, 26.0f, 4.0f, 54.0f, 2.0f);
    g.setColour (col::label);
    tkText (g, "LIMIT", { 1108.0f, 40.0f, 60.0f, 24.0f }, Fonts::get().label (12.5f), 0.22f, Justification::centredLeft);
}

void Tk46Editor::paintPlate (Graphics& g)
{
    using namespace tk;
    auto& F = Fonts::get();
    auto pr = plate.toFloat();
    const bool preOn = pv ("preon") > 0.5f, echoOn = pv ("echoon") > 0.5f;
    if (Art::get().stage.isValid())
    {
        // printed headers dim with their section, as in the vector plate
        g.setColour (Colour (0xff141414).withAlpha (0.65f));
        if (! preOn) { g.fillRect ((float) K1, 156.0f, (float) (K2 - K1), 16.0f); g.fillRect ((float) (K1 - 72), 409.0f, (float) (K2 - K1 + 144), 4.0f); }
        if (! echoOn) { g.fillRect ((float) K3, 156.0f, (float) (K4 - K3), 16.0f); g.fillRect ((float) (K3 - 72), 409.0f, (float) (K4 - K3 + 144), 4.0f); }
        if (echoOn && proc.synced.load())
        {
            const float lr = 11.0f;
            g.setGradientFill (ColourGradient (amber.withAlpha (0.45f), ledPos.x, ledPos.y, amber.withAlpha (0.0f), ledPos.x + lr * 3.2f, ledPos.y, true));
            g.fillEllipse (ledPos.x - lr * 3.2f, ledPos.y - lr * 3.2f, lr * 6.4f, lr * 6.4f);
            g.setGradientFill (ColourGradient (Colour (0xffffe0a6), ledPos.x - lr * 0.3f, ledPos.y - lr * 0.3f, Colour (0xffb9761d), ledPos.x + lr, ledPos.y + lr, true));
            g.fillEllipse (ledPos.x - lr, ledPos.y - lr, lr * 2, lr * 2);
        }
        paintCurveScreen (g, curveScr.toFloat());
        paintEchoScreen (g, echoScr.toFloat());
        return;
    }
    DropShadow (Colours::black.withAlpha (0.8f), 24, { 0, 6 }).drawForRectangle (g, plate);
    g.setGradientFill (ColourGradient (Colour (0xff1d1d1d), 0, pr.getY(), Colour (0xff141414), 0, pr.getBottom(), false));
    g.fillRoundedRectangle (pr, 12.0f);
    g.setColour (col::plateBd);
    g.drawRoundedRectangle (pr.reduced (1.5f), 12.0f, 3.0f);

    g.setColour (amber.withAlpha (preOn ? 1.0f : 0.35f));
    tkText (g, "PREAMP", { (float) K1, 156.0f, (float) (K2 - K1), 16.0f }, F.label (12.5f), 0.45f, Justification::centred);
    g.fillRect ((float) (K1 - 72), 410.0f, (float) (K2 - K1 + 144), 2.0f);
    g.setColour (amber.withAlpha (echoOn ? 1.0f : 0.35f));
    tkText (g, "ECHO", { (float) K3, 156.0f, (float) (K4 - K3), 16.0f }, F.label (12.5f), 0.45f, Justification::centred);
    g.fillRect ((float) (K3 - 72), 410.0f, (float) (K4 - K3 + 144), 2.0f);
    g.setColour (Colour (0xff34363b));
    g.fillRect ((float) D1, 152.0f, 1.0f, 260.0f);
    g.fillRect ((float) D2, 152.0f, 1.0f, 260.0f);

    // brand
    drawWordmark (g, F.anton (96.0f), "TK4G", { (float) brandX - 112.0f, 186.0f, 224.0f, 72.0f }, 0.12f);
    g.setColour (amber);
    tkText (g, "TAPE PREAMP", { (float) D1, 274.0f, (float) (D2 - D1), 16.0f }, F.label (12.5f), 0.45f, Justification::centred);
    tkText (g, "& ECHO", { (float) D1, 294.0f, (float) (D2 - D1), 16.0f }, F.label (12.5f), 0.45f, Justification::centred);

    // SYNC lamp: lit while the echo follows the host tempo
    const bool lit = echoOn && proc.synced.load();
    const float lr = 11.0f;
    g.setColour (Colour (0xff2e2e2e));
    g.fillEllipse (ledPos.x - lr - 4, ledPos.y - lr - 4, (lr + 4) * 2, (lr + 4) * 2);
    g.setColour (Colour (0xff0c0c0c));
    g.drawEllipse (ledPos.x - lr - 4, ledPos.y - lr - 4, (lr + 4) * 2, (lr + 4) * 2, 1.2f);
    if (lit)
    {
        g.setGradientFill (ColourGradient (amber.withAlpha (0.45f), ledPos.x, ledPos.y, amber.withAlpha (0.0f), ledPos.x + lr * 3.2f, ledPos.y, true));
        g.fillEllipse (ledPos.x - lr * 3.2f, ledPos.y - lr * 3.2f, lr * 6.4f, lr * 6.4f);
    }
    g.setGradientFill (ColourGradient (lit ? Colour (0xffffe0a6) : Colour (0xff3a2b14), ledPos.x - lr * 0.3f, ledPos.y - lr * 0.3f,
                                       lit ? Colour (0xffb9761d) : Colour (0xff1c140a), ledPos.x + lr, ledPos.y + lr, true));
    g.fillEllipse (ledPos.x - lr, ledPos.y - lr, lr * 2, lr * 2);
    g.setColour (col::label);
    tkText (g, "SYNC", { ledPos.x - 40.0f, ledPos.y + 22.0f, 80.0f, 16.0f }, F.value (12.0f), 0.12f, Justification::centred);

    paintCurveScreen (g, curveScr.toFloat());
    paintEchoScreen (g, echoScr.toFloat());
}

void Tk46Editor::paintCurveScreen (Graphics& g, Rectangle<float> b)
{
    using namespace tk;
    auto& F = Fonts::get();
    const bool preOn = pv ("preon") > 0.5f, tapeOn = pv ("tapeon") > 0.5f;
    g.setColour (col::screen);
    g.fillRoundedRectangle (b, 4.0f);
    const float L = b.getX() + 16, R = b.getRight() - 16, T = b.getY() + 52, B = b.getBottom() - 30;
    g.setColour (col::grid);
    for (int i = 0; i <= 4; ++i)
    {
        const float x = L + i * (R - L) / 4, y = T + i * (B - T) / 4;
        g.drawLine (x, T, x, B, 1.0f);
        g.drawLine (L, y, R, y, 1.0f);
    }
    {
        Path d; d.startNewSubPath (L, B); d.lineTo (R, T);
        Path dashed; const float dl[] { 3.0f, 4.0f };
        PathStrokeType (1.0f).createDashedStroke (dashed, d, dl, 2);
        g.setColour (col::gridHi);
        g.fillPath (dashed);
    }
    // transfer curve of the record amp + tape at the current settings (drawn, not measured):
    // softer with DRIVE, BOOST and a hot BIAS; lopsided as the bias moves off centre
    const double drive = pv ("drive") / 10.0, boostDb = pv ("boost"), biasV = pv ("bias");
    const double k = preOn ? 0.5 + 2.2 * drive + boostDb / 9.0 + 0.8 * (biasV - 0.5) + (tapeOn ? 0.3 : 0.0) : (tapeOn ? 0.6 : 0.02);
    const double asym = preOn ? 0.10 + 0.25 * (biasV - 0.5) : 0.0;
    auto f = [&] (double u)
    {
        auto s = [&] (double v) { return std::tanh (k * v + asym) - std::tanh (asym); };
        const double n = u >= 0.0 ? s (1.0) : -s (-1.0);
        return s (u) / std::abs (n);
    };
    const float cx = 0.5f * (L + R), cy = 0.5f * (T + B), hw = 0.5f * (R - L), hh = 0.5f * (B - T);
    Path curve;
    for (int i = 0; i <= 120; ++i)
    {
        const double u = i / 60.0 - 1.0;
        const Point<float> p (cx + (float) u * hw, cy - (float) f (u) * hh);
        if (i == 0) curve.startNewSubPath (p); else curve.lineTo (p);
    }
    g.setColour (col::blue.withAlpha (preOn || tapeOn ? 1.0f : 0.35f));
    g.strokePath (curve, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
    // the dot rides on the curve with the input peak (0 dBFS = right edge)
    const double u0 = jlimit (0.0, 1.0, (double) recLv);
    const Point<float> dot (cx + (float) u0 * hw, cy - (float) f (u0) * hh);
    g.setColour (Colour (0xffcfe6ff));
    g.fillEllipse (Rectangle<float> (10.0f, 10.0f).withCentre (dot));
    g.setColour (col::blue);
    g.drawEllipse (Rectangle<float> (10.0f, 10.0f).withCentre (dot), 2.0f);

    auto tag = Rectangle<float> (b.getX() + 14, b.getY() + 12, b.getWidth() - 28, 24);
    g.setColour (amber);
    g.fillRoundedRectangle (tag, 5.0f);
    g.setColour (Colour (0xff1a1206));
    const String t = preOn ? (tapeOn ? String (CharPointer_UTF8 ("EF86 \xc2\xb7 ECC81 \xc2\xb7 TAPE")) : String (CharPointer_UTF8 ("EF86 \xc2\xb7 ECC81")))
                           : (tapeOn ? String ("TAPE ONLY") : String ("BYPASS"));
    tkText (g, t, tag, F.label (12.5f), 0.08f, Justification::centred);
    g.setColour (col::dim);
    g.setFont (F.value (11.5f));
    g.drawText ("IN", Rectangle<float> (L, B + 8, 40, 14), Justification::centredLeft);
    const float pk = Decibels::gainToDecibels (inLv, -60.0f);
    g.drawText (inLv > 0.001f ? "PEAK " + String (roundToInt (pk)) + " dB" : String ("PEAK -inf"), Rectangle<float> (R - 120, B + 8, 120, 14), Justification::centredRight);
    g.setColour (Colour (0xff34363b));
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
}

void Tk46Editor::paintEchoScreen (Graphics& g, Rectangle<float> b)
{
    using namespace tk;
    auto& F = Fonts::get();
    const bool on = pv ("echoon") > 0.5f, sync = pv ("echomode") < 0.5f;
    const float alpha = on ? 1.0f : 0.4f;
    g.setColour (col::screen);
    g.fillRoundedRectangle (b, 4.0f);
    const float L = b.getX() + 14, R = b.getRight() - 14, T = b.getY() + 52, B = b.getBottom() - 30;
    const double ms = proc.echoMs.load();
    const double bpm = proc.hostBpm.load() > 1.0f ? proc.hostBpm.load() : 120.0;
    const double beatMs = 60000.0 / bpm;
    // window: four beats, or longer when the repeats are slow
    const double winMs = jmax (4.0 * beatMs, ms * 4.5);
    const int beats = (int) std::ceil (winMs / beatMs - 1e-6);
    const int every = beats > 16 ? 4 : 1;
    if (beats <= 8)   // eighths in between when there is room
        for (int i = 0; i < beats; ++i)
        {
            const float x = L + (float) ((i + 0.5) * beatMs / winMs) * (R - L);
            if (x > R) break;
            g.setColour (col::grid.withAlpha (0.6f));
            g.drawLine (x, T - 6, x, B, 1.0f);
        }
    for (int i = 0; i <= beats; i += every)
    {
        const float x = L + (float) (i * beatMs / winMs) * (R - L);
        if (x > R + 0.5f) break;
        g.setColour (i % 4 == 0 ? col::gridHi : col::grid);
        g.drawLine (x, T - 6, x, B, 1.0f);
        if (i % 4 == 0 && x < R - 60)
        {
            g.setColour (col::dim);
            g.setFont (F.value (11.5f));
            g.drawText (String (i / 4 + 1), Rectangle<float> (x + 3, B + 8, 30, 14), Justification::centredLeft);
        }
    }
    auto ydb = [&] (double db) { return T + (float) (-db / 36.0) * (B - T); };
    g.setColour (col::grid);
    for (int db : { 0, -12, -24, -36 }) g.drawLine (L, ydb (db), R, ydb (db), 1.0f);

    // repeats: feedback per pass, a little extra loss from the loop filters and wear
    const double fb = jmax (0.001f, pv ("feedback")), wearV = pv ("wear");
    const double lossDb = 0.6 + 2.0 * wearV + 0.0015 * pv ("echolow") + 4000.0 / jmax (1000.0f, pv ("echohigh"));
    std::vector<Point<float>> pts;
    for (int n = 0; ; ++n)
    {
        const double t = n * ms;
        if (t > winMs) break;
        const double db = n == 0 ? 0.0 : jmax (-36.0, 20.0 * std::log10 (fb) * (n - 1) - 6.0 - lossDb * (n - 1));
        if (db <= -35.9) break;
        pts.push_back ({ L + (float) (t / winMs) * (R - L), ydb (db) });
        if (n > 64) break;
    }
    if (pts.size() > 1)
    {
        Path area; area.startNewSubPath (pts[0].x, B);
        for (auto& p : pts) area.lineTo (p);
        area.lineTo (pts.back().x, B); area.closeSubPath();
        g.setColour (col::blue.withAlpha (0.07f * alpha));
        g.fillPath (area);
        Path line; line.startNewSubPath (pts[0]);
        for (size_t i = 1; i < pts.size(); ++i) line.lineTo (pts[i]);
        Path dashed; const float dl[] { 3.0f, 4.0f };
        PathStrokeType (1.3f).createDashedStroke (dashed, line, dl, 2);
        g.setColour (amber.withAlpha (alpha));
        g.fillPath (dashed);
    }
    for (size_t n = 0; n < pts.size(); ++n)
    {
        const float w = jmin (4.0f + (float) n, 9.0f);
        g.setColour ((n == 0 ? Colour (0xffe6e8ec).withAlpha (0.7f) : col::blue.withAlpha (jmax (0.35f, 0.95f - 0.08f * (float) n))).withMultipliedAlpha (alpha));
        g.fillRoundedRectangle (pts[n].x - w * 0.5f, pts[n].y, w, B - pts[n].y, 1.5f);
        if (n > 0) { g.setColour (Colour (0xffcfe6ff).withAlpha (alpha)); g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre (pts[n])); }
    }

    auto tag = Rectangle<float> (b.getX() + 14, b.getY() + 12, b.getWidth() - 28, 24);
    g.setColour (amber.withAlpha (alpha));
    g.fillRoundedRectangle (tag, 5.0f);
    g.setColour (Colour (0xff1a1206));
    String t = String (roundToInt (ms)) + " ms";
    if (sync) t = Tk46Processor::divisionNames()[(int) pv ("echodiv")].toUpperCase() + String (CharPointer_UTF8 (" \xc2\xb7 ")) + t;
    tkText (g, t, tag, F.label (12.5f), 0.08f, Justification::centred);
    g.setColour (col::dim);
    g.setFont (F.value (11.5f));
    const String right = ! sync ? String ("FREE") : (proc.hostBpm.load() > 1.0f ? String (roundToInt (bpm)) + " BPM" : String ("120 BPM (NO HOST)"));
    g.drawText (right, Rectangle<float> (R - 130, B + 8, 130, 14), Justification::centredRight);
    g.setColour (Colour (0xff34363b));
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
}

void Tk46Editor::paintPanels (Graphics& g)
{
    using namespace tk;
    auto& F = Fonts::get();
    auto panel = [&] (Rectangle<int> r, const String& title, bool on)
    {
        if (! Art::get().stage.isValid())
        {
            g.setColour (col::panel);
            g.fillRoundedRectangle (r.toFloat().reduced (0.5f), 12.0f);
            g.setColour (col::panelBd);
            g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 12.0f, 1.2f);
        }
        g.setColour (on ? col::text : col::dim);
        tkText (g, title, { (float) r.getX() + 26.0f, (float) r.getY() + 22.0f, 220.0f, 24.0f }, F.label (18.0f), 0.28f, Justification::centredLeft);
    };
    panel (pPre, "PREAMP", pv ("preon") > 0.5f);
    panel (pTape, "TAPE", pv ("tapeon") > 0.5f);
    panel (pEcho, "ECHO", pv ("echoon") > 0.5f);
    g.setColour (col::dim);
    g.setFont (F.value (13.0f));
    g.drawText (pv ("preinput") < 0.5f ? "MIC = EF86 full gain" : "RADIO = line, -16 dB", Rectangle<float> (208.0f, 560.0f, 150.0f, 18.0f), Justification::centredLeft);
}

void Tk46Editor::resized()
{
    inKnob.setBounds (Rectangle<int> (100, 100).withCentre ({ 322, 66 }).withY (12));
    outKnob.setBounds (Rectangle<int> (100, 100).withCentre ({ 1340, 66 }).withY (12));
    prevBtn.setBounds (378, 32, 28, 42);
    presetBox.setBounds (410, 30, 440, 46);
    nextBtn.setBounds (854, 32, 28, 42);
    advButton.setBounds (908, 32, 140, 41);
    limitToggle.setBounds (1176, 39, 58, 28);
    sizeBtn.setBounds (1408, 44, 18, 18);

    auto big = [] (tk::Knob& k, int cx) { k.setBounds (cx - 85, KY - 86, 170, 216); };
    big (drive, K1); big (tone, K2); big (time, K3); big (feedback, K4);

    auto small = [] (tk::Knob& k, int cx, int size) { const int w = size + 40; k.setBounds (cx - w / 2, 654 - size / 2 - 26, w, size + 52); };
    small (boost, 98, 60); small (bias, 193, 60); small (level, 288, 60);
    small (tapeBias, 432, 54); small (wow, 507, 54); small (flutter, 582, 54); small (hiss, 657, 54);
    small (spread, 820, 58); small (wear, 950, 58); small (echoLow, 1080, 58); small (echoHigh, 1210, 58); small (mix, 1340, 58);

    auto seg = [] (tk::Seg& s, int x, int cells, int w) { s.setBounds (x, 550 - tk::Seg::kCapH, cells * w, tk::Seg::kCapH + tk::Seg::kCellH); };
    seg (inputSeg, 52, 2, 72);
    seg (speedSeg, 402, 3, 50); seg (headSeg, 568, 2, 64);
    seg (divSeg, 756, 7, 46); seg (modeSeg, 1094, 2, 56); seg (outSeg, 1222, 3, 56);

    preToggle.setBounds (pPre.getRight() - 84, pPre.getY() + 20, 58, 28);
    tapeToggle.setBounds (pTape.getRight() - 84, pTape.getY() + 20, 58, 28);
    echoToggle.setBounds (pEcho.getRight() - 84, pEcho.getY() + 20, 58, 28);

    advPanel.setBounds (0, kH, kW, kDrawer);
}
