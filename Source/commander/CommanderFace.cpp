#include "CommanderFace.h"
#include "CommanderParams.h"
#include "CommanderImg.h"

using namespace juce;

namespace
{
    const Colour darkInk (0xff18181a), whiteInk (0xffe4e4e0);

    Image load (const char* name)
    {
        int n = 0; auto* d = CommanderImg::getNamedResource (name, n);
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
    // the part of the "all lit" render that lies under a component of the front
    void paintLit (Graphics& g, const Image& lit, const Component& c)
    {
        if (lit.isValid()) g.drawImage (lit.getClippedImage (c.getBounds() * 2), c.getLocalBounds().toFloat());
    }
}

// ---------------------------------------------------------------------------------------------- CmKnob
CmKnob::CmKnob (AudioProcessorValueTreeState& s, const String& id, Colour c) : ink (c), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
CmKnob::~CmKnob() { slider.setLookAndFeel (nullptr); }
void CmKnob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void CmKnob::paint (Graphics& g)
{
    if (film.isValid())
    {
        const int cell = film.getWidth(), frames = film.getHeight() / cell;
        const int i = jlimit (0, frames - 1, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (frames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), slider.getBounds().toFloat());
    }
    g.setFont (ui::Fonts::get().interMed (10.5f));
    g.setColour (ink.withAlpha (0.85f));
    g.drawText (valueText ? valueText (slider.getValue()) : String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 13), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- CmKey / CmJack
CmKey::CmKey (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void CmKey::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void CmKey::paint (Graphics& g) { if (on) paintLit (g, lit, *this); }

CmJack::CmJack (AudioProcessorValueTreeState& s, const String& id, int ch)
    : channel (ch), att (*s.getParameter (id), [this] (float v) { routed = roundToInt (v); repaint(); }, nullptr) { att.sendInitialUpdate(); }
void CmJack::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture ((float) channel); }
void CmJack::paint (Graphics& g) { if (routed == channel || routed == 2) g.drawImage (plugged, getLocalBounds().toFloat()); }

// ---------------------------------------------------------------------------------------------- the front
CommanderFace::CommanderFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& hv)
    : apvts (s), prefix (pre), supply (hv), jackI (s, pre + "channel", 0), jackII (s, pre + "channel", 1),
      syncAtt (s, pre + "vibsync", syncBtn), phaseAtt (s, pre + "phase", phaseBtn)
{
    panelImg = load ("panel_jpg");
    const auto lit = load ("panel_on_jpg"), light = roundCells (load ("knob_light_jpg")), dark = roundCells (load ("knob_dark_jpg"));
    struct K { const char *id, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "vol1", "Volume of input I: the plain channel, straight to the master. It sits ahead of the first transistor, so high settings make the preamp itself fuzz" },
             { "treble1", "Treble of input I" }, { "bass1", "Bass of input I" },
             { "vol2", "Volume of input II: the channel with the vibrato and the reverb" },
             { "treble2", "Treble of input II" }, { "bass2", "Bass of input II" },
             { "vibrato", "Vibrato depth, input II only (it is a tremolo, as on most amps of its time). A transistor works as a resistor that opens and closes; at the top it chops, and gets louder" },
             { "speed", "Vibrato speed: 3.5 to 9 Hz, the range of the original oscillator" },
             { "reverb", "Reverb, input II only. The amp has a socket for an external echo or reverb unit; here a spring tank is plugged into it" },
             { "master", "Master volume, ahead of the driver transistor and the valves" } })
    {
        const bool top = knobs.size() < 3;
        auto* n = knobs.add (new CmKnob (s, pre + k.id, top ? darkInk : whiteInk));
        n->film = top ? light : dark;
        n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    knobs[7]->valueText = [this] (double v) { return syncBtn.getToggleState() ? String (commanderkit::divName (commanderkit::divIndex ((float) v))) : String (v, 1); };
    for (auto& k : std::initializer_list<K> {
             { "bright1", "Bright, input I: the guitar filter of the leaflet, about 12 dB more from 2 kHz up" },
             { "bright2", "Bright, input II: the guitar filter of the leaflet, about 12 dB more from 2 kHz up" },
             { "beat", "Beat: takes the lows and the very top away and leaves the middle, for both inputs" },
             { "standby", "Stand by: cuts the high tension. The note dies away as the capacitors drain, and comes back when you release it" },
             { "power", "Mains: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)" } })
    {
        const String id (k.id);
        auto* n = keys.add (new CmKey (s, id == "power" ? id : pre + id));
        n->lit = lit; n->setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    if (lit.isValid())
    {
        jackI.plugged = roundCells (lit.getClippedImage (jackRect (0) * 2));
        jackII.plugged = roundCells (lit.getClippedImage (jackRect (1) * 2));
    }
    jackI.setTooltip ("Input I: plug the guitar in here. INPUT below the front can also feed both");
    jackII.setTooltip ("Input II: plug the guitar in here. INPUT below the front can also feed both");
    addAndMakeVisible (jackI); addAndMakeVisible (jackII);
    syncBtn.setTooltip ("Sync: the vibrato follows the DAW's tempo. SPEED then picks a note length, one per mark, from 1/1 to 1/16T, and the loudest point falls on the beat while the DAW plays");
    phaseBtn.setTooltip ("With both inputs: on = they add up. Off = as in the real amp, where they come out in opposite phase and partly cancel");
    for (auto* b : { &syncBtn, &phaseBtn }) { b->setClickingTogglesState (true); b->setLookAndFeel (&smallKey); addAndMakeVisible (b); }
    syncBtn.onStateChange = [this] { knobs[7]->repaint(); };
}
CommanderFace::~CommanderFace() { for (auto* b : { &syncBtn, &phaseBtn }) b->setLookAndFeel (nullptr); }

void CommanderFace::tick()
{
    repaint (eye);
    const int ch = roundToInt (apvts.getRawParameterValue (prefix + "channel")->load());
    phaseBtn.setAlpha (ch == 2 ? 1.0f : 0.5f);
    for (int i = 0; i < 9; ++i) knobs[i]->setAlpha ((i < 3 ? ch != 1 : ch != 0) ? 1.0f : 0.8f);      // the input nothing is plugged into
}

void CommanderFace::paint (Graphics& g)
{
    g.setOpacity (1.0f);
    g.drawImage (panelImg, getLocalBounds().toFloat());

    // the magic band (EM800): two green bars that grow towards each other, and meet when the amp is at full power
    const bool on = apvts.getRawParameterValue ("power")->load() > 0.5f;
    const float glow = on ? jlimit (0.0f, 1.0f, (supply.load() - 80.0f) / 450.0f) : 0.0f;
    if (glow <= 0.0f) return;
    const auto r = eye.toFloat().reduced (5.0f, 5.5f);
    const float lv = drive != nullptr ? jlimit (0.0f, 1.0f, std::sqrt (jmax (0.0f, drive->load()))) : 0.0f, w = r.getWidth() * 0.5f * (0.16f + 0.84f * lv);
    const Colour c (0xff4dffb0);
    g.setColour (c.withAlpha (0.10f * glow)); g.fillRect (r);
    for (auto b : { r.withWidth (w), r.withLeft (r.getRight() - w) })
    {
        g.setColour (c.withAlpha (0.18f * glow)); g.fillRoundedRectangle (b.expanded (2.5f), 3.0f);
        g.setColour (c.withMultipliedBrightness (0.92f).withAlpha (0.9f * glow)); g.fillRect (b);
        g.setColour (Colours::white.withAlpha (0.25f * glow)); g.fillRect (b.withSizeKeepingCentre (b.getWidth(), 2.0f));
    }
}

void CommanderFace::SmallKey::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (b.getToggleState() ? Colour (0xffd8281c) : Colour (over ? 0xff333438 : 0xff232427)); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (whiteInk.withAlpha (0.35f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
}
void CommanderFace::SmallKey::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (whiteInk.withAlpha (b.getToggleState() ? 1.0f : 0.8f));
    g.setFont (ui::Fonts::get().interMed (10.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

// Blender: blender/commander/com_front.py, same px
void CommanderFace::resized()
{
    const int x[] { 235, 345, 455, 235, 345, 455, 620, 730, 885, 1190 };
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (x[i] - 34, (i < 3 ? 99 : 211) - 34, 68, 81);
    for (int i = 0; i < keys.size(); ++i) keys[i]->setBounds (938 + 68 * i - 33, 74, 66, 52);
    jackI.setBounds (jackRect (0)); jackII.setBounds (jackRect (1));
    syncBtn.setBounds (787, 203, 42, 17);
    phaseBtn.setBounds (512, 203, 46, 17);
}
