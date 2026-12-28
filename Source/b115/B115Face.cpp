#include "B115Face.h"
#include "B115Img.h"

using namespace juce;

namespace
{
    const Colour ink      (0xff111214);
    const Colour inkSoft  (0xff3b3d41);

    Image loadRes (const char* name)
    {
        int size = 0;
        if (auto* data = B115Img::getNamedResource (name, size))
            return ImageFileFormat::loadFrom (data, (size_t) size);
        return Image();
    }

    // the parts were rendered on their own: fade their borders into the panel. inner / outer = radii (2x px) for a round
    // fade around each frame's centre, or a square fade of `outer` px from the edges when inner < 0
    Image feather (Image im, int fh, float inner, float outer)
    {
        if (im.isNull()) return im;
        Image out (Image::ARGB, im.getWidth(), im.getHeight(), true);
        Image::BitmapData src (im, Image::BitmapData::readOnly), dst (out, Image::BitmapData::writeOnly);
        const int w = im.getWidth();
        for (int y = 0; y < im.getHeight(); ++y)
        {
            const int fy = y % fh;
            for (int x = 0; x < w; ++x)
            {
                float a;
                if (inner >= 0.0f)
                {
                    const float d = std::hypot ((float) x + 0.5f - (float) w * 0.5f, (float) fy + 0.5f - (float) fh * 0.5f);
                    a = jlimit (0.0f, 1.0f, (outer - d) / (outer - inner));
                }
                else
                {
                    const int d = jmin (jmin (fy, fh - 1 - fy), jmin (x, w - 1 - x));
                    a = jlimit (0.0f, 1.0f, (float) d / outer);
                }
                dst.setPixelColour (x, y, src.getPixelColour (x, y).withMultipliedAlpha (a * a * (3.0f - 2.0f * a)));
            }
        }
        return out;
    }

    const char* kKnobLabels[b115kit::kNumKnobs] { "GAIN", "BASS", "LOW MID", "HIGH MID", "TREBLE", "VOLUME" };
    const char* kFreqs[b115kit::kNumKnobs] { "", "60 HZ", "400 HZ", "1.5 KHZ", "10 KHZ", "" };
    const char* kKnobTips[b115kit::kNumKnobs] {
        "Gain: 1M log pot between the input valve and the driver valve",
        "Bass: four-band active EQ, about +4 / -13 dB around 60 Hz",
        "Low Mid: about +4 / -11 dB around 400 Hz",
        "High Mid: about +5 / -11 dB around 1.5 kHz",
        "Treble: about +6 / -17 dB shelf from 3 kHz up",
        "Volume: 500k log pot into the output valve (turn it up to make that valve growl)" };
}

// ============================================================ B115Knob
B115Knob::B115Knob (AudioProcessorValueTreeState& s, const String& id, const String& l, bool eqScale)
    : label (l), eq (eqScale), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.addMouseListener (this, false);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
B115Knob::~B115Knob() { slider.setLookAndFeel (nullptr); }

void B115Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (eq ? 30 : 10);
    slider.setBounds (r.removeFromTop (knobDiameter + 24).withSizeKeepingCentre (knobDiameter + 24, knobDiameter + 24));
}

