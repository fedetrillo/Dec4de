#include "HoneyFace.h"
#include "HoneyImg.h"

using namespace juce;

namespace
{
    const Colour honey     (0xffe0a13a);
    const Colour honeyDark (0xff9c5f14);
    const Colour honeyLite (0xfff4c76a);
    const Colour capCream  (0xffd2d5d9);
}

HoneyFace::HoneyFace (AudioProcessorValueTreeState& s, const String& pre)
    : apvts (s), prefix (pre),
      drive (s, pre + "drive", "OVERDRIVE", capCream), tone (s, pre + "tone", "TONE", capCream), volume (s, pre + "volume", "VOLUME", capCream)
{
    for (auto* k : { &drive, &tone, &volume })
    {
        k->setGeometry (100, 64.0f, 13.0f, 15.5f);   // big rendered knob (the scale is printed on the panel)
        k->setVintage (true);
    }
    {   // rendered panel and knobs (scale and labels are printed on the panel)
        int n = 0;
        if (auto* d = HoneyImg::getNamedResource ("panel_jpg", n)) panelImg = ImageCache::getFromMemory (d, n);
        if (auto* d = HoneyImg::getNamedResource ("knob_jpg", n))
        {
            auto film = loadRoundFilmStrip (d, n);
            for (auto* k : { &drive, &tone, &volume }) k->setFilmStrip (film, 64);
        }
    }
    for (auto* k : { &drive, &tone, &volume }) addAndMakeVisible (k);
}

void HoneyFace::tick() { repaint (ledRect.expanded (8)); }

void HoneyFace::paint (Graphics& g)
{
    g.drawImageAt (tolex, 0, 0);
    auto pf = body.toFloat();

    // faceplate: one Blender render (aqua front, chrome trim and pinstripe, printing, lamp bezel); knobs are film strips
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    {
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (pf.expanded (4.0f), 9.0f);
        g.reduceClipRegion (clip);
        g.setOpacity (1.0f);
        g.drawImage (panelImg, pf.expanded (4.0f));
    }

    // brand
    auto br = brandRect.toFloat();
    paintBrand (g, br.withHeight (62.0f), "HON3Y", 54.0f);   // BATTERY AMPLIFIER is printed on the panel

    // jewel lamp follows the battery
    const float batt = apvts.getRawParameterValue (prefix + "battery")->load() / 10.0f;
    auto led = ledRect.toFloat();
    const auto* power = apvts.getRawParameterValue ("power");       // only the suite has it
    const float glow = power != nullptr && power->load() < 0.5f ? 0.15f : 0.35f + 0.65f * batt;
    g.setColour (honey.withAlpha (0.35f * glow)); g.fillEllipse (led.expanded (4.0f));
    g.setGradientFill (ColourGradient (honeyLite.withMultipliedBrightness (glow), led.getX() + 2, led.getY() + 2,
                                       honeyDark.withMultipliedBrightness (glow), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.2f);
}

void HoneyFace::resized()
{
    if (tolex.getWidth() != getWidth() || tolex.getHeight() != getHeight()) tolex = makeTolex (getWidth(), getHeight());

    // the amp: grille on the left, knobs on a dark plate, name on the right
    body = getLocalBounds().reduced (18, 14).withTrimmedBottom (4);
    auto bb = body.reduced (16, 16);
    bb.removeFromLeft (20);
    auto brand = bb.removeFromRight (250);
    brandRect = brand.withSizeKeepingCentre (240, 84).translated (0, -14);
    ledRect = Rectangle<int> (12, 12).withCentre ({ brand.getCentreX(), brand.getBottom() - 26 });
    bb.removeFromRight (20);
    controlPlate = bb.reduced (0, 6);
    {
        auto k = controlPlate.reduced (16, 8);
        const int w = k.getWidth() / 3;
        for (auto* c : { &drive, &tone, &volume })
            c->setBounds (k.removeFromLeft (w).withSizeKeepingCentre (130, controlPlate.getHeight() - 12));
    }
}

void paintBatteryGauge (Graphics& g, Rectangle<float> r, float volts)
{
    // a little 9 V cell whose charge drops with the BATTERY knob and flickers with sag
    auto& F = ui::Fonts::get();
    auto cell = r.withTrimmedRight (10.0f);
    g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (cell, 4.0f);
    g.setColour (ui::textDim); g.drawRoundedRectangle (cell, 4.0f, 1.2f);
    g.fillRoundedRectangle (Rectangle<float> (cell.getRight() + 1.0f, cell.getCentreY() - 8.0f, 7.0f, 16.0f), 2.0f);
    const float frac = jlimit (0.0f, 1.0f, (volts - 6.0f) / 3.2f);
    auto fill = cell.reduced (4.0f);
    g.setColour (frac > 0.45f ? honey : (frac > 0.2f ? Colour (0xffe0702a) : ui::led));
    g.fillRoundedRectangle (fill.withWidth (fill.getWidth() * frac), 2.0f);
    g.setColour (ui::text);
    g.setFont (F.interBold (13.0f));
    g.drawText (String (volts, 1) + " V", cell, Justification::centred, false);
    g.setColour (ui::textFaint);
    g.setFont (F.interMed (10.0f));
    g.drawText ("sag under load", r.translated (0, r.getHeight() + 4.0f).withHeight (14.0f), Justification::centredLeft, false);
}
