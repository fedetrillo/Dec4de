#include "B115Editor.h"

using namespace juce;

namespace
{
    static constexpr int kBaseH = 592, kDrawerH = 438;   // same drawer as DIC4DE

    // black grille cloth with fine vertical ribs
    Image makeGrille (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.fillAll (Colour (0xff121314));
        Random rnd (3);
        for (int x = 0; x < w; x += 3)
        {
            g.setColour (Colour (0xff27282b).withAlpha (0.7f + 0.3f * rnd.nextFloat()));
            g.fillRect (x, 0, 2, h);
        }
        for (int i = 0; i < w * h / 40; ++i)
        {
            g.setColour (Colours::white.withAlpha (0.02f * rnd.nextFloat()));
            g.fillRect (rnd.nextInt (w), rnd.nextInt (h), 1, 1);
        }
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.55f), 0, 0, Colours::transparentBlack, 0, (float) h * 0.6f, false));
        g.fillRect (0, 0, w, h);
        return img;
    }
}

B115Editor::B115Editor (B115Processor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      cThr (p.apvts, "compthr", "THRESHOLD"), cRatio (p.apvts, "compratio", "RATIO"), cAtt (p.apvts, "compatt", "ATTACK"),
      cRel (p.apvts, "comprel", "RELEASE"), cKnee (p.apvts, "compknee", "KNEE"), cHpf (p.apvts, "comphpf", "SC HPF"),
      cMakeup (p.apvts, "compmakeup", "MAKEUP"), cMix (p.apvts, "compmix", "MIX"),
      compAtt (p.apvts, "compon", compToggle), autoRelAtt (p.apvts, "compautorel", autoRelToggle), autoMkAtt (p.apvts, "compautomk", autoMkToggle),
      cabAtt (p.apvts, "cabon", cabToggle),
      compDetect (p.apvts, "compdetect", { "PEAK", "RMS" }),
      cabType (p.apvts, "cabtype", { "1x15", "4x10", "8x10", "IR" }),
      face (p.apvts, {}),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuit) while playing. Exports always render in HQ. Off = about half the CPU.");
    compToggle.setButtonText ("COMP");
    compToggle.setTooltip ("Compressor at the very start of the chain, before the input valve");
    autoRelToggle.setButtonText ("AUTO REL");
    autoRelToggle.setTooltip ("Program-dependent release: fast after short peaks, slower after long loud passages");
    autoMkToggle.setButtonText ("AUTO GAIN");
    autoMkToggle.setTooltip ("Adds makeup gain from the threshold and ratio, on top of MAKEUP");
    // detector: PEAK catches every pluck, RMS follows the average level (smoother)
    cHpf.slider.setTooltip ("Side-chain high-pass: the compressor stops reacting to the lowest notes");
    cabToggle.setButtonText ("CAB");
    cabToggle.setTooltip ("On: a bass cab voicing (1x15 like the combo, 4x10, 8x10) or your IR. Off: the dry line out.");

    addAndMakeVisible (face);
    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &cThr, &cRatio, &cAtt, &cRel, &cKnee, &cHpf, &cMakeup, &cMix, &compToggle, &autoRelToggle, &autoMkToggle, &compDetect,
             &cabToggle, &cabType, &irButton })
        addAndMakeVisible (c);

    prevBtn.getProperties().set ("flat", true);
    nextBtn.getProperties().set ("flat", true);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    presetBox.onChange = [this] { const int i = presetBox.getSelectedItemIndex(); if (i >= 0 && i != proc.getCurrentProgram()) proc.setCurrentProgram (i); };
    auto step = [this] (int d)
    {
        const int n = proc.getNumPrograms();
        proc.setCurrentProgram ((proc.getCurrentProgram() + d + n) % n);
        presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    };
    prevBtn.onClick = [step] { step (-1); };
    nextBtn.onClick = [step] { step (1); };
    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit about -6 dBFS");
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) B115Processor::cabIR));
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

B115Editor::~B115Editor() { setLookAndFeel (nullptr); }

