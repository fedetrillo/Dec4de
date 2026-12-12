#include "SansEditor.h"
#include "SansImg.h"

using namespace juce;

namespace
{
    constexpr int kBaseH = 694, kDrawerH = 438;   // same drawer as DIC4DE
    const Colour yellow    (0xfff5c518);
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

void DipLever::paintButton (Graphics& g, bool over, bool)
{
    if (imageMode) return;
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    // slot
    g.setColour (Colour (0xff0b0c0d)); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (Colour (0xff3a3c40)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
    // lever: up = on
    const bool on = getToggleState();
    auto lever = r.reduced (3.0f).withHeight (r.getHeight() * 0.46f);
    if (! on) lever.setY (r.getBottom() - 3.0f - lever.getHeight());
    const Colour c = on ? yellow : Colour (0xffc9ccd0);
    g.setGradientFill (ColourGradient (c.brighter (0.25f), lever.getX(), lever.getY(), c.darker (0.35f), lever.getX(), lever.getBottom(), false));
    g.fillRoundedRectangle (lever, 2.0f);
    g.setColour (Colours::black.withAlpha (0.35f));
    for (int i = 0; i < 3; ++i)
        g.drawHorizontalLine ((int) (lever.getY() + lever.getHeight() * (0.3f + 0.2f * (float) i)), lever.getX() + 3.0f, lever.getRight() - 3.0f);
    if (over) { g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (r, 3.0f); }
}

SansEditor::SansEditor (SansProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      inputSel (p.apvts, "inputsel", { "LEAD", "NORM", "BASS" }),
      presAtt (p.apvts, "presence", presence), driveAtt (p.apvts, "drive", drive),
      highAtt (p.apvts, "high", high), levelAtt (p.apvts, "level", level),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuit) while playing. Exports always render in HQ. Off = about half the CPU.");
    roomToggle.setButtonText ("ROOM");
    presence.setTooltip ("Presence Drive: gain and treble of the first stage (100k rheostat in its ground leg)");
    drive.setTooltip ("Amp Drive: how hard the second op-amp stage is pushed into its rails");
    high.setTooltip ("High: treble of the output stage (0 = dark, 10 = flat)");
    level.setTooltip ("Level: the pedal's output pot");

    for (auto [sl, id] : { std::pair<Slider*, const char*> { &presence, "presence" }, { &drive, "drive" }, { &high, "high" }, { &level, "level" } })
    {
        sl->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        sl->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        sl->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        sl->setMouseDragSensitivity (220);
        auto* prm = p.apvts.getParameter (id);
        sl->setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
    }
    {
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
    }

    for (int i = 0; i < 8; ++i)
    {
        dipAtt[i] = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, SansProcessor::kDipIds[i], dips[i]);
        dips[i].setTooltip (dipTip[i]);
        dips[i].imageMode = true;
        dips[i].onStateChange = [this] { repaint (dipRect); repaint (cGuide); };
        addAndMakeVisible (dips[i]);
    }

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &inputSel, &presence, &drive, &high, &level,
             &roomMix, &roomSize, &roomToggle })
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
    advButton.onClick = [this] { setAdvanced (! advOpen); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);
    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    tuner.attach (*this);
    startTimerHz (30);
}

SansEditor::~SansEditor() { setLookAndFeel (nullptr); }

void SansEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (1320, open ? kBaseH + kDrawerH : kBaseH);
}

void SansEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void SansEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    driveLv = jmax (proc.drive.load(), driveLv * 0.8f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (ledRect.expanded (10));
    {
        Slider* ks[4] { &level, &high, &presence, &drive };
        for (int i = 0; i < 4; ++i)
            if (const float v = (float) ks[i]->getValue(); v != lastKnob[i]) { lastKnob[i] = v; repaint (knobF[i].getSmallestIntegerContainer()); }
    }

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

    auto dim = [] (bool on, std::initializer_list<Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.45f); };
    dim (gateToggle.getToggleState(), { &thrKnob });
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
}

void SansEditor::paintBody (Graphics& g)
{
    auto pf = body.toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    if (panelImg.isNull()) return;

    // the faceplate rendered in Blender (frame = body expanded by 4, rounded like the chassis)
    Graphics::ScopedSaveState ss (g);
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
    Slider* ks[4] { &level, &high, &presence, &drive };
    for (int i = 0; i < 4; ++i)
    {
        if (knobImg[i].isNull()) continue;
        const int fs = knobImg[i].getWidth(), frames = knobImg[i].getHeight() / fs;
        const int f = jlimit (0, frames - 1, roundToInt ((float) ks[i]->valueToProportionOfLength (ks[i]->getValue()) * (float) (frames - 1)));
        g.drawImage (knobImg[i], knobF[i].getX(), knobF[i].getY(), knobF[i].getWidth(), knobF[i].getHeight(), 0, f * fs, fs, fs);
    }
}

