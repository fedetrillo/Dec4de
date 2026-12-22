#include "CrocoFace.h"
#include "CrocoParams.h"
#include "CrocoImg.h"

using namespace juce;

namespace
{
    const Colour brownInk (0xff2a1206);
    Image load (const char* name)
    {
        int n = 0; auto* d = CrocoImg::getNamedResource (name, n);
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

// ---------------------------------------------------------------------------------------------- CrKnob
CrKnob::CrKnob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
CrKnob::~CrKnob() { slider.setLookAndFeel (nullptr); }
void CrKnob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void CrKnob::paint (Graphics& g)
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

// ---------------------------------------------------------------------------------------------- CrToggle / CrJack
CrToggle::CrToggle (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void CrToggle::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void CrToggle::paint (Graphics& g) { if (on && lit.isValid()) g.drawImage (lit.getClippedImage (getBounds() * 2), getLocalBounds().toFloat()); }

CrJack::CrJack (AudioProcessorValueTreeState& s, const String& id, int n)
    : number (n), att (*s.getParameter (id), [this] (float v) { routed = roundToInt (v); repaint(); }, nullptr) { att.sendInitialUpdate(); }
void CrJack::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture ((float) number); }
void CrJack::paint (Graphics& g) { if ((routed == number || routed == 2) && plugged.isValid()) g.drawImage (plugged, getLocalBounds().toFloat()); }

// ---------------------------------------------------------------------------------------------- the front
CrocoFace::CrocoFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& volts)
    : apvts (s), prefix (pre), supply (volts), syncAtt (s, pre + "tremsync", syncBtn)
{
    panelImg = load ("panel_jpg"); litImg = load ("panel_on_jpg");
    const auto film = roundCells (load ("knob_jpg"));
    struct K { const char *id, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "vol1", "Volume of jack I. The output transistor clips from about 6 with an ordinary guitar" },
             { "vol2", "Volume of jack II. With nothing in that jack it still loads the other one a little, as in the amp" },
             { "tone", "Tone: how much of the highs goes to ground. The amp is bright by nature, its output does not hold the speaker back" },
             { "speed", "Tremolo speed: about 6 to 10 Hz, the range of the original oscillator" },
             { "depth", "Tremolo depth: gentle up to 7, and from there to 10 it bites the notes in pieces" } })
    {
        auto* n = knobs.add (new CrKnob (s, pre + k.id));
        n->film = film; n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    knobs[3]->valueText = [this] (double v) { return syncBtn.getToggleState() ? String (crocokit::divName (crocokit::divIndex ((float) v))) : String (v, 1); };
    for (auto& k : std::initializer_list<K> {
             { "trem", "Tremolo, the amp's footswitch. It only ever takes volume away: without it the amp is at its loudest" },
             { "power", "Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)" } })
    {
        const String id (k.id);
        auto* n = toggles.add (new CrToggle (s, id == "power" ? id : pre + id));
        n->lit = litImg; n->setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    for (int i = 0; i < 2; ++i)
    {
        auto* j = jacks.add (new CrJack (s, pre + "input", i));
        j->setTooltip ("Plug the guitar in here. The two jacks are alike, each with its own VOLUME; INPUT below the front can also feed both");
        addAndMakeVisible (j);
    }
    syncBtn.setTooltip ("Sync: the tremolo follows the DAW's tempo. SPEED then picks a note length, one per mark, from 1/1 to 1/16T, and the loudest point falls on the beat while the DAW plays");
    syncBtn.setClickingTogglesState (true); syncBtn.setLookAndFeel (&smallKey); addAndMakeVisible (syncBtn);
    syncBtn.onStateChange = [this] { knobs[3]->repaint(); };
    tick();
}
CrocoFace::~CrocoFace() { syncBtn.setLookAndFeel (nullptr); }

void CrocoFace::tick()
{
    const bool on = apvts.getRawParameterValue ("power")->load() > 0.5f;
    const float g = on ? 1.0f - 0.5f * jlimit (0.0f, 1.0f, (25.0f - supply.load()) / 6.0f) : 0.0f;
    if (std::abs (g - glow) > 0.01f) { glow = g; repaint (jewel); }
    const bool trem = apvts.getRawParameterValue (prefix + "trem")->load() > 0.5f;
    for (int i : { 3, 4 }) knobs[i]->setAlpha (trem ? 1.0f : 0.8f);
}

void CrocoFace::paint (Graphics& g)
{
    g.setOpacity (1.0f);
    g.drawImage (panelImg, getLocalBounds().toFloat());
    if (glow > 0.0f && litImg.isValid()) { g.setOpacity (jmin (1.0f, glow)); g.drawImage (litImg.getClippedImage (jewel * 2), jewel.toFloat()); }
}

void CrocoFace::SmallKey::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.8f);
    if (b.getToggleState()) { g.setColour (brownInk); g.fillRoundedRectangle (r, 4.0f); }
    else if (over) { g.setColour (brownInk.withAlpha (0.18f)); g.fillRoundedRectangle (r, 4.0f); }
    g.setColour (brownInk); g.drawRoundedRectangle (r, 4.0f, 1.4f);
}
void CrocoFace::SmallKey::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? Colour (0xfff0c050) : brownInk);
    g.setFont (ui::Fonts::get().interMed (11.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

// Blender: blender/croco/cr_front.py, same px
void CrocoFace::resized()
{
    const int kx[] { 262, 404, 546, 720, 862 };
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (kx[i] - 41, 138 - 41, 82, 138);
    toggles[0]->setBounds (1000 - 24, 98, 48, 83); toggles[1]->setBounds (1204 - 24, 98, 48, 83);
    for (int i = 0; i < jacks.size(); ++i)
    {
        const Rectangle<int> r (122 - 34, (i == 0 ? 98 : 184) - 34, 68, 68);
        jacks[i]->setBounds (r); jacks[i]->plugged = roundCells (litImg.getClippedImage (r * 2));
    }
    syncBtn.setBounds (770, 205, 42, 18);
}
