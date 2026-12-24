#include "SinmarcFace.h"
#include "SinmarcParams.h"
#include "SinmarcImg.h"

using namespace juce;

namespace
{
Image picture (const char* name)
{
    int n = 0; auto* d = SinmarcImg::getNamedResource (name, n);
    return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
}
Image strip (const char* name)
{
    int n = 0; auto* d = SinmarcImg::getNamedResource (name, n);
    return d != nullptr ? loadRoundFilmStrip (d, n) : Image();
}
// Blender: blender/sinmarc/sin_front.py, same px
constexpr int kJackX[4] { 100, 156, 560, 616 }, kKnobX[6] { 246, 344, 442, 706, 804, 902 }, kRow = 226;
const Rectangle<int> kEye { 590, 69, 140, 24 }, kLamp { 1150, 58, 80, 46 }, kToggle { 1132, 196, 104, 70 };
Rectangle<int> jackArea (int i) { return { kJackX[i] - 26, kRow - 26, 52, 130 }; }      // to click
Rectangle<int> plugArea (int i) { return { kJackX[i] - 26, kRow - 26, 90, 130 }; }      // the plug, its cable and their shadow, down to the edge
}

SmKnob::SmKnob (AudioProcessorValueTreeState& s, const String& id, const Image& f) : film (f), att (s, id, *this)
{
    setSliderStyle (Slider::RotaryVerticalDrag);
    setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
}
bool SmKnob::hitTest (int x, int y) { return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) <= 34.0f; }
void SmKnob::paint (Graphics& g)
{
    if (! film.isValid()) return;
    const int cell = film.getWidth(), frames = film.getHeight() / cell;
    const int i = jlimit (0, frames - 1, roundToInt (valueToProportionOfLength (getValue()) * (frames - 1)));
    g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> ((float) cell * 0.5f, (float) cell * 0.5f).withCentre (getLocalBounds().toFloat().getCentre()));
}

SinmarcFace::SinmarcFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& hv)
    : apvts (s), prefix (pre), supply (hv), power (s),
      panel (picture ("panel_jpg")), panelOn { picture ("panel_on1_jpg"), picture ("panel_on2_jpg") }, knobStrip (strip ("knob_jpg")),
      vol1 (s, pre + "vol1", knobStrip), treb1 (s, pre + "treb1", knobStrip), bass1 (s, pre + "bass1", knobStrip),
      vol2 (s, pre + "vol2", knobStrip), treb2 (s, pre + "treb2", knobStrip), bass2 (s, pre + "bass2", knobStrip),
      inputSel (s, pre + "inputs", { "CONTRABAJO", "BAJA", "BOTH" })
{
    vol1.setTooltip ("Volume of the double bass channel, after its first valve. Two more valves follow, so it is the dirtier of the two when pushed");
    vol2.setTooltip ("Volume of the bass guitar channel, after its first valve. A small capacitor keeps the highs when it is low");
    for (auto* k : { &treb1, &treb2 }) k->setTooltip ("Treble. It is a log pot: most of the action is past 5");
    bass1.setTooltip ("Bass. This channel is already heavy: a fixed network lifts the lows and scoops out what is around 300 Hz");
    bass2.setTooltip ("Bass. It is a log pot: most of the action is past 5");
    for (auto* k : { &vol1, &treb1, &bass1, &vol2, &treb2, &bass2 }) { addAndMakeVisible (k); k->onValueChange = [this] { repaint (0, 262, getWidth(), 20); }; }
    addAndMakeVisible (inputSel);
    tick();
}

int SinmarcFace::choice (const char* id) const { return roundToInt (apvts.getRawParameterValue (prefix + id)->load()); }
void SinmarcFace::setChoice (const char* id, int v)
{
    auto* prm = apvts.getParameter (prefix + id);
    prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) v)); prm->endChangeGesture();
}
int SinmarcFace::jackAt (Point<int> p) const { for (int i = 0; i < 4; ++i) if (jackArea (i).contains (p)) return i; return -1; }

void SinmarcFace::tick()
{
    // the eye: quick to close, slow to open, as its diode, 1 uF and 470k make it; its heater takes a moment too
    const bool live = power.isOn();
    const float to = live && drive != nullptr ? jlimit (0.0f, 1.15f, drive->load()) : 0.0f;
    eye += (to - eye) * (to > eye ? 0.6f : 0.12f);
    warm += ((live ? 1.0f : 0.0f) - warm) * 0.15f;
    repaint (kEye.expanded (14));
    if (const int now = choice ("inputs") + 3 * choice ("low1") + 6 * choice ("low2") + (live ? 12 : 0); now != shown) { shown = now; repaint(); }
}

