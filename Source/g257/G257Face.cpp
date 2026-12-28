#include "G257Face.h"
#include "G257Images.h"

using namespace juce;

// ---------------------------------------------------------------------------------------------- sprites
namespace g257ui
{
    const Image& image (Sprite s)
    {
        static const Image imgs[] = {
            ImageCache::getFromMemory (G257Images::plate_jpg, G257Images::plate_jpgSize),
            ImageCache::getFromMemory (G257Images::reel0_jpg, G257Images::reel0_jpgSize),
            ImageCache::getFromMemory (G257Images::reel1_jpg, G257Images::reel1_jpgSize),
            ImageCache::getFromMemory (G257Images::knob_jpg,  G257Images::knob_jpgSize),
            ImageCache::getFromMemory (G257Images::eye_jpg,   G257Images::eye_jpgSize),
            ImageCache::getFromMemory (G257Images::keyred_jpg,    G257Images::keyred_jpgSize),
            ImageCache::getFromMemory (G257Images::keyyellow_jpg, G257Images::keyyellow_jpgSize),
            ImageCache::getFromMemory (G257Images::keygreen_jpg,  G257Images::keygreen_jpgSize) };
        return imgs[(int) s];
    }
    Rectangle<float> frameRect (Sprite s, int frames, Point<float> at)
    {
        const auto& img = image (s);
        return { at.x, at.y, (float) img.getWidth() * 0.5f, (float) (img.getHeight() / frames) * 0.5f };
    }
    void drawFrame (Graphics& g, Sprite s, int frames, int f, Point<float> at)
    {
        const auto& img = image (s);
        const int h = img.getHeight() / frames;
        f = jlimit (0, frames - 1, f);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImageTransformed (img.getClippedImage ({ 0, f * h, img.getWidth(), h }), AffineTransform::scale (0.5f).translated (at.x, at.y));
    }
}

// ---------------------------------------------------------------------------------------------- G257Scale
G257Scale::G257Scale (AudioProcessorValueTreeState& s, const String& id)
    : param (s.getParameter (id)),
      att (*s.getParameter (id), [this] (float v) { value = v; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
    setRepaintsOnMouseActivity (false);
    setMouseCursor (MouseCursor::LeftEdgeResizeCursor);
}

// positions measured on the render (its 0 and 100 ticks), relative to this component (at 47, 406 of the front, which starts 86 under the plugin's top)
float G257Scale::trackX0() const { return 352.0f * 0.72f - 47.0f; }
float G257Scale::trackX1() const { return 1675.0f * 0.72f - 47.0f; }

void G257Scale::setFromX (float x)
{
    att.setValueAsPartOfGesture (jlimit (0.0f, 100.0f, (x - trackX0()) / (trackX1() - trackX0()) * 100.0f));
}
void G257Scale::mouseDown (const MouseEvent& e) { att.beginGesture(); setFromX ((float) e.x); }
void G257Scale::mouseDrag (const MouseEvent& e) { setFromX ((float) e.x); }
void G257Scale::mouseUp (const MouseEvent&) { att.endGesture(); }
void G257Scale::mouseDoubleClick (const MouseEvent&) { att.setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue())); }
void G257Scale::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    att.setValueAsCompleteGesture (jlimit (0.0f, 100.0f, value + (w.deltaY > 0 ? 1.0f : -1.0f) * (w.isReversed ? -1.0f : 1.0f)));
}

