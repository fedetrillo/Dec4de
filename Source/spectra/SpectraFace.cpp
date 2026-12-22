#include "SpectraFace.h"
#include "SpectraImg.h"

using namespace juce;

namespace
{
    Image load (const char* name)
    {
        int n = 0; auto* d = SpectraImg::getNamedResource (name, n);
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

// ---------------------------------------------------------------------------------------------- S2Knob
S2Knob::S2Knob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
S2Knob::~S2Knob() { slider.setLookAndFeel (nullptr); }
void S2Knob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void S2Knob::paint (Graphics& g)
{
    if (film.isValid())
    {
        const int cell = film.getWidth(), frames = film.getHeight() / cell;
        const int i = jlimit (0, frames - 1, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (frames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), slider.getBounds().toFloat());
    }
    g.setFont (ui::Fonts::get().interMed (10.5f));
    g.setColour (Colour (0xff141416).withAlpha (0.8f));
    g.drawText (String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 13), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- S2Rocker
S2Rocker::S2Rocker (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void S2Rocker::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void S2Rocker::paint (Graphics& g) { if (on && on3d.isValid()) g.drawImage (on3d.getClippedImage (getBounds() * 2), getLocalBounds().toFloat()); }

// ---------------------------------------------------------------------------------------------- the front
SpectraFace::SpectraFace (AudioProcessorValueTreeState& s, const String& pre)
{
    panelImg = load ("panel_jpg");
    const auto onImg = load ("panel_on_jpg"), film = roundCells (load ("knob_jpg"));
    struct K { const char *id, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "volume", "Volume. There is no master: it sits between the two halves of the first valve, and past 4 or 5 the big KT88 pair starts to give in. A capacitor across it keeps the top end bright, more so the lower it is set" },
             { "treble", "Treble" }, { "bass", "Bass" },
             { "contour", "Contour: the mids. At 0 they are scooped out, at 10 they fill in" } })
    {
        auto* n = knobs.add (new S2Knob (s, pre + k.id));
        n->film = film;
        n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    for (auto& k : std::initializer_list<K> {
             { "standby", "Standby: cuts the high tension. The note dies away as the capacitors drain, and comes back when you release it" },
             { "polarity", "Polarity: in the real amp this turned the mains connection over to quieten the hum. Here it turns the sound over, for when the amp is blended with another track" },
             { "power", "Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)" } })
    {
        const String id (k.id);
        auto* n = rockers.add (new S2Rocker (s, id == "power" ? id : pre + id));
        n->on3d = onImg; n->setTooltip (k.tip);
        addAndMakeVisible (n);
    }
}

void SpectraFace::paint (Graphics& g) { g.drawImage (panelImg, getLocalBounds().toFloat()); }

// Blender: blender/spectra/s2_front.py, same px
void SpectraFace::resized()
{
    const int x[] { 272, 390, 508, 626 };
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (x[i] - 34, 209 - 34, 68, 81);
    const int r[] { 1088, 1152, 1216 };
    for (int i = 0; i < rockers.size(); ++i) rockers[i]->setBounds (r[i] - 25, 209 - 40, 50, 80);
}
