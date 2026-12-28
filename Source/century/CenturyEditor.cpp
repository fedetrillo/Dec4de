#include "CenturyEditor.h"

using namespace juce;

CenturyEditor::CenturyEditor (CenturyProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle), powerAtt (p.apvts, "poweramp", powerToggle),
      face (p.apvts, {}),
      octAtt (p.apvts, "octon", octToggle), fuzzAtt (p.apvts, "fuzzon", fuzzToggle), compAtt (p.apvts, "compon", compToggle),
      blendAtt (p.apvts, "blendon", blendToggle), cabAtt (p.apvts, "cabon", cabToggle),
      octPos (p.apvts, "octpos", { "PRE", "POST" }), fuzzRoute (p.apvts, "fuzzroute", { "SERIES", "PARALLEL" }), cabType (p.apvts, "cabtype", { "1x15", "2x10", "4x10", "8x10", "IR" }),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      down1 (p.apvts, "down1", "-1"), up (p.apvts, "up", "+1"), dry (p.apvts, "dry", "DRY"),
      fzDrive (p.apvts, "fuzzdrive", "DRIVE"), fzGate (p.apvts, "fuzzgate", "GATE"), fzStab (p.apvts, "fuzzstab", "STAB"), fzMix (p.apvts, "fuzzmix", "MIX"),
      squeeze (p.apvts, "squeeze", "SQUEEZE"), attack (p.apvts, "attack", "ATTACK"),
      blend (p.apvts, "blend", "BLEND"), xover (p.apvts, "dicut", "HIGH CUT"),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);

    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("The circuit runs 4x oversampled: cleaner highs with a lot of gain. Off = 1x, about half the CPU. Exports always render in HQ.");
    addAndMakeVisible (hqToggle);
    powerToggle.setButtonText ("POWER AMP");
    powerToggle.setTooltip ("Solid-state power amp stage: clean until it hits its rails, then clips like the real head when cranked");
    addAndMakeVisible (powerToggle);
    octToggle.setButtonText ("OCTAVE");
    fuzzToggle.setButtonText ("FUZZ");
    fuzzToggle.onStateChange = [this] { repaint (cFuzz.expanded (2)); };
    compToggle.setButtonText ("COMP");
    blendToggle.setButtonText ("DI BLEND");
    cabToggle.setButtonText ("CAB");

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &face,
             &octToggle, &fuzzToggle, &compToggle, &blendToggle, &cabToggle, &octPos, &fuzzRoute, &cabType,
             &lowCut, &highCut, &fzDrive, &fzGate, &fzStab, &fzMix, &down1, &up, &dry, &squeeze, &attack, &grMeter, &blend, &xover, &irButton })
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

    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit -6 dBFS");
    autoBtn.onClick = [this] { proc.startAutoInput(); };

    irButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Load a bass cab impulse response (.wav / .aif)", File(), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
            [this] (const FileChooser& fc)
            {
                auto f = fc.getResult();
                if (! f.existsAsFile()) return;
                proc.loadImpulseResponse (f);
                if (auto* prm = proc.apvts.getParameter ("cabtype"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) CenturyProcessor::cabIR));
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
    tuner.attach (*this);
    setAdvanced (advOpen);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    startTimerHz (30);
}

CenturyEditor::~CenturyEditor() { setLookAndFeel (nullptr); }

void CenturyEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kBaseW, open ? kBaseH + kDrawerH : kBaseH);
}

void CenturyEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void CenturyEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    compLv = jmax (proc.compGR.load(), compLv * 0.85f);
    grMeter.setDb (compLv);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    face.tick();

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
    dim (octToggle.getToggleState(), { &octPos, &down1, &up, &dry });
    dim (fuzzToggle.getToggleState(), { &fuzzRoute, &fzDrive, &fzGate, &fzStab, &fzMix });
    dim (compToggle.getToggleState(), { &squeeze, &attack, &grMeter });
    dim (blendToggle.getToggleState(), { &blend, &xover });
    dim (cabToggle.getToggleState(), { &cabType, &irButton });
    dim (gateToggle.getToggleState(), { &thrKnob });
}

void CenturyEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    auto& F = ui::Fonts::get();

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

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    for (auto r : { cOct, cComp, cBlend, cCab }) paintCard (g, r, {}, true, false);
    paintCard (g, cFuzz, {}, true, fuzzToggle.getToggleState());

    g.setColour (ui::textFaint);
    g.setFont (F.interMed (10.0f));
    g.drawText ("bass cabinet", cCab.reduced (14, 10).removeFromTop (24), Justification::centredRight, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void CenturyEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (face.height());

    // ---- top bar (same as DIC4DE)
    auto t = topBar.reduced (20, 8);
    logoSlot = t.removeFromLeft (128);
    t.removeFromLeft (20);
    inMeter = t.removeFromLeft (4).withSizeKeepingCentre (4, 56);
    t.removeFromLeft (10);
    inKnob.setBounds (t.removeFromLeft (64).withSizeKeepingCentre (64, 76));
    t.removeFromLeft (6);
    autoBtn.setBounds (t.removeFromLeft (52).withSizeKeepingCentre (52, 22));
    t.removeFromLeft (26);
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
    {   // POWER AMP over HQ, one column
        auto col = t.removeFromRight (128).withSizeKeepingCentre (128, 60);
        powerToggle.setBounds (col.removeFromTop (26));
        hqToggle.setBounds (col.removeFromBottom (26).removeFromRight (70));
    }
    t.removeFromRight (14);
    {   // presets on top, the tuner strip under them
        auto col = t.withSizeKeepingCentre (jmin (290, t.getWidth()), 60);
        presetArea = col.removeFromTop (32);
        tuner.mini.setBounds (col.removeFromBottom (22));
        tuner.big.setBounds (0, topBar.getBottom(), kBaseW, kBaseH - topBar.getBottom());   // over faceplate and deck
    }
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    face.setBounds (stage);

    // ---- deck in signal order: DI BLEND (split) | COMP | OCTAVE | FUZZ | (amp) | CAB  (switch + selector on top, knobs below)
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (kBaseH);
    advPanel.setBounds (drawer);
    cBlend = s.removeFromLeft (164); s.removeFromLeft (10);
    cComp = s.removeFromLeft (228); s.removeFromLeft (10);
    cOct = s.removeFromLeft (232); s.removeFromLeft (10);
    cFuzz = s.removeFromLeft (300); s.removeFromLeft (10);
    cCab = s;

    static constexpr int kW = 66, kH = 100;
    layoutRow (layoutCardHeader (cOct, &octToggle, 104, &octPos, 92), { &down1, &up, &dry }, kW, kH);
    layoutRow (layoutCardHeader (cFuzz, &fuzzToggle, 84, &fuzzRoute, 150), { &fzDrive, &fzGate, &fzStab, &fzMix }, kW, kH);
    {
        auto body = layoutCardHeader (cComp, &compToggle, 92, nullptr, 0);
        grMeter.setBounds (body.removeFromRight (70).withSizeKeepingCentre (70, kH));
        layoutRow (body, { &squeeze, &attack }, kW, kH);
    }
    layoutRow (layoutCardHeader (cBlend, &blendToggle, 104, nullptr, 0), { &blend, &xover }, kW, kH);

    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (14);
    auto irRow = cb.removeFromTop (26);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (8);
}