void G257Scale::paint (Graphics& g)
{
    // the chrome strip, ticks and slot are in the render: only the needle and the read-out move
    auto& F = ui::Fonts::get();
    const float xv = trackX0() + (trackX1() - trackX0()) * value / 100.0f;
    const float slotT = 728.0f * 0.72f - 492.0f, slotB = 739.0f * 0.72f - 492.0f;
    g.setColour (Colour (0xffd8261c).withAlpha (0.10f));
    g.fillRect (Rectangle<float> (trackX0(), slotT + 2.0f, xv - trackX0(), slotB - slotT - 4.0f));
    auto nd = Rectangle<float> (9.0f, 14.0f).withCentre ({ xv, (slotT + slotB) * 0.5f });
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (nd.translated (2.0f, 2.5f).expanded (1.0f), 2.0f);
    g.setGradientFill (ColourGradient (Colour (0xffef4a3a), nd.getX(), nd.getY(), Colour (0xff8e140e), nd.getRight(), nd.getBottom(), false));
    g.fillRoundedRectangle (nd, 2.0f);
    g.setColour (Colours::white.withAlpha (0.35f)); g.drawVerticalLine ((int) nd.getX() + 2, nd.getY() + 2.0f, nd.getBottom() - 2.0f);

    auto ro = Rectangle<float> (1745.0f * 0.72f - 47.0f, 692.0f * 0.72f - 492.0f, 145.0f * 0.72f, 48.0f * 0.72f);
    const String txt (roundToInt (value));
    g.setFont (F.anton (34.0f));
    g.setColour (Colour (0xffffe9c8).withAlpha (0.18f));
    for (auto d : { Point<float> (-1.5f, 0), Point<float> (1.5f, 0), Point<float> (0, -1.5f), Point<float> (0, 1.5f) })
        g.drawText (txt, ro.translated (d.x, d.y), Justification::centred);
    g.setColour (Colour (0xfff6efe2));
    g.drawText (txt, ro, Justification::centred);
}

// ---------------------------------------------------------------------------------------------- G257Key
G257Key::G257Key (AudioProcessorValueTreeState& s, const String& id, int md, Colour c, const String& l)
    : mode (md), colour (c), legend (l),
      att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}

void G257Key::mouseDown (const MouseEvent&)
{
    if (mode == 0) att.setValueAsCompleteGesture (0.0f);
    else if (mode == 1) att.setValueAsCompleteGesture (1.0f);
    else att.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
}

void G257Key::paint (Graphics& g)
{
    // legend printed on the case (render); the key itself: frame 0 up, 1 latched
    using namespace g257ui;
    const auto pos = getPosition().toFloat();
    const Sprite sp = mode == 1 ? keyRed : mode == 2 ? keyYellow : keyGreen;
    const Point<int> o = mode == 1 ? Point<int> (2390, 86) : mode == 2 ? Point<int> (2390, 204) : Point<int> (2390, 554);
    drawFrame (g, sp, 2, isDown() ? 1 : 0, rp (o.x, o.y) - pos);
}

// ---------------------------------------------------------------------------------------------- G257Knob
void G257Knob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider&)
{
    juce::ignoreUnused (w, h);
    g257ui::drawFrame (g, g257ui::knob, 64, roundToInt (pos * 63.0f), Point<int> (x, y).toFloat());
}

G257Knob::G257Knob (AudioProcessorValueTreeState& s, const String& id, const String& l)
    : label (l), param (s.getParameter (id)), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
G257Knob::~G257Knob() { slider.setLookAndFeel (nullptr); }
void G257Knob::resized()
{
    // the knob where the render has it; the label is printed above it, the value goes below
    const auto pos = getPosition().toFloat();
    slider.setBounds (g257ui::frameRect (g257ui::knob, 64, g257ui::rp (344, 240) - pos).toNearestInt());
    valueArea = Rectangle<int> (0, roundToInt (520.0f * 0.72f - 86.0f - pos.y) - 12, getWidth(), 24);
}
void G257Knob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    g.setColour (Colour (0xff141210));
    g.setFont (F.anton (19.0f));
    g.drawText (param->getCurrentValueAsText(), valueArea, Justification::centred);
}

// ---------------------------------------------------------------------------------------------- the front
G257Face::G257Face (AudioProcessorValueTreeState& s, const String& pre)
    : pTape (s.getRawParameterValue (pre + "tape")), inSuite (pre.isNotEmpty()),
      volume (s, pre + "volume"),
      keyAudio (s, pre + "tape", 0, Colour (0xff1f8a4c), "AUDIZIONE"),
      keyTape (s, pre + "tape", 1, Colour (0xffd8281f), "NASTRO"),
      keyEcho (s, pre + "echoon", 2, Colour (0xffeec21b), "ECO"),
      boostKnob (s, "boost", "BOOST")
{
    boostKnob.slider.setTooltip ("Boost: a one-transistor booster pedal in front of the Micro jack (LPB-1 circuit, from P1GNO1SE), up to +24 dB. Drives the first 12AX7 into clipping too: more saturation and sustain");
    keyAudio.setTooltip ("AUDIZIONE: the amp alone (Posizione Audio)");
    keyTape.setTooltip ("NASTRO: through the tape (record and play back)");
    keyEcho.setTooltip ("ECO: tape echo on / off");
    volume.setTooltip ("Volume: the 0.5M pot between the two 12AX7 halves, so it is the gain too. Past 60 the second triode and the EL95 clip: a fuzz at 100");
    for (Component* c : std::initializer_list<Component*> { &boostKnob, &volume, &keyAudio, &keyTape, &keyEcho }) addAndMakeVisible (c);
    // snapshot / first frame: reels already turning if the tape is on
    reelSpeed = pTape->load() > 0.5f ? 1.0f : 0.0f;
    reelAngle = 0.35f;
}

