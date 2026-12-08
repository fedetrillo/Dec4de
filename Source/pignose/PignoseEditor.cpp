#include "PignoseEditor.h"

using namespace juce;

namespace
{
    const Colour cream     (0xffeee3c8);
    const Colour creamDark (0xffb9a882);
    const Colour ink       (0xfff1e6cc);   // silkscreen on the dark panel
    const Colour leatherC  (0xff5a3a26);
    const Colour panelC    (0xff1d1714);

    Image makeLeather (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.setGradientFill (ColourGradient (leatherC.brighter (0.12f), 0, 0, leatherC.darker (0.35f), 0, (float) h, false));
        g.fillAll();
        Random rng (7);
        for (int i = 0; i < w * h / 7; ++i)   // pebbled grain
        {
            const float x = rng.nextFloat() * (float) w, y = rng.nextFloat() * (float) h, r = 0.6f + rng.nextFloat() * 1.6f;
            g.setColour ((rng.nextBool() ? Colours::black : Colours::white).withAlpha (0.05f + 0.06f * rng.nextFloat()));
            g.fillEllipse (x, y, r, r);
        }
        return img;
    }
}

// ---------------------------------------------------------------------------------------------- PigKnob
void PigKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float d = jmin (r.getWidth(), r.getHeight());
    auto k = r.withSizeKeepingCentre (d, d);
    const float ang = a0 + pos * (a1 - a0);
    const auto c = k.getCentre();

    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillEllipse (k.translated (0, d * 0.05f).expanded (1.0f));
    // skirt
    g.setGradientFill (ColourGradient (cream.brighter (0.1f), k.getX(), k.getY(), creamDark.darker (0.25f), k.getRight(), k.getBottom(), false));
    g.fillEllipse (k);
    g.setColour (Colours::black.withAlpha (0.35f)); g.drawEllipse (k, 1.0f);
    if (big)
    {
        // knurled rim, then a recessed dish with two dimples and a raised pointer bar
        for (int i = 0; i < 48; ++i)
        {
            const float t = ang + MathConstants<float>::twoPi * (float) i / 48.0f;
            const Point<float> p1 = c.getPointOnCircumference (d * 0.49f, t), p2 = c.getPointOnCircumference (d * 0.43f, t);
            g.setColour (Colours::black.withAlpha (0.18f)); g.drawLine ({ p1, p2 }, 1.2f);
        }
        auto dish = k.reduced (d * 0.11f);
        g.setGradientFill (ColourGradient (creamDark.darker (0.15f), dish.getX(), dish.getY(), cream.brighter (0.15f), dish.getRight(), dish.getBottom(), false));
        g.fillEllipse (dish);
        g.setColour (Colours::black.withAlpha (0.25f)); g.drawEllipse (dish, 1.0f);
        for (float s : { -1.0f, 1.0f })
        {
            const auto p = c.getPointOnCircumference (d * 0.14f, ang + s * MathConstants<float>::halfPi);
            auto hole = Rectangle<float> (d * 0.12f, d * 0.17f).withCentre (p);
            Path ph; ph.addEllipse (hole);
            ph.applyTransform (AffineTransform::rotation (ang, p.x, p.y));
            g.setColour (Colour (0xff2a1d16)); g.fillPath (ph);
            g.setColour (Colours::white.withAlpha (0.25f)); g.strokePath (ph, PathStrokeType (1.0f));
        }
    }
    else
    {
        auto cap = k.reduced (d * 0.2f);
        g.setGradientFill (ColourGradient (cream.brighter (0.2f), cap.getX(), cap.getY(), creamDark, cap.getRight(), cap.getBottom(), false));
        g.fillEllipse (cap);
    }
    // pointer
    const auto p1 = c.getPointOnCircumference (d * (big ? 0.30f : 0.12f), ang), p2 = c.getPointOnCircumference (d * 0.47f, ang);
    g.setColour (Colour (0xff2a1d16)); g.drawLine ({ p1, p2 }, big ? 4.0f : 3.0f);
}

