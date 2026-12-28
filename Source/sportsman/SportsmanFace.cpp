#include "SportsmanFace.h"
#if __has_include("SportsmanImg.h")
 #include "SportsmanImg.h"
 #define SP_HAS_IMG 1
#else
 #define SP_HAS_IMG 0
#endif

using namespace juce;

namespace
{
    const Colour ink (0xffeef4f5);   // white print on the blue plate

#if SP_HAS_IMG
    // a rendered film strip (JPEG, square cells stacked vertically), each cell's edge faded out in a circle
    Image loadRoundStrip (const char* name)
    {
        int n = 0;
        auto* d = SportsmanImg::getNamedResource (name, n);
        if (d == nullptr) return {};
        auto src = ImageCache::getFromMemory (d, n);
        if (! src.isValid()) return {};
        Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
        { Graphics g (im); g.drawImageAt (src, 0, 0); }
        const int cell = im.getWidth();
        const float R = (float) cell * 0.5f, fade = jmax (4.0f, (float) cell * 0.06f);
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
#endif

}

// ---------------------------------------------------------------------------------------------- SpKnob
void SpKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    if (film) return;
    // fallback when the rendered art is missing
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float R = r.getWidth() * 0.5f, a = a0 + pos * (a1 - a0);
    g.setColour (Colour (0xff101012)); g.fillEllipse (r);
    g.setColour (Colour (0xffd8d9db)); g.fillEllipse (r.reduced (R * 0.4f));
    g.setColour (Colours::white); g.drawLine (Line<float> (r.getCentre().getPointOnCircumference (R * 0.65f, a), r.getCentre().getPointOnCircumference (R * 0.95f, a)), 3.0f);
}

SpKnob::SpKnob (AudioProcessorValueTreeState& s, const String& id, const String& l)
    : label (l), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
SpKnob::~SpKnob() { slider.setLookAndFeel (nullptr); }

void SpKnob::resized() { slider.setBounds (getLocalBounds().withHeight (108)); }

void SpKnob::setFilmStrip (Image strip, int frames)
{
    film = std::move (strip); filmFrames = frames; lnf.film = film.isValid(); repaint();
}

void SpKnob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    g.setFont (F.interMed (11.0f));
    if (filmFrames > 0 && film.isValid())
    {
        const int cell = film.getWidth();
        const int i = jlimit (0, filmFrames - 1, roundToInt ((float) slider.valueToProportionOfLength (slider.getValue()) * (float) (filmFrames - 1)));
        const float half = (float) cell * 0.25f;
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (half * 2.0f, half * 2.0f).withCentre (slider.getBounds().toFloat().getCentre()));
        g.setColour (ink.withAlpha (0.85f));
        g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 14.0f), Justification::centred);
        return;
    }
    g.setColour (ink);
    g.drawText (label, b.withHeight (22.0f), Justification::centred);
    g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 16.0f), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- SpJacks / SpRocker
namespace
{
    void drawCell (Graphics& g, const Image& film, int i, Point<float> c)
    {
        const int cell = film.getWidth();
        const float d = (float) cell * 0.5f;
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (d, d).withCentre (c));
    }
}

