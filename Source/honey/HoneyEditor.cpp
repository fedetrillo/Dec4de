#include "HoneyEditor.h"
#include "HoneyImg.h"

using namespace juce;

namespace
{
    const Colour honey     (0xffe0a13a);
    const Colour honeyDark (0xff9c5f14);
    const Colour honeyLite (0xfff4c76a);
    const Colour capCream  (0xffd2d5d9);
}

HoneyEditor::HoneyEditor (HoneyProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      drive (p.apvts, "drive", "OVERDRIVE", capCream), tone (p.apvts, "tone", "TONE", capCream), volume (p.apvts, "volume", "VOLUME", capCream),
      battery (p.apvts, "battery", "BATTERY"), roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabtype", { "2\" MINI", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuit) while playing. Exports always render in HQ. Off = about half the CPU.");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    battery.slider.setTooltip ("Battery voltage: a tired cell sags and squashes when you dig in");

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

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &drive, &tone, &volume, &battery, &roomMix, &roomSize, &roomToggle, &cabToggle, &cabType, &irButton })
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

    irButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Load an impulse response (.wav / .aif)", File(), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
            [this] (const FileChooser& fc)
            {
                auto f = fc.getResult();
                if (! f.existsAsFile()) return;
                proc.loadImpulseResponse (f);
                if (auto* prm = proc.apvts.getParameter ("cabtype"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) HoneyProcessor::cabIR));
                repaint();
            });
    };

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

HoneyEditor::~HoneyEditor() { setLookAndFeel (nullptr); }

void HoneyEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kBaseW, open ? kBaseH + kDrawerH : kBaseH);
}

void HoneyEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void HoneyEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    sagLv = jmax (proc.batterySag.load(), sagLv * 0.9f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (gaugeRect.expanded (4)); repaint (ledRect.expanded (8));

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
    dim (cabToggle.getToggleState(), { &cabType, &irButton });
}

void HoneyEditor::paintBody (Graphics& g)
{
    auto& F = ui::Fonts::get();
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
    const float batt = proc.apvts.getRawParameterValue ("battery")->load() / 10.0f;
    auto led = ledRect.toFloat();
    const float glow = 0.35f + 0.65f * batt;
    g.setColour (honey.withAlpha (0.35f * glow)); g.fillEllipse (led.expanded (4.0f));
    g.setGradientFill (ColourGradient (honeyLite.withMultipliedBrightness (glow), led.getX() + 2, led.getY() + 2,
                                       honeyDark.withMultipliedBrightness (glow), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.2f);
}

void HoneyEditor::paintBattery (Graphics& g)
{
    // a little 9 V cell whose charge drops with the BATTERY knob and flickers with sag
    auto& F = ui::Fonts::get();
    auto r = gaugeRect.toFloat();
    const float batt = proc.apvts.getRawParameterValue ("battery")->load() / 10.0f;
    const float volts = 6.8f + 2.4f * batt - sagLv;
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

void HoneyEditor::paint (Graphics& g)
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

    // strip
    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cBatt, "POWER", true, false);
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    paintBattery (g);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void HoneyEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (230);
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

    // ---- the amp: grille on the left, knobs on a dark plate, name on the right
    body = stage.reduced (18, 14).withTrimmedBottom (4);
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

    // ---- control strip
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (kBaseH);
    advPanel.setBounds (drawer);
    cBatt = s.removeFromLeft (300); s.removeFromLeft (10);
    cRoom = s.removeFromLeft (220); s.removeFromLeft (10);
    cCab = s;
    constexpr int kH = 100;
    {
        auto b = layoutCardHeader (cBatt, nullptr, 0, nullptr, 0);
        battery.setBounds (b.removeFromLeft (100).withSizeKeepingCentre (76, kH));
        b.removeFromLeft (10);
        gaugeRect = b.withSizeKeepingCentre (b.getWidth() - 20, 34).translated (0, -6);
    }
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (14);
    auto irRow = cb.removeFromTop (26);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (8);
}