PigKnob::PigKnob (AudioProcessorValueTreeState& s, const String& id, const String& l, bool b)
    : label (l), big (b), att (s, id, slider)
{
    lnf.big = b;
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
PigKnob::~PigKnob() { slider.setLookAndFeel (nullptr); }

void PigKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (26);
    r.removeFromBottom (22);
    const int d = big ? jmin (r.getWidth(), r.getHeight()) : jmin (r.getWidth() - 50, r.getHeight() - 8);
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void PigKnob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    g.setColour (ink);
    drawTracked (g, label, b.withHeight (22.0f), F.narrow (big ? 17.0f : 14.0f), 0.22f, Justification::centred);
    g.setFont (F.interMed (11.5f));
    g.setColour (ink.withAlpha (0.75f));
    g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 18.0f), Justification::centred);

    // scale dots, and the end legends
    auto sb = slider.getBounds().toFloat();
    const auto c = sb.getCentre();
    const float rr = sb.getWidth() * 0.5f + 7.0f;
    for (int i = 0; i <= 10; ++i)
    {
        const float a = MathConstants<float>::pi * (1.2f + 1.6f * (float) i / 10.0f);
        g.setColour (ink.withAlpha (0.7f));
        g.fillEllipse (Rectangle<float> (3.0f, 3.0f).withCentre (c.getPointOnCircumference (rr, a)));
    }
    if (ends.size() == 2)
    {
        g.setFont (F.narrow (11.0f));
        for (int e = 0; e < 2; ++e)
        {
            const float a = MathConstants<float>::pi * (e == 0 ? 1.2f : 2.8f);
            const auto p = c.getPointOnCircumference (rr + 12.0f, a).translated (0, 12.0f);
            g.drawText (ends[e], Rectangle<float> (60.0f, 14.0f).withCentre (p), Justification::centred);
        }
    }
}

// ---------------------------------------------------------------------------------------------- PigToggle
PigToggle::PigToggle (AudioProcessorValueTreeState& s, const String& id, StringArray l, const String& t)
    : labels (std::move (l)), title (t),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}

void PigToggle::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture ((float) (selected == 0 ? 1 : 0)); }

void PigToggle::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    g.setColour (ink);
    drawTracked (g, title, b.removeFromTop (20.0f), F.narrow (13.0f), 0.22f, Justification::centred);
    auto mid = b.withSizeKeepingCentre (b.getWidth(), b.getHeight());
    auto top = mid.removeFromTop (18.0f), bot = mid.removeFromBottom (18.0f);
    g.setFont (F.narrow (12.5f));
    g.setColour (selected == 0 ? ink : ink.withAlpha (0.45f)); g.drawText (labels[0], top, Justification::centred);
    g.setColour (selected == 1 ? ink : ink.withAlpha (0.45f)); g.drawText (labels[1], bot, Justification::centred);
    // nut + lever
    const auto c = mid.getCentre();
    auto nut = Rectangle<float> (26.0f, 26.0f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xffe8eaec), nut.getX(), nut.getY(), Colour (0xff70757a), nut.getRight(), nut.getBottom(), false));
    g.fillEllipse (nut);
    g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (nut, 1.0f);
    const float dir = selected == 0 ? -1.0f : 1.0f;
    const Point<float> tip (c.x, c.y + dir * jmin (26.0f, mid.getHeight() * 0.5f - 2.0f));
    g.setColour (Colours::black.withAlpha (0.35f)); g.drawLine ({ c.translated (2, 2), tip.translated (2, 2) }, 7.0f);
    g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), c.x - 4, c.y, Colour (0xff8a8f94), c.x + 4, c.y, false));
    g.drawLine ({ c, tip }, 7.0f);
    g.fillEllipse (Rectangle<float> (11.0f, 11.0f).withCentre (tip));
}

