#include "MaderaFace.h"
#include "MaderaParams.h"
#include "MaderaImg.h"

using namespace juce;

namespace
{
    const Colour ink (0xff221a12), woodLight (0xffe9d3a6);
    Image load (const char* name)
    {
        int n = 0; auto* d = MaderaImg::getNamedResource (name, n);
        return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
    }
    // Blender: blender/madera/md_front.py, same px. The left slide; the right one is its mirror image
    const Point<float> kZero { 320, 214 }, kTravel { -160, -104 };      // where the handle hangs at 0, and its way to 6
    static constexpr int kHandle = 90, kHang = 12;                             // side of its picture, and where in it the hanging corner is
}

// ---------------------------------------------------------------------------------------------- MdKnob
MdKnob::MdKnob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
MdKnob::~MdKnob() { slider.setLookAndFeel (nullptr); }
void MdKnob::resized() { slider.setBounds (getLocalBounds().withHeight (getWidth())); }
void MdKnob::paint (Graphics& g)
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

// ---------------------------------------------------------------------------------------------- MdSlide
MdSlide::MdSlide (AudioProcessorValueTreeState& s, const String& id, bool m) : mirror (m), att (s, id, *this)
{
    setSliderStyle (Slider::LinearHorizontal);
    setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
}
Rectangle<int> MdSlide::area (bool m)
{
    const Rectangle<int> r (140, 66, 262, 236);
    return m ? r.withX (1320 - r.getRight()) : r;
}
Point<float> MdSlide::at (double k) const
{
    auto p = kZero + kTravel * (float) k;
    if (mirror) p.x = 1320.0f - p.x;
    return p - area (mirror).getPosition().toFloat();
}
double MdSlide::along (Point<float> p) const
{
    const auto a = at (0.0), d = at (1.0) - a, q = p - a;
    return (q.x * d.x + q.y * d.y) / (d.x * d.x + d.y * d.y);
}
bool MdSlide::hitTest (int x, int y)
{
    const Point<float> p ((float) x, (float) y);
    const auto q = p - at (valueToProportionOfLength (getValue()));
    if (Rectangle<float> (mirror ? -70.0f : -8.0f, -10.0f, 78.0f, 82.0f).contains (q)) return true;         // the handle
    const double k = along (p); const auto c = at (jlimit (0.0, 1.0, k));
    return k > -0.05 && k < 1.05 && p.getDistanceFrom (c) < 14.0f;                                             // the slot
}
void MdSlide::mouseDown (const MouseEvent& e)
{
    const double now = valueToProportionOfLength (getValue()), k = along (e.position);
    const auto q = e.position - at (now);
    const bool onHandle = Rectangle<float> (mirror ? -70.0f : -8.0f, -10.0f, 78.0f, 82.0f).contains (q);
    grab = onHandle ? now - k : 0.0;             // a click in the slot brings the handle there
    if (e.mods.isPopupMenu()) return;
    startedDragging();
    if (! onHandle) setValue (proportionOfLengthToValue (jlimit (0.0, 1.0, k)), sendNotificationSync);
}
void MdSlide::mouseDrag (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    setValue (proportionOfLengthToValue (jlimit (0.0, 1.0, along (e.position) + grab)), sendNotificationSync);
}
void MdSlide::mouseUp (const MouseEvent& e) { if (! e.mods.isPopupMenu()) stoppedDragging(); }
void MdSlide::paint (Graphics& g)
{
    const auto p = at (valueToProportionOfLength (getValue()));
    g.drawImage (handle, Rectangle<float> (p.x - (float) (mirror ? kHandle - kHang : kHang), p.y - (float) kHang, (float) kHandle, (float) kHandle));
    g.setFont (ui::Fonts::get().interMed (10.5f));
    g.setColour (ink.withAlpha (0.85f));
    g.drawText (String (getValue(), 1), Rectangle<int> (60, 13).withCentre ({ (mirror ? 1320 - 176 : 176) - area (mirror).getX(), 89 - area (mirror).getY() }), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- MdSwitch / MdJack
MdSwitch::MdSwitch (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr) { att.sendInitialUpdate(); }
void MdSwitch::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void MdSwitch::paint (Graphics& g) { if (on && lit.isValid()) g.drawImage (lit.getClippedImage (getBounds() * 2), getLocalBounds().toFloat()); }

MdJack::MdJack (AudioProcessorValueTreeState& s, const String& pre, int ch, bool l)
    : channel (ch), low (l), att (*s.getParameter (pre + "input"), [this] (float v) { routed = roundToInt (v); repaint(); }, nullptr),
      lowAtt (*s.getParameter (pre + (ch == 0 ? "low1" : "low2")), [this] (float v) { lowNow = v > 0.5f; repaint(); }, nullptr)
{ att.sendInitialUpdate(); lowAtt.sendInitialUpdate(); }
void MdJack::mouseDown (const MouseEvent&)
{
    lowAtt.setValueAsCompleteGesture (low ? 1.0f : 0.0f);
    if (routed != maderakit::both) att.setValueAsCompleteGesture ((float) channel);
}
void MdJack::paint (Graphics& g)
{
    if ((routed == channel || routed == maderakit::both) && low == lowNow && lit.isValid()) g.drawImage (lit.getClippedImage (getBounds() * 2), getLocalBounds().toFloat());
}

// ---------------------------------------------------------------------------------------------- the front
MaderaFace::MaderaFace (AudioProcessorValueTreeState& s, const String& pre)
    : apvts (s), prefix (pre), panelImg (load ("panel_jpg")), vol1 (s, pre + "vol1", false), vol2 (s, pre + "vol2", true), syncAtt (s, pre + "tremsync", syncBtn)
{
    const auto lit = load ("panel_on_jpg"), film = load ("knob_png");
    struct K { const char *id, *tip; };
    vol1.handle = load ("handle1_png"); vol2.handle = load ("handle2_png");
    vol1.setTooltip ("Volume of channel I, the plain one. The big valves start to give in at about 2 with an ordinary guitar");
    vol2.setTooltip ("Volume of channel II, the bright one with reverb and tremolo. It has one more valve and gets loud sooner");
    addAndMakeVisible (vol1); addAndMakeVisible (vol2);
    for (auto& k : std::initializer_list<K> {
             { "bass1", "Bass of channel I" }, { "mid1", "Mids of channel I: at 0 they are scooped out" }, { "treble1", "Treble of channel I" },
             { "presence", "Presence: takes the highs out of the output stage's feedback, for both channels" },
             { "treble2", "Treble of channel II" }, { "bass2", "Bass of channel II. A small capacitor after its second valve keeps this channel lean, whatever the knob says" },
             { "send", "Reverb send: how hard the springs are driven. High up, their valve distorts" }, { "reverb", "Reverb level: how much of the springs comes back" },
             { "speed", "Tremolo speed: about 5.5 to 8.7 Hz, the range of the original oscillator" },
             { "intensity", "Tremolo depth. A neon lamp blinks in front of a light-dependent resistor: a round-shouldered throb rather than a sine" } })
    {
        auto* n = knobs.add (new MdKnob (s, pre + k.id));
        n->film = film; n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    knobs[8]->valueText = [this] (double v) { return syncBtn.getToggleState() ? String (maderakit::divName (maderakit::divIndex ((float) v))) : String (v, 1); };
    for (auto& k : std::initializer_list<K> {
             { "standby", "Standby: up = the high tension is cut. The note dies away, and the amp takes a moment to come back" },
             { "power", "Mains: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)" },
             { "bright1", "Bright, channel I: lets the highs past the volume. The lower the volume, the more it does" },
             { "bright2", "Bright, channel II: lets the highs past the volume. This channel is bright already" } })
    {
        const String id (k.id);
        auto* n = switches.add (new MdSwitch (s, id == "power" ? id : pre + id));
        n->lit = lit; n->setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    for (int i = 0; i < 4; ++i)
    {
        auto* j = jacks.add (new MdJack (s, pre, i / 2, i % 2 == 1));
        j->lit = lit;
        j->setTooltip (i % 2 == 0 ? "Plug in here: full level. INPUT below the front can also feed both channels" : "Plug in here: half the level, for a cleaner sound");
        addAndMakeVisible (j);
    }
    syncBtn.setTooltip ("Sync: the tremolo follows the DAW's tempo. VELOCIDAD then picks a note length, one per mark, from 1/1 to 1/16T, and the loudest point falls on the beat while the DAW plays");
    syncBtn.setClickingTogglesState (true); syncBtn.setLookAndFeel (&smallKey); addAndMakeVisible (syncBtn);
    syncBtn.onStateChange = [this] { knobs[8]->repaint(); };
    tick();
}
MaderaFace::~MaderaFace() { syncBtn.setLookAndFeel (nullptr); }

void MaderaFace::tick()
{
    // the channel that is not in use steps back
    const int in = roundToInt (apvts.getRawParameterValue (prefix + "input")->load());
    const float a = in == maderakit::two ? 0.75f : 1.0f, b = in == maderakit::one ? 0.75f : 1.0f;
    // The sliders stay solid: dimmed, the slot would show through the steel.
    vol1.setAlpha (1.0f); vol2.setAlpha (1.0f);
    for (int i = 0; i < knobs.size(); ++i) if (i != 3) knobs[i]->setAlpha (i < 3 ? a : b);
}

void MaderaFace::paint (Graphics& g) { g.drawImage (panelImg, getLocalBounds().toFloat()); }

void MaderaFace::SmallKey::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.7f);
    if (b.getToggleState() || over) { g.setColour (ink.withAlpha (b.getToggleState() ? 1.0f : 0.15f)); g.fillRoundedRectangle (r, 3.0f); }
    g.setColour (ink); g.drawRoundedRectangle (r, 3.0f, 1.1f);
}
void MaderaFace::SmallKey::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? woodLight : ink);
    g.setFont (ui::Fonts::get().interMed (10.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

void MaderaFace::resized()
{
    const Point<int> at[] { { 450, 236 }, { 534, 236 }, { 618, 236 }, { 702, 236 }, { 786, 236 }, { 870, 236 }, { 664, 122 }, { 734, 122 }, { 808, 122 }, { 878, 122 } };
    for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (at[i].x - 36, at[i].y - 36, 72, i < 6 ? 106 : 104);
    vol1.setBounds (MdSlide::area (false)); vol2.setBounds (MdSlide::area (true));
    const Point<int> sw[] { { 62, 124 }, { 62, 232 }, { 192, 284 }, { 1128, 284 } };
    for (int i = 0; i < switches.size(); ++i) switches[i]->setBounds (sw[i].x - 20, sw[i].y - 26, 40, 48);
    for (int i = 0; i < jacks.size(); ++i) jacks[i]->setBounds ((i < 2 ? 122 : 1198) - 22, (i % 2 == 0 ? 232 : 124) - 21, 72, 66);      // wide enough for the shadow of the plug
    syncBtn.setBounds (916, 58, 34, 15);
}
