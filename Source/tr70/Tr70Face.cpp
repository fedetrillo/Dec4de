#include "Tr70Face.h"
#include "Tr70Img.h"

using namespace juce;

namespace
{
    const Colour ink (0xff18181a);

    Image load (const char* name)
    {
        int n = 0; auto* d = Tr70Img::getNamedResource (name, n);
        return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
    }
    // a piece of a render with its edges faded out, so that its shadow has no border on the plate
    Image softPiece (const Image& src)
    {
        Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
        { Graphics g (im); g.drawImageAt (src, 0, 0); }
        Image::BitmapData bd (im, Image::BitmapData::readWrite);
        for (int y = 0; y < im.getHeight(); ++y)
            for (int x = 0; x < im.getWidth(); ++x)
            {
                const float t = jlimit (0.0f, 1.0f, ((float) jmin (jmin (x, im.getWidth() - 1 - x), jmin (y, im.getHeight() - 1 - y)) + 0.5f) / 14.0f);
                if (t < 1.0f) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (t * t * (3.0f - 2.0f * t)));
            }
        return im;
    }
    // rendered square cells stacked vertically (or just one), each with its edge faded out in a circle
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

// ---------------------------------------------------------------------------------------------- TrKnob
TrKnob::TrKnob (AudioProcessorValueTreeState& s, const String& id, bool selector) : steps (selector), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    if (steps) slider.setMouseDragSensitivity (90);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
TrKnob::~TrKnob() { slider.setLookAndFeel (nullptr); }
void TrKnob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void TrKnob::paint (Graphics& g)
{
    if (film.isValid())
    {
        const int cell = film.getWidth(), frames = film.getHeight() / cell;
        const double turn = steps ? 0.5 + (slider.getValue() - 1.0) * 38.0 / 270.0 : slider.valueToProportionOfLength (slider.getValue());
        const int i = jlimit (0, frames - 1, roundToInt (turn * (frames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), slider.getBounds().toFloat());
    }
    if (steps) return;
    g.setFont (ui::Fonts::get().interMed (10.5f));
    g.setColour (ink.withAlpha (0.8f));
    g.drawText (String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 13), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- TrToggle / TrJack
TrToggle::TrToggle (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void TrToggle::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void TrToggle::paint (Graphics& g) { if (on) g.drawImage (up, getLocalBounds().toFloat()); }
void TrToggle::resized() { if (on3d.isValid()) up = softPiece (on3d.getClippedImage (getBounds() * 2)); }

TrJack::TrJack (AudioProcessorValueTreeState& s, const String& channelId, const String& lowId, int ch, bool isLow)
    : channel (ch), low (isLow),
      chAtt (*s.getParameter (channelId), [this] (float v) { routed = roundToInt (v); repaint(); }, nullptr),
      lowAtt (*s.getParameter (lowId), [this] (float v) { lowOn = v > 0.5f; repaint(); }, nullptr) { chAtt.sendInitialUpdate(); lowAtt.sendInitialUpdate(); }
void TrJack::mouseDown (const MouseEvent&)
{
    if (routed != 2 || lowOn == low) chAtt.setValueAsCompleteGesture ((float) channel);      // with both plugged in, HIGH / LOW moves the pair
    lowAtt.setValueAsCompleteGesture (low ? 1.0f : 0.0f);
}
void TrJack::paint (Graphics& g) { if ((routed == channel || routed == 2) && lowOn == low) g.drawImage (plugged, getLocalBounds().toFloat()); }

// ---------------------------------------------------------------------------------------------- the front
Tr70Face::Tr70Face (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& volts) : apvts (s), prefix (pre), supply (volts)
{
    panelImg = load ("panel_jpg"); onImg = load ("panel_on_jpg");
    const auto film = roundCells (load ("knob_jpg"));
    struct K { const char *id, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "vol1", "Volume of channel 1. It turns the first amplifier's gain down as well as the signal, as in the original" },
             { "bass1", "Bass of channel 1" }, { "medium1", "Medium of channel 1: flat at 10, and a deep cut round 1 kHz as you turn it down" }, { "treble1", "Treble of channel 1" },
             { "vol2", "Volume of channel 2. It has about five times the gain of channel 1, and distorts in the upper third" },
             { "bass2", "Bass of channel 2" }, { "medium2", "Medium of channel 2: flat at 10, and a deep cut round 1 kHz as you turn it down" }, { "treble2", "Treble of channel 2" },
             { "reverb", "Spring reverb. It never goes through the Sferasound, so with channel 1 it stays still behind the moving sound" },
             { "send", "Which channel feeds the reverb: 1, both, or 2" },
             { "speed", "Sferasound speed while it is on SLOW: 0.55 to about 5 Hz. FAST ignores it" } })
    {
        auto* n = knobs.add (new TrKnob (s, pre + k.id, knobs.size() == kSend));
        n->film = film;
        n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    for (auto& k : std::initializer_list<K> {
             { "sfera", "Sferasound: the electronic rotating speaker, on channel 1 only. Off = channel 1 goes straight through, a little louder" },
             { "fast", "Slow or fast rotor. It takes about two seconds to speed up and four to slow down" },
             { "power", "Mains: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)" } })
    {
        const String id (k.id);
        auto* n = toggles.add (new TrToggle (s, id == "power" ? id : pre + id));
        n->on3d = onImg; n->setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    for (int i = 0; i < 4; ++i)
    {
        auto* j = jacks.add (new TrJack (s, pre + "channel", pre + "low", i / 2, i % 2 == 1));
        j->setBounds ((i / 2 == 0 ? 70 : 418) - 30, (i % 2 == 0 ? 118 : 186) - 28, 60, 60);        // a little low, for the plug's shadow
        if (onImg.isValid()) j->plugged = roundCells (onImg.getClippedImage (j->getBounds() * 2));
        j->setTooltip (String ("Channel ") + String (i / 2 + 1) + (i % 2 ? ", LOW: about 8 dB quieter, for loud pickups and keyboards" : ", HIGH: the normal guitar input") + ". INPUT below the front can also feed both channels");
        addAndMakeVisible (j);
    }
}

void Tr70Face::tick()
{
    const float g = toggles[2]->on ? jlimit (0.0f, 1.0f, supply.load() / 20.0f) : 0.0f;
    if (std::abs (g - glow) > 0.01f) { glow = g; repaint (lamp); }
    const int ch = roundToInt (apvts.getRawParameterValue (prefix + "channel")->load());
    const bool rotor = apvts.getRawParameterValue (prefix + "sfera")->load() > 0.5f, fast = apvts.getRawParameterValue (prefix + "fast")->load() > 0.5f;
    for (int i = 0; i < 8; ++i) knobs[i]->setAlpha ((i < 4 ? ch != 1 : ch != 0) ? 1.0f : 0.8f);      // the channel nothing is plugged into
    knobs[10]->setAlpha (ch != 1 && rotor && ! fast ? 1.0f : 0.8f);
}

void Tr70Face::paint (Graphics& g)
{
    g.drawImage (panelImg, getLocalBounds().toFloat());
    if (glow > 0.0f && onImg.isValid()) { g.setOpacity (glow); g.drawImage (onImg.getClippedImage (lamp * 2), lamp.toFloat()); }
}

// Blender: blender/tr70/tr_front.py, same px
void Tr70Face::resized()
{
    const int x[] { 136, 202, 268, 334, 484, 550, 616, 682, 782, 856, 946 };
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (x[i] - 28, 152 - 28, 56, 69);
    const Point<int> t[] { { 1006, 152 }, { 1056, 152 }, { 1226, 192 } };
    for (int i = 0; i < toggles.size(); ++i) toggles[i]->setBounds (t[i].x - 20, t[i].y - 28, 40, 66);
}
