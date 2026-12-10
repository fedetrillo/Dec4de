#include "PluginEditor.h"

using namespace juce;

// ============================================================ ModeButtons
ModeButtons::ModeButtons (AudioProcessorValueTreeState& s)
    : att (*s.getParameter ("mode"), [this] (float v) { mode = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
Rectangle<int> ModeButtons::buttonRect (int i) const
{
    return Rectangle<int> (26, 26).withCentre ({ getWidth() / 2, 18 + i * 58 });
}
void ModeButtons::paint (Graphics& g)
{
    const char* names[] = { "SATURATION", "FUZZ" };
    for (int i = 0; i < 2; ++i)
    {
        const bool on = (mode == i + 1);
        auto r = buttonRect (i).toFloat();
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (r.translated (0, on ? 1.0f : 3.0f), 3.0f);
        g.setGradientFill (ColourGradient (on ? Colours::white : Colour (0xffb5b8bc), r.getX(), r.getY(),
                                           on ? Colour (0xffd6d8db) : Colour (0xff8a8e93), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r.translated (0, on ? 1.0f : 0.0f), 3.0f);
        g.setColour (Colours::black); g.drawRoundedRectangle (r.translated (0, on ? 1.0f : 0.0f), 3.0f, 1.0f);
        if (on) { g.setColour (Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (r.expanded (3.0f), 5.0f, 2.0f); }
        g.setColour (ui::text);
        drawTracked (g, names[i], Rectangle<float> (0, r.getBottom() + 5.0f, (float) getWidth(), 14.0f),
                     ui::Fonts::get().narrow (12.5f), 0.03f, Justification::centred);
    }
}
void ModeButtons::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 2; ++i)
        if (buttonRect (i).expanded (6).contains (e.getPosition()))
            att.setValueAsCompleteGesture ((float) (mode == i + 1 ? 0 : i + 1));
}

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

DecadeOctEditor::DecadeOctEditor (DecadeOctProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle), powerAtt (p.apvts, "poweramp", powerToggle),
      pre (p.apvts, "pre", "PRE", Colour (0xffece5d3)), post (p.apvts, "post", "POST", Colour (0xff62acea)),
      low (p.apvts, "low", "LOW", Colour (0xffbcbfc3)), mid (p.apvts, "mid", "MID", Colour (0xffbcbfc3)),
      high (p.apvts, "high", "HIGH", Colour (0xffbcbfc3)), modeButtons (p.apvts),
      octAtt (p.apvts, "octon", octToggle), roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle),
      octPos (p.apvts, "octpos", { "PRE", "POST" }), cabType (p.apvts, "cabmodel", { "ORIG", "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      down2 (p.apvts, "down2", "-2"), down1 (p.apvts, "down1", "-1"), up (p.apvts, "up", "+1"), dry (p.apvts, "dry", "DRY"),
      fzDrive (p.apvts, "fuzzdrive", "SUSTAIN"), fzTone (p.apvts, "fuzztone", "TONE"), fzGate (p.apvts, "fuzzgate", "GATE"),
      fzBlend (p.apvts, "fuzzblend", "BLEND"), fzVol (p.apvts, "fuzzvol", "VOLUME"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"), lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      lid (p.apvts, "lid"), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);

    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuits) while playing. Exports always render in HQ. Off = about half the CPU.");
    addAndMakeVisible (hqToggle);
    powerToggle.setButtonText ("POWER AMP");
    powerToggle.setTooltip ("Solid-state power amp stage: clean until it hits its rails, then clips like the real head when cranked");
    addAndMakeVisible (powerToggle);
    octToggle.setButtonText ("OCTAVE");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    cabToggle.setTooltip ("Off = the power amp straight to the DAW, no speaker");
    lid.slider.setTooltip ("Lid: left = a lid shut in front of the speaker, right = open. Works on every cab, IR included");
    advButton.onClick = [this] { setAdvanced (! advOpen); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &pre, &post, &low, &mid, &high, &modeButtons,
             &octToggle, &roomToggle, &cabToggle, &octPos, &cabType,
             &down1, &up, &dry, &fzDrive, &fzTone, &fzGate, &fzBlend, &fzVol, &roomMix, &roomSize, &lowCut, &highCut, &irButton, &lid })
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
    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    startTimerHz (30);
}

DecadeOctEditor::~DecadeOctEditor() { setLookAndFeel (nullptr); }

void DecadeOctEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (1440, open ? 900 : 462);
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
    const bool fuzzOn = modeButtons.mode == DecadeOctProcessor::modeFuzz;
    const float a = fuzzOn ? 1.0f : 0.4f;
    if (fzDrive.getAlpha() != a) { for (auto* k : { &fzDrive, &fzTone, &fzGate, &fzBlend, &fzVol }) k->setAlpha (a); repaint (cFuzz); }
    auto dim = [] (bool on, std::initializer_list<Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.45f); };
    dim (octToggle.getToggleState(), { &octPos, &down2, &down1, &up, &dry });
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
    dim (cabToggle.getToggleState(), { &cabType, &irButton, &lid });
    dim (gateToggle.getToggleState(), { &thrKnob });
    static int lastMode = -1;
    if (lastMode != modeButtons.mode) { lastMode = modeButtons.mode; repaint (cFuzz); }
}