void B115Knob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const auto k = slider.getBounds().toFloat();
    if (Lnf::strip().isValid())
    {
        // scale, frequency and name are printed on the rendered panel: only the value while it is touched
        if (hover || slider.isMouseButtonDown())
        {
            auto lab = getLocalBounds().toFloat().withTop (k.getBottom() - 2.0f);
            g.setColour (inkSoft);
            g.setFont (F.interMed (11.5f));
            g.drawText (String (slider.getValue(), 1), lab.withTrimmedTop (26.0f).withHeight (14.0f), Justification::centredTop, false);
        }
        return;
    }
    const auto c = k.getCentre();
    const float a0 = MathConstants<float>::pi * 1.25f, a1 = MathConstants<float>::pi * 2.75f;
    const float rTick = knobDiameter * 0.5f + 5.0f;

    if (eq)
    {
        // printed boost / cut scale, as round the MIDRANGE knob of the original
        g.setColour (ink);
        for (int i = 0; i <= 10; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / 10.0f;
            const float len = (i == 0 || i == 5 || i == 10) ? 7.0f : 4.0f;
            g.drawLine (Line<float> (c.getPointOnCircumference (rTick, a), c.getPointOnCircumference (rTick + len, a)), i == 5 ? 2.0f : 1.3f);
        }
        g.setFont (F.interBold (12.0f));
        auto put = [&] (const String& s, float a, float dr)
        {
            auto p = c.getPointOnCircumference (rTick + dr, a);
            g.drawText (s, Rectangle<float> (30, 14).withCentre (p), Justification::centred, false);
        };
        put ("0", (a0 + a1) * 0.5f, 15.0f);
        put (String::fromUTF8 ("\xe2\x88\x92"), a0, 17.0f);
        put ("+", a1, 17.0f);
        if (freq.isNotEmpty())
        {
            g.setFont (F.interBold (11.5f).withExtraKerningFactor (0.06f));
            g.drawText (freq, Rectangle<float> ((float) getWidth(), 14.0f).withY (-2.0f), Justification::centred, false);
        }
    }
    else
    {
        // the little white index dot printed at zero
        g.setColour (ink);
        g.fillEllipse (Rectangle<float> (4.5f, 4.5f).withCentre (c.getPointOnCircumference (rTick + 2.0f, a0)));
    }

    auto lab = getLocalBounds().toFloat().withTop (k.getBottom() - 2.0f);
    g.setColour (ink);
    g.setFont (F.anton (21.0f).withHorizontalScale (0.92f).withExtraKerningFactor (0.03f));
    g.drawText (label, lab.withHeight (26.0f), Justification::centredTop, false);
    if (hover || slider.isMouseButtonDown())
    {
        g.setColour (inkSoft);
        g.setFont (F.interMed (11.5f));
        g.drawText (String (slider.getValue(), 1), lab.withTrimmedTop (26.0f).withHeight (14.0f), Justification::centredTop, false);
    }
}

const Image& B115Knob::Lnf::strip()
{
    static const Image img = feather (loadRes ("knob_strip_jpg"), 240, 92.0f, 99.0f);
    return img;
}

void B115Knob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (12.0f);
    const auto c = area.getCentre();
    if (const auto& st = strip(); st.isValid())
    {
        static constexpr int kFrames = 96, kF = 240;
        const int i = jlimit (0, kFrames - 1, roundToInt (pos * (float) (kFrames - 1)));
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (st.getClippedImage ({ 0, i * kF, kF, kF }), Rectangle<float> (120.0f, 120.0f).withCentre (c));
        return;
    }
    const float R = area.getWidth() * 0.5f;
    const float ang = a0 + pos * (a1 - a0);

    // shadow on the panel
    g.setColour (Colours::black.withAlpha (0.28f)); g.fillEllipse (area.translated (3.0f, 6.0f));
    g.setColour (Colours::black.withAlpha (0.22f)); g.fillEllipse (area.expanded (1.0f).translated (1.5f, 3.0f));

    // knurled skirt
    Path skirt;
    const int teeth = 60;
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

    // black cap with machined concentric rings
    const float rCap = rRing * 0.86f;
    auto cap = Rectangle<float> (rCap * 2.0f, rCap * 2.0f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xff2b2c2f), c.x - rCap, c.y - rCap, Colour (0xff0a0a0b), c.x + rCap, c.y + rCap, false));
    g.fillEllipse (cap);
    for (float rr = rCap * 0.12f; rr < rCap * 0.97f; rr += 2.2f)
    {
        g.setColour (Colours::white.withAlpha (0.045f + 0.03f * std::sin (rr * 0.9f)));
        g.drawEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), 0.7f);
    }
    // light sweeping across the rings
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.20f), c.x - rCap * 0.5f, c.y - rCap * 0.6f,
                                       Colours::transparentWhite, c.x + rCap * 0.1f, c.y + rCap * 0.1f, true));
    g.fillEllipse (cap);

    // white index dot near the edge of the cap
    const auto d = c.getPointOnCircumference (rCap * 0.72f, ang);
    g.setColour (Colour (0xfff2f0ea));
    g.fillEllipse (Rectangle<float> (R * 0.16f, R * 0.16f).withCentre (d));
}

