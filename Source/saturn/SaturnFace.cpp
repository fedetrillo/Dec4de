#include "SaturnFace.h"
#include "SaturnParams.h"
#include "SaturnImg.h"

using namespace juce;

namespace
{
    const Colour whiteInk (0xffeceae2);

    Image load (const char* name)
    {
        int n = 0; auto* d = SaturnImg::getNamedResource (name, n);
        return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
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

// ---------------------------------------------------------------------------------------------- SaKnob
SaKnob::SaKnob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
SaKnob::~SaKnob() { slider.setLookAndFeel (nullptr); }
void SaKnob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void SaKnob::paint (Graphics& g)
{
    if (film.isValid())
    {
        const int cell = film.getWidth(), frames = film.getHeight() / cell;
        const int i = jlimit (0, frames - 1, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (frames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), slider.getBounds().toFloat());
    }
    g.setFont (ui::Fonts::get().interMed (10.5f));
    g.setColour (whiteInk.withAlpha (0.85f));
    g.drawText (valueText ? valueText (slider.getValue()) : String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 14), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- SaSwitch / SaJack
SaSwitch::SaSwitch (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void SaSwitch::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void SaSwitch::paint (Graphics& g) { if (on && lit.isValid()) g.drawImage (lit.getClippedImage (getBounds() * 2), getLocalBounds().toFloat()); }

SaJack::SaJack (AudioProcessorValueTreeState& s, const String& pre, int ch, bool isLow)
    : channel (ch), low (isLow), att (*s.getParameter (pre + "channel"), [this] (float v) { routed = roundToInt (v); repaint(); }, nullptr),
      lowAtt (*s.getParameter (pre + (ch == 0 ? "low1" : "low2")), [this] (float v) { lowNow = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); lowAtt.sendInitialUpdate(); }
void SaJack::mouseDown (const MouseEvent&)
{
    if (routed != 2) att.setValueAsCompleteGesture ((float) channel);      // with both channels in use, only the jack changes
    lowAtt.setValueAsCompleteGesture (low ? 1.0f : 0.0f);
}
void SaJack::paint (Graphics& g) { if ((routed == channel || routed == 2) && lowNow == low) g.drawImage (plugged, getLocalBounds().toFloat()); }

// ---------------------------------------------------------------------------------------------- the front
SaturnFace::SaturnFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& hv)
    : apvts (s), prefix (pre), supply (hv), syncAtt (s, pre + "tremsync", syncBtn)
{
    panelImg = load ("panel_jpg");
    const auto lit = load ("panel_on_jpg"), film = roundCells (load ("knob_jpg"));
    litImg = roundCells (lit.getClippedImage ({ 2 * 1236, 2 * (84 - 26), 104, 104 }));
    struct K { const char *id, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "vol1", "Volume of channel 1, the darker one. The amp gives way very gradually: clean up to about 5" },
             { "treble1", "Treble of channel 1" }, { "bass1", "Bass of channel 1" },
             { "reverb1", "How much of channel 1 goes to the springs. It is taken after VOLUME, so it follows it" },
             { "depth1", "Tremolo depth of channel 1: a lamp shining on a photocell. As in the amp, 0 is not quite off; the footswitch is" },
             { "speed", "Tremolo speed, for both channels: 1.2 to 3.4 Hz, the range of the original oscillator. SYNC goes faster" },
             { "depth2", "Tremolo depth of channel 2" }, { "reverb2", "How much of channel 2 goes to the springs, after its VOLUME" },
             { "bass2", "Bass of channel 2" }, { "treble2", "Treble of channel 2" },
             { "vol2", "Volume of channel 2, the brighter one: a small capacitor keeps its highs when VOLUME is low" } })
    {
        auto* n = knobs.add (new SaKnob (s, pre + k.id));
        n->film = film; n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    knobs[5]->valueText = [this] (double v) { return syncBtn.getToggleState() ? String (saturnkit::divName (saturnkit::divIndex ((float) v))) : String (v, 1); };
    for (auto& k : std::initializer_list<K> {
             { "power", "Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)" },
             { "trempedal", "Footswitch: starts and stops the tremolo of both channels" },
             { "revpedal", "Footswitch: reverb on and off" } })
    {
        const String id (k.id);
        auto* n = switches.add (new SaSwitch (s, id == "power" ? id : pre + id));
        n->lit = lit; n->setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    for (int i = 0; i < 4; ++i)
    {
        auto* j = jacks.add (new SaJack (s, pre, i / 2, i % 2 == 1));
        j->setTooltip (String (i / 2 == 0 ? "Channel 1" : "Channel 2") + (i % 2 ? ", input 2: a little softer and darker" : ", input 1: full level") + ". INPUT below the front can also feed both channels");
        addAndMakeVisible (j);
    }
    syncBtn.setTooltip ("Sync: the tremolo follows the DAW's tempo. SPEED then picks a note length, one per mark, from 1/1 to 1/16T, and the loudest point falls on the beat while the DAW plays");
    syncBtn.setClickingTogglesState (true); syncBtn.setLookAndFeel (&smallKey); addAndMakeVisible (syncBtn);
    syncBtn.onStateChange = [this] { knobs[5]->repaint(); };
    for (int i = 0; i < 4; ++i) jacks[i]->plugged = lit;
    tick();
}
SaturnFace::~SaturnFace() { syncBtn.setLookAndFeel (nullptr); }

void SaturnFace::tick()
{
    const bool on = apvts.getRawParameterValue ("power")->load() > 0.5f;
    const float g = on ? 1.0f - 0.35f * jlimit (0.0f, 1.0f, (72.0f - supply.load()) / 14.0f) : 0.0f;
    if (std::abs (g - glow) > 0.01f) { glow = g; repaint (pilot); }
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (prefix + id)->load(); };
    const int ch = roundToInt (P ("channel"));
    for (int i = 0; i < 11; ++i)
    {
        const bool used = i == 5 ? P ("trempedal") > 0.5f : i < 5 ? ch != 1 : ch != 0;
        knobs[i]->setAlpha (used ? 1.0f : 0.7f);
    }
}

void SaturnFace::paint (Graphics& g)
{
    g.setOpacity (1.0f);
    g.drawImage (panelImg, getLocalBounds().toFloat());
    if (glow > 0.0f && litImg.isValid()) { g.setOpacity (jmin (1.0f, glow)); g.drawImage (litImg, pilot.toFloat()); }
}

void SaturnFace::SmallKey::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (b.getToggleState() ? Colour (0xff1fae52) : Colour (over ? 0xff2c2030 : 0xff1c1420)); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (whiteInk.withAlpha (0.4f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
}
void SaturnFace::SmallKey::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (whiteInk.withAlpha (b.getToggleState() ? 1.0f : 0.8f));
    g.setFont (ui::Fonts::get().interMed (10.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

// Blender: blender/saturn/sat_front.py, same px
void SaturnFace::resized()
{
    const int kx[] { 212, 290, 368, 446, 524, 613, 702, 780, 858, 936, 1014 };
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (kx[i] - 30, 84 - 30, 60, 98);
    const Rectangle<int> sw[] { { 1204, 56, 32, 54 }, { 1050, 208, 66, 50 }, { 1158, 208, 66, 50 } };
    for (int i = 0; i < switches.size(); ++i) switches[i]->setBounds (sw[i]);
    const int jx[] { 98, 148, 1078, 1128 };
    for (int i = 0; i < jacks.size(); ++i)
    {
        const Rectangle<int> r (jx[i] - 22, 84 - 22, 44, 44);
        jacks[i]->setBounds (r);
        if (jacks[i]->plugged.getWidth() > 200) jacks[i]->plugged = roundCells (jacks[i]->plugged.getClippedImage (r * 2));
    }
    syncBtn.setBounds (642, 138, 34, 15);
}