void B115Editor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (1320, open ? kBaseH + kDrawerH : kBaseH);
}

void B115Editor::setParam (const char* id, float v)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    repaint();
}

void B115Editor::timerCallback()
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
    auto dim = [] (bool on, std::initializer_list<Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.45f); };
    dim (gateToggle.getToggleState(), { &thrKnob });
    dim (compToggle.getToggleState(), { &cThr, &cRatio, &cAtt, &cRel, &cKnee, &cHpf, &cMakeup, &cMix, &autoRelToggle, &autoMkToggle, &compDetect });
    compLv = jmax (proc.compGR.load(), compLv * 0.85f);
    repaint (compGrRect.expanded (2));
    dim (cabToggle.getToggleState(), { &cabType, &irButton });
    face.tick();
}

void B115Editor::paint (Graphics& g)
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
    if (grLv > 0.0f)
    {
        g.setColour (ui::led);
        g.fillRoundedRectangle (grRect.toFloat().withWidth ((float) grRect.getWidth() * jlimit (0.0f, 1.0f, grLv / 12.0f)), 1.5f);
    }
    g.setColour (ui::hair);
    g.drawVerticalLine (gateToggle.getX() - 20, (float) topBar.getY() + 20, (float) topBar.getBottom() - 20);

    g.drawImageAt (grille, grilleBand.getX(), grilleBand.getY());      // the cloth of the combo, under its panel

    // control strip
    g.setColour (Colour (0xff111214)); g.fillRect (Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cCab, {}, true, false);
    paintCard (g, cComp, {}, true, false);
    {
        // gain-reduction meter of the compressor
        g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (compGrRect.toFloat(), 1.5f);
        if (compLv > 0.05f && compToggle.getToggleState())
        {
            g.setColour (ui::led);
            const float w = (float) compGrRect.getWidth() * jlimit (0.0f, 1.0f, compLv / 20.0f);
            g.fillRoundedRectangle (compGrRect.toFloat().withX ((float) compGrRect.getRight() - w).withWidth (w), 1.5f);
        }
        g.setColour (ui::textFaint);
        g.setFont (F.interMed (10.0f));
        g.drawText ("GR " + String (compToggle.getToggleState() ? compLv : 0.0f, 1) + " dB", compGrRect.withY (compGrRect.getY() - 16).withHeight (14),
                    Justification::centredRight, false);
    }
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void B115Editor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (332);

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

    // ---- the combo front: aluminium panel (its top trim over the edge of the bar), grille
    face.setBounds (0, stage.getY() - 4, stage.getWidth(), 286);      // the cloth covers its last 4
    grilleBand = stage.withTrimmedTop (282);
    grille = makeGrille (grilleBand.getWidth(), grilleBand.getHeight());

    // ---- control strip: COMPRESSOR (first in the chain), CAB
    auto st = Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (st.removeFromRight (40));
    st.removeFromRight (10);
    drawer = getLocalBounds().withTop (kBaseH);
    advPanel.setBounds (drawer);
    cCab = st.removeFromRight (350); st.removeFromRight (10);
    cComp = st;
    {
        auto in = cComp.reduced (14, 10);
        auto head = in.removeFromTop (26);
        compToggle.setBounds (head.removeFromLeft (96));
        head.removeFromLeft (16);
        compDetect.setBounds (head.removeFromLeft (130));
        head.removeFromLeft (16);
        autoRelToggle.setBounds (head.removeFromLeft (118));
        head.removeFromLeft (8);
        autoMkToggle.setBounds (head.removeFromLeft (124));
        compGrRect = head.removeFromRight (150).withSizeKeepingCentre (150, 4).translated (0, 6);
        in.removeFromTop (6);
        layoutRow (in, { &cThr, &cRatio, &cAtt, &cRel, &cKnee, &cHpf, &cMakeup, &cMix }, 70, jmin (100, in.getHeight()));
    }
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    cb.removeFromTop (10);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (14);
    auto row = cb.removeFromTop (28);
    irButton.setBounds (row.removeFromLeft (84));
    irNameRect = row.withTrimmedLeft (10);
}
