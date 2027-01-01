#include "PluginEditor.h"
#include "decade/DecadeParams.h"

using namespace juce;

// ============================================================ LidSlider
void LidSlider::Lnf::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&)
{
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    auto slot = r.withSizeKeepingCentre (r.getWidth() - 10.0f, 8.0f);
    g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (slot, 3.0f);
    g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (slot, 3.0f, 0.8f);
    auto cap = Rectangle<float> (20.0f, r.getHeight() - 4.0f).withCentre ({ jlimit (slot.getX() + 6.0f, slot.getRight() - 6.0f, pos), r.getCentreY() });
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (cap.translated (1.5f, 2.0f), 3.0f);
    g.setGradientFill (ColourGradient (Colour (0xff3a3c40), cap.getX(), cap.getY(), Colour (0xff111213), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (Colours::white.withAlpha (0.85f));
    g.drawVerticalLine ((int) cap.getCentreX(), cap.getY() + 2.0f, cap.getBottom() - 2.0f);
}
LidSlider::LidSlider (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::LinearHorizontal);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    addAndMakeVisible (slider);
}
LidSlider::~LidSlider() { slider.setLookAndFeel (nullptr); }

// ============================================================ the guide behind the "?"
// In the order of their numbers on the window (paintOverChildren); the last ones have no number.
static std::vector<GuidePanel::Entry> guideEntries()
{
    return {
        { "INPUT", "How hard you hit the amp. Press AUTO and play your loudest part for 4 seconds: it sets INPUT for you." },
        { "GATE", "Silence between notes. Turn THRESHOLD up if noise gets through, and down if it cuts your notes short." },
        { "PRESETS AND TUNER", "The arrows go from one preset to the next, and the name opens the list. Click the strip below for the big tuner." },
        { "POWER AMP AND HQ", "POWER AMP adds the output stage, which clips when POST is high. HQ has cleaner highs; off, it takes about half the CPU." },
        { "OUTPUT", "LOW CUT and HIGH CUT trim the ends of the sound. LIMIT holds the peaks, and OUTPUT sets the final level." },
        { "THE AMP", "PRE is the drive and POST the volume of the amp. SATURATION and FUZZ change its character: click the lit one again for the normal channel." },
        { "OCTAVE", "Adds an octave below (-1) and above (+1); DRY is your own note. PRE: they go through the amp. POST: added clean after it. One note at a time." },
        { "FUZZ", "These knobs work while FUZZ is lit on the amp. BLEND mixes in the clean signal, and its GATE chokes the notes." },
        { "CAB", "The speaker, by size. ORIG is the 8\" of the amp itself, and IR loads your own file. LID shuts a lid in front of it. MOD is our voicing, ORIGINAL the stock amp." },
        { "ROOM", "The room around the speaker. MIX is how much of it you hear, and SIZE how big it is." },
        { "ADVANCED", "Six-band EQ with an analyser, slopes for the cuts, and the limiter in detail. Click a frequency to start, and SOLO to hear only that band." },
        { "NO SOUND, OR TOO THIN?", "See if GATE is too high, or MUTE is on in the big tuner. With CAB off, or IR and no file loaded, there is no speaker: it sounds thin and harsh." } };
}

DecadeOctEditor::DecadeOctEditor (DecadeOctProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle), powerAtt (p.apvts, "poweramp", powerToggle),
      face (p.apvts, {}),
      octAtt (p.apvts, "octon", octToggle), roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle),
      octPos (p.apvts, "octpos", { "PRE", "POST" }), cabType (p.apvts, "cabmodel", { "ORIG", "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      voicing (p.apvts, "voicing", { "MOD", "ORIGINAL" }),
      down2 (p.apvts, "down2", "-2"), down1 (p.apvts, "down1", "-1"), up (p.apvts, "up", "+1"), dry (p.apvts, "dry", "DRY"),
      fzDrive (p.apvts, "fuzzdrive", "SUSTAIN"), fzTone (p.apvts, "fuzztone", "TONE"), fzGate (p.apvts, "fuzzgate", "GATE"),
      fzBlend (p.apvts, "fuzzblend", "BLEND"), fzVol (p.apvts, "fuzzvol", "VOLUME"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"), lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      lid (p.apvts, "lid"), advPanel (p.apvts, p.adv, p.limitGR), guide (guideEntries(), 4, 11)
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
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    cabToggle.setTooltip ("Off = the power amp straight to the DAW, no speaker");
    lid.slider.setTooltip ("Lid: left = a lid shut in front of the speaker, right = open. Works on every cab, IR included");
    advButton.onClick = [this] { setDrawer (drawerShown == advanced ? closed : advanced); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);
    guideBtn.setTooltip ("What everything is, in short");
    guideBtn.onClick = [this] { setDrawer (drawerShown == help ? closed : help); };
    addAndMakeVisible (guideBtn);
    addChildComponent (guide);

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &face,
             &octToggle, &roomToggle, &cabToggle, &octPos, &cabType,
             &down1, &up, &dry, &fzDrive, &fzTone, &fzGate, &fzBlend, &fzVol, &roomMix, &roomSize, &lowCut, &highCut, &irButton, &lid, &voicing })
        addAndMakeVisible (c);

    // presets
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
        chooser = std::make_unique<FileChooser> ("Load an impulse response (.wav / .aif)", File(), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
            [this] (const FileChooser& fc)
            {
                auto f = fc.getResult();
                if (! f.existsAsFile()) return;
                proc.loadImpulseResponse (f);
                if (auto* prm = proc.apvts.getParameter ("cabmodel"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) DecadeOctProcessor::cabIR));
                repaint();
            });
    };

    addAndMakeVisible (sizeBtn);
    sizeBtn.getScale = [this] { return (float) proc.apvts.state.getProperty ("uiScale", 1.0f); };
    sizeBtn.setScale = [this] (float sc) { proc.apvts.state.setProperty ("uiScale", sc, nullptr); setScaleFactor (sc); };
    setDrawer ((bool) proc.apvts.state.getProperty ("advOpen", false) ? advanced : closed);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    tuner.attach (*this);
    startTimerHz (30);
}

