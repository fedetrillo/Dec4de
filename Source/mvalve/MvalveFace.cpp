#include "MvalveFace.h"
#include "MvalveImg.h"

using namespace juce;

namespace
{
    Image load (const char* name)
    {
        int n = 0; auto* d = MvalveImg::getNamedResource (name, n);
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

// ---------------------------------------------------------------------------------------------- MvKnob
MvKnob::MvKnob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
MvKnob::~MvKnob() { slider.setLookAndFeel (nullptr); }
void MvKnob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void MvKnob::paint (Graphics& g)
{
    if (film.isValid())
    {
        const int cell = film.getWidth(), frames = film.getHeight() / cell;
        const int i = jlimit (0, frames - 1, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (frames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), slider.getBounds().toFloat());
    }
    g.setFont (ui::Fonts::get().interMed (10.5f));
    g.setColour (Colour (0xffd8d8d4).withAlpha (0.75f));
    g.drawText (String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 13), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- MvRocker
MvRocker::MvRocker (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void MvRocker::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void MvRocker::paint (Graphics& g) { if (on && on3d.isValid()) g.drawImage (on3d.getClippedImage (getBounds() * 2), getLocalBounds().toFloat()); }

// ---------------------------------------------------------------------------------------------- the front
MvalveFace::MvalveFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& volts) : supply (volts)
{
    panelImg = load ("panel_jpg"); onImg = load ("panel_on_jpg");
    const auto film = roundCells (load ("knob_jpg"));
    struct K { const char *id, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "drive", "Drive of the tube channel: how hard the valve is hit. The valve runs on about 40 volts, so it gives in early" },
             { "master", "Volume of the tube channel, after the valve. In its upper third the output stage starts to clip as well" },
             { "hi1", "Treble of the tube channel" }, { "mid1", "Middle of the tube channel" }, { "lo1", "Bass of the tube channel" },
             { "vol", "Volume of the clean channel. No valve in it: it stays clean until past the middle" },
             { "hi2", "Treble of the clean channel" }, { "mid2", "Middle of the clean channel" }, { "lo2", "Bass of the clean channel" },
             { "reverb", "Spring reverb, for both channels" } })
    {
        auto* n = knobs.add (new MvKnob (s, pre + k.id));
        n->film = film;
        n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    for (auto& k : std::initializer_list<K> {
             { "tube", "Channel: up = TUBE, down = CLEAN" },
             { "mix", "Mix: both channels at once, whatever the switch on its left says" },
             { "power", "Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)" } })
    {
        const String id (k.id);
        auto* n = rockers.add (new MvRocker (s, id == "power" ? id : pre + id));
        n->on3d = onImg; n->setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    tick();
}

void MvalveFace::tick()
{
    const bool tube = rockers[0]->on || rockers[1]->on, clean = ! rockers[0]->on || rockers[1]->on;
    const float g = rockers[2]->on ? jlimit (0.0f, 1.0f, supply.load() / 30.0f) : 0.0f, r = tube ? g : 0.0f;
    if (std::abs (g - green) > 0.01f) { green = g; repaint (greenLamp); }
    if (std::abs (r - red) > 0.01f) { red = r; repaint (redLamp); }
    for (int i = 0; i < 9; ++i) knobs[i]->setAlpha ((i < 5 ? tube : clean) ? 1.0f : 0.6f);      // the channel that is not in use
}

void MvalveFace::paint (Graphics& g)
{
    g.drawImage (panelImg, getLocalBounds().toFloat());
    if (! onImg.isValid()) return;
    if (green > 0.0f) { g.setOpacity (green); g.drawImage (onImg.getClippedImage (greenLamp * 2), greenLamp.toFloat()); }
    if (red > 0.0f) { g.setOpacity (red); g.drawImage (onImg.getClippedImage (redLamp * 2), redLamp.toFloat()); }
}

// Blender: blender/mvalve/mv_front.py, same px
void MvalveFace::resized()
{
    const int x[] { 280, 352, 424, 496, 568, 676, 748, 820, 892, 1012 };
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (x[i] - 27, 134 - 27, 54, 74);
    const int r[] { 74, 136, 1240 };
    for (int i = 0; i < rockers.size(); ++i) rockers[i]->setBounds (r[i] - 21, 134 - 35, 42, 70);
}