// ============================================================ the front
B115Face::B115Face (AudioProcessorValueTreeState& s, const String& pre)
    : active (s), ultraLo (*s.getParameter (pre + "ultralo")), ultraHi (*s.getParameter (pre + "ultrahi"))
{
    panelImg = loadRes ("panel_jpg");
    rockLoOn = feather (loadRes ("rocker_lo_on_jpg"), 84, -1.0f, 10.0f);
    rockHiOn = feather (loadRes ("rocker_hi_on_jpg"), 84, -1.0f, 10.0f);
    jewelOff = feather (loadRes ("jewel_off_jpg"), 112, 40.0f, 54.0f);
    for (int i = 0; i < b115kit::kNumKnobs; ++i)
    {
        knobs[i] = std::make_unique<B115Knob> (s, pre + b115kit::kKnobIds[i], kKnobLabels[i], i >= 1 && i <= 4);
        knobs[i]->freq = kFreqs[i];
        knobs[i]->slider.setTooltip (kKnobTips[i]);
        addAndMakeVisible (*knobs[i]);
    }
}

void B115Face::tick()
{
    const int now = (ultraLo.getValue() > 0.5f ? 1 : 0) + (ultraHi.getValue() > 0.5f ? 2 : 0) + (active.isOn() ? 4 : 0);
    if (now != shown) { shown = now; repaint(); }
}

void B115Face::mouseDown (const MouseEvent& e)
{
    auto flip = [] (RangedAudioParameter& p)
    {
        p.beginChangeGesture();
        p.setValueNotifyingHost (p.getValue() > 0.5f ? 0.0f : 1.0f);
        p.endChangeGesture();
    };
    if (rockerLo.expanded (6.0f).contains (e.position))      flip (ultraLo);
    else if (rockerHi.expanded (6.0f).contains (e.position)) flip (ultraHi);
    else if (jewel.expanded (12.0f).contains (e.position))   active.toggle();
    tick();
}

void B115Face::paint (Graphics& g)
{
    // rendered at 2x, then the switched parts
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.setOpacity (1.0f);
    g.drawImage (panelImg, Rectangle<float> (0.0f, 0.0f, 1320.0f, 290.0f));
    if (ultraLo.getValue() > 0.5f) g.drawImage (rockLoOn, Rectangle<float> (48.0f, 42.0f).withCentre (rockerLo.getCentre()));
    if (ultraHi.getValue() > 0.5f) g.drawImage (rockHiOn, Rectangle<float> (48.0f, 42.0f).withCentre (rockerHi.getCentre()));
    if (! active.isOn()) g.drawImage (jewelOff, Rectangle<float> (56.0f, 56.0f).withCentre (jewel.getCentre()));
}

void B115Face::resized()
{
    // the places of the render
    auto pp = Rectangle<int> (0, 4, getWidth(), 282).reduced (22, 18).withTrimmedBottom (8);
    pp.removeFromLeft (96 + 14);          // the input jack
    const auto ultraBox = pp.removeFromLeft (104);
    pp.removeFromLeft (14);
    const auto nameBox = pp.removeFromRight (224).reduced (0, 16);
    pp.removeFromRight (18);

    auto mb = pp.reduced (10, 8).withTrimmedTop (22);
    const int slot = mb.getWidth() / 6;
    for (auto& k : knobs) k->knobDiameter = jmin (92, slot - 40);
    knobs[0]->setBounds (mb.removeFromLeft (slot).withTrimmedTop (14));
    knobs[5]->setBounds (mb.removeFromRight (slot).withTrimmedTop (14));
    auto eb = mb.withTrimmedTop (10).withTrimmedBottom (2);
    const int es = eb.getWidth() / 4;
    for (int i = 1; i <= 4; ++i) knobs[i]->setBounds (eb.removeFromLeft (es).withTrimmedTop (2));

    const float cx = (float) ultraBox.getCentreX() - 8.0f, h = (float) ultraBox.getHeight();
    rockerLo = Rectangle<float> (32.0f, 28.0f).withCentre ({ cx, (float) ultraBox.getY() + h * 0.32f + 6.0f });
    rockerHi = Rectangle<float> (32.0f, 28.0f).withCentre ({ cx, (float) ultraBox.getY() + h * 0.74f + 6.0f });
    jewel = Rectangle<float> (22.0f, 22.0f).withCentre ({ (float) nameBox.getCentreX(), (float) nameBox.getBottom() - 46.0f });
}
