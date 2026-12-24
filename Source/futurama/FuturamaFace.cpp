#include "FuturamaFace.h"
#include "FuturamaImg.h"

using namespace juce;

namespace
{
Image picture (const char* name)
{
    int n = 0; auto* d = FuturamaImg::getNamedResource (name, n);
    return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
}
// The film of a moving part (square cells, 2x), cut to a circle of this radius in px, its edge faded over `edge` px
Image film (const char* name, float radius, float edge = 1.5f)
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
            const float in = 2.0f * radius - std::hypot ((float) x + 0.5f - c, (float) (y % w) + 0.5f - c);
            if (in < fade) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (jlimit (0.0f, 1.0f, in / fade)));
        }
    return im;
}
}

FuJack::FuJack (AudioProcessorValueTreeState& s, const String& id, const Image& f, int i)
    : film (f), index (i), att (*s.getParameter (id), [this] (float v) { value = roundToInt (v); repaint(); }, nullptr) { att.sendInitialUpdate(); }
void FuJack::mouseDown (const MouseEvent&)
{
    att.setValueAsCompleteGesture (value == 2 || value == index ? (float) (1 - index) : 2.0f);      // out: the other one is left with it; in: both
}
void FuJack::paint (Graphics& g)
{
    if (! film.isValid()) return;
    const int w = film.getWidth(), k = value == 2 || value == index ? 1 : 0;
    g.drawImage (film.getClippedImage ({ 0, k * w, w, w }), getLocalBounds().toFloat());
}

FuturamaFace::FuturamaFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>&)
    : panel (picture ("panel_jpg")), knobFilm (film ("knob_jpg", 45.0f)),
      volume1 (s, pre + "volume1", knobFilm), volume2 (s, pre + "volume2", knobFilm), tone (s, pre + "tone", knobFilm),
      power (s, "power", film ("lamp_jpg", 31.0f, 10.0f)),
      input1 (s, pre + "input", film ("jack1_jpg", 27.0f, 6.0f), 0), input2 (s, pre + "input", film ("jack2_jpg", 27.0f, 6.0f), 1)
{
    volume1.slider.setTooltip ("Volume 1: the level of input 1. With nothing in input 1 it still loads input 2: the lower it is, the quieter the amp");
    volume2.slider.setTooltip ("Volume 2: the level of input 2. With nothing in input 2 it still loads input 1: the lower it is, the quieter the amp");
    tone.slider.setTooltip ("Tone: takes the top away towards 0. On the old amp the mains switch was at the end of its travel; here it is the red lamp");
    input1.setTooltip ("Input 1. Click to plug or unplug the lead; with both jacks in use the two volumes add up");
    input2.setTooltip ("Input 2, the same as input 1. Click to plug or unplug the lead; with both jacks in use the two volumes add up");
    power.setTooltip ("Mains: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
    for (Component* c : std::initializer_list<Component*> { &volume1, &volume2, &tone, &input1, &input2, &power }) addAndMakeVisible (c);
}

void FuturamaFace::paint (Graphics& g)
{
    if (panel.isValid()) g.drawImage (panel, getLocalBounds().toFloat()); else g.fillAll (Colour (0xff18191c));
}

// Blender: blender/futurama/fut_front.py, same px
void FuturamaFace::resized()
{
    auto at = [] (Component& c, int x, int y, int half) { c.setBounds (x - half, y - half, 2 * half, 2 * half); };
    at (volume1, 438, 122, 48); at (volume2, 612, 122, 48); at (tone, 786, 122, 48);
    at (power, 288, 122, 32); at (input1, 936, 122, 28); at (input2, 1044, 122, 28);
}
