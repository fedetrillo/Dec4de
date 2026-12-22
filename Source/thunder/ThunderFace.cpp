#include "ThunderFace.h"
#if __has_include("ThunderImg.h")
 #include "ThunderImg.h"
 #define TH_HAS_IMG 1
#else
 #define TH_HAS_IMG 0
#endif

using namespace juce;

namespace
{
    const Colour ink (0xff141416);   // black silkscreen on the white plate

#if TH_HAS_IMG
    // a rendered film strip (JPEG, square cells stacked vertically), each cell's edge faded out in a circle
    Image loadRoundStrip (const char* name)
    {
        int n = 0;
        auto* d = ThunderImg::getNamedResource (name, n);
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

// ---------------------------------------------------------------------------------------------- ThKnob
void ThKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    if (film) return;
    // fallback when the rendered art is missing
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float R = r.getWidth() * 0.5f, a = a0 + pos * (a1 - a0);
    g.setColour (Colour (0xff101012)); g.fillEllipse (r);
    g.setColour (Colour (0xffd8d9db)); g.fillEllipse (r.reduced (R * 0.4f));
    g.setColour (Colours::white); g.drawLine (Line<float> (r.getCentre().getPointOnCircumference (R * 0.65f, a), r.getCentre().getPointOnCircumference (R * 0.95f, a)), 3.0f);
}

ThKnob::ThKnob (AudioProcessorValueTreeState& s, const String& id, const String& l, bool b)
    : label (l), big (b), att (s, id, slider)
{
    lnf.big = b;
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
ThKnob::~ThKnob() { slider.setLookAndFeel (nullptr); }

void ThKnob::resized() { slider.setBounds (getLocalBounds().withHeight (106).withSizeKeepingCentre (106, 106).withY (24)); }   // centre at y = 77

void ThKnob::setFilmStrip (Image strip, int frames)
{
    film = std::move (strip); filmFrames = frames; lnf.film = film.isValid(); repaint();
}

void ThKnob::paint (Graphics& g)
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
        g.setColour (ink.withAlpha (0.7f));
        g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 16.0f), Justification::centred);
        return;
    }
    g.setColour (ink);
    g.drawText (label, b.withHeight (22.0f), Justification::centred);
    g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 16.0f), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- ThJacks / ThToggle
namespace
{
    void drawCell (Graphics& g, const Image& film, int i, Point<float> c)
    {
        const int cell = film.getWidth();
        const float d = (float) cell * 0.5f;
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (d, d).withCentre (c));
    }
}