// ---------------------------------------------------------------------------------------------- editor
PignoseEditor::PignoseEditor (PignoseProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      volume (p.apvts, "volume", "VOLUME", true), battery (p.apvts, "battery", "BATTERY", false), lid (p.apvts, "lid", "LID", false),
      version (p.apvts, "version", { "GE", "SI" }, "CIRCUIT"), outSel (p.apvts, "outsel", { "SPEAKER", "PREAMP OUT" }, "OUTPUT"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuit) while playing. Exports always render in HQ. Off = about half the CPU.");
    roomToggle.setButtonText ("ROOM");
    volume.slider.setTooltip ("Volume: the only control on the amp. It is also its gain: past half way the push-pull stage runs out of battery");
    battery.slider.setTooltip ("Battery: 10 = fresh cells, 0 = nearly flat (lower voltage, more internal resistance: earlier breakup and sag)");
    lid.slider.setTooltip ("Lid: 0 = shut in front of the speaker (muffled, boxy), 10 = wide open");
    battery.ends = { "FLAT", "FRESH" };
    lid.ends = { "SHUT", "OPEN" };
    version.setTooltip ("GE: the original all-germanium PNP circuit. SI: the later silicon NPN circuit (2SC9014 / TIP41C)");
    outSel.setTooltip ("Speaker: the 5\" cone in its box. Preamp Out: the output transformer's secondary through 33k, no speaker");

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &volume, &battery, &lid, &version, &outSel, &roomMix, &roomSize, &roomToggle })
        addAndMakeVisible (c);

    prevBtn.getProperties().set ("flat", true);
    nextBtn.getProperties().set ("flat", true);
    refreshPresetBox();
    presetBox.onChange = [this]
    {
        const int i = presetBox.getSelectedItemIndex();
        if (i >= 0 && i != proc.getCurrentProgram()) proc.setCurrentProgram (i);
    };
    auto step = [this] (int d)
    {
        const int n = proc.getNumPrograms();
        proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n);
        presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    };
    prevBtn.onClick = [step] { step (-1); };
    nextBtn.onClick = [step] { step (1); };
    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit about -10 dBFS");
    autoBtn.onClick = [this] { proc.startAutoInput(); };

    addAndMakeVisible (sizeBtn);
    sizeBtn.getScale = [this] { return (float) proc.apvts.state.getProperty ("uiScale", 1.0f); };
    sizeBtn.setScale = [this] (float sc) { proc.apvts.state.setProperty ("uiScale", sc, nullptr); setScaleFactor (sc); };
    setSize (1180, 694);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    startTimerHz (30);
}

PignoseEditor::~PignoseEditor() { setLookAndFeel (nullptr); }

void PignoseEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void PignoseEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    driveLv = jmax (proc.drive.load(), driveLv * 0.8f);
    vcc = proc.supply.load();
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (ledRect.expanded (14));
    repaint (cInfo);

    float autoDb;
    if (proc.takeAutoResult (autoDb))
        if (auto* prm = proc.apvts.getParameter ("input"))
            prm->setValueNotifyingHost (prm->convertTo0to1 (autoDb));
    const bool listening = proc.isAutoInputRunning();
    const String autoText = listening ? "LISTEN" : "AUTO";
    if (autoBtn.getButtonText() != autoText) autoBtn.setButtonText (autoText);
    autoBtn.getProperties().set ("active", listening);
    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram())
        presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);

    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &roomMix, (Component*) &roomSize }) c->setAlpha (roomToggle.getToggleState() ? 1.0f : 0.45f);
    lid.setAlpha (outSel.index() == 0 ? 1.0f : 0.45f);
}

