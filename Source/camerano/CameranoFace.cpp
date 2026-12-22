#include "CameranoFace.h"
#include "CameranoParams.h"
#include "CameranoImg.h"

using namespace juce;

namespace
{
    const Colour whiteInk (0xffeceae2);

    Image load (const char* name)
    {
        int n = 0; auto* d = CameranoImg::getNamedResource (name, n);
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
    // the light of the two lamps on the plate: a strip of the "all on" render that fades out downwards
    Image lampStrip (const Image& lit)
    {
        if (! lit.isValid()) return {};
        const int h = 150;
        Image im (Image::ARGB, lit.getWidth(), h, true);
        { Graphics g (im); g.drawImageAt (lit, 0, 0); }
        Image::BitmapData bd (im, Image::BitmapData::readWrite);
        for (int y = 60; y < h; ++y)
        {
            const float t = 1.0f - (float) (y - 60) / (float) (h - 60);
            for (int x = 0; x < im.getWidth(); ++x) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (t));
        }
        return im;
    }
}

// ---------------------------------------------------------------------------------------------- CaKnob
CaKnob::CaKnob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
CaKnob::~CaKnob() { slider.setLookAndFeel (nullptr); }
void CaKnob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void CaKnob::paint (Graphics& g)
{
    if (film.isValid())
    {
        const int cell = film.getWidth(), frames = film.getHeight() / cell;
        const int i = jlimit (0, frames - 1, roundToInt (slider.valueToProportionOfLength (slider.getValue()) * (frames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), slider.getBounds().toFloat());
    }
    g.setFont (ui::Fonts::get().interMed (10.5f));
    g.setColour (whiteInk.withAlpha (0.85f));
    g.drawText (valueText ? valueText (slider.getValue()) : String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 13), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- CaSwitch / CaJack
CaSwitch::CaSwitch (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void CaSwitch::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void CaSwitch::paint (Graphics& g) { if (on && lit.isValid()) g.drawImage (lit.getClippedImage (getBounds() * 2), getLocalBounds().toFloat()); }

CaJack::CaJack (AudioProcessorValueTreeState& s, const String& pre, int ch, bool isLow)
    : channel (ch), low (isLow), att (*s.getParameter (pre + "channel"), [this] (float v) { routed = roundToInt (v); repaint(); }, nullptr),
      lowAtt (*s.getParameter (pre + (ch == 0 ? "low1" : "low2")), [this] (float v) { lowNow = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); lowAtt.sendInitialUpdate(); }
void CaJack::mouseDown (const MouseEvent&)
{
    if (routed != 2) att.setValueAsCompleteGesture ((float) channel);      // with both channels in use, only the jack changes
    lowAtt.setValueAsCompleteGesture (low ? 1.0f : 0.0f);
}
void CaJack::paint (Graphics& g) { if ((routed == channel || routed == 2) && lowNow == low) g.drawImage (plugged, getLocalBounds().toFloat()); }

// ---------------------------------------------------------------------------------------------- the front
CameranoFace::CameranoFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& hv)
    : apvts (s), prefix (pre), supply (hv), syncAtt (s, pre + "tremsync", syncBtn)
{
    panelImg = load ("panel_jpg");
    const auto lit = load ("panel_on_jpg"), film = roundCells (load ("knob_jpg"));
    litImg = lampStrip (lit);
    struct K { const char *id, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "vol1", "Volume of channel I: two pots on one shaft, one ahead of the second transistor and one after it, so it opens late and fast. The reverb is taken between the two" },
             { "vol2", "Volume of channel II, the louder one. The output transistors clip early: jack 1 and VOLUME near 1 for clean sounds" },
             { "treble", "Treble of channel II" }, { "bass", "Bass of channel II" },
             { "reverb", "Reverb, channel I only, as in the amp. It is fed ahead of the second half of VOLUME: with VOLUME low it gets wetter" },
             { "speed", "Tremolo speed: 3 to 8 Hz, the range of the original oscillator" },
             { "depth", "Tremolo depth. It moves the bias of a transistor: gentle up to 6, and it chops the sound off at 10" } })
    {
        auto* n = knobs.add (new CaKnob (s, pre + k.id));
        n->film = film; n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    knobs[5]->valueText = [this] (double v) { return syncBtn.getToggleState() ? String (cameranokit::divName (cameranokit::divIndex ((float) v))) : String (v, 1); };
    for (auto& k : std::initializer_list<K> {
             { "organ", "Channel I. NORMAL: the full sound. ORGAN: only what the three tabs let through" },
             { "tabbass", "Bass tab, works with the switch on ORGAN: the lows, below about 300 Hz" },
             { "tabmedium", "Medium tab, works with the switch on ORGAN: from about 700 Hz up, gently" },
             { "tabtreble", "Treble tab, works with the switch on ORGAN: thin and bright. With no tab down, channel I is silent" },
             { "trem1", "Sends channel I through the tremolo. The way through it is thinner in the lows, as in the amp" },
             { "trem2", "Sends channel II through the tremolo. The way through it is thinner in the lows, as in the amp" },
             { "power", "Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)" },
             { "trempedal", "Footswitch, T: starts and stops the tremolo" },
             { "revpedal", "Footswitch, R: reverb on and off" } })
    {
        const String id (k.id);
        auto* n = switches.add (new CaSwitch (s, id == "power" ? id : pre + id));
        n->lit = lit; n->setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    for (int i = 0; i < 4; ++i)
    {
        auto* j = jacks.add (new CaJack (s, pre, i / 2, i == 1 || i == 2));
        j->setTooltip (String (i / 2 == 0 ? "Channel I" : "Channel II") + (i == 1 || i == 2 ? ", jack 1: about 14 dB less, for loud pickups and cleaner sounds" : ", jack 2: full level")
                       + ". INPUT below the front can also feed both channels");
        addAndMakeVisible (j);
    }
    syncBtn.setTooltip ("Sync: the tremolo follows the DAW's tempo. SPEED then picks a note length, one per mark, from 1/1 to 1/16T, and the loudest point falls on the beat while the DAW plays");
    syncBtn.setClickingTogglesState (true); syncBtn.setLookAndFeel (&smallKey); addAndMakeVisible (syncBtn);
    syncBtn.onStateChange = [this] { knobs[5]->repaint(); };
    for (int i = 0; i < 4; ++i) jacks[i]->plugged = lit;
    tick();
}
CameranoFace::~CameranoFace() { syncBtn.setLookAndFeel (nullptr); }

void CameranoFace::tick()
{
    const bool on = apvts.getRawParameterValue ("power")->load() > 0.5f;
    const float g = on ? 1.0f - 0.35f * jlimit (0.0f, 1.0f, (59.0f - supply.load()) / 12.0f) : 0.0f;
    if (std::abs (g - glow) > 0.01f) { glow = g; repaint (0, 0, getWidth(), 75); }
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (prefix + id)->load() > 0.5f; };
    const int ch = roundToInt (apvts.getRawParameterValue (prefix + "channel")->load());
    const bool trem = (ch != 1 && P ("trem1")) || (ch != 0 && P ("trem2"));
    const bool used[] { ch != 1, ch != 0, ch != 0, ch != 0, ch != 1, trem, trem };
    for (int i = 0; i < 7; ++i) knobs[i]->setAlpha (used[i] ? 1.0f : 0.75f);
    for (int i = 1; i < 4; ++i) switches[i]->setAlpha (ch != 1 && P ("organ") ? 1.0f : 0.6f);
}

void CameranoFace::paint (Graphics& g)
{
    g.setOpacity (1.0f);
    g.drawImage (panelImg, getLocalBounds().toFloat());
    if (glow > 0.0f && litImg.isValid())
        for (int x : { 420, 900 })          // each lamp and the light it throws on the plate
        {
            Graphics::ScopedSaveState keep (g); g.reduceClipRegion (x - 130, 0, 260, 75);
            g.setOpacity (jmin (1.0f, glow)); g.drawImage (litImg, Rectangle<float> (0, 0, 1320, 75));
        }
}

void CameranoFace::SmallKey::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (b.getToggleState() ? Colour (0xff1fae52) : Colour (over ? 0xff2c2030 : 0xff1c1420)); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (whiteInk.withAlpha (0.4f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
}
void CameranoFace::SmallKey::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (whiteInk.withAlpha (b.getToggleState() ? 1.0f : 0.8f));
    g.setFont (ui::Fonts::get().interMed (10.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

// Blender: blender/camerano/cam_front.py, same px
void CameranoFace::resized()
{
    const int kx[] { 232, 1135, 945, 1040, 640, 640, 752 };
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (kx[i] - 30, (i == 4 ? 97 : 212) - 30, 60, i == 4 ? 83 : 88);
    const Rectangle<int> sw[] { { 98, 86, 40, 23 }, { 310, 194, 54, 36 }, { 365, 194, 54, 36 }, { 420, 194, 54, 36 }, { 534, 201, 40, 23 }, { 830, 201, 40, 23 }, { 1163, 77, 23, 40 }, { 1205, 66, 37, 48 }, { 1242, 66, 37, 48 } };
    for (int i = 0; i < switches.size(); ++i) switches[i]->setBounds (sw[i]);
    const int jx[] { 86, 150, 1200, 1258 };
    for (int i = 0; i < jacks.size(); ++i)
    {
        const Rectangle<int> r (jx[i] - 24, 212 - 22, 48, 48);
        jacks[i]->setBounds (r);
        if (jacks[i]->plugged.getWidth() > 200) jacks[i]->plugged = roundCells (jacks[i]->plugged.getClippedImage (r * 2));
    }
    syncBtn.setBounds (678, 239, 37, 16);
}
