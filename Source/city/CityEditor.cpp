#include "CityEditor.h"

using namespace juce;

CityEditor::CityEditor (CityProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      face (p.apvts, {}),
      sag (p.apvts, "sag", "SAG"), roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      ratDist (p.apvts, "ratdist", "DISTORTION"), ratFilt (p.apvts, "ratfilter", "FILTER"), ratVol (p.apvts, "ratvol", "VOLUME"),
      roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle), ratAtt (p.apvts, "raton", ratToggle),
      cabGuitar (p.apvts, "cabtype", { "1x12", "2x12", "4x12", "4x12 V30" }, 0),
      cabBass (p.apvts, "cabtype", { "1x15", "2x10", "4x10", "8x10" }, 4),
      cabIr (p.apvts, "cabtype", { "IR" }, 8),
      ratMode (p.apvts, "ratmode", { "RAT2", "TURBO", "DIRTY" }),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    ratToggle.setButtonText ("RAT");
    sag.slider.setTooltip ("How much the supply droops when you dig in (the 450 V rail feeding six EL34s)");
    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &face, &sag, &roomMix, &roomSize, &roomToggle, &cabToggle, &ratToggle, &ratMode, &ratDist, &ratFilt, &ratVol, &cabGuitar, &cabBass, &cabIr, &irButton })
        addAndMakeVisible (c);

    prevBtn.getProperties().set ("flat", true);
    nextBtn.getProperties().set ("flat", true);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    presetBox.onChange = [this] { const int i = presetBox.getSelectedItemIndex(); if (i >= 0) proc.setCurrentProgram (i); };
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
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            proc.loadImpulseResponse (f);
            setParam ("cabtype", (float) CityProcessor::cabIR);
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

CityEditor::~CityEditor() { setLookAndFeel (nullptr); }

void CityEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kBaseW, open ? kBaseH + kDrawerH : kBaseH);
}

void CityEditor::setParam (const char* id, float v)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    repaint();
}

void CityEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2)); repaint (grRect.expanded (2));
    float autoDb;
    if (proc.takeAutoResult (autoDb)) setParam ("input", autoDb);
    const bool listening = proc.isAutoInputRunning();
    if (autoBtn.getButtonText() != (listening ? "LISTEN" : "AUTO")) autoBtn.setButtonText (listening ? "LISTEN" : "AUTO");
    autoBtn.getProperties().set ("active", listening);
    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram()) presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    face.tick();
    auto dim = [] (bool on, std::initializer_list<Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.45f); };
    dim (gateToggle.getToggleState(), { &thrKnob });
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
    dim (ratToggle.getToggleState(), { &ratMode, &ratDist, &ratFilt, &ratVol });
    dim (cabToggle.getToggleState(), { &cabGuitar, &cabBass, &cabIr, &irButton });
}

void CityEditor::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    g.fillAll (ui::bg);
    g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, 0, Colour (0xff141517), 0, (float) topBar.getBottom(), false));
    g.fillRect (topBar);
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth());
    paintMakerLogo (g, logoSlot.toFloat());
    paintMeter (g, inMeter, inLv);
    paintMeter (g, outMeter, outLv);
    g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (grRect.toFloat(), 1.5f);
    g.setColour (ui::hair);
    g.drawVerticalLine (gateToggle.getX() - 20, (float) topBar.getY() + 20, (float) topBar.getBottom() - 20);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cRat, {}, true, false);
    paintCard (g, cPower, "POWER", true, false);
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    g.setColour (ui::textDim);
    g.setFont (F.interMed (12.0f));

    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
    g.setColour (ui::textDim);
    drawTracked (g, "GUITAR", guitarLabel.toFloat(), F.interBold (10.5f), 0.1f, Justification::centredLeft);
    drawTracked (g, "BASS", bassLabel.toFloat(), F.interBold (10.5f), 0.1f, Justification::centredLeft);
}

void CityEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (face.height());

    auto t = topBar.reduced (20, 8);
    logoSlot = t.removeFromLeft (128);
    t.removeFromLeft (20);
    sizeBtn.setBounds (t.removeFromRight (20).withSizeKeepingCentre (18, 18));
    t.removeFromRight (10);
    inMeter = t.removeFromLeft (4).withSizeKeepingCentre (4, 56);
    t.removeFromLeft (10);
    inKnob.setBounds (t.removeFromLeft (64).withSizeKeepingCentre (64, 76));
    t.removeFromLeft (6);
    autoBtn.setBounds (t.removeFromLeft (52).withSizeKeepingCentre (52, 22));
    t.removeFromLeft (34);
    gateToggle.setBounds (t.removeFromLeft (84).withSizeKeepingCentre (84, 24));
    t.removeFromLeft (8);
    thrKnob.setBounds (t.removeFromLeft (70).withSizeKeepingCentre (70, 76));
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
    auto pa = tcol.removeFromTop (32);
    tuner.mini.setBounds (tcol.removeFromBottom (22));
    tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (jmax (stage.getHeight(), 340)));
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    face.setBounds (stage);

    auto st = Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (st.removeFromRight (40));
    st.removeFromRight (10);
    drawer = getLocalBounds().withTop (kBaseH);
    advPanel.setBounds (drawer);
    cRat = st.removeFromLeft (330); st.removeFromLeft (10);
    cPower = st.removeFromLeft (120); st.removeFromLeft (10);
    cRoom = st.removeFromLeft (210); st.removeFromLeft (10);
    cCab = st;
    static constexpr int kH = 100;
    {
        auto b = layoutCardHeader (cPower, nullptr, 0, nullptr, 0);
        sag.setBounds (b.withSizeKeepingCentre (76, kH));
    }
    layoutRow (layoutCardHeader (cRat, &ratToggle, 84, &ratMode, 190), { &ratDist, &ratFilt, &ratVol }, 84, kH);
    {
    }
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    cb.removeFromTop (4);
    auto gRow = cb.removeFromTop (28);
    guitarLabel = gRow.removeFromLeft (62);
    cabGuitar.setBounds (gRow);
    cb.removeFromTop (8);
    auto bRow = cb.removeFromTop (28);
    bassLabel = bRow.removeFromLeft (62);
    cabBass.setBounds (bRow);
    cb.removeFromTop (8);
    auto irRow = cb.removeFromTop (28);
    irRow.removeFromLeft (62);
    cabIr.setBounds (irRow.removeFromLeft (70));
    irRow.removeFromLeft (8);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (10);
}