void DecadeOctEditor::paintPanel (Graphics& g)
{
    auto pf = panel.toFloat();
    // panel body + silver frame
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    g.setColour (Colour (0xff080808)); g.fillRoundedRectangle (pf.expanded (4.0f), 9.0f);
    g.setColour (ui::silver); g.fillRoundedRectangle (pf.expanded (1.5f), 7.5f);
    g.setGradientFill (ColourGradient (Colour (0xff2c2d30), pf.getCentreX(), pf.getY(), Colour (0xff1d1e20), pf.getCentreX(), pf.getBottom(), false));
    g.fillRoundedRectangle (pf, 6.0f);

    // section dividers
    g.setColour (Colour (0xffbfc2c6));
    for (auto x : { secGain.getX(), secEq.getX(), secBrand.getX() })
        g.drawVerticalLine (x, pf.getY() + 4.0f, pf.getBottom() - 4.0f);

    auto& F = ui::Fonts::get();
    g.setColour (ui::text);
    // INPUT
    drawTracked (g, "INPUT", secInput.toFloat().withHeight (30.0f).translated (0, 12.0f), F.narrow (19.0f), 0.04f, Justification::centred);
    auto jack = jackRect.toFloat();
    g.setColour (Colours::black.withAlpha (0.7f)); g.fillEllipse (jack.translated (0, 3));
    g.setGradientFill (ColourGradient (Colour (0xffeceef0), jack.getX(), jack.getY(), Colour (0xff6d7075), jack.getRight(), jack.getBottom(), false));
    g.fillEllipse (jack);
    g.setColour (Colour (0xff8b8f94)); g.drawEllipse (jack.reduced (6.0f), 2.0f);
    g.setColour (Colour (0xff030303)); g.fillEllipse (jack.reduced (13.0f));

    // brackets
    auto bracket = [&] (Rectangle<int> sec, const String& t, int width)
    {
        auto r = Rectangle<float> ((float) width, 22.0f).withCentre ({ (float) sec.getCentreX(), (float) panel.getY() + 22.0f });
        auto f = F.narrow (16.5f).withExtraKerningFactor (0.04f);
        const float tw = GlyphArrangement::getStringWidth (f, t) + 16.0f;
        const float y = r.getCentreY() + 1.0f;
        g.setColour (Colour (0xffe6e6e6));
        Path p;
        p.startNewSubPath (r.getX(), y + 7.0f); p.lineTo (r.getX(), y); p.lineTo (r.getCentreX() - tw * 0.5f, y);
        p.startNewSubPath (r.getCentreX() + tw * 0.5f, y); p.lineTo (r.getRight(), y); p.lineTo (r.getRight(), y + 7.0f);
        g.strokePath (p, PathStrokeType (1.5f));
        g.setFont (f);
        g.drawText (t, r.withSizeKeepingCentre (tw, 22.0f).translated (0, -1), Justification::centred, false);
    };
    bracket (secGain, "GAIN", secGain.getWidth() - 40);
    bracket (secEq, "EQUALIZATION", secEq.getWidth() - 40);

    // brand + power
    auto br = secBrand.toFloat();
    auto word = br.withSizeKeepingCentre (br.getWidth(), 56.0f).translated (0, -14.0f);
    paintBrand (g, word, "DIC4DE", 52.0f);
    auto led = ledRect.toFloat();
    g.setColour (Colour (0xff2fcf62).withAlpha (0.35f)); g.fillEllipse (led.expanded (4.0f));
    g.setGradientFill (ColourGradient (Colour (0xffd8ffe4), led.getX() + 3, led.getY() + 3, Colour (0xff2fcf62), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.5f);
    g.setColour (ui::text);
    drawTracked (g, "POWER", Rectangle<float> (led.getRight() + 8.0f, led.getY() - 4.0f, 70.0f, 18.0f), F.narrow (14.0f), 0.04f, Justification::centredLeft);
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

    // stage
    g.drawImageAt (tolex, stage.getX(), stage.getY());
    paintPanel (g);

    // strip
    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    const bool fuzzOn = modeButtons.mode == DecadeOctProcessor::modeFuzz;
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

void DecadeOctEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (206);
    if (tolex.getWidth() != stage.getWidth() || tolex.getHeight() != stage.getHeight())
        tolex = makeTolex (stage.getWidth(), stage.getHeight());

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
    presetArea = t.withSizeKeepingCentre (jmin (290, t.getWidth()), 36);
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // ---- faceplate
    panel = stage.reduced (18, 14);
    auto pnl = panel;
    secInput = pnl.removeFromLeft (110);
    secGain = pnl.removeFromLeft (124 + 84 + 124 + 28);
    secEq = pnl.removeFromLeft (124 * 3 + 28);
    secBrand = pnl;
    jackRect = Rectangle<int> (52, 52).withCentre ({ secInput.getCentreX(), panel.getY() + 104 });
    auto knobRow = [&] (Rectangle<int> sec) { return sec.withTrimmedTop (38).withHeight (140).reduced (14, 0); };
    auto gr = knobRow (secGain);
    pre.setBounds (gr.removeFromLeft (124).withHeight (136));
    post.setBounds (gr.removeFromRight (124).withHeight (136));
    modeButtons.setBounds (gr.withTrimmedTop (22).withHeight (110));
    auto er = knobRow (secEq);
    for (auto* k : { &low, &mid, &high }) k->setBounds (er.removeFromLeft (124).withHeight (136));
    ledRect = Rectangle<int> (10, 10).withCentre ({ secBrand.getCentreX() - 26, panel.getY() + panel.getHeight() / 2 + 40 });

    // ---- control strip: OCTAVE | FUZZ | CAB | ROOM | ADVANCED tab (signal order), the drawer under it
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), 170).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (stage.getBottom() + 170);
    advPanel.setBounds (drawer);
    cOct = s.removeFromLeft (260); s.removeFromLeft (10);
    cFuzz = s.removeFromLeft (390); s.removeFromLeft (10);
    cRoom = s.removeFromRight (200); s.removeFromRight (10);
    cCab = s;

    constexpr int kH = 100;
    layoutRow (layoutCardHeader (cOct, &octToggle, 104, &octPos, 104), { &down1, &up, &dry }, 70, kH);
    layoutRow (layoutCardHeader (cFuzz, nullptr, 0, nullptr, 0), { &fzDrive, &fzTone, &fzGate, &fzBlend, &fzVol }, 68, kH);
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);

    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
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
