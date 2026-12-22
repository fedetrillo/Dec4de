#include "SansFace.h"
#include "SansParams.h"
#include "SansImg.h"

using namespace juce;

namespace
{
    const char* dipTip[8] {
        "Mid Boost 1: a second ground leg (10n) on the presence stage, more low-mid gain",
        "Mid Boost 2: 22n + 1k ground leg on the presence stage, a stronger, fuller mid push",
        "Low Drive: lets the lows through into the amp stage (10k across the link), thicker and looser",
        "Clean Amp: 100k across the first stage's feedback, about 20 dB less gain",
        "Bright: 4n7 across the link into AMP DRIVE, more upper mids into the clipper",
        "Vintage Tubes: 100p across the clipper's feedback, a smoother, darker breakup",
        "Speaker Edge: raises the last speaker filter, more bite on top",
        "Close Miking: 4n7 + 100k across the output stage, warmer and rounder, like a mic close to the cone" };
}

SansFace::SansFace (AudioProcessorValueTreeState& s, const String& pre)
    : inputSel (s, pre + "inputsel", { "LEAD", "NORM", "BASS" }),
      levelAtt (s, sanskit::ownId (pre, "level"), level), highAtt (s, pre + "high", high), presAtt (s, pre + "presence", presence), driveAtt (s, pre + "drive", drv)
{
    presence.setTooltip ("Presence Drive: gain and treble of the first stage (100k rheostat in its ground leg)");
    drv.setTooltip ("Amp Drive: how hard the second op-amp stage is pushed into its rails");
    high.setTooltip ("High: treble of the output stage (0 = dark, 10 = flat)");
    level.setTooltip ("Level: the pedal's output pot");

    for (auto [sl, id] : { std::pair<Slider*, const char*> { &presence, "presence" }, { &drv, "drive" }, { &high, "high" }, { &level, "level" } })
    {
        sl->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        sl->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        sl->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        sl->setMouseDragSensitivity (220);
        auto* prm = s.getParameter (sanskit::ownId (pre, id));
        sl->setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
    }
    auto get = [] (const char* res)
    {
        int size = 0;
        if (auto* data = SansImg::getNamedResource (res, size))
            return ImageFileFormat::loadFrom (data, (size_t) size);
        return Image();
    };
    panelImg = get ("panel_jpg");
    panelOnImg = get ("panel_on_jpg");
    const char* strips[4] { "knob_level_jpg", "knob_high_jpg", "knob_presence_jpg", "knob_drive_jpg" };
    for (int i = 0; i < 4; ++i) knobImg[i] = get (strips[i]);

    for (int i = 0; i < 8; ++i)
    {
        dipAtt[i] = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (s, pre + sanskit::kDipIds[i], dips[i]);
        dips[i].setTooltip (dipTip[i]);
        dips[i].onStateChange = [this] { repaint (dipRect); if (onSwitch) onSwitch(); };
        addAndMakeVisible (dips[i]);
    }
    for (Component* c : std::initializer_list<Component*> { &inputSel, &presence, &drv, &high, &level }) addAndMakeVisible (c);
}

void SansFace::tick()
{
    driveLv = jmax (drive != nullptr ? drive->load() : 0.0f, driveLv * 0.8f);
    repaint (ledRect.expanded (10));
    for (int i = 0; i < 4; ++i)
        if (const float v = (float) knobs[i]->getValue(); v != lastKnob[i]) { lastKnob[i] = v; repaint (knobF[i].getSmallestIntegerContainer()); }
}

