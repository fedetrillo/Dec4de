#include "Tube2Editor.h"

using namespace juce;

namespace
{
    const Colour amber     (0xffffa23a);
    const Colour amberDark (0xffa4500e);
    const Colour chanCol[3] { Colour (0xff4fc36b), Colour (0xffffb43a), Colour (0xffff4a2e) };   // green / amber / red LEDs
    const Colour capBlack  (0xff2b2c2f);
    const char* groupName[4] { "CLEAN", "CRUNCH", "LEAD", "EQUALIZER" };
}

Tube2Editor::Tube2Editor (Tube2Processor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      channel (p.apvts, "channel", { "CLEAN", "CRUNCH", "LEAD" }),
      vol1 (p.apvts, "vol1", "VOLUME", capBlack), gain2 (p.apvts, "gain2", "GAIN", capBlack), vol2 (p.apvts, "vol2", "VOLUME", capBlack),
      gain3 (p.apvts, "gain3", "GAIN", capBlack), voice3 (p.apvts, "voice3", "VOICING", capBlack), vol3 (p.apvts, "vol3", "VOLUME", capBlack),
      bass (p.apvts, "bass", "BASS", capBlack), mid (p.apvts, "mid", "MID", capBlack), treble (p.apvts, "treble", "TREBLE", capBlack),
      master (p.apvts, "master", "MASTER", capBlack),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabtype", { "SIM", "8\"", "10\"", "12\"", "IR" })
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuit) while playing. Exports always render in HQ. Off = about half the CPU.");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("MIXER OUT");
    cabToggle.setTooltip ("On: the MIXER output with its speaker emulation (SIM), a cab voicing or an IR. Off: the dry POWER AMP output.");
    voice3.slider.setTooltip ("Lead voicing: sweeps the bridged-T in front of the lead filter (mids forward at 0, scooped and brighter at 10)");

    for (auto* k : { &vol1, &gain2, &vol2, &gain3, &voice3, &vol3, &bass, &mid, &treble, &master })
        k->setGeometry (62, 39.0f, 10.0f, 13.0f);

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &channel, &vol1, &gain2, &vol2, &gain3, &voice3, &vol3, &bass, &mid, &treble, &master,
             &roomMix, &roomSize, &roomToggle, &cabToggle, &cabType, &irButton })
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) Tube2Processor::cabIR));
                repaint();
            });
    };

    addAndMakeVisible (sizeBtn);
    sizeBtn.getScale = [this] { return (float) proc.apvts.state.getProperty ("uiScale", 1.0f); };
    sizeBtn.setScale = [this] (float sc) { proc.apvts.state.setProperty ("uiScale", sc, nullptr); setScaleFactor (sc); };
    setSize (1320, 520);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    startTimerHz (30);
}

Tube2Editor::~Tube2Editor() { setLookAndFeel (nullptr); }

void Tube2Editor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void Tube2Editor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (valveRect.expanded (6));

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

    const int ch = jlimit (0, 2, (int) proc.apvts.getRawParameterValue ("channel")->load());
    if (ch != shownCh)
    {
        shownCh = ch;
        dim (ch == 0, { &vol1 });
        dim (ch == 1, { &gain2, &vol2 });
        dim (ch == 2, { &gain3, &voice3, &vol3 });
        repaint (body);
    }
}

void Tube2Editor::paintValve (Graphics& g, Rectangle<float> r)
{
    // a 12AX7 behind a window in the panel: glows warmer with the output level
    g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (r.expanded (5.0f), 8.0f);
    g.setColour (ui::silver.withAlpha (0.6f)); g.drawRoundedRectangle (r.expanded (5.0f), 8.0f, 1.2f);
    const float lv = jlimit (0.0f, 1.0f, outLv * 2.5f);
    auto glass = r.reduced (r.getWidth() * 0.22f, 4.0f);
    const float glow = 0.55f + 0.45f * lv;
    g.setGradientFill (ColourGradient (amber.withAlpha (0.55f * glow), glass.getCentreX(), glass.getBottom() - glass.getHeight() * 0.35f,
                                       Colours::transparentBlack, glass.getCentreX(), glass.getY(), true));
    g.fillRoundedRectangle (glass.expanded (glass.getWidth() * 0.5f, 0.0f), glass.getWidth() * 0.5f);
    g.setColour (Colour (0x30ffffff)); g.fillRoundedRectangle (glass, glass.getWidth() * 0.45f);
    g.setColour (Colour (0x80ffffff)); g.drawRoundedRectangle (glass, glass.getWidth() * 0.45f, 1.0f);
    // plates and heaters
    auto plates = glass.reduced (glass.getWidth() * 0.18f, glass.getHeight() * 0.22f);
    g.setColour (Colour (0xff4a4b4e)); g.fillRect (plates.removeFromLeft (plates.getWidth() * 0.42f));
    g.fillRect (plates.removeFromRight (plates.getWidth() * 0.72f));
    for (int i = 0; i < 2; ++i)
    {
        const float x = glass.getX() + glass.getWidth() * (0.35f + 0.3f * (float) i);
        g.setColour (amber.withMultipliedBrightness (glow)); g.fillEllipse (x - 2.5f, glass.getBottom() - glass.getHeight() * 0.3f, 5.0f, 5.0f);
    }
}