// a click on a jack plugs the bass there; the switch and the lamp turn the amp on and off
void SinmarcFace::mouseDown (const MouseEvent& e)
{
    if (kToggle.contains (e.getPosition()) || kLamp.contains (e.getPosition())) { power.toggle(); return; }
    const int j = jackAt (e.getPosition());
    if (j < 0) return;
    setChoice (j < 2 ? "low1" : "low2", j % 2);
    if (choice ("inputs") != sinmarckit::both) setChoice ("inputs", j < 2 ? sinmarckit::contrabajo : sinmarckit::guitarraBaja);
}
MouseCursor SinmarcFace::getMouseCursor()
{
    const auto p = getMouseXYRelative();
    return jackAt (p) >= 0 || kToggle.contains (p) || kLamp.contains (p) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor;
}

void SinmarcFace::paint (Graphics& g)
{
    if (! panel.isValid()) { g.fillAll (Colour (0xffb9b3a8)); return; }
    g.drawImage (panel, getLocalBounds().toFloat());
    auto lit = [&] (Rectangle<int> r, int plug = 0) { g.drawImage (panelOn[plug], r.getX(), r.getY(), r.getWidth(), r.getHeight(), r.getX() * 2, r.getY() * 2, r.getWidth() * 2, r.getHeight() * 2); };
    const int in = choice ("inputs");
    if (in != sinmarckit::guitarraBaja) lit (plugArea (choice ("low1")), choice ("low1"));
    if (in != sinmarckit::contrabajo) lit (plugArea (2 + choice ("low2")), choice ("low2"));
    if (power.isOn()) { lit (kLamp); lit (kToggle); }

    g.setColour (Colour (0xff17181a)); g.fillRoundedRectangle (inputSel.getBounds().toFloat().expanded (1.0f), 6.0f);
    g.setFont (ui::Fonts::get().interMed (11.0f));
    int i = 0;
    for (auto* k : { &vol1, &treb1, &bass1, &vol2, &treb2, &bass2 })
    {
        const bool used = in == sinmarckit::both || (in == sinmarckit::contrabajo) == (i < 3);
        g.setColour (Colour (0xff1b1a18).withAlpha (used ? 0.9f : 0.4f));
        g.drawText (String (k->getValue(), 1), Rectangle<int> (60, 14).withCentre ({ kKnobX[i], 272 }), Justification::centred);
        ++i;
    }

    // the EM84: a strip of blue-green light from each end, growing towards the middle
    const auto glass = kEye.toFloat().reduced (4.0f, 4.0f);
    if (warm > 0.01f)
    {
        const float half = glass.getWidth() * 0.5f, len = half * jlimit (0.0f, 1.0f, 0.30f + 0.70f * std::sqrt (jmax (0.0f, eye)));
        const float over = jlimit (0.0f, 1.0f, (eye - 0.95f) * 6.0f);       // past the end they overlap, and that part shines brighter
        g.setColour (Colour (0xff0d5a55).withAlpha (0.30f * warm)); g.fillRect (glass);
        for (int side = 0; side < 2; ++side)
        {
            const float x = side == 0 ? glass.getX() : glass.getRight() - len;
            for (float grow : { 7.0f, 4.0f, 2.0f }) { g.setColour (Colour (0xff48f5e0).withAlpha (0.07f * warm)); g.fillRoundedRectangle (Rectangle<float> (x, glass.getY(), len, glass.getHeight()).expanded (grow), 3.0f + grow); }
            g.setGradientFill (ColourGradient (Colour (0xffc9fff6).withAlpha (warm), 0, glass.getCentreY(), Colour (0xff3fd9c8).withAlpha (warm), 0, glass.getY() - 1.0f, false));
            g.fillRect (Rectangle<float> (x, glass.getY(), len, glass.getHeight()));
        }
        if (over > 0.0f) { g.setColour (Colours::white.withAlpha (0.85f * over * warm)); g.fillRect (Rectangle<float> (5.0f + 16.0f * over, glass.getHeight()).withCentre (glass.getCentre())); }
    }
    g.setColour (Colours::white.withAlpha (0.10f)); g.fillRect (glass.withHeight (4.0f));
}

void SinmarcFace::paintOverChildren (Graphics& g)
{
    // the channel that is not in use steps back
    const int in = choice ("inputs");
    if (in == sinmarckit::both) return;
    g.setColour (Colour (0xffb5afa4).withAlpha (0.45f));
    for (int i = 0; i < 3; ++i) g.fillEllipse (Rectangle<float> (66, 66).withCentre ({ (float) kKnobX[in == sinmarckit::contrabajo ? 3 + i : i], (float) kRow }));
}

void SinmarcFace::resized()
{
    int i = 0;
    for (auto* k : { &vol1, &treb1, &bass1, &vol2, &treb2, &bass2 }) k->setBounds (Rectangle<int> (84, 84).withCentre ({ kKnobX[i++], kRow }));
    inputSel.setBounds (800, 68, 270, 26);
}
