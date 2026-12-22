#include "BassKingFace.h"
#include "BassKingParams.h"
#include "BassKingImg.h"

using namespace juce;

namespace
{
Image strip (const char* name)
{
    int n = 0; auto* d = BassKingImg::getNamedResource (name, n);
    return d != nullptr ? loadRoundFilmStrip (d, n) : Image();
}
Image picture (const char* name)
{
    int n = 0; auto* d = BassKingImg::getNamedResource (name, n);
    return d != nullptr ? ImageCache::getFromMemory (d, n) : Image();
}
void drawCell (Graphics& g, const Image& film, int i, Point<float> c)
{
    const int cell = film.getWidth(); const float d = (float) cell * 0.5f;
    g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (d, d).withCentre (c));
}
}

// ---------------------------------------------------------------------------------------------- BkKnob
BkKnob::BkKnob (AudioProcessorValueTreeState& s, const String& id, const Image& f, float grabDiameter)
    : film (f), grab (grabDiameter), att (s, id, *this)
{
    setSliderStyle (Slider::RotaryVerticalDrag);
    setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
}
bool BkKnob::hitTest (int x, int y) { return getLocalBounds().toFloat().getCentre().getDistanceFrom ({ (float) x, (float) y }) <= grab * 0.5f; }
void BkKnob::paint (Graphics& g)
{
    if (! film.isValid()) return;
    const int frames = film.getHeight() / film.getWidth();
    drawCell (g, film, jlimit (0, frames - 1, roundToInt (valueToProportionOfLength (getValue()) * (frames - 1))), getLocalBounds().toFloat().getCentre());
}

// ---------------------------------------------------------------------------------------------- BkKey
BkKey::BkKey (AudioProcessorValueTreeState& s, const String& id, const Image& f, bool inv)
    : film (f), invert (inv), att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void BkKey::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void BkKey::paint (Graphics& g)
{
    if (! film.isValid()) return;
    const int cell = film.getWidth();
    g.drawImage (film.getClippedImage ({ 0, on != invert ? cell : 0, cell, cell }), getLocalBounds().toFloat());
}

// ---------------------------------------------------------------------------------------------- the front
BassKingFace::BassKingFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& hv)
    : apvts (s), prefix (pre), supply (hv),
      panel (picture ("panel_jpg")), ringStrip (strip ("ring_jpg")), barStrip (strip ("bar_jpg")), aluStrip (strip ("alu_jpg")),
      echo1 (s, pre + "echo1", ringStrip, 90), vol1 (s, pre + "vol1", barStrip, 56), treb1 (s, pre + "treb1", ringStrip, 90), bass1 (s, pre + "bass1", barStrip, 56),
      treb2 (s, pre + "treb2", ringStrip, 90), bass2 (s, pre + "bass2", barStrip, 56), echo2 (s, pre + "echo2", ringStrip, 90), vol2 (s, pre + "vol2", barStrip, 56),
      master (s, pre + "master", aluStrip, 68), mtreble (s, pre + "mtreble", aluStrip, 68), mbass (s, pre + "mbass", aluStrip, 68),
      power (s, "power", picture ("red_jpg"), false), standby (s, pre + "standby", picture ("black_jpg"), true),
      inputSel (s, pre + "inputs", { "INPUT I", "INPUT II", "I + II" })
{
    for (auto* k : { &vol1, &vol2 }) k->setTooltip ("Volume of this input (the bar in the middle), after its first valve. That valve hardly ever distorts");
    for (auto* k : { &echo1, &echo2 }) k->setTooltip ("Echo-Hall (the ring): how much of this input goes to the tape echo in the red socket at the back. TIME, REPEATS and WEAR are below");
    for (auto* k : { &bass1, &bass2 }) k->setTooltip ("Bass of this input (the bar in the middle). At 5 it already lifts the lows a little, as the real one does");
    for (auto* k : { &treb1, &treb2 }) k->setTooltip ("Treble of this input (the ring)");
    master.setTooltip ("Master volume. Past the red of the meter the two diodes ahead of the power amp start to cut");
    mtreble.setTooltip ("Treble of the whole amp, both inputs and the echo");
    mbass.setTooltip ("Bass of the whole amp, both inputs and the echo");
    power.setTooltip ("Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
    standby.setTooltip ("Standby: key out cuts the high tension. The note dies away as the capacitors drain, and swells back when you press it");

    for (Component* c : std::initializer_list<Component*> { &echo1, &vol1, &treb1, &bass1, &treb2, &bass2, &echo2, &vol2, &master, &mtreble, &mbass, &power, &standby, &inputSel })
        addAndMakeVisible (c);
    for (auto* k : { &echo1, &vol1, &treb1, &bass1, &treb2, &bass2, &echo2, &vol2, &master, &mtreble, &mbass })
        k->onValueChange = [this] { repaint (0, 250, getWidth(), 22); repaint (440, 186, 440, 20); };
    tick();
}

int BassKingFace::inputs() const { return roundToInt (apvts.getRawParameterValue (prefix + "inputs")->load()); }

void BassKingFace::tick()
{
    // the needle: quick up, slow back, as the rectifier and its 10 uF make it
    const bool live = apvts.getRawParameterValue ("power")->load() > 0.5f;
    const float to = live && drive != nullptr ? jlimit (0.0f, 1.12f, drive->load()) : 0.0f;
    needle += (to - needle) * (to > needle ? 0.45f : 0.10f);
    repaint (meterRect);
    if (const int now = inputs(); now != shownInputs)
    {
        shownInputs = now;
        repaint();
    }
}

// a click on the sockets plugs the bass there
void BassKingFace::mouseDown (const MouseEvent& e)
{
    const int side = e.x < 110 ? basskingkit::inputI : e.x > getWidth() - 110 ? basskingkit::inputII : -1;
    if (side < 0) return;
    auto* prm = apvts.getParameter (prefix + "inputs");
    prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->convertTo0to1 ((float) side)); prm->endChangeGesture();
}