void SansEditor::paint (Graphics& g)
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

    g.drawImageAt (tolex, stage.getX(), stage.getY());
    paintBody (g);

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

    // strip
    g.setColour (Colour (0xff111214)); g.fillRect (Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cGuide, "VOICING SWITCHES", true, false);
    {
        // the chart printed on the back of the pedal: what each switch does
        const char* guide[8] { "Mid Boost 1: fuller low mids",   "Mid Boost 2: stronger mid push",
                               "Low Drive: lows into the clipper", "Clean Amp: about 20 dB less gain",
                               "Bright: more upper mids",         "Vintage Tubes: smoother breakup",
                               "Speaker Edge: more bite on top",  "Close Miking: warmer, rounder" };
        auto gr = cGuide.reduced (16, 12);
        gr.removeFromTop (32);
        const int cw = gr.getWidth() / 4, rh = gr.getHeight() / 2;
        for (int i = 0; i < 8; ++i)
        {
            auto cell = Rectangle<int> (gr.getX() + cw * (i / 2), gr.getY() + rh * (i % 2), cw, rh).reduced (4, 6);
            const bool on = dips[i].getToggleState();
            g.setColour (on ? yellow : ui::textFaint);
            g.setFont (F.interBold (12.0f));
            g.drawText (String (i + 1), cell.removeFromLeft (18), Justification::centredLeft);
            g.setColour (on ? ui::text : ui::textDim);
            g.setFont (F.interMed (11.5f));
            g.drawFittedText (guide[i], cell, Justification::centredLeft, 2);
        }
    }
}

void SansEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (444);
    if (tolex.getWidth() != stage.getWidth() || tolex.getHeight() != stage.getHeight())
        tolex = makeTolex (stage.getWidth(), stage.getHeight());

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
    // presets on top, the tuner strip under them
    auto tcol = t.withSizeKeepingCentre (jmin (320, t.getWidth()), 60);
    presetArea = tcol.removeFromTop (32);
    tuner.mini.setBounds (tcol.removeFromBottom (22));
    tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (jmax (stage.getHeight(), 340)));
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // ---- the pedal: LEVEL / HIGH in a column | brand, input switch, drive LED and the voicing DIPs (2 x 4) | PRESENCE / DRIVE
    body = stage.reduced (18, 14).withTrimmedBottom (4);
    auto bb = body.reduced (16, 12);
    const int colW = 270;
    knobL = bb.removeFromLeft (colW);
    knobR = bb.removeFromRight (colW);
    bb.reduce (24, 0);
    auto placeColumn = [] (Rectangle<int> r, Component& a, Component& b)
    {
        auto k = r.reduced (4, 2);
        const int h = k.getHeight() / 2;
        a.setBounds (k.removeFromTop (h).withSizeKeepingCentre (172, h).translated (0, 8));
        b.setBounds (k.withSizeKeepingCentre (172, h).translated (0, 8));
    };
    placeColumn (knobL, level, high);
    placeColumn (knobR, presence, drive);
    // knobs: 106 px, centred where the old face knobs were; film strip frames are 132 x 132 around them
    {
        Slider* ks[4] { &level, &high, &presence, &drive };
        for (int i = 0; i < 4; ++i)
        {
            const auto c = ks[i]->getBounds().getPosition() + Point<int> (86, 86);
            knobF[i] = Rectangle<float> (132.0f, 132.0f).withCentre (c.toFloat());
            ks[i]->setBounds (Rectangle<int> (106, 106).withCentre (c));
        }
    }
    panelF = body.toFloat().expanded (4.0f);

    auto mid = bb;
    brandRect = mid.removeFromTop (78).withSizeKeepingCentre (420, 78);
    mid.removeFromTop (30);
    auto selRow = mid.removeFromTop (30);
    selRect = selRow.withSizeKeepingCentre (230, 30);
    inputSel.setBounds (selRect);
    ledRect = Rectangle<int> (12, 12).withCentre ({ selRect.getRight() + 30, selRect.getCentreY() });
    mid.removeFromTop (16);
    dipRect = mid.withSizeKeepingCentre (jmin (mid.getWidth(), 520), mid.getHeight());

    auto d = dipRect.reduced (40, 14);
    const int dw = 24, dh = 38, pitch = d.getWidth() / 4, rowH = d.getHeight() / 2;
    for (int row = 0; row < 2; ++row)
    {
        for (int i = 0; i < 4; ++i)
            dips[row * 4 + i].setBounds (Rectangle<int> (dw, dh).withCentre ({ d.getX() + pitch * i + pitch / 2, d.getY() + rowH * row + 8 + dh / 2 }));
        auto& a = dips[row * 4]; auto& b = dips[row * 4 + 3];
        dipBank[row] = Rectangle<int> (a.getX(), a.getY(), b.getRight() - a.getX(), dh);
    }

    // ---- control strip
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (kBaseH);
    advPanel.setBounds (drawer);
    cRoom = s.removeFromLeft (300); s.removeFromLeft (10);
    cGuide = s;
    constexpr int kH = 100;
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
}
