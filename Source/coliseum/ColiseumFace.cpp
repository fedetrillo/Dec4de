#include "ColiseumFace.h"
#include "ColiseumImg.h"

using namespace juce;

namespace
{
Image picture (const char* name)
{
    int n = 0; auto* d = ColiseumImg::getNamedResource (name, n);
    return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
}
// The film of a moving part, cut to the part itself so that no edge of its cell shows on the panel (whose shadows are already
// there): a circle or a rectangle, given in px from the centre of the cell, with its edge faded.
Image film (const char* name, float halfW, float halfH, bool round = false)
{
    auto src = picture (name);
    if (! src.isValid()) return {};
    Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
    { Graphics g (im); g.drawImageAt (src, 0, 0); }
    const int w = im.getWidth(); const float c = (float) w * 0.5f, fade = round ? 3.0f : 1.5f;       // in px of the film, twice those of the panel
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

// ---------------------------------------------------------------------------------------------- ClKnob
ClKnob::ClKnob (AudioProcessorValueTreeState& s, const String& id, const Image& f) : film (f), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
ClKnob::~ClKnob() { slider.setLookAndFeel (nullptr); }
void ClKnob::paint (Graphics& g)
{
    if (film.isValid()) cell (g, film, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (film.getHeight() / film.getWidth() - 1)), getLocalBounds());
}

// ---------------------------------------------------------------------------------------------- ClSwitch
ClSwitch::ClSwitch (AudioProcessorValueTreeState& s, const String& id, const Image& f, int fx)
    : film (f), fixed (fx), att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void ClSwitch::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (fixed >= 0 ? (float) fixed : on ? 0.0f : 1.0f); }
void ClSwitch::paint (Graphics& g) { cell (g, film, (fixed < 0 ? on : on == (fixed == 1)) ? 1 : 0, getLocalBounds()); }

// ---------------------------------------------------------------------------------------------- the front
ColiseumFace::ColiseumFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>&)
    : panel (picture ("panel_jpg")), knobFilm (film ("knob_jpg", 45.0f, 45.0f, true)), slideFilm (film ("slide_jpg", 22.0f, 9.0f)),
      volume (s, pre + "volume", knobFilm), lobass (s, pre + "lobass", knobFilm), hibass (s, pre + "hibass", knobFilm), mid (s, pre + "mid", knobFilm), treble (s, pre + "treble", knobFilm),
      brite (s, pre + "brite", slideFilm), midhi (s, pre + "midhi", slideFilm), trebhi (s, pre + "trebhi", slideFilm),
      input1 (s, pre + "input", film ("jack1_jpg", 29.0f, 29.0f, true), 0), input2 (s, pre + "input", film ("jack2_jpg", 29.0f, 29.0f, true), 1),
      polarity (s, pre + "polarity", film ("pol_jpg", 35.0f, 35.0f)), power (s, "power", film ("pow_jpg", 35.0f, 35.0f))
{
    volume.slider.setTooltip ("Volume: two controls on one shaft, one before the four bands and one after them. High settings clip the transistors of the bands first, and then the power amp");
    lobass.slider.setTooltip ("Lo bass: the band from 20 to 80 Hz, with a transistor of its own. At 0 it is gone; with the four bands at 0 the amp is silent");
    hibass.slider.setTooltip ("Hi bass: the band from 80 to 250 Hz, with a transistor of its own");
    mid.slider.setTooltip ("Mid: the band from 250 Hz to 1 kHz, with a transistor of its own");
    treble.slider.setTooltip ("Treble: the band from 1 to 10 kHz, with a transistor of its own");
    brite.setTooltip ("Norm / brite: brite takes the bass out of the first stage and leaves the top as it was");
    midhi.setTooltip ("Mid lo / hi: hi moves the band up, from about 500 to 700 Hz, and makes it thinner");
    trebhi.setTooltip ("Treble lo / hi: hi moves the band up, and leaves 1 kHz out of it");
    input1.setTooltip ("Input 1: full gain. Click a jack to plug into it");
    input2.setTooltip ("Input 2: 6 dB less, for basses with a lot of output. Click a jack to plug into it");
    polarity.setTooltip ("Polarity: on the old amp it turned the mains round against hum. Here it turns the phase of the sound round");
    power.setTooltip ("Mains: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
    for (Component* c : std::initializer_list<Component*> { &volume, &lobass, &hibass, &mid, &treble, &brite, &midhi, &trebhi, &input1, &input2, &polarity, &power }) addAndMakeVisible (c);
}

void ColiseumFace::paint (Graphics& g)
{
    if (panel.isValid()) g.drawImage (panel, getLocalBounds().toFloat()); else g.fillAll (Colour (0xff202124));
}

// Blender: blender/coliseum/col_front.py, same px
void ColiseumFace::resized()
{
    auto at = [] (Component& c, int x, int y, int half) { c.setBounds (x - half, y - half, 2 * half, 2 * half); };
    int x = 208; for (auto* k : { &volume, &lobass, &hibass, &mid, &treble }) { at (*k, x, 142, 48); x += 114; }
    at (brite, 208, 214, 24); at (midhi, 550, 214, 24); at (trebhi, 664, 214, 24);
    at (input1, 92, 90, 30); at (input2, 92, 194, 30);
    at (polarity, 1178, 137, 36); at (power, 1250, 137, 36);
}
