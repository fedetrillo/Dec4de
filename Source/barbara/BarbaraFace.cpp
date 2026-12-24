#include "BarbaraFace.h"
#include "BarbaraParams.h"
#include "BarbaraImg.h"

using namespace juce;

namespace
{
Image picture (const char* name)
{
    int n = 0; auto* d = BarbaraImg::getNamedResource (name, n);
    return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
}
// The film of a moving part, cut to the part itself so that no edge of its cell shows on the panel (whose shadows are already
// there): a circle or a rectangle, given in px from the centre of the cell, with its edge faded.
Image film (const char* name, float halfW, float halfH, bool round = false, float edge = 1.5f)
{
    auto src = picture (name);
    if (! src.isValid()) return {};
    Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
    { Graphics g (im); g.drawImageAt (src, 0, 0); }
    const int w = im.getWidth(); const float c = (float) w * 0.5f, fade = 2.0f * edge;
    Image::BitmapData bd (im, Image::BitmapData::readWrite);
    for (int y = 0; y < im.getHeight(); ++y)
        for (int x = 0; x < w; ++x)
        {
            const float dx = std::abs ((float) x + 0.5f - c), dy = std::abs ((float) (y % w) + 0.5f - c);
            const float in = round ? 2.0f * halfW - std::sqrt (dx * dx + dy * dy) : jmin (2.0f * halfW - dx, 2.0f * halfH - dy);
            if (in < fade) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (jlimit (0.0f, 1.0f, in / fade)));
        }
    return im;
}
void cell (Graphics& g, const Image& film, int i, Rectangle<int> where)
{
    if (! film.isValid()) return;
    const int w = film.getWidth(), frames = film.getHeight() / w;
    g.drawImage (film.getClippedImage ({ 0, jlimit (0, frames - 1, i) * w, w, w }), where.toFloat());
}
}

// ---------------------------------------------------------------------------------------------- BrKnob
BrKnob::BrKnob (AudioProcessorValueTreeState& s, const String& id, const Image& f) : film (f), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
BrKnob::~BrKnob() { slider.setLookAndFeel (nullptr); }
void BrKnob::paint (Graphics& g)
{
    if (film.isValid()) cell (g, film, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (film.getHeight() / film.getWidth() - 1)), getLocalBounds());
}

// ---------------------------------------------------------------------------------------------- BrSwitch
BrSwitch::BrSwitch (AudioProcessorValueTreeState& s, const String& id, const Image& f)
    : film (f), att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void BrSwitch::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void BrSwitch::paint (Graphics& g) { cell (g, film, on ? 1 : 0, getLocalBounds()); }

// ---------------------------------------------------------------------------------------------- BrLadder
void BrLadder::show (float drive)
{
    const int n = jlimit (0, 10, (int) std::floor (Decibels::gainToDecibels (drive, -100.0f) / 3.0f) + 10);
    if (n != lit) { lit = n; repaint(); }
}
void BrLadder::paint (Graphics& g)
{
    // Blender: the ten windows start 4 px under the top of the slot, 11.6 px apart
    for (int i = 0; i < lit; ++i)
    {
        const auto c = i < 6 ? Colour (0xff58e070) : i < 9 ? Colour (0xffffc23a) : Colour (0xffff4030);
        const Rectangle<float> r (10.0f, 4.0f + 11.6f * (float) (9 - i), 10.0f, 8.6f);
        g.setColour (c.withAlpha (0.16f)); g.fillRoundedRectangle (r.expanded (3.0f, 1.4f), 3.0f);
        g.setGradientFill (ColourGradient (c.brighter (0.7f), r.getCentreX(), r.getCentreY(), c.darker (0.25f), r.getX(), r.getY(), true));
        g.fillRoundedRectangle (r, 1.0f);
    }
}

// ---------------------------------------------------------------------------------------------- the front
BarbaraFace::BarbaraFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>&)
    : panel (picture ("panel_jpg")), knobFilm (film ("knob_jpg", 29.5f, 29.5f, true)), rockerFilm (film ("sw_jpg", 16.0f, 25.0f)),
      volume (s, pre + "volume", knobFilm), lo (s, pre + "lo", rockerFilm), hi (s, pre + "hi", rockerFilm), power (s, "power", film ("led_jpg", 10.0f, 10.0f, true))
{
    static const char* what[7] { "the floor. At noon it does nothing", "the body of the low strings", "warmth, or mud", "growl of the fingers", "the note in the mix", "the attack", "strings and frets" };
    addAndMakeVisible (volume); addAndMakeVisible (ladder);
    volume.slider.setTooltip ("Volume: the last thing before the power amp. It stays clean until the 400 W run out; watch the ladder");
    for (int k = 0; k < 7; ++k)
    {
        band[k] = std::make_unique<BrKnob> (s, pre + barbarakit::bands[k].id, knobFilm);
        band[k]->slider.setTooltip (String (barbarakit::bands[k].name) + ": " + what[k] + ". 15 dB up or down; double click = flat");
        addAndMakeVisible (*band[k]);
    }
    lo.setTooltip ("Lo contour: 15 dB more at 40 Hz. With the 50 Hz knob up it adds to 30 dB, and the power amp notices");
    hi.setTooltip ("Hi contour: 15 dB more at 4 kHz, for presence and edge");
    ladder.setTooltip ("Power level: 3 dB a light. The red one is the power amp clipping");
    power.setTooltip ("Mains: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
    for (auto* c : { &lo, &hi, &power }) addAndMakeVisible (c);
}

void BarbaraFace::paint (Graphics& g)
{
    if (panel.isValid()) g.drawImage (panel, getLocalBounds().toFloat()); else g.fillAll (Colour (0xff202124));
}

// Blender: blender/barbara/bar_front.py, same px
void BarbaraFace::resized()
{
    auto at = [] (Component& c, int x, int y, int half) { c.setBounds (x - half, y - half, 2 * half, 2 * half); };
    at (volume, 224, 98, 36);
    for (int k = 0; k < 7; ++k) at (*band[k], 561 + 98 * k, 98, 36);
    at (lo, 561, 196, 32); at (hi, 659, 196, 32); at (power, 224, 292, 16);
    ladder.setBounds (371, 38, 30, 122);
}