void PignoseEditor::paintCase (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto cr = caseRect.toFloat();

    // the case: pebbled leatherette, rounded corners, cream piping
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (cr.translated (0, 9).expanded (3), 22.0f);
    {
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (cr, 20.0f);
        g.reduceClipRegion (clip);
        g.drawImageAt (leather, caseRect.getX(), caseRect.getY());
    }
    g.setColour (cream.withAlpha (0.85f)); g.drawRoundedRectangle (cr.reduced (7.0f), 15.0f, 2.0f);
    g.setColour (Colours::black.withAlpha (0.4f)); g.drawRoundedRectangle (cr.reduced (9.5f), 13.0f, 1.0f);
    // stitching
    {
        Path st; st.addRoundedRectangle (cr.reduced (13.0f), 11.0f);
        Path dashed; const float dl[] { 5.0f, 4.0f };
        PathStrokeType (1.2f).createDashedStroke (dashed, st, dl, 2);
        g.setColour (cream.withAlpha (0.45f)); g.fillPath (dashed);
    }

    // grille: round speaker opening behind cloth, the lid hinge above it
    auto gr = grille.toFloat();
    g.setColour (Colour (0xff0d0a08)); g.fillEllipse (gr.expanded (8.0f));
    g.setColour (cream.withAlpha (0.8f)); g.drawEllipse (gr.expanded (8.0f), 2.0f);
    g.setGradientFill (ColourGradient (Colour (0xff3b2f27), gr.getCentreX(), gr.getCentreY(), Colour (0xff1a1410), gr.getRight(), gr.getBottom(), true));
    g.fillEllipse (gr);
    {
        Graphics::ScopedSaveState ss (g);
        Path cl; cl.addEllipse (gr); g.reduceClipRegion (cl);
        g.setColour (Colours::black.withAlpha (0.28f));
        for (float y = gr.getY(); y < gr.getBottom(); y += 3.0f) g.drawHorizontalLine ((int) y, gr.getX(), gr.getRight());
        for (float x = gr.getX(); x < gr.getRight(); x += 3.0f) g.drawVerticalLine ((int) x, gr.getY(), gr.getBottom());
        // the lid's shadow over the cone when it is shut
        const float shut = 1.0f - (float) proc.apvts.getRawParameterValue ("lid")->load() / 10.0f;
        g.setColour (Colours::black.withAlpha (0.55f * shut));
        g.fillRect (gr.withHeight (gr.getHeight() * (0.15f + 0.85f * shut)));
    }

    // control panel: dark plate with cream silkscreen
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (pf.translated (0, 4), 10.0f);
    g.setGradientFill (ColourGradient (panelC.brighter (0.15f), pf.getX(), pf.getY(), panelC.darker (0.4f), pf.getX(), pf.getBottom(), false));
    g.fillRoundedRectangle (pf, 10.0f);
    g.setColour (cream.withAlpha (0.55f)); g.drawRoundedRectangle (pf.reduced (5.0f), 7.0f, 1.0f);
    for (auto corner : { pf.getTopLeft() + Point<float> (14, 14), pf.getTopRight() + Point<float> (-14, 14),
                         pf.getBottomLeft() + Point<float> (14, -14), pf.getBottomRight() + Point<float> (-14, -14) })
    {
        auto sc = Rectangle<float> (9.0f, 9.0f).withCentre (corner);
        g.setGradientFill (ColourGradient (Colour (0xffdcdfe2), sc.getX(), sc.getY(), Colour (0xff6a6e72), sc.getRight(), sc.getBottom(), false));
        g.fillEllipse (sc);
        g.setColour (Colours::black.withAlpha (0.6f)); g.drawLine (sc.getX() + 2, sc.getCentreY(), sc.getRight() - 2, sc.getCentreY(), 1.2f);
    }

    // brand
    auto br = brandRect.toFloat();
    paintBrand (g, br.withHeight (50.0f), "P1GNO1SE", 38.0f);
    g.setColour (ink);
    drawTracked (g, "PORTABLE BATTERY AMPLIFIER", br.withTrimmedTop (54.0f).withHeight (16.0f), F.narrow (12.0f), 0.26f, Justification::centred);

    // pilot: glows with the supply, flickers brighter as the output stage clips
    {
        auto led = ledRect.toFloat();
        const float on = jlimit (0.0f, 1.0f, (vcc - 4.0f) / 5.0f);
        const float lv = jlimit (0.0f, 1.0f, 0.45f + 0.55f * on + 0.25f * jlimit (0.0f, 1.0f, (driveLv - 0.6f) * 3.0f));
        const Colour c (0xffff4a2e);
        g.setColour (c.withAlpha (0.35f * lv)); g.fillEllipse (led.expanded (7.0f * lv));
        g.setGradientFill (ColourGradient (c.brighter (0.4f).withMultipliedBrightness (lv), led.getX() + 2, led.getY() + 2,
                                           c.darker (1.5f), led.getRight(), led.getBottom(), true));
        g.fillEllipse (led);
        g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.2f);
        g.setColour (ink);
        g.setFont (F.narrow (11.5f));
        g.drawText (String (vcc, 1) + " V", led.withWidth (70.0f).translated (led.getWidth() + 8.0f, 0).withSizeKeepingCentre (70.0f, 14.0f), Justification::centredLeft);
    }

}