ThJacks::ThJacks (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void ThJacks::mouseDown (const MouseEvent& e)
{
    att.setValueAsCompleteGesture (e.position.getDistanceFrom (c[0]) <= e.position.getDistanceFrom (c[1]) ? 0.0f : 1.0f);
}
void ThJacks::paint (Graphics& g)
{
    for (int i = 0; i < 2; ++i)
    {
        if (film.isValid()) { drawCell (g, film, i == selected ? 1 : 0, c[i]); continue; }
        g.setColour (Colour (0xffb9bcc0)); g.fillEllipse (Rectangle<float> (38, 38).withCentre (c[i]));
        g.setColour (i == selected ? Colour (0xffc03020) : Colours::black); g.fillEllipse (Rectangle<float> (18, 18).withCentre (c[i]));
    }
}

ThToggle::ThToggle (AudioProcessorValueTreeState& s, const String& id, bool inv)
    : invert (inv), att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void ThToggle::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void ThToggle::paint (Graphics& g)
{
    const bool up = on != invert;
    const auto c = getLocalBounds().toFloat().getCentre();
    if (film.isValid()) { drawCell (g, film, up ? 0 : 1, c); return; }
    g.setColour (Colour (0xffb9bcc0)); g.fillEllipse (Rectangle<float> (34, 34).withCentre (c));
    g.setColour (Colours::black); g.drawLine (Line<float> (c, c.translated (0, up ? -22.0f : 22.0f)), 7.0f);
}

// ---------------------------------------------------------------------------------------------- the front
ThunderFace::ThunderFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& hv)
    : apvts (s), supply (hv),
      volume (s, pre + "volume", "VOL", true), tone (s, pre + "tone", "TONE", true),
      jacks (s, pre + "jack"), standby (s, pre + "standby", true), power (s, "power", false)
{
    volume.slider.setTooltip ("Volume: the 500k pot after the first valve. It breaks up from about 5; near 10 the 6L6s clip unevenly, their bias shifts and the supply sags");
    tone.slider.setTooltip ("Tone: fades between a dark path (bottom) and a bright, bass-light one (top). It also changes how hard the next valve is driven");
    jacks.setTooltip ("Input jacks: click HI or LO. LO is padded by about 7 dB");
    standby.setTooltip ("Standby: lever down cuts the high tension. The note dies away as the capacitors drain, and swells back when you lift it");
    power.setTooltip ("Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
#if TH_HAS_IMG
    {
        int n = 0;
        if (auto* d = ThunderImg::getNamedResource ("panel_jpg", n)) panelImg = ImageCache::getFromMemory (d, n);
        if (panelImg.isValid())
        {
            // the whole front is one Blender render (blender/thunder/th_front.py); the knobs, jacks and
            // toggles are film strips; the lamp and the logo are painted live
            const auto strip = loadRoundStrip ("knob_jpg");
            volume.setFilmStrip (strip, 64);
            tone.setFilmStrip (strip, 64);
            jacks.film = loadRoundStrip ("jack_jpg");
            standby.film = power.film = loadRoundStrip ("toggle_jpg");
        }
    }
#endif
    for (Component* c : std::initializer_list<Component*> { &jacks, &volume, &tone, &standby, &power })
        addAndMakeVisible (c);
}

void ThunderFace::tick() { repaint (ledRect.expanded (60, 14)); }

void ThunderFace::paint (Graphics& g)
{
    if (panelImg.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (panelImg, getLocalBounds().toFloat());
        paintBrand (g, brandRect.toFloat(), "THUND3R", 58.0f);
        paintPilot (g);
        return;
    }
    g.setColour (Colour (0xffe9e9e6)); g.fillRect (plate);
    g.setColour (ink); g.fillRect (plate.withHeight (34).withCentre ({ plate.getCentreX(), 197 - 86 }));
    paintBrand (g, brandRect.toFloat(), "THUND3R", 58.0f);
    paintPilot (g);
}

void ThunderFace::paintPilot (Graphics& g)
{
    auto led = ledRect.toFloat();
    // the red jewel follows the high tension (it dips as the supply sags) and is dark with POWER off
    const bool on = apvts.getRawParameterValue ("power")->load() > 0.5f;
    const float lv = on ? jlimit (0.25f, 1.0f, 0.25f + 0.75f * (supply.load() - 300.0f) / 125.0f) : 0.0f;
    const Colour c (0xffff3320);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (led.expanded (7.0f).translated (1, 3));
    g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), led.getX() - 6, led.getY() - 6, Colour (0xff5d6166), led.getRight() + 6, led.getBottom() + 6, false));
    g.fillEllipse (led.expanded (6.0f));
    g.setColour (c.withAlpha (0.22f * lv)); g.fillEllipse (led.expanded (6.0f));
    g.setGradientFill (ColourGradient (c.brighter (0.6f * lv).withMultipliedBrightness (0.35f + 0.65f * lv), led.getX() + 3, led.getY() + 3, c.darker (1.4f), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    for (int i = 0; i < 6; ++i)   // jewel facets
    {
        g.setColour (Colours::white.withAlpha (0.12f));
        g.drawLine (Line<float> (led.getCentre(), led.getCentre().getPointOnCircumference (led.getWidth() * 0.5f, (float) i * MathConstants<float>::pi / 3.0f)), 0.8f);
    }
}

// Blender: blender/thunder/th_front.py, same px
void ThunderFace::resized()
{
    jacks.setBounds (180, 80, 220, 62);
    jacks.c[0] = { 215.0f - 180.0f, 197.0f - 166.0f };
    jacks.c[1] = { 350.0f - 180.0f, 197.0f - 166.0f };
    volume.setBounds (430, 34, 140, 176);
    tone.setBounds (590, 34, 140, 176);
    standby.setBounds (950, 76, 70, 70);
    power.setBounds (1130, 76, 70, 70);
}