void SansFace::paint (Graphics& g)
{
    g.drawImageAt (tolex, 0, 0);
    auto pf = body.toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);

    // the faceplate rendered in Blender (frame = body expanded by 4, rounded like the chassis)
    g.saveState();
    { Path clip; clip.addRoundedRectangle (panelF, 9.0f); g.reduceClipRegion (clip); }
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.setOpacity (1.0f);
    g.drawImage (panelImg, panelF);

    // a switch that is on: its lever up and its legend lit, cut from the second render
    auto fromOn = [&] (Rectangle<float> r)   // r in editor px
    {
        const auto src = ((r - panelF.getPosition()) * 2.0f).getSmallestIntegerContainer();
        g.drawImage (panelOnImg, r.getX(), r.getY(), r.getWidth(), r.getHeight(), src.getX(), src.getY(), src.getWidth(), src.getHeight());
    };
    for (int i = 0; i < 8; ++i)
        if (dips[i].getToggleState())
        {
            auto d = dips[i].getBounds().toFloat();
            fromOn (d.expanded (8.0f, 4.0f));                                             // lever and its slot
            fromOn (d.withY (d.getBottom() + 19.0f).withHeight (30.0f).expanded (24.0f, 0)); // legend
        }

    // knobs: the film strip frame for the current position
    for (int i = 0; i < 4; ++i)
    {
        if (knobImg[i].isNull()) continue;
        const int fs = knobImg[i].getWidth(), frames = knobImg[i].getHeight() / fs;
        const int f = jlimit (0, frames - 1, roundToInt ((float) knobs[i]->valueToProportionOfLength (knobs[i]->getValue()) * (float) (frames - 1)));
        g.drawImage (knobImg[i], knobF[i].getX(), knobF[i].getY(), knobF[i].getWidth(), knobF[i].getHeight(), 0, f * fs, fs, fs);
    }
    g.restoreState();

    // drive LED (live): lights as the clipper's output nears its rails; its DRIVE legend is on the faceplate
    {
        auto led = ledRect.toFloat();
        const float lv = jlimit (0.0f, 1.0f, (driveLv - 0.45f) * 2.2f);
        const Colour c = Colour (0xffff4a2e);
        if (lv > 0.02f) { g.setColour (c.withAlpha (0.4f * lv)); g.fillEllipse (led.expanded (6.0f * lv)); }
        g.setGradientFill (ColourGradient (c.darker (2.2f).interpolatedWith (c.brighter (0.4f), lv), led.getX() + 2, led.getY() + 2,
                                           c.darker (3.0f).interpolatedWith (c, lv), led.getRight(), led.getBottom(), true));
        g.fillEllipse (led);
        g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.0f);
    }
}

void SansFace::resized()
{
    if (tolex.getWidth() != getWidth() || tolex.getHeight() != getHeight()) tolex = makeTolex (getWidth(), getHeight());

    // LEVEL / HIGH in a column | name, input switch, drive LED and the voicing DIPs (2 x 4) | PRESENCE / DRIVE
    body = getLocalBounds().reduced (18, 14).withTrimmedBottom (4);
    auto bb = body.reduced (16, 12);
    const int colW = 270;
    const auto knobL = bb.removeFromLeft (colW);
    const auto knobR = bb.removeFromRight (colW);
    bb.reduce (24, 0);
    auto placeColumn = [] (Rectangle<int> r, Component& a, Component& b)
    {
        auto k = r.reduced (4, 2);
        const int h = k.getHeight() / 2;
        a.setBounds (k.removeFromTop (h).withSizeKeepingCentre (172, h).translated (0, 8));
        b.setBounds (k.withSizeKeepingCentre (172, h).translated (0, 8));
    };
    placeColumn (knobL, level, high);
    placeColumn (knobR, presence, drv);
    // knobs: 106 px, centred where the old face knobs were; film strip frames are 132 x 132 around them
    {
        for (int i = 0; i < 4; ++i)
        {
            const auto c = knobs[i]->getBounds().getPosition() + Point<int> (86, 86);
            knobF[i] = Rectangle<float> (132.0f, 132.0f).withCentre (c.toFloat());
            knobs[i]->setBounds (Rectangle<int> (106, 106).withCentre (c));
        }
    }
    panelF = body.toFloat().expanded (4.0f);

    auto mid = bb;
    mid.removeFromTop (108);      // the name, on the plate
    auto selRow = mid.removeFromTop (30);
    const auto selRect = selRow.withSizeKeepingCentre (230, 30);
    inputSel.setBounds (selRect);
    ledRect = Rectangle<int> (12, 12).withCentre ({ selRect.getRight() + 30, selRect.getCentreY() });
    mid.removeFromTop (16);
    dipRect = mid.withSizeKeepingCentre (jmin (mid.getWidth(), 520), mid.getHeight());

    auto d = dipRect.reduced (40, 14);
    const int dw = 24, dh = 38, pitch = d.getWidth() / 4, rowH = d.getHeight() / 2;
    for (int row = 0; row < 2; ++row)
        for (int i = 0; i < 4; ++i)
            dips[row * 4 + i].setBounds (Rectangle<int> (dw, dh).withCentre ({ d.getX() + pitch * i + pitch / 2, d.getY() + rowH * row + 8 + dh / 2 }));
}