DecadeOctEditor::~DecadeOctEditor() { setLookAndFeel (nullptr); }

void DecadeOctEditor::setDrawer (int which)
{
    drawerShown = which;
    proc.apvts.state.setProperty ("advOpen", which == advanced, nullptr);      // the guide is not remembered
    advButton.setToggleState (which == advanced, dontSendNotification);
    guideBtn.getProperties().set ("active", which == help);
    advPanel.setVisible (which == advanced);
    guide.setVisible (which == help);
    setSize (1440, which == closed ? 462 : 900);
    repaint();
}

void DecadeOctEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void DecadeOctEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (grRect.expanded (2));
    float autoDb;
    if (proc.takeAutoResult (autoDb))
        if (auto* prm = proc.apvts.getParameter ("input"))
            prm->setValueNotifyingHost (prm->convertTo0to1 (autoDb));
    const bool listening = proc.isAutoInputRunning();
    const String autoText = listening ? "LISTEN" : "AUTO";
    if (autoBtn.getButtonText() != autoText) autoBtn.setButtonText (autoText);
    autoBtn.getProperties().set ("active", listening);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram())
        presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    // cards dim when off
    const bool fuzzOn = face.mode() == decadekit::modeFuzz;
    const float a = fuzzOn ? 1.0f : 0.4f;
    if (fzDrive.getAlpha() != a) { for (auto* k : { &fzDrive, &fzTone, &fzGate, &fzBlend, &fzVol }) k->setAlpha (a); repaint (cFuzz); }
    auto dim = [] (bool on, std::initializer_list<Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.45f); };
    dim (octToggle.getToggleState(), { &octPos, &down2, &down1, &up, &dry });
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
    dim (cabToggle.getToggleState(), { &cabType, &irButton, &lid });
    dim (gateToggle.getToggleState(), { &thrKnob });
    static int lastMode = -1;
    if (lastMode != face.mode()) { lastMode = face.mode(); repaint (cFuzz); }
}

void DecadeOctEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    auto& F = ui::Fonts::get();

    // top bar
    g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, 0, Colour (0xff141517), 0, (float) topBar.getBottom(), false));
    g.fillRect (topBar);
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth());
    paintMakerLogo (g, logoSlot.toFloat());
    paintMeter (g, inMeter, inLv);
    paintMeter (g, outMeter, outLv);
    {
        // limiter gain-reduction bar (fills left as it limits, up to 6 dB)
        g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (grRect.toFloat(), 1.5f);
        const float grDb = -Decibels::gainToDecibels (1.0f - jlimit (0.0f, 0.99f, grLv));
        const float f = jlimit (0.0f, 1.0f, grDb / 6.0f);
        g.setColour (ui::accent);
        g.fillRoundedRectangle (grRect.toFloat().withWidth (f * (float) grRect.getWidth()), 1.5f);
    }
    g.setColour (ui::hair);
    g.drawVerticalLine (gateToggle.getX() - 20, (float) topBar.getY() + 20, (float) topBar.getBottom() - 20);

    // strip
    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    const bool fuzzOn = face.mode() == decadekit::modeFuzz;
    paintCard (g, cOct, {}, true, false);
    paintCard (g, cFuzz, "FUZZ", fuzzOn, fuzzOn);
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    g.setColour (ui::textFaint);
    g.setFont (F.interMed (10.0f));
    g.drawText (fuzzOn ? "on - from panel" : "off - press FUZZ on the panel", cFuzz.reduced (14, 10).withHeight (26), Justification::centredRight, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (12.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
    g.setColour (ui::textDim);
    drawTracked (g, "LID", lidLabel.toFloat(), F.interBold (11.0f), 0.2f, Justification::centredLeft);
    g.setFont (F.interMed (10.5f));
    g.drawText ("SHUT", lid.getBounds().withY (lid.getBottom() + 2).withHeight (14), Justification::centredLeft);
    g.drawText ("OPEN", lid.getBounds().withY (lid.getBottom() + 2).withHeight (14), Justification::centredRight);
}

void DecadeOctEditor::paintOverChildren (Graphics& g)
{
    if (drawerShown != help || tuner.big.isVisible()) return;
    const Point<int> at[] { inKnob.getBounds().getBottomLeft().translated (4, -8), gateToggle.getBounds().getTopLeft().translated (2, -10),
                            presetArea.getTopLeft().translated (4, 2), powerToggle.getBounds().getTopLeft().translated (0, -2),
                            outKnob.getBounds().getBottomRight().translated (-4, -8), face.getBounds().getTopLeft().translated (26, 24),
                            cOct.getTopLeft().translated (4, 4), cFuzz.getTopLeft().translated (4, 4), cCab.getTopLeft().translated (4, 4),
                            cRoom.getTopLeft().translated (4, 4), advButton.getBounds().getTopLeft().translated (4, 4) };
    for (int i = 0; i < (int) std::size (at); ++i) GuidePanel::badge (g, at[i], String (i + 1), ui::accentFor (this));
}

void DecadeOctEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (206);

    // ---- top bar: [logo slot] | meter INPUT | GATE pill THRESHOLD |   < preset >   | OUTPUT meter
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
    {   // the "?" over the window size
        auto col = t.removeFromRight (24).withSizeKeepingCentre (24, 56);
        guideBtn.setBounds (col.removeFromTop (24));
        sizeBtn.setBounds (col.removeFromBottom (18).withSizeKeepingCentre (18, 18));
    }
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
    // presets on top, the tuner strip under them
    auto tcol = t.withSizeKeepingCentre (jmin (290, t.getWidth()), 60);
    presetArea = tcol.removeFromTop (32);
    tuner.mini.setBounds (tcol.removeFromBottom (22));
    tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (jmax (stage.getHeight(), 340)));
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    face.setBounds (stage);

    // ---- control strip: OCTAVE | FUZZ | CAB | ROOM | ADVANCED tab (signal order), the drawer under it
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), 170).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (stage.getBottom() + 170);
    advPanel.setBounds (drawer);
    guide.setBounds (drawer);
    cOct = s.removeFromLeft (260); s.removeFromLeft (10);
    cFuzz = s.removeFromLeft (390); s.removeFromLeft (10);
    cRoom = s.removeFromRight (200); s.removeFromRight (10);
    cCab = s;

    static constexpr int kH = 100;
    layoutRow (layoutCardHeader (cOct, &octToggle, 104, &octPos, 104), { &down1, &up, &dry }, 70, kH);
    layoutRow (layoutCardHeader (cFuzz, nullptr, 0, nullptr, 0), { &fzDrive, &fzTone, &fzGate, &fzBlend, &fzVol }, 68, kH);
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);

    auto cb = layoutCardHeader (cCab, &cabToggle, 84, &voicing, 190);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (16);
    auto row = cb.removeFromTop (28);
    irButton.setBounds (row.removeFromLeft (84));
    row.removeFromLeft (10);
    auto lidArea = row.removeFromRight (jmin (220, row.getWidth() / 2));
    irNameRect = row;
    lidLabel = lidArea.removeFromLeft (34);
    lid.setBounds (lidArea);
}
