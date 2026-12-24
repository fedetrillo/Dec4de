#include "AgudoFace.h"
#include "AgudoParams.h"
#include "AgudoImg.h"

using namespace juce;

namespace
{
    const Colour creamInk (0xffe2dac4);
    Image load (const char* name)
    {
        int n = 0; auto* d = AgudoImg::getNamedResource (name, n);
        return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
    }
    Image strip (const char* name)
    {
        int n = 0; auto* d = AgudoImg::getNamedResource (name, n);
        return loadRoundFilmStrip (d, n);
    }
    // a square cut out of the lit front, its edge faded out in a circle so that the plug's shadow blends in
    Image roundCut (const Image& src, Rectangle<int> r)
    {
        if (! src.isValid()) return {};
        Image im (Image::ARGB, r.getWidth(), r.getHeight(), true);
        { Graphics g (im); g.drawImageAt (src, -r.getX(), -r.getY()); }
        const float R = (float) r.getWidth() * 0.5f, fade = R * 0.3f;
        Image::BitmapData bd (im, Image::BitmapData::readWrite);
        for (int y = 0; y < im.getHeight(); ++y)
            for (int x = 0; x < im.getWidth(); ++x)
            {
                const float t = jlimit (0.0f, 1.0f, (R - std::hypot ((float) x + 0.5f - R, (float) y + 0.5f - R)) / fade);
                if (t < 1.0f) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (t * t * (3.0f - 2.0f * t)));
            }
        return im;
    }
    const int jackX[] { 68, 126, 532, 590 }, knobX[] { 214, 310, 406, 678, 774, 870 }, rowY = 90;
}

// ---------------------------------------------------------------------------------------------- AgKnob
AgKnob::AgKnob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
AgKnob::~AgKnob() { slider.setLookAndFeel (nullptr); }
void AgKnob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void AgKnob::paint (Graphics& g)
{
    if (film.isValid())
    {
        const int cell = film.getWidth(), frames = film.getHeight() / cell;
        const int i = jlimit (0, frames - 1, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (frames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), slider.getBounds().toFloat());
    }
    g.setFont (ui::Fonts::get().interMed (11.0f));
    g.setColour (creamInk.withAlpha (0.8f));
    g.drawText (String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 14), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- the front
AgudoFace::AgudoFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& volts)
    : supply (volts), inputAtt (*s.getParameter (pre + "input"), [this] (float v)
      {
          input = roundToInt (v);
          const bool both = input == agudokit::both;
          for (int i = 0; i < jacks.size(); ++i) jacks[i]->in = i == 0 ? input != agudokit::normal : i == 1 ? both : i == 2 && input != agudokit::bass;
          tick(); repaint();
      }, nullptr), power (s)
{
    panelImg = load ("panel_jpg"); litImg = load ("panel_on_jpg");
    const Image pointer = strip ("knob_pointer_jpg"), leather = strip ("knob_leather_jpg"), metal = strip ("knob_metal_jpg");
    struct K { const char *id, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "vol1", "Volume of the BASS channel, the full one. The two EL34 start to give in at about 4, and from there it keeps getting thicker" },
             { "treble1", "Treble of the BASS channel" },
             { "bass1", "Bass of the BASS channel. All the way down the tone control is almost flat, and much quieter: there the middle comes forward" },
             { "vol2", "Volume of the NORMAL channel, the treble one: hardly any lows, so it breaks up tight and bright" },
             { "treble2", "Treble of the NORMAL channel: this one bites, start low" },
             { "bass2", "Bass of the NORMAL channel. There is not much to bring up, a small capacitor after it keeps the lows out" } })
    {
        auto* n = knobs.add (new AgKnob (s, pre + k.id));
        n->film = knobs.size() % 3 == 1 ? pointer : knobs.size() < 4 ? leather : metal; n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    const char* tips[] { "Plug in here: the BASS channel. On the amp both jacks of a channel sound the same",
                         "A lead from here to the NORMAL channel, so that both play at once. Click to put it in or take it out",
                         "Plug in here: the NORMAL channel, the bright one",
                         "Plug in here: the NORMAL channel. On the amp both jacks of a channel sound the same" };
    for (int i = 0; i < 4; ++i)
    {
        auto* j = jacks.add (new Jack());
        j->setTooltip (tips[i]);
        j->click = [this, i]
        {
            const int to = i == 0 ? agudokit::bass : i > 1 ? agudokit::normal : input == agudokit::both ? agudokit::bass : agudokit::both;
            inputAtt.setValueAsCompleteGesture ((float) to);
        };
        addAndMakeVisible (j);
    }
    powerArea.setTooltip ("Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
    powerArea.setMouseCursor (MouseCursor::PointingHandCursor);
    powerArea.click = [this] { power.toggle(); tick(); };
    addAndMakeVisible (powerArea);
    inputAtt.sendInitialUpdate();
}

void AgudoFace::tick()
{
    const bool now = power.isOn();
    const float g = now ? 1.0f - 0.5f * jlimit (0.0f, 1.0f, (456.0f - supply.load()) / 70.0f) : 0.0f;      // it dips when the amp is pushed
    if (now != on || std::abs (g - glow) > 0.01f) { on = now; glow = g; repaint (lever.getUnion (jewel)); }
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setAlpha (input == agudokit::both || input == i / 3 ? 1.0f : 0.6f);
}

void AgudoFace::paint (Graphics& g)
{
    g.setOpacity (1.0f);
    g.drawImage (panelImg, getLocalBounds().toFloat());
    if (! litImg.isValid()) return;
    if (on) g.drawImage (litImg.getClippedImage (lever * 2), lever.toFloat());
    if (glow > 0.0f) { g.setOpacity (jmin (1.0f, glow)); g.drawImage (litImg.getClippedImage (jewel * 2), jewel.toFloat()); }
}

// the lead between the two channels hangs in front of everything
void AgudoFace::paintOverChildren (Graphics& g)
{
    if (input != agudokit::both) return;
    const float x0 = (float) jackX[1], x1 = (float) jackX[2], y = (float) rowY;
    Path p; p.startNewSubPath (x0, y + 2); p.cubicTo (x0 + 2, y + 172, x1 - 2, y + 172, x1, y + 2);
    const PathStrokeType::EndCapStyle cap = PathStrokeType::rounded;
    g.setColour (Colours::black.withAlpha (0.28f)); g.strokePath (p, { 11.0f, PathStrokeType::curved, cap }, AffineTransform::translation (3.0f, 7.0f));
    g.setColour (Colour (0xff0b0a0a)); g.strokePath (p, { 8.0f, PathStrokeType::curved, cap });
    g.setColour (Colour (0xff2b2826)); g.strokePath (p, { 4.0f, PathStrokeType::curved, cap }, AffineTransform::translation (-0.6f, -1.0f));
    g.setColour (Colours::white.withAlpha (0.20f)); g.strokePath (p, { 1.2f, PathStrokeType::curved, cap }, AffineTransform::translation (-1.2f, -2.0f));
}

// Blender: blender/agudo/ag_front.py, same px
void AgudoFace::resized()
{
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (knobX[i] - 44, rowY - 44, 88, 128);
    for (int i = 0; i < jacks.size(); ++i)
    {
        const Rectangle<int> r (jackX[i] - 30, rowY - 30, 60, 60);
        jacks[i]->setBounds (r); jacks[i]->plugged = roundCut (litImg, r * 2);
    }
    powerArea.setBounds (lever.getUnion (jewel));
}