void BassKingFace::paint (Graphics& g)
{
    if (panel.isValid()) g.drawImage (panel, getLocalBounds().toFloat());
    else g.fillAll (Colour (0xff1c1c1b));
    g.setColour (Colour (0xff17181a)); g.fillRoundedRectangle (inputSel.getBounds().toFloat().expanded (1.0f), 6.0f);

    const Colour ink (0xffcfd0cf);
    g.setFont (ui::Fonts::get().interMed (10.5f));
    auto value = [&] (float cx, float y, const String& s, float alpha) { g.setColour (ink.withAlpha (alpha)); g.drawText (s, Rectangle<float> (170, 14).withCentre ({ cx, y }), Justification::centred); };
    auto two = [&] (float cx, const char* a, const Slider& ka, const char* b, const Slider& kb, bool used)
    { value (cx, 263.0f, String (a) + " " + String (ka.getValue(), 1) + "    " + b + " " + String (kb.getValue(), 1), used ? 0.95f : 0.4f); };
    const int in = inputs();
    two (210, "VOL", vol1, "ECHO", echo1, in != basskingkit::inputII);  two (356, "BASS", bass1, "TREBLE", treb1, in != basskingkit::inputII);
    two (964, "BASS", bass2, "TREBLE", treb2, in != basskingkit::inputI); two (1110, "VOL", vol2, "ECHO", echo2, in != basskingkit::inputI);
    int i = 0; for (auto* k : { &master, &mtreble, &mbass }) { static const char* n[] { "MASTER", "TREBLE", "BASS" }; value (536.0f + 124.0f * (float) i + (i == 0 ? 52.0f : i == 1 ? 43.0f : 36.0f), 195.0f, String (n[i]) + " " + String (k->getValue(), 1), 0.95f); ++i; }
}

void BassKingFace::paintOverChildren (Graphics& g)
{
    // the input that is not in use steps back
    if (const int in = inputs(); in != basskingkit::inputBoth)
        for (int k = 0; k < 2; ++k)
        {
            const float x = (in == basskingkit::inputII ? 210.0f : 964.0f) + 146.0f * (float) k;
            g.setColour (Colour (0xff232322).withAlpha (0.55f)); g.fillEllipse (Rectangle<float> (92, 92).withCentre ({ x, 206.0f }));
        }
    // the needle over the lit dial: it swings from far below, so it stays almost upright
    const bool live = apvts.getRawParameterValue ("power")->load() > 0.5f;
    const auto dial = meterRect.toFloat().reduced (6.0f);
    Graphics::ScopedSaveState keep (g); g.reduceClipRegion (dial.toNearestInt());
    if (! live) { g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (dial); }
    const float t = jlimit (0.0f, 1.0f, needle * 0.73f), x = dial.getX() + 6.0f + t * (dial.getWidth() - 12.0f), lean = (t - 0.5f) * 7.0f;
    g.setColour (Colours::black.withAlpha (0.35f)); g.drawLine (x + 1.5f - lean, dial.getBottom(), x + 1.5f + lean, dial.getY() + 1.0f, 1.6f);
    g.setColour (Colour (0xffd01818)); g.drawLine (x - lean, dial.getBottom(), x + lean, dial.getY() + 1.0f, 1.6f);
}

// Blender: blender/bassking/bk_front.py, same px
void BassKingFace::resized()
{
    auto at = [] (Component& c, int x, int y, int d) { c.setBounds (Rectangle<int> (d, d).withCentre ({ x, y })); };
    at (echo1, 210, 206, 96); at (vol1, 210, 206, 72);  at (treb1, 356, 206, 96); at (bass1, 356, 206, 72);
    at (treb2, 964, 206, 96); at (bass2, 964, 206, 72); at (echo2, 1110, 206, 96); at (vol2, 1110, 206, 72);
    at (master, 536, 147, 80); at (mtreble, 660, 147, 80); at (mbass, 784, 147, 80);
    at (power, 598, 235, 64); at (standby, 722, 235, 64);
    inputSel.setBounds (540, 287, 240, 25);
}