void G257Face::tick()
{
    eyeLv = jmax (drive != nullptr ? drive->load() : 0.0f, eyeLv * 0.88f);
    reelSpeed += ((pTape->load() > 0.5f ? 1.0f : 0.0f) - reelSpeed) * 0.12f;
    if (reelSpeed > 0.001f) { reelAngle += reelSpeed * 0.11f; repaint (reelL); repaint (reelR); }
    repaint (eyeRect.expanded (6));
}

void G257Face::paint (Graphics& g)
{
    // the Blender plate (2880 x 910 at 2x) across the stage, then whatever moves on top of it
    const auto& pl = g257ui::image (g257ui::plate);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImageTransformed (pl, AffineTransform::scale (0.5f).translated (0.0f, g257ui::kTop));
    if (inSuite)      // the ZURR4 under the badge: covered with the bare metal beside it
        g.drawImageTransformed (pl.getClippedImage ({ 1490, 164, 80, 22 }), AffineTransform::translation (1386.0f, 164.0f).scaled (0.5f).translated (0.0f, g257ui::kTop));
    // the stage is a few pixels taller than the render: stretch its first and last rows over the gaps
    const float bottom = g257ui::kTop + (float) pl.getHeight() * 0.5f;
    g.drawImageTransformed (pl.getClippedImage ({ 0, 0, pl.getWidth(), 1 }),
                            AffineTransform::scale (0.5f, g257ui::kTop + 0.5f));
    g.drawImageTransformed (pl.getClippedImage ({ 0, pl.getHeight() - 1, pl.getWidth(), 1 }),
                            AffineTransform::scale (0.5f, (float) getHeight() - bottom + 0.5f).translated (0.0f, bottom - 0.5f));
    static constexpr float third = MathConstants<float>::twoPi / 3.0f;   // three windows: the flange repeats every 120 degrees
    auto frameFor = [] (float a) { const float m = std::fmod (a, third); return (int) ((m < 0 ? m + third : m) / third * 16.0f) % 16; };
    g257ui::drawFrame (g, g257ui::reel0, 16, frameFor (reelAngle), g257ui::rp (708, 50));
    g257ui::drawFrame (g, g257ui::reel1, 16, frameFor (reelAngle * 1.12f), g257ui::rp (1485, 50));
    g257ui::drawFrame (g, g257ui::eye, 16, roundToInt (jlimit (0.0f, 1.0f, eyeLv) * 15.0f), g257ui::rp (160, 128));
}

void G257Face::resized()
{
    // every rectangle is measured on the render
    reelL   = g257ui::frameRect (g257ui::reel0, 16, g257ui::rp (708, 50)).getSmallestIntegerContainer();
    reelR   = g257ui::frameRect (g257ui::reel1, 16, g257ui::rp (1485, 50)).getSmallestIntegerContainer();
    eyeRect = g257ui::frameRect (g257ui::eye, 16, g257ui::rp (160, 128)).getSmallestIntegerContainer();
    volume.setBounds (47, 406, 1346, 47);
    keyTape.setBounds  (g257ui::frameRect (g257ui::keyRed,    2, g257ui::rp (2390, 86)).getSmallestIntegerContainer().withRight (1312));
    keyEcho.setBounds  (g257ui::frameRect (g257ui::keyYellow, 2, g257ui::rp (2390, 204)).getSmallestIntegerContainer().withRight (1312));
    keyAudio.setBounds (g257ui::frameRect (g257ui::keyGreen,  2, g257ui::rp (2390, 554)).getSmallestIntegerContainer().withRight (1312));
    boostKnob.setBounds (150, 114, 190, 200);
}