void PignoseEditor::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    g.fillAll (ui::bg);
    g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, 0, Colour (0xff141517), 0, (float) topBar.getBottom(), false));
    g.fillRect (topBar);
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth());
    paintMakerLogo (g, logoSlot.toFloat());
    paintMeter (g, inMeter, inLv);
    paintMeter (g, outMeter, outLv);
    {
        g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (grRect.toFloat(), 1.5f);
        const float grDb = -Decibels::gainToDecibels (1.0f - jlimit (0.0f, 0.99f, grLv));
        g.setColour (ui::accent);
        g.fillRoundedRectangle (grRect.toFloat().withWidth (jlimit (0.0f, 1.0f, grDb / 6.0f) * (float) grRect.getWidth()), 1.5f);
    }
    g.setColour (ui::hair);
    g.drawVerticalLine (gateToggle.getX() - 20, (float) topBar.getY() + 20, (float) topBar.getBottom() - 20);

    g.setColour (Colour (0xff101113)); g.fillRect (stage);
    paintCase (g);

    // strip
    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cInfo, "CIRCUIT", true, false);
    {
        const bool si = version.index() == 1;
        auto r = cInfo.reduced (18, 12);
        r.removeFromTop (30);
        g.setColour (ui::text);
        g.setFont (F.interBold (13.0f));
        g.drawText (si ? "SI: silicon NPN (2SC9014, 2 x TIP41C), 6 x AA" : "GE: germanium PNP (2SB172A, 2SB175B, 2 x 2SB324H), 9 V pack",
                    r.removeFromTop (20), Justification::centredLeft);
        g.setColour (ui::textDim);
        g.setFont (F.interMed (12.0f));
        g.drawFittedText (si ? "50k linear volume, 1M / 120k input bias, diode-biased output stage, 2.2 ohm emitters, 1000u on the supply. Harder knee, earlier fuzz."
                             : "A10k log volume, 470k / 39k input bias, thermistor-biased output stage, 1 ohm emitters, no reservoir cap. Rounder breakup, more sag.",
                          r.removeFromTop (36), Justification::centredLeft, 2);
        g.setColour (ui::textFaint);
        g.drawText ("Supply now: " + String (vcc, 2) + " V", r.removeFromTop (18), Justification::centredLeft);
    }
}

void PignoseEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (444);

    // ---- top bar (same as the rest of the family)
    auto t = topBar.reduced (20, 8);
    logoSlot = t.removeFromLeft (128);
    t.removeFromLeft (20);
    inMeter = t.removeFromLeft (4).withSizeKeepingCentre (4, 56);
    t.removeFromLeft (10);
    inKnob.setBounds (t.removeFromLeft (64).withSizeKeepingCentre (64, 76));
    t.removeFromLeft (6);
    autoBtn.setBounds (t.removeFromLeft (52).withSizeKeepingCentre (52, 22));
    t.removeFromLeft (34);
    gateToggle.setBounds (t.removeFromLeft (84).withSizeKeepingCentre (84, 24));
    t.removeFromLeft (8);
    thrKnob.setBounds (t.removeFromLeft (70).withSizeKeepingCentre (70, 76));
    sizeBtn.setBounds (t.removeFromRight (20).withSizeKeepingCentre (18, 18));
    t.removeFromRight (10);
    outMeter = t.removeFromRight (4).withSizeKeepingCentre (4, 56);
    t.removeFromRight (10);
    outKnob.setBounds (t.removeFromRight (64).withSizeKeepingCentre (64, 76));
    t.removeFromRight (14);
    {
        auto lim = t.removeFromRight (84);
        limitToggle.setBounds (lim.withSizeKeepingCentre (84, 24).translated (0, -6));
        grRect = Rectangle<int> (lim.getX(), lim.getCentreY() + 12, 84, 3);
    }
    t.removeFromRight (12);
    highCut.setBounds (t.removeFromRight (66).withSizeKeepingCentre (66, 76));
    lowCut.setBounds (t.removeFromRight (66).withSizeKeepingCentre (66, 76));
    t.removeFromRight (12);
    hqToggle.setBounds (t.removeFromRight (70).withSizeKeepingCentre (70, 24));
    t.removeFromRight (14);
    {
        auto pa = t.withSizeKeepingCentre (jmin (300, t.getWidth()), 36);
        prevBtn.setBounds (pa.removeFromLeft (32));
        nextBtn.setBounds (pa.removeFromRight (32));
        presetBox.setBounds (pa.reduced (4, 0));
    }

    // ---- the amp: leatherette case, control plate on the left, round grille on the right
    caseRect = stage.reduced (26, 18);
    auto inner = caseRect.reduced (30, 28);
    const int gd = jmin (inner.getHeight(), 340);
    grille = inner.removeFromRight (gd + 30).withSizeKeepingCentre (gd, gd);
    inner.removeFromRight (20);
    panel = inner;

    if (leather.getWidth() != caseRect.getWidth() || leather.getHeight() != caseRect.getHeight())
        leather = makeLeather (caseRect.getWidth(), caseRect.getHeight());

    // plate: brand on top, then VOLUME | BATTERY | LID | CIRCUIT | OUTPUT in one row
    auto pnl = panel.reduced (24, 20);
    brandRect = pnl.removeFromTop (78).withSizeKeepingCentre (420, 78);
    ledRect = Rectangle<int> (14, 14).withCentre ({ pnl.getX() + 22, brandRect.getY() + 24 });
    pnl.removeFromTop (8);
    auto row = pnl;
    volume.setBounds (row.removeFromLeft (230).withSizeKeepingCentre (220, jmin (row.getHeight(), 246)));
    const int w = row.getWidth() / 4;
    battery.setBounds (row.removeFromLeft (w).withSizeKeepingCentre (jmin (w, 150), 150).translated (0, -14));
    lid.setBounds (row.removeFromLeft (w).withSizeKeepingCentre (jmin (w, 150), 150).translated (0, -14));
    version.setBounds (row.removeFromLeft (w).withSizeKeepingCentre (jmin (w, 100), 130).translated (0, -14));
    outSel.setBounds (row.withSizeKeepingCentre (jmin (w, 100), 130).translated (0, -14));

    // ---- control strip
    auto s = getLocalBounds().withTop (stage.getBottom()).reduced (14, 10);
    cRoom = s.removeFromLeft (300); s.removeFromLeft (10);
    cInfo = s;
    constexpr int kH = 100;
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
}
