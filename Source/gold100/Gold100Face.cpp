#include "Gold100Face.h"
#include "Gold100Params.h"
#include "Gold100Img.h"

using namespace juce;

namespace
{
    const Colour blackInk (0xff17130c);
    Image load (const char* name)
    {
        int n = 0; auto* d = Gold100Img::getNamedResource (name, n);
        return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
    }
    // rendered square cells stacked vertically, each with its edge faded out in a circle
    Image roundCells (const Image& src)
    {
        if (! src.isValid()) return {};
        Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
        { Graphics g (im); g.drawImageAt (src, 0, 0); }
        const int cell = im.getWidth();
        const float R = (float) cell * 0.5f, fade = jmax (4.0f, (float) cell * 0.05f);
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

// ---------------------------------------------------------------------------------------------- GdKnob
GdKnob::GdKnob (AudioProcessorValueTreeState& s, const String& id, int sz, bool valueBeside) : size (sz), beside (valueBeside), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
GdKnob::~GdKnob() { slider.setLookAndFeel (nullptr); }
void GdKnob::placeAt (int cx, int cy) { setBounds (cx - size / 2, cy - size / 2, size + (beside ? 90 : 0), size + (beside ? 0 : 18)); }
void GdKnob::paint (Graphics& g)
{
    if (film.isValid())
    {
        const int cell = film.getWidth(), frames = film.getHeight() / cell;
        const int i = jlimit (0, frames - 1, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (frames - 1)));
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), slider.getBounds().toFloat());
        if (dimmed) { g.setColour (Colour (0x50d9b868)); g.fillEllipse (slider.getBounds().toFloat().reduced ((float) size * 0.032f)); }
    }
    g.setFont (ui::Fonts::get().interMed (12.0f));
    g.setColour (blackInk);
    const auto t = valueText ? valueText (slider.getValue()) : String (slider.getValue(), 1);
    if (beside) g.drawText (t, Rectangle<int> (size / 2 + 93, size / 2 + 2, 48, 16), Justification::centredLeft);
    else g.drawText (t, getLocalBounds().withTop (size + (size > 60 ? 4 : 0)).withHeight (14), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- GdJack
GdJack::GdJack (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { in = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void GdJack::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (in ? 0.0f : 1.0f); }
void GdJack::paint (Graphics& g) { if (in && plugged.isValid()) g.drawImage (plugged, getLocalBounds().toFloat()); }

// ---------------------------------------------------------------------------------------------- the front
Gold100Face::Gold100Face (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& volts)
    : apvts (s), prefix (pre), supply (volts), power (s)
{
    panelImg = load ("panel_jpg"); litImg = load ("panel_on_jpg");
    pilotImg = roundCells (litImg.getClippedImage (pilot * 2)); overImg = roundCells (litImg.getClippedImage (over * 2));
    const auto film = roundCells (load ("knob_jpg"));
    auto knob = [&] (OwnedArray<GdKnob>& to, const String& id, int size, bool beside, const char* tip)
    {
        auto* k = to.add (new GdKnob (s, pre + id, size, beside));
        k->film = film; k->slider.setTooltip (tip); addAndMakeVisible (k);
    };
    for (int i = 0; i < kChannels; ++i)
    {
        const String n (i + 1);
        knob (volumes, "volume" + n, 94, false, "Volume of this input. With an ordinary guitar the valves behind the mixer start to give in at about 1.5");
        knob (tones, "tone" + n, 54, false, "Tone of this input: it only takes away. To the left the highs go, to the right the lows, in the middle nothing");
        auto* j = jacks.add (new GdJack (s, pre + "in" + n));
        j->setTooltip ("Click to plug the guitar in or pull it out. It can go into several inputs at once, each with its own volume and tone");
        addAndMakeVisible (j);
    }
    knob (masters, "treble", 94, true, "Treble, for all inputs");
    knob (masters, "bass", 94, true, "Bass, for all inputs");
    knob (masters, "volume", 94, true, "Master volume: how hard the transistor output stage is driven. It stays clean up to its limit and then clips at once; the red lamp warns");
    for (int i : { 0, 1 }) masters[i]->valueText = [] (double v) { return (v > 5.049 ? "+" : "") + String (std::abs (v - 5.0) < 0.05 ? 0.0 : v - 5.0, 1); };
    tick();
}

void Gold100Face::tick()
{
    const float g = power.isOn() ? 1.0f - 0.5f * jlimit (0.0f, 1.0f, (75.0f - supply.load()) / 30.0f) : 0.0f;
    if (std::abs (g - glow) > 0.01f) { glow = g; repaint (pilot); repaint (rocker); }
    const float r = power.isOn() && drive != nullptr ? jlimit (0.0f, 1.0f, (drive->load() - 0.75f) / 0.15f) : 0.0f;
    if (std::abs (r - red) > 0.01f) { red = r; repaint (over); }
    for (int i = 0; i < kChannels; ++i)
    {
        const bool used = apvts.getRawParameterValue (prefix + "in" + String (i + 1))->load() > 0.5f;
        volumes[i]->setDimmed (! used); tones[i]->setDimmed (! used);
    }
}

void Gold100Face::mouseDown (const MouseEvent& e) { if (overPower (e.getPosition())) { power.toggle(); tick(); } }
void Gold100Face::mouseMove (const MouseEvent& e) { setMouseCursor (overPower (e.getPosition()) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }

void Gold100Face::paint (Graphics& g)
{
    g.setOpacity (1.0f);
    g.drawImage (panelImg, getLocalBounds().toFloat());
    if (glow > 0.0f)
    {
        g.drawImage (litImg.getClippedImage (rocker * 2), rocker.toFloat());
        g.setOpacity (jmin (1.0f, glow)); g.drawImage (pilotImg, pilot.toFloat());
    }
    if (red > 0.0f) { g.setOpacity (red); g.drawImage (overImg, over.toFloat()); }
}

// Blender: blender/gold100/gd_front.py, same px
void Gold100Face::resized()
{
    const int cx[kChannels] { 262, 412, 562, 712 }, my[] { 96, 206, 316 };
    for (int i = 0; i < kChannels; ++i)
    {
        volumes[i]->placeAt (cx[i], 172); tones[i]->placeAt (cx[i], 278);
        const Rectangle<int> r (cx[i] - 25, 350 - 24, 50, 50);
        jacks[i]->setBounds (r); jacks[i]->plugged = roundCells (litImg.getClippedImage (r * 2));
    }
    for (int i = 0; i < 3; ++i) masters[i]->placeAt (905, my[i]);
}
