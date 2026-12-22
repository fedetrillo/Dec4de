#include "CityFace.h"
#include "CityParams.h"
#include "CityImg.h"

using namespace juce;

namespace
{
    const Colour ink      (0xff16171a);
    const Colour inkSoft  (0xff3a3c40);

    Image cityImg (const char* name)
    {
        int n = 0;
        if (auto* d = CityImg::getNamedResource (name, n)) return ImageCache::getFromMemory (d, n);
        return {};
    }
    Image cityStrip (const char* name)
    {
        int n = 0;
        if (auto* d = CityImg::getNamedResource (name, n)) return loadRoundFilmStrip (d, n);
        return {};
    }

    // red ring around a plugged jack (the jacks themselves are on the rendered panel)
    void drawLitRing (Graphics& g, Rectangle<float> j)
    {
        const float R = j.getWidth() * 0.5f;
        g.setColour (Colour (0xffd23a22).withAlpha (0.28f)); g.drawEllipse (j.expanded (R * 0.36f), 3.0f);
        g.setColour (Colour (0xffd23a22)); g.drawEllipse (j.expanded (R * 0.26f), 1.8f);
    }
}


// ============================================================ CityKnob
CityKnob::CityKnob (AudioProcessorValueTreeState& s, const String& id, const String& l)
    : label (l), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.addMouseListener (this, false);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
CityKnob::~CityKnob() { slider.setLookAndFeel (nullptr); }

void CityKnob::resized()
{
    slider.setBounds (getLocalBounds().removeFromTop (knobDiameter + 16).withSizeKeepingCentre (knobDiameter + 16, knobDiameter + 16));
}

void CityKnob::setFilmStrip (Image strip, int frames)
{
    film = std::move (strip); filmFrames = frames;
    slider.getProperties().set ("film", true);
    repaint();
}

void CityKnob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const auto k = slider.getBounds().toFloat();
    if (filmFrames > 0 && film.isValid())
    {
        // the rendered knob; the zero dot and the label are printed on the panel
        const int cell = film.getWidth();
        const int i = jlimit (0, filmFrames - 1, roundToInt ((float) slider.valueToProportionOfLength (slider.getValue()) * (float) (filmFrames - 1)));
        g.setOpacity (1.0f);
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> ((float) cell * 0.5f, (float) cell * 0.5f).withCentre (k.getCentre()));
        if (hover || slider.isMouseButtonDown())
        {
            g.setColour (inkSoft);
            g.setFont (F.interMed (11.5f));
            g.drawText (String (slider.getValue(), 1), Rectangle<float> (0, k.getBottom() + 36.0f, (float) getWidth(), 14.0f), Justification::centredTop, false);
        }
        return;
    }
    // the little white dot printed at zero
    const float a0 = MathConstants<float>::pi * 1.2f;
    auto dot = k.getCentre().getPointOnCircumference (knobDiameter * 0.5f + 7.0f, a0);
    g.setColour (ink); g.drawEllipse (Rectangle<float> (6.0f, 7.0f).withCentre (dot), 1.6f);

    auto lab = getLocalBounds().toFloat().withTop (k.getBottom() + 2.0f);
    g.setColour (ink);
    g.setFont (F.interMed (14.5f).withExtraKerningFactor (0.03f));
    g.drawFittedText (label, lab.withHeight (32.0f).toNearestInt(), Justification::centredTop, 2, 1.0f);
    if (hover || slider.isMouseButtonDown())
    {
        g.setColour (inkSoft);
        g.setFont (F.interMed (11.5f));
        g.drawText (String (slider.getValue(), 1), lab.withTrimmedTop (34.0f).withHeight (14.0f), Justification::centredTop, false);
    }
}

void CityKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    if (s.getProperties()["film"]) return;   // CityKnob paints the rendered frame
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.0f);
    const auto c = area.getCentre();
    const float R = area.getWidth() * 0.5f;
    const float ang = a0 + pos * (a1 - a0);

    // body: a round skirt with a tapered pointer (the classic pointer knob of the era)
    auto shape = [&] (float r)
    {
        Path p;
        p.addEllipse (Rectangle<float> (r * 1.48f, r * 1.48f).withCentre (c));
        Path beak;
        beak.startNewSubPath (c.x - r * 0.42f, c.y);
        beak.quadraticTo (c.x - r * 0.30f, c.y - r * 0.78f, c.x - r * 0.10f, c.y - r * 0.99f);
        beak.quadraticTo (c.x, c.y - r * 1.04f, c.x + r * 0.10f, c.y - r * 0.99f);
        beak.quadraticTo (c.x + r * 0.30f, c.y - r * 0.78f, c.x + r * 0.42f, c.y);
        beak.closeSubPath();
        p.addPath (beak);
        p.applyTransform (AffineTransform::rotation (ang, c.x, c.y));
        return p;
    };

    // contact shadow on the panel
    {
        auto sh = shape (R);
        sh.applyTransform (AffineTransform::translation (3.5f, 6.0f));
        g.setColour (Colours::black.withAlpha (0.32f));
        g.fillPath (sh);
        auto sh2 = shape (R * 1.03f);
        sh2.applyTransform (AffineTransform::translation (1.5f, 3.0f));
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillPath (sh2);
    }
    // skirt (lower, wider) then the moulded top
    auto skirt = shape (R);
    g.setGradientFill (ColourGradient (Colour (0xff3a3b3d), c.x - R, c.y - R, Colour (0xff050505), c.x + R * 0.6f, c.y + R, false));
    g.fillPath (skirt);
    g.setColour (Colour (0xff000000)); g.strokePath (skirt, PathStrokeType (1.0f));

    Path top; top.addEllipse (Rectangle<float> (R * 1.18f, R * 1.18f).withCentre (c));
    ColourGradient tg (Colour (0xff2c2d30), c.x - R * 0.7f, c.y - R * 0.8f, Colour (0xff0a0a0b), c.x + R * 0.5f, c.y + R * 0.7f, false);
    tg.addColour (0.35, Colour (0xff1c1d1f));
    g.setGradientFill (tg);
    g.fillPath (top);
    g.setColour (Colours::white.withAlpha (0.10f)); g.strokePath (top, PathStrokeType (1.0f));

    // glossy bakelite highlights
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.34f), c.x - R * 0.35f, c.y - R * 0.45f,
                                       Colours::transparentWhite, c.x - R * 0.05f, c.y - R * 0.05f, true));
    g.fillEllipse (Rectangle<float> (R * 0.85f, R * 0.55f).withCentre ({ c.x - R * 0.22f, c.y - R * 0.28f }));
    g.setColour (Colours::white.withAlpha (0.06f));
    g.fillEllipse (Rectangle<float> (R * 0.70f, R * 0.70f).withCentre (c));

    // engraved white line along the pointer
    const auto tip = c.getPointOnCircumference (R * 0.80f, ang), inner = c.getPointOnCircumference (R * 0.30f, ang);
    g.setColour (Colour (0xffe9e6dc));
    g.drawLine ({ inner, tip }, 2.4f);
}

// ============================================================ the front
CityFace::CityFace (AudioProcessorValueTreeState& s, const String& pre)
    : apvts (s), prefix (pre), active (s),
      normal (s, pre + "normal", "NORMAL\nVOLUME"), brilliant (s, pre + "brilliant", "BRILLIANT\nVOLUME"),
      bass (s, pre + "bass", "BASS"), middle (s, pre + "middle", "MIDDLE"),
      treble (s, pre + "treble", "TREBLE"), presence (s, pre + "presence", "PRESENCE")
{
    // rendered faceplate and knob (one film strip for all six pointer knobs)
    panelImg = cityImg ("panel_jpg");
    auto k = cityStrip ("knob_jpg");
    for (auto* kn : { &normal, &brilliant, &bass, &middle, &treble, &presence }) { kn->setFilmStrip (k, 64); addAndMakeVisible (kn); }
}