void Tube2Editor::paintBody (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto pf = body.toFloat();

    // faceplate: same build as the rest of the family (black panel, silver frame)
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    g.setColour (Colour (0xff080808)); g.fillRoundedRectangle (pf.expanded (4.0f), 9.0f);
    g.setColour (ui::silver); g.fillRoundedRectangle (pf.expanded (1.5f), 7.5f);
    g.setGradientFill (ColourGradient (Colour (0xff1d1e21), pf.getX(), pf.getY(), Colour (0xff121315), pf.getX(), pf.getBottom(), false));
    g.fillRoundedRectangle (pf, 6.0f);

    // brand + valve window
    auto br = brandRect.toFloat();
    paintBrand (g, br.withHeight (58.0f), "TUB3 II", 50.0f);
    g.setColour (amber);
    drawTracked (g, "3-CHANNEL VALVE PREAMP", br.withTrimmedTop (62.0f).withHeight (16.0f), F.narrow (12.0f), 0.22f, Justification::centred);
    paintValve (g, valveRect.toFloat());

    // channel groups: silkscreen frame + LED, the active channel lit
    const int ch = jlimit (0, 2, (int) proc.apvts.getRawParameterValue ("channel")->load());
    for (int i = 0; i < 4; ++i)
    {
        auto gr = groupRect[i].toFloat();
        const bool on = i == 3 || i == ch;
        g.setColour ((on ? ui::text : ui::textFaint).withAlpha (on ? 0.55f : 0.3f));
        g.drawRoundedRectangle (gr, 6.0f, 1.0f);
        auto head = gr.withHeight (24.0f).reduced (8.0f, 0.0f);
        g.setColour (on ? ui::text : ui::textFaint);
        drawTracked (g, groupName[i], head, F.narrow (13.0f), 0.24f, Justification::centred);
        if (i < 3)
        {
            auto led = ledRect[i].toFloat();
            const Colour c = chanCol[i];
            if (on) { g.setColour (c.withAlpha (0.35f)); g.fillEllipse (led.expanded (4.0f)); }
            g.setGradientFill (ColourGradient ((on ? c.brighter (0.4f) : c.darker (2.2f)), led.getX() + 2, led.getY() + 2,
                                               (on ? c : c.darker (3.0f)), led.getRight(), led.getBottom(), true));
            g.fillEllipse (led);
            g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.0f);
        }
    }
    g.setColour (amber.withAlpha (0.8f));
    g.fillRect (Rectangle<float> (pf.getX() + 16.0f, pf.getBottom() - 10.0f, pf.getWidth() - 32.0f, 1.5f));
}

void Tube2Editor::paint (Graphics& g)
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
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    paintCard (g, cInfo, "OUTPUTS", true, false);
    {
        auto r = cInfo.reduced (16, 10).withTrimmedTop (32).toFloat();
        const bool mixer = cabToggle.getToggleState();
        auto line = [&] (const String& a, const String& b, bool on)
        {
            auto row = r.removeFromTop (22.0f);
            g.setColour (on ? amber : ui::textFaint); g.fillEllipse (row.removeFromLeft (8.0f).withSizeKeepingCentre (7.0f, 7.0f));
            row.removeFromLeft (8.0f);
            g.setColour (on ? ui::text : ui::textFaint); g.setFont (F.interBold (12.0f));
            g.drawText (a, row.removeFromLeft (92.0f), Justification::centredLeft, false);
            g.setColour (ui::textDim); g.setFont (F.interMed (11.0f));
            g.drawText (b, row, Justification::centredLeft, true);
        };
        line ("POWER AMP", "dry line out, for an amp + cab", ! mixer);
        line ("MIXER", "speaker emulation / cab / IR", mixer);
    }
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void Tube2Editor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (270);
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
    presetArea = t.withSizeKeepingCentre (jmin (320, t.getWidth()), 36);
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // ---- the preamp: brand, valve window and channel switch on the left, four knob groups
    body = stage.reduced (18, 14).withTrimmedBottom (4);
    auto bb = body.reduced (16, 14);
    auto left = bb.removeFromLeft (230);
    brandRect = left.removeFromTop (84).withSizeKeepingCentre (220, 84);
    left.removeFromTop (6);
    channel.setBounds (left.removeFromBottom (30).reduced (6, 0));
    left.removeFromBottom (10);
    valveRect = left.withSizeKeepingCentre (64, jmin (left.getHeight(), 92));
    bb.removeFromLeft (18);
    controlPlate = bb;

    // groups: CLEAN (1 knob), CRUNCH (2), LEAD (3), EQ (4) -> 10 knob slots plus the gaps
    auto k = controlPlate.withTrimmedTop (12);
    const int gap = 14, slot = (k.getWidth() - 3 * gap) / 10;
    FaceKnob* groups[4][4] { { &vol1 }, { &gain2, &vol2 }, { &gain3, &voice3, &vol3 }, { &bass, &mid, &treble, &master } };
    const int counts[4] { 1, 2, 3, 4 };
    for (int i = 0; i < 4; ++i)
    {
        auto gr = k.removeFromLeft (slot * counts[i]);
        if (i < 3) k.removeFromLeft (gap);
        groupRect[i] = gr.reduced (2, 0);
        auto inner = gr.reduced (0, 10);
        if (i < 3)
        {
            ledRect[i] = Rectangle<int> (10, 10).withCentre ({ gr.getCentreX(), inner.getBottom() - 6 });
            inner.removeFromBottom (18);
        }
        else inner.removeFromBottom (18);
        inner.removeFromTop (18);
        for (int j = 0; j < counts[i]; ++j)
            groups[i][j]->setBounds (inner.removeFromLeft (slot).withSizeKeepingCentre (jmin (slot, 116), jmin (inner.getHeight(), 170)));
    }

    // ---- control strip
    auto s = getLocalBounds().withTop (stage.getBottom()).reduced (14, 10);
    cRoom = s.removeFromLeft (240); s.removeFromLeft (10);
    cInfo = s.removeFromRight (330); s.removeFromRight (10);
    cCab = s;
    constexpr int kH = 100;
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 130, nullptr, 0);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (14);
    auto irRow = cb.removeFromTop (26);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (8);
}