SpJacks::SpJacks (AudioProcessorValueTreeState& s, const String& id, const String& channelId, int ch)
    : channel (ch),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr),
      chAtt (*s.getParameter (channelId), [this] (float v) { routed = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
    chAtt.sendInitialUpdate();
}
void SpJacks::mouseDown (const MouseEvent& e)
{
    att.setValueAsCompleteGesture (e.position.getDistanceFrom (c[0]) <= e.position.getDistanceFrom (c[1]) ? 0.0f : 1.0f);
    if (routed != channel && routed != 2) chAtt.setValueAsCompleteGesture ((float) channel);
}
void SpJacks::paint (Graphics& g)
{
    const bool here = routed == channel || routed == 2;
    for (int i = 0; i < 2; ++i)
    {
        if (film.isValid()) { drawCell (g, film, here && i == selected ? 1 : 0, c[i]); continue; }
        g.setColour (Colour (0xffb9bcc0)); g.fillEllipse (Rectangle<float> (34, 34).withCentre (c[i]));
        g.setColour (here && i == selected ? Colour (0xffc03020) : Colours::black); g.fillEllipse (Rectangle<float> (16, 16).withCentre (c[i]));
    }
}

SpRocker::SpRocker (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void SpRocker::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void SpRocker::paint (Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    if (film.isValid()) { drawCell (g, film, on ? 1 : 0, c); return; }
    g.setColour (Colours::black); g.fillRect (Rectangle<float> (50, 30).withCentre (c));
    g.setColour (ink); g.fillRect (Rectangle<float> (3, 12).withCentre (c.translated (on ? 9.0f : -9.0f, 0)));
}

// ---------------------------------------------------------------------------------------------- the front
SportsmanFace::SportsmanFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& hv)
    : apvts (s), prefix (pre), supply (hv),
      stdJacks (s, pre + "stdjack", pre + "channel", 0), fxJacks (s, pre + "fxjack", pre + "channel", 1),
      power (s, "power"), phase (s, pre + "phase"), standby (s, pre + "standby"), tremSw (s, pre + "tremsw"), revSw (s, pre + "revsw")
{
    struct K { const char *id, *label, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "stdvolume", "VOLUME", "Standard channel volume. This channel is the louder and dirtier one: it breaks up from about 6" },
             { "stdtone", "TONE", "Standard channel tone: fades between a dark path and a bright one. In the middle both meet and the low mids are scooped" },
             { "volume", "VOLUME", "Tremolo-Reverb channel volume. Two pots on one shaft, as in the amp: it also sets how hard the springs are driven" },
             { "tone", "TONE", "Tremolo-Reverb channel tone. It shapes the dry sound only, the reverb is taken before it" },
             { "speed", "SPEED", "Tremolo speed: about 4 to 7 Hz, the range of the original oscillator" },
             { "intensity", "INTENSITY", "Tremolo depth. It swings the bias of the valve after the reverb, so the tails pulse too. Only on the Tremolo-Reverb channel" },
             { "reverb", "INTENSITY", "Reverb: level of the spring tank. It also loads the dry sound a little, as in the amp. Only on the Tremolo-Reverb channel" } })
    {
        auto* n = knobs.add (new SpKnob (s, pre + k.id, k.label));
        n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    stdJacks.setTooltip ("Standard channel inputs. LOW is full range; HIGH is the treble input, with the bass cut by a small capacitor");
    fxJacks.setTooltip ("Tremolo-Reverb channel inputs. LOW is full range; HIGH is the treble input, with the bass cut by a small capacitor");
    phase.setTooltip ("With BOTH: on = the channels add up. Off = as in the real amp, where they come out in opposite phase and partly cancel");
    standby.setTooltip ("Standby: mutes the amp with the valves kept warm (the original switch grounds the signal). The lamp lights while muted");
    power.setTooltip ("Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
    tremSw.setTooltip ("Tremolo foot switch: off lets the tremolo die away");
    revSw.setTooltip ("Reverb foot switch: off stops feeding the springs, the tail rings out");
#if SP_HAS_IMG
    {
        int n = 0;
        if (auto* d = SportsmanImg::getNamedResource ("panel_jpg", n)) panelImg = ImageCache::getFromMemory (d, n);
        if (panelImg.isValid())
        {
            // the whole front is one Blender render (blender/sportsman/sp_front.py); the knobs, jacks, rockers
            // and lamps are film strips; the logo is painted live
            const auto strip = loadRoundStrip ("knob_jpg");
            for (auto* k : knobs) k->setFilmStrip (strip, 64);
            stdJacks.film = fxJacks.film = loadRoundStrip ("jack_jpg");
            power.film = phase.film = standby.film = tremSw.film = revSw.film = loadRoundStrip ("rocker_jpg");
            lampFilm = loadRoundStrip ("lamp_jpg");
        }
    }
#endif
    for (Component* c : std::initializer_list<Component*> { &stdJacks, &fxJacks, &power, &phase, &standby, &tremSw, &revSw })
        addAndMakeVisible (c);
}

void SportsmanFace::tick()
{
    repaint (powerLamp); repaint (standbyLamp);
    phase.setAlpha (apvts.getRawParameterValue (prefix + "channel")->load() > 1.5f ? 1.0f : 0.5f);
}

void SportsmanFace::paint (Graphics& g)
{
    if (panelImg.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (panelImg, getLocalBounds().toFloat());
        paintBrand (g, brandRect.toFloat(), "SP0RTSM4N", 60.0f);
        paintLamps (g);
        return;
    }
    g.setColour (Colour (0xff0a86ac)); g.fillRect (24, 14, 1272, 274);
    g.setColour (Colour (0xff101012)); g.fillRect (24, 236, 1272, 52);
    paintBrand (g, brandRect.toFloat(), "SP0RTSM4N", 60.0f);
    paintLamps (g);
}

void SportsmanFace::paintLamps (Graphics& g)
{
    // the power lamp follows the high tension (it dips as the supply sags); the other is the standby neon
    const bool on = apvts.getRawParameterValue ("power")->load() > 0.5f, sby = apvts.getRawParameterValue (prefix + "standby")->load() > 0.5f;
    auto lamp = [&] (Rectangle<int> r, float lv)
    {
        const auto c = r.toFloat().getCentre();
        if (! lampFilm.isValid())
        {
            g.setColour (Colour (0xff40250a).interpolatedWith (Colour (0xffffb040), lv));
            g.fillRect (Rectangle<float> (44, 16).withCentre (c));
            return;
        }
        drawCell (g, lampFilm, 0, c);
        g.saveState(); g.setOpacity (lv); drawCell (g, lampFilm, 1, c); g.restoreState();
    };
    lamp (powerLamp, on ? jlimit (0.3f, 1.0f, 0.3f + 0.7f * (supply.load() - 270.0f) / 100.0f) : 0.0f);
    lamp (standbyLamp, on && sby ? 1.0f : 0.0f);
}

// Blender: blender/sportsman/sp_front.py, same px
void SportsmanFace::resized()
{
    {
        const int x[] = { 110, 220, 365, 475, 865, 975, 1160 };
        for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (x[i] - 54, 78, 108, 120);
    }
    static constexpr int by = 262;
    stdJacks.setBounds (80, by - 25, 170, 50);
    fxJacks.setBounds (335, by - 25, 170, 50);
    for (auto* j : { &stdJacks, &fxJacks }) { j->c[0] = { 30.0f, 25.0f }; j->c[1] = { 140.0f, 25.0f }; }
    {
        SpRocker* r[] = { &power, &phase, &standby, &tremSw, &revSw };
        const int x[] = { 600, 690, 845, 1040, 1160 };
        for (int i = 0; i < 5; ++i) r[i]->setBounds (x[i] - 30, by - 30, 60, 60);
    }
}