void CityFace::setParam (const char* id, float v)
{
    if (auto* prm = apvts.getParameter (prefix + id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    repaint();
}

void CityFace::tick()
{
    const int j = jack(), now = j + (atten() ? 4 : 0);
    if (now != shownJacks) { shownJacks = now; repaint (jackArea.expanded (16)); }     // a preset may have moved the cable
    repaint (lamp.expanded (16.0f).toNearestInt());
    normal.setAlpha (j == citykit::jackBrilliant ? 0.55f : 1.0f);
    brilliant.setAlpha (j == citykit::jackNormal ? 0.55f : 1.0f);
}

// jack grid: col 0 = SLAVE (decorative), 1 = ATTEN INPUT, 2 = INPUT; row 0 = NORMAL, 1 = BRILLIANT
Rectangle<float> CityFace::jackRect (int col, int row) const
{
    // col 3 = the lone jack to the right (decorative), between the rows
    const float d = 44.0f;
    const float cx = (float) jackArea.getX() + 26.0f + (float) col * 76.0f - (col == 3 ? 18.0f : 0.0f);
    const float cy = (float) jackArea.getCentreY() + 4.0f + (col == 3 ? 16.0f : (row == 0 ? -50.0f : 50.0f));
    return Rectangle<float> (d, d).withCentre ({ cx, cy });
}

void CityFace::mouseDown (const MouseEvent& e)
{
    const int jack = this->jack();
    const bool atten = this->atten();
    bool n = jack != citykit::jackBrilliant, b = jack != citykit::jackNormal;
    for (int col = 1; col <= 2; ++col)
        for (int row = 0; row < 2; ++row)
            if (jackRect (col, row).expanded (8.0f).contains (e.position))
            {
                const bool wantAtten = col == 1;
                if (wantAtten != atten) { n = row == 0; b = row == 1; setParam ("atten", wantAtten ? 1.0f : 0.0f); }
                else if (row == 0) n = ! n || ! b;   // toggle this channel, never leave both unplugged
                else               b = ! b || ! n;
                setParam ("jack", (float) (n && b ? citykit::jackBridged : (n ? citykit::jackNormal : citykit::jackBrilliant)));
                return;
            }
    if (lamp.expanded (12.0f).contains (e.position)) { active.toggle(); repaint(); }
}

void CityFace::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff1b1c1f), 0, 0, Colour (0xff121315), 0, (float) getHeight(), false));
    g.fillAll();

    // the faceplate is one Blender render of panel.expanded (4): brushed aluminium, printing, brand, jacks, lamp.
    // The knobs are film strips; the plugged-jack rings and the lamp state are drawn live on top.
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (pf.expanded (3.0f).translated (0, 2.0f), 5.0f);
    {
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (pf.expanded (4.0f), 6.0f);
        g.reduceClipRegion (clip);
        g.setOpacity (1.0f);
        g.drawImage (panelImg, pf.expanded (4.0f));
    }

    const int jack = this->jack();
    const bool atten = this->atten();
    const bool n = jack != citykit::jackBrilliant, b = jack != citykit::jackNormal;
    for (int col = 1; col < 3; ++col)
        for (int row = 0; row < 2; ++row)
            if ((col == 1) == atten && (row == 0 ? n : b))
                drawLitRing (g, jackRect (col, row));

    // pilot lamp: rendered lit; dimmed when bypassed, with a soft glow when on
    const bool bypass = ! active.isOn();
    const auto led = lamp;
    if (bypass)
    {
        auto jewel = led.expanded (4.0f);
        g.setGradientFill (ColourGradient (Colour (0xe05a1c14), jewel.getX() + 6, jewel.getY() + 6, Colour (0xf0200605), jewel.getRight(), jewel.getBottom(), true));
        g.fillEllipse (jewel);
        g.setColour (Colours::white.withAlpha (0.35f)); g.fillEllipse (Rectangle<float> (6.0f, 4.5f).withCentre ({ jewel.getX() + 9.0f, jewel.getY() + 8.0f }));
    }
    else
    {
        g.setColour (Colour (0xffff4a2e).withAlpha (0.18f)); g.fillEllipse (led.expanded (14.0f));
    }
}

void CityFace::resized()
{
    panel = Rectangle<int> (0, 0, kWidth, height()).reduced (18, 16);      // the aluminium fills the front
    auto pp = panel.reduced (20, 12);
    jackArea = pp.removeFromLeft (250);
    pp.removeFromLeft (6);
    const auto lampArea = pp.removeFromRight (92);
    lamp = Rectangle<float> (22.0f, 22.0f).withCentre ({ (float) lampArea.getCentreX(), (float) lampArea.getCentreY() - 26.0f });
    pp.removeFromRight (10);
    pp.removeFromTop (86);
    const int w = pp.getWidth() / 6;
    for (auto* k : { &normal, &brilliant, &bass, &middle, &treble, &presence })
    {
        k->knobDiameter = jmin (128, w - 20);
        k->setBounds (pp.removeFromLeft (w));
    }
}
