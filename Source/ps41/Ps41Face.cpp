#include "Ps41Face.h"
#include <Ps41Data.h>

using namespace juce;

namespace
{
    // the front as rendered in Blender at 2x: plate 2164 x 576 (panel 1082 x 288), knob strip 128 frames of 212 x 212
    const Image& plateImage()
    {
        static const Image img = ImageCache::getFromMemory (Ps41Data::ps41_plate_jpg, Ps41Data::ps41_plate_jpgSize);
        return img;
    }
    const Image& knobStrip()
    {
        static const Image img = ImageCache::getFromMemory (Ps41Data::ps41_knob_strip_png, Ps41Data::ps41_knob_strip_pngSize);
        return img;
    }
    static constexpr int kKnobFrames = 128, kKnobFramePx = 212;

    const Colour inkSoft  (0xff3a3c40);

    const char* kKnobLabels[ps41kit::kNumKnobs] { "PRE-AMP", "BUZZ", "PUNCH", "CRUNCH", "DRIVE", "LOW", "HIGH", "LEVEL" };
    const char* kKnobTips[ps41kit::kNumKnobs] {
        "Pre-Amp: gain of the first op-amp stage, soft-clipped by its feedback diodes",
        "Buzz: low-end of the second stage (a Baxandall bass control inside its loop): the loose speaker buzz",
        "Punch: mid-band boost / cut of the third stage, from scooped to honking",
        "Crunch: treble-weighted gain into the first rail clipper (potted section, circuit guessed)",
        "Drive: gain of the second rail clipper (potted section, circuit guessed)",
        "Low: bass boost / cut of the active tone stage",
        "High: treble boost / cut of the active tone stage",
        "Level: the output level pot" };
}

// ============================================================ Ps41Knob
Ps41Knob::Ps41Knob (AudioProcessorValueTreeState& s, const String& id, const String& l)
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
Ps41Knob::~Ps41Knob() { slider.setLookAndFeel (nullptr); }

void Ps41Knob::resized()
{
    slider.setBounds (getLocalBounds().removeFromTop (knobDiameter + 16).withSizeKeepingCentre (knobDiameter + 16, knobDiameter + 16));
}

void Ps41Knob::paint (Graphics& g)
{
    // legend and the zero dot are printed on the rendered plate; only the value on hover
    if (hover || slider.isMouseButtonDown())
    {
        auto& F = ui::Fonts::get();
        const auto k = slider.getBounds().toFloat();
        auto lab = getLocalBounds().toFloat().withTop (k.getBottom() + 2.0f);
        g.setColour (inkSoft);
        g.setFont (F.interMed (11.5f));
        g.drawText (String (slider.getValue(), 1), lab.withTrimmedTop (34.0f).withHeight (14.0f), Justification::centredTop, false);
    }
}

void Ps41Knob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider&)
{
    // one frame of the Blender knob (shadow included), centred on the slider
    const auto& strip = knobStrip();
    const int frame = jlimit (0, kKnobFrames - 1, roundToInt (pos * (float) (kKnobFrames - 1)));
    const auto dst = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).withSizeKeepingCentre (106.0f, 106.0f);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (strip, dst.getX(), dst.getY(), dst.getWidth(), dst.getHeight(), 0, frame * kKnobFramePx, kKnobFramePx, kKnobFramePx);
}

// ============================================================ the front
Ps41Face::Ps41Face (AudioProcessorValueTreeState& s, const String& pre) : active (s)
{
    for (int i = 0; i < ps41kit::kNumKnobs; ++i)
    {
        knobs[i] = std::make_unique<Ps41Knob> (s, ps41kit::ownId (pre, ps41kit::kKnobIds[i]), kKnobLabels[i]);
        knobs[i]->slider.setTooltip (kKnobTips[i]);
        addAndMakeVisible (*knobs[i]);
    }
}

void Ps41Face::tick()
{
    driveLv = jmax (drive != nullptr ? drive->load() : 0.0f, driveLv * 0.8f);
    repaint (lamp.getUnion (lamp.translated (0, 96.0f)).expanded (16.0f).toNearestInt());
    for (auto& k : knobs) k->setAlpha (active.isOn() ? 1.0f : 0.6f);
}

void Ps41Face::mouseDown (const MouseEvent& e)
{
    if (lamp.expanded (14.0f).contains (e.position)) { active.toggle(); repaint(); }
}

void Ps41Face::paint (Graphics& g)
{
    g.setGradientFill (ColourGradient (Colour (0xff1b1c1f), 0, 0, Colour (0xff121315), 0, (float) getHeight(), false));
    g.fillAll();

    // the front rendered in Blender (aluminium, legends, jack, lamp bezel); lamp and LED states drawn on top
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (pf.expanded (3.0f).translated (0, -1.0f), 4.0f);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.setOpacity (1.0f);   // drawImage uses the current colour's alpha
    g.drawImage (plateImage(), pf, RectanglePlacement::stretchToFit);

    // ACTIVE lamp: the render shows it lit; bypassed = dark jewel
    const bool bypass = ! active.isOn();
    const auto led = lamp;
    if (bypass)
    {
        auto j = led.reduced (1.0f);
        g.setGradientFill (ColourGradient (Colour (0xff6a2a22), j.getX() + 5, j.getY() + 5, Colour (0xff230805), j.getRight(), j.getBottom(), true));
        g.fillEllipse (j);
        g.setColour (Colours::white.withAlpha (0.35f)); g.fillEllipse (Rectangle<float> (5.0f, 3.5f).withCentre ({ j.getX() + 7.0f, j.getY() + 6.0f }));
    }
    else
    {
        g.setColour (Colour (0xffff4a2e).withAlpha (0.18f)); g.fillEllipse (led.expanded (9.0f));
    }

    // DRIVE LED glows with the clipping
    {
        auto d = Rectangle<float> (11, 11).withCentre ({ led.getCentreX(), led.getBottom() + 74.0f });
        const float lv = bypass ? 0.0f : jlimit (0.0f, 1.0f, (driveLv - 0.45f) * 2.2f);
        if (lv > 0.02f)
        {
            const Colour c (0xffff4a2e);
            g.setColour (c.withAlpha (0.4f * lv)); g.fillEllipse (d.expanded (6.0f * lv));
            g.setGradientFill (ColourGradient (Colour (0xffffc8b8).withAlpha (lv), d.getX() + 3, d.getY() + 3, c.withAlpha (lv), d.getRight(), d.getBottom(), true));
            g.fillEllipse (d);
        }
    }
}

void Ps41Face::resized()
{
    panel = { 18, 16, 1082, 288 };
    auto pp = panel.reduced (16, 14);
    pp.removeFromLeft (100);
    const auto lampArea = pp.removeFromRight (84);
    lamp = Rectangle<float> (22.0f, 22.0f).withCentre ({ (float) lampArea.getCentreX(), (float) lampArea.getY() + 64.0f });
    pp.removeFromTop (104);
    const int w = pp.getWidth() / ps41kit::kNumKnobs;
    for (auto& k : knobs)
    {
        k->knobDiameter = jmin (112, w - 18);
        k->setBounds (pp.removeFromLeft (w));
    }
}
