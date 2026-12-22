#include "SupremFace.h"
#include "SupremParams.h"
#if __has_include("SupremImg.h")
 #include "SupremImg.h"
 #define SU_HAS_IMG 1
#else
 #define SU_HAS_IMG 0
#endif

using namespace juce;

namespace
{
    const Colour ink (0xff141416);   // black silkscreen on the aluminium

#if SU_HAS_IMG
    // a rendered film strip (JPEG, square cells stacked vertically), each cell's edge faded out in a circle
    Image loadRoundStrip (const char* name)
    {
        int n = 0;
        auto* d = SupremImg::getNamedResource (name, n);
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

// ---------------------------------------------------------------------------------------------- SuKnob
void SuKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    if (film) return;
    // fallback when the rendered art is missing
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float R = r.getWidth() * 0.5f, a = a0 + pos * (a1 - a0);
    g.setColour (Colour (0xff101012)); g.fillEllipse (r);
    g.setColour (Colour (0xffd8d9db)); g.fillEllipse (r.reduced (R * 0.4f));
    g.setColour (Colours::white); g.drawLine (Line<float> (r.getCentre().getPointOnCircumference (R * 0.65f, a), r.getCentre().getPointOnCircumference (R * 0.95f, a)), 3.0f);
}

SuKnob::SuKnob (AudioProcessorValueTreeState& s, const String& id)
    : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
SuKnob::~SuKnob() { slider.setLookAndFeel (nullptr); }

void SuKnob::resized() { slider.setBounds (getLocalBounds().withSizeKeepingCentre (72, 72).withY (20)); }   // centre at y = 56

void SuKnob::setFilmStrip (Image strip, int frames)
{
    film = std::move (strip); filmFrames = frames; lnf.film = film.isValid(); repaint();
}

void SuKnob::paint (Graphics& g)
{
    if (filmFrames > 0 && film.isValid())
    {
        const int cell = film.getWidth();
        const int i = jlimit (0, filmFrames - 1, roundToInt ((float) slider.valueToProportionOfLength (slider.getValue()) * (float) (filmFrames - 1)));
        const float d = (float) cell * 0.5f;
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (d, d).withCentre (slider.getBounds().toFloat().getCentre()));
    }
    g.setFont (ui::Fonts::get().interMed (10.5f));
    g.setColour (ink.withAlpha (0.8f));
    g.drawText (valueText ? valueText (slider.getValue()) : String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 15), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- SuToggle
namespace
{
    void drawCell (Graphics& g, const Image& film, int i, Point<float> c)
    {
        const int cell = film.getWidth();
        const float d = (float) cell * 0.5f;
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (d, d).withCentre (c));
    }
}

SuToggle::SuToggle (AudioProcessorValueTreeState& s, const String& id, bool inv)
    : invert (inv), att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void SuToggle::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void SuToggle::paint (Graphics& g)
{
    const bool up = on != invert;
    const auto c = getLocalBounds().toFloat().getCentre();
    if (film.isValid()) { drawCell (g, film, up ? 0 : 1, c); return; }
    g.setColour (Colour (0xffb9bcc0)); g.fillEllipse (Rectangle<float> (34, 34).withCentre (c));
    g.setColour (Colours::black); g.drawLine (Line<float> (c, c.translated (0, up ? -22.0f : 22.0f)), 7.0f);
}

