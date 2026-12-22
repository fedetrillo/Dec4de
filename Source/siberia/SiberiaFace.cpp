#include "SiberiaFace.h"
#include "SiberiaImg.h"

using namespace juce;

namespace
{
Image picture (const char* name)
{
    int n = 0; auto* d = SiberiaImg::getNamedResource (name, n);
    return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
}
Image strip (const char* name)
{
    int n = 0; auto* d = SiberiaImg::getNamedResource (name, n);
    return d != nullptr ? loadRoundFilmStrip (d, n) : Image();
}
const Rectangle<int> window { 860, 50, 148, 174 }, lamp { 1218, 146, 52, 52 };
const Point<float> leds[] { { 918, 240 }, { 950, 240 } };
}

// ---------------------------------------------------------------------------------------------- SbKnob
SbKnob::SbKnob (AudioProcessorValueTreeState& s, const String& id, const Image& f) : film (f), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
SbKnob::~SbKnob() { slider.setLookAndFeel (nullptr); }
void SbKnob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void SbKnob::paint (Graphics& g)
{
    if (film.isValid())
    {
        const int cell = film.getWidth(), frames = film.getHeight() / cell;
        const int i = jlimit (0, frames - 1, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (frames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), slider.getBounds().toFloat());
    }
    g.setFont (ui::Fonts::get().interMed (11.0f)); g.setColour (Colour (0xffdedbc8));
    g.drawText (String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 14), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- SbToggle
SbToggle::SbToggle (AudioProcessorValueTreeState& s, const String& id, const Image& f, bool inv)
    : film (f), invert (inv), att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void SbToggle::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void SbToggle::paint (Graphics& g)
{
    if (! film.isValid()) return;
    const int cell = film.getWidth();
    g.drawImage (film.getClippedImage ({ 0, on != invert ? cell : 0, cell, cell }), getLocalBounds().toFloat());
}

// ---------------------------------------------------------------------------------------------- the front
SiberiaFace::SiberiaFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>&)
    : apvts (s), panel (picture ("panel_jpg")), lit (picture ("panel_on_jpg")), knobFilm (strip ("knob_jpg")), toggleFilm (strip ("toggle_jpg")),
      volume (s, pre + "volume", knobFilm), bass (s, pre + "bass", knobFilm), lomid (s, pre + "lomid", knobFilm), himid (s, pre + "himid", knobFilm), treble (s, pre + "treble", knobFilm),
      bright (s, pre + "bright", strip ("bright_jpg"), false), standby (s, pre + "standby", toggleFilm, true), power (s, "power", toggleFilm, false)
{
    volume.slider.setTooltip ("Volume, between the valve and the transistors. High settings reach the 50 V rails, where the power amp clips hard");
    bass.slider.setTooltip ("Bass: how much of everything up to the low mids goes through. Nothing in this amp boosts: each knob lets its own band in");
    lomid.slider.setTooltip ("Lo mid: how much of the band around 400 Hz goes through");
    himid.slider.setTooltip ("Hi mid: how much of the band around 1.5 kHz goes through");
    treble.slider.setTooltip ("Treble: how much of the top goes through. With all four at 0 the amp is silent; with all four on 10 it is flat, and loudest");
    bright.setTooltip ("Bright: a small capacitor across VOLUME lets the highs past it. The lower the volume, the more it does");
    standby.setTooltip ("Standby: lever down disconnects the speaker");
    power.setTooltip ("Mains: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
    for (Component* c : std::initializer_list<Component*> { &volume, &bass, &lomid, &himid, &treble, &bright, &standby, &power }) addAndMakeVisible (c);
    tick();
}

void SiberiaFace::tick()
{
    const bool on = apvts.getRawParameterValue ("power")->load() > 0.5f;
    const float to = on ? 1.0f : 0.0f, was = warm;
    warm = warm < 0.0f ? to : std::abs (to - warm) < 0.01f ? to : warm + 0.08f * (to - warm);      // a heater takes its time
    if (warm != was) { repaint (window); repaint (lamp); }
    const float g = on && lfo != nullptr ? jlimit (0.0f, 1.0f, lfo->load()) : 0.0f, had = green;
    green = g > green ? g : green + 0.35f * (g - green);
    if (green < 0.01f) green = 0.0f;
    if (green != had) for (auto& p : leds) repaint (Rectangle<float> (36, 36).withCentre (p).toNearestInt());
}

void SiberiaFace::paint (Graphics& g)
{
    g.setOpacity (1.0f);
    if (panel.isValid()) g.drawImage (panel, getLocalBounds().toFloat()); else g.fillAll (Colour (0xff4a5136));
    if (lit.isValid())
    {
        g.setOpacity (jlimit (0.0f, 1.0f, warm));
        g.drawImage (lit.getClippedImage (window * 2), window.toFloat());
        if (apvts.getRawParameterValue ("power")->load() > 0.5f) { g.setOpacity (1.0f); g.drawImage (lit.getClippedImage (lamp * 2), lamp.toFloat()); }
    }
    if (green > 0.0f)
        for (auto& p : leds)
        {
            const Colour c (0xff58ff6a);
            g.setGradientFill (ColourGradient (c.withAlpha (0.55f * green), p, c.withAlpha (0.0f), p.translated (17, 0), true)); g.fillEllipse (Rectangle<float> (34, 34).withCentre (p));
            g.setColour (c.withAlpha (green)); g.fillEllipse (Rectangle<float> (9, 9).withCentre (p));
            g.setColour (Colours::white.withAlpha (0.6f * green)); g.fillEllipse (Rectangle<float> (4, 4).withCentre (p));
        }
}

// Blender: blender/siberia/sib_front.py, same px
void SiberiaFace::resized()
{
    int x[] { 236, 446, 560, 674, 788 }, i = 0;
    for (auto* k : { &volume, &bass, &lomid, &himid, &treble }) k->setBounds (x[i++] - 46, 172 - 46, 92, 106);
    i = 0; int t[] { 340, 1076, 1168 };
    for (auto* k : { &bright, &standby, &power }) k->setBounds (t[i++] - 34, 172 - 34, 68, 68);
}
