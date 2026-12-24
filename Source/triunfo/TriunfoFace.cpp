#include "TriunfoFace.h"
#include "TriunfoParams.h"
#include "TriunfoImg.h"

using namespace juce;

namespace
{
    const Colour brownInk (0xff2a1206);
    Image load (const char* name)
    {
        int n = 0; auto* d = TriunfoImg::getNamedResource (name, n);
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

// ---------------------------------------------------------------------------------------------- TfKnob
TfKnob::TfKnob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
TfKnob::~TfKnob() { slider.setLookAndFeel (nullptr); }
void TfKnob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void TfKnob::paint (Graphics& g)
{
    if (film.isValid())
    {
        const int cell = film.getWidth(), frames = film.getHeight() / cell;
        const int i = jlimit (0, frames - 1, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (frames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), slider.getBounds().toFloat());
    }
    g.setFont (ui::Fonts::get().interMed (12.0f));
    g.setColour (brownInk);
    g.drawText (valueText ? valueText (slider.getValue()) : String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 14), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- TfJack
TfJack::TfJack (AudioProcessorValueTreeState& s, const String& id, int n)
    : number (n), att (*s.getParameter (id), [this] (float v) { routed = roundToInt (v); repaint(); }, nullptr) { att.sendInitialUpdate(); }
void TfJack::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture ((float) number); }
void TfJack::paint (Graphics& g) { if (routed == number && plugged.isValid()) g.drawImage (plugged, getLocalBounds().toFloat()); }

// ---------------------------------------------------------------------------------------------- the front
TriunfoFace::TriunfoFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& volts)
    : apvts (s), prefix (pre), supply (volts), syncAtt (s, pre + "tremsync", syncBtn), power (s)
{
    panelImg = load ("panel_jpg"); litImg = load ("panel_on_jpg");
    const auto film = roundCells (load ("knob_jpg"));
    struct K { const char *id, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "volume", "Volume. The two output valves give in at about 3 with an ordinary guitar, and there is no feedback to hide it" },
             { "tone", "Tone: one way the highs jump past VOLUME, the other way they go to ground. The lower the volume, the more the bright side does" },
             { "reverb", "Reverb volume: how much of the springs comes back. Their last valve has almost no bias, so loud notes splash and quiet ones hardly do" },
             { "speed", "Tremolo speed: about 3 to 8 Hz, the range of the original oscillator" },
             { "depth", "Tremolo depth: it moves the bias of the output valves. 0 = off, as on the amp; a third of the way is a sway, all the way up it shuts them off" } })
    {
        auto* n = knobs.add (new TfKnob (s, pre + k.id));
        n->film = film; n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    knobs[3]->valueText = [this] (double v) { return syncBtn.getToggleState() ? String (triunfokit::divName (triunfokit::divIndex ((float) v))) : String (v, 1); };
    for (int i = 0; i < 2; ++i)
    {
        auto* j = jacks.add (new TfJack (s, pre + "input", i));
        j->setTooltip (i == 0 ? "Plug in here: full level" : "Plug in here: half the level, for a cleaner sound");
        addAndMakeVisible (j);
    }
    syncBtn.setTooltip ("Sync: the tremolo follows the DAW's tempo. SPEED then picks a note length, one per mark, from 1/1 to 1/16T, and the loudest point falls on the beat while the DAW plays");
    syncBtn.setClickingTogglesState (true); syncBtn.setLookAndFeel (&smallKey); addAndMakeVisible (syncBtn);
    syncBtn.onStateChange = [this] { knobs[3]->repaint(); };
    tick();
}
TriunfoFace::~TriunfoFace() { syncBtn.setLookAndFeel (nullptr); }

void TriunfoFace::tick()
{
    const bool on = power.isOn();
    const float g = on ? 1.0f - 0.5f * jlimit (0.0f, 1.0f, (306.0f - supply.load()) / 60.0f) : 0.0f;
    if (std::abs (g - glow) > 0.01f) { glow = g; repaint (jewel); }
    const bool trem = apvts.getRawParameterValue (prefix + "trem")->load() > 0.5f;
    for (int i : { 3, 4 }) knobs[i]->setAlpha (trem ? 1.0f : 0.8f);
}

void TriunfoFace::mouseDown (const MouseEvent& e) { if (jewel.contains (e.getPosition())) { power.toggle(); tick(); } }
void TriunfoFace::mouseMove (const MouseEvent& e) { setMouseCursor (jewel.contains (e.getPosition()) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor); }

void TriunfoFace::paint (Graphics& g)
{
    g.setOpacity (1.0f);
    g.drawImage (panelImg, getLocalBounds().toFloat());
    if (glow > 0.0f && litImg.isValid()) { g.setOpacity (jmin (1.0f, glow)); g.drawImage (litImg.getClippedImage (jewel * 2), jewel.toFloat()); }
}

void TriunfoFace::SmallKey::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.8f);
    if (b.getToggleState()) { g.setColour (brownInk); g.fillRoundedRectangle (r, 4.0f); }
    else if (over) { g.setColour (brownInk.withAlpha (0.18f)); g.fillRoundedRectangle (r, 4.0f); }
    g.setColour (brownInk); g.drawRoundedRectangle (r, 4.0f, 1.4f);
}
void TriunfoFace::SmallKey::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? Colour (0xfff0c050) : brownInk);
    g.setFont (ui::Fonts::get().interMed (11.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

// Blender: blender/triunfo/tf_front.py, same px
void TriunfoFace::resized()
{
    const int kx[] { 250, 440, 630, 840, 1030 };
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (kx[i] - 56, 166 - 56, 112, 151);
    for (int i = 0; i < jacks.size(); ++i)
    {
        const Rectangle<int> r (116 - 38, (i == 0 ? 112 : 220) - 38, 76, 76);
        jacks[i]->setBounds (r); jacks[i]->plugged = roundCells (litImg.getClippedImage (r * 2));
    }
    syncBtn.setBounds (914, 230, 42, 18);
}