// ---------------------------------------------------------------------------------------------- the front
SupremFace::SupremFace (AudioProcessorValueTreeState& s, const String& pre, std::atomic<float>& hv)
    : apvts (s), prefix (pre), supply (hv),
      volume (s, pre + "volume"), bass (s, pre + "bass"), treble (s, pre + "treble"), hall (s, pre + "hall"), master (s, pre + "master"),
      vibrato (s, pre + "vibrato"), tempo (s, pre + "tempo"),
      vibOn (s, pre + "vibon", false), standby (s, pre + "standby", true), power (s, "power", false),
      modelSel (s, pre + "model", { "SUPER 80", "LUXOR 30" }), syncAtt (s, pre + "vibsync", syncBtn)
{
    volume.slider.setTooltip (String::fromUTF8 ("Lautst\xc3\xa4rke: channel volume, right after the first valve and the tone controls. The SUPER 80 has a lot of gain: it breaks up early"));
    bass.slider.setTooltip ("Bass: low end");
    treble.slider.setTooltip (String::fromUTF8 ("H\xc3\xb6hen: treble. On the SUPER 80 it brings in the full-range path, so it adds level too"));
    hall.slider.setTooltip ("Echo-Hall: the LUXOR 30's valve-driven spring reverb, lent to the SUPER 80 (its schematic leaves it out)");
    master.slider.setTooltip (String::fromUTF8 ("Gesamtlautst\xc3\xa4rke: master volume, SUPER 80 only. As on the real amp it does not go down to silence"));
    vibrato.slider.setTooltip ("Vibrato: depth of the tremolo. The SUPER 80 modulates the driver valves, the LUXOR 30 the bias of the EL34s (deeper)");
    tempo.slider.setTooltip ("Tempo: speed of the vibrato, 2 to 10 Hz");
    vibOn.setTooltip ("Vibrato on / off (the footswitch on the real amps)");
    syncBtn.setTooltip ("Sync: the vibrato follows the DAW's tempo. TEMPO then picks a note length, one per mark, from 1/1 to 1/16T, and the loudest point falls on the beat while the DAW plays");
    syncBtn.setClickingTogglesState (true);
    syncBtn.setLookAndFeel (&syncLnf);
    syncBtn.onStateChange = [this] { tempo.repaint(); };
    tempo.valueText = [this] (double v) { return syncBtn.getToggleState() ? String (supremkit::divName (supremkit::divIndex ((float) v))) : String (v, 1); };
    standby.setTooltip ("Vollbetrieb / Standby: lever down cuts the high tension. The note dies away as the capacitors drain, and swells back when you lift it");
    power.setTooltip ("Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
#if SU_HAS_IMG
    {
        // the fronts are Blender renders (blender/suprem/sup_front.py); knobs and levers are film strips,
        // the lamps, the logo and the values are painted live
        const char* names[2] { "panel_super_jpg", "panel_luxor_jpg" };
        for (int i = 0; i < 2; ++i) { int n = 0; if (auto* d = SupremImg::getNamedResource (names[i], n)) panelImg[i] = ImageCache::getFromMemory (d, n); }
        const auto strip = loadRoundStrip ("knob_jpg");
        for (auto* k : { &volume, &bass, &treble, &hall, &master, &vibrato, &tempo }) k->setFilmStrip (strip, 64);
        standby.film = power.film = loadRoundStrip ("toggle_jpg");
        vibOn.film = loadRoundStrip ("toggle_vib_jpg");
    }
#endif
    for (Component* c : std::initializer_list<Component*> {
             &volume, &bass, &treble, &hall, &master, &vibrato, &tempo, &vibOn, &syncBtn, &standby, &power, &modelSel })
        addAndMakeVisible (c);
    showModel();
}

SupremFace::~SupremFace() { syncBtn.setLookAndFeel (nullptr); }

void SupremFace::showModel()
{
    const int m = apvts.getRawParameterValue (prefix + "model")->load() > 0.5f ? 1 : 0;
    if (m == shownModel) return;
    shownModel = m;
    master.setVisible (m == 0);      // the LUXOR 30 has neither
    standby.setVisible (m == 0);
    repaint();
}

void SupremFace::tick()
{
    repaint (lampRect);
    showModel();
    for (auto* k : { &vibrato, &tempo }) k->setAlpha (vibOn.isOn() ? 1.0f : 0.75f);
}

void SupremFace::paint (Graphics& g)
{
    const auto& img = panelImg[jmax (0, shownModel)];
    if (img.isValid()) { g.setOpacity (1.0f); g.drawImage (img, getLocalBounds().toFloat()); }
    else { g.setColour (Colour (0xffc4c4c2)); g.fillRect (plate); }
    g.setColour (Colour (0xff17181a)); g.fillRoundedRectangle (modelSel.getBounds().toFloat().expanded (1.0f), 6.0f);
    paintBrand (g, brandRect.toFloat(), "SUPR3M", 30.0f);
    paintLamps (g);
}

// a small black key printed on the front, lit in the accent colour when on
void SupremFace::SyncLnf::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (b.getToggleState() ? ui::accent : Colour (over ? 0xff2a2b2e : 0xff17181a)); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
}
void SupremFace::SyncLnf::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? Colour (0xff101113) : Colour (0xffd6d7d9));
    g.setFont (ui::Fonts::get().interMed (10.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}
// square jewels: green = high tension up (it dips as the supply sags), red = mains
void SupremFace::paintLamps (Graphics& g)
{
    const bool on = apvts.getRawParameterValue ("power")->load() > 0.5f;
    const float ht = on ? jlimit (0.06f, 1.0f, (supply.load() - 250.0f) / 200.0f) : 0.0f;
    auto jewel = [&g] (Point<float> c, Colour col, float lv)
    {
        const auto r = Rectangle<float> (24, 24).withCentre (c);
        g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (r.expanded (3.0f).translated (0.5f, 2.0f), 3.0f);
        g.setGradientFill (ColourGradient (Colour (0xfff0f1f2), r.getX(), r.getY(), Colour (0xff6d7074), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r.expanded (2.5f), 3.0f);
        g.setGradientFill (ColourGradient (col.brighter (0.7f * lv).withMultipliedBrightness (0.28f + 0.72f * lv), c.x - 3, c.y - 4, col.darker (1.2f).withMultipliedBrightness (0.4f + 0.6f * lv), r.getRight(), r.getBottom(), true));
        g.fillRoundedRectangle (r, 1.5f);
        g.setColour (Colours::white.withAlpha (0.10f + 0.12f * lv)); g.fillRoundedRectangle (r.reduced (3.0f).withHeight (6.0f), 1.5f);
        g.setColour (Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (r, 1.5f, 1.0f);
        if (lv > 0.0f) { g.setGradientFill (ColourGradient (col.withAlpha (0.30f * lv), c, col.withAlpha (0.0f), c.translated (30.0f, 0), true)); g.fillEllipse (Rectangle<float> (60, 60).withCentre (c)); }
    };
    if (shownModel == 0) jewel ({ 1026.0f, 59.0f }, Colour (0xff18c860), ht);
    jewel ({ 1092.0f, 59.0f }, Colour (0xffff2a1c), on ? 1.0f : 0.0f);
}

// Blender: blender/suprem/sup_front.py, same px
void SupremFace::resized()
{
    SuKnob* k[] { &volume, &bass, &treble, &hall, &master, &vibrato, &tempo };
    const int x[] { 198, 302, 406, 510, 632, 754, 858 };
    for (int i = 0; i < 7; ++i) k[i]->setBounds (x[i] - 48, 24, 96, 116);
    vibOn.setBounds (942 - 26, 50, 52, 60);
    syncBtn.setBounds (942 - 24, 117, 48, 17);
    standby.setBounds (1168 - 26, 36, 52, 60);
    power.setBounds (1250 - 26, 36, 52, 60);
    modelSel.setBounds (1034, 194, 224, 26);
}
