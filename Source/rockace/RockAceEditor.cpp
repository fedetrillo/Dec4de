#include "RockAceEditor.h"

using namespace juce;

namespace
{
    static constexpr int kDrawerH = 438;   // same drawer as DIC4DE (900 - 462)
}

RockAceEditor::RockAceEditor (RockAceProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      face (p.apvts, {}),
      sustain (p.apvts, "sustain", "SUSTAIN"), tone (p.apvts, "tone", "TONE"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      cabSel (p.apvts, "cabtype", { "ORIG", "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      chRate (p.apvts, "chrate", "RATE"), chDepth (p.apvts, "chdepth", "DEPTH"), chMix (p.apvts, "chmix", "MIX"),
      chorusAtt (p.apvts, "chorus", chorusToggle), stereoAtt (p.apvts, "chstereo", stereoToggle),
      roomAtt (p.apvts, "roomon", roomToggle), compAtt (p.apvts, "comp", compToggle),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    face.drive = &p.led;
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("At 44.1 / 48 kHz the circuit always runs 4x oversampled, so HQ only changes anything at 88.2 kHz and up (2x instead of 1x). Exports always render in HQ.");
    roomToggle.setButtonText ("ROOM");
    compToggle.setButtonText ("TJ1");
    chorusToggle.setButtonText ("CHORUS");
    stereoToggle.setButtonText ("STEREO");
    chorusToggle.setTooltip ("X100-style chorus: one bucket-brigade line with a slow triangle sweep");
    stereoToggle.setTooltip ("Stereo: dry on the left, chorus on the right (the wide headphone sound). Off: both mixed on both sides");
    compToggle.setTooltip ("TJ1: the jumper that connects the compressor's detector. Off = no compression, the first stage stays at full gain (the way some players run it)");
    sustain.slider.setTooltip ("Sustain trim: the internal TP1 trimmer, the compressor's detector gain. Up = it squeezes earlier and harder");


    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &face,
             &sustain, &tone, &compToggle, &chorusToggle, &stereoToggle, &chRate, &chDepth, &chMix, &roomMix, &roomSize, &roomToggle, &cabSel, &irButton })
        addAndMakeVisible (c);

    tone.slider.setTooltip ("Tone (mod, not on the real units): 0 = stock. Up opens the filters after the diode clipper (resistors in series with C15, C22, C13): more harmonics, more fuzz. Distortion modes only");
    irButton.setTooltip ("Load a cabinet impulse response (.wav / .aif)");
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) RockAceProcessor::cabIR));
                repaint();
            });
    };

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

RockAceEditor::~RockAceEditor() { setLookAndFeel (nullptr); }

void RockAceEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (1320, open ? 640 + kDrawerH : 640);
}


void RockAceEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void RockAceEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    compLv = proc.compGR.load() * 0.4f + compLv * 0.6f;
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (compMeter.expanded (4, 20));

    const int model = (int) proc.apvts.getRawParameterValue ("model")->load();
    const bool dist = proc.apvts.getRawParameterValue ("dist")->load() > 0.5f;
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
    dim (gateToggle.getToggleState(), { &thrKnob });
    sustain.setAlpha (compToggle.getToggleState() && model < 2 ? 1.0f : 0.45f);
    tone.setAlpha (model >= 2 || ! dist ? 0.45f : 1.0f);
    compToggle.setAlpha (model == 2 ? 0.45f : 1.0f);
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
    dim (chorusToggle.getToggleState(), { &chRate, &chDepth, &chMix, &stereoToggle });
}

void RockAceEditor::paint (Graphics& g)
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

    // strip
    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cComp, "INSIDE", true, false);
    paintCard (g, cCab, "CAB", true, false);
    {
        const String ir = proc.getIrName();
        g.setColour (ui::textDim); g.setFont (F.interMed (11.5f));
        g.drawText (ir.isEmpty() ? String ("no IR loaded") : ir, irButton.getBounds().translated (irButton.getWidth() + 12, 0).withWidth (cCab.getRight() - irButton.getRight() - 28),
                    Justification::centredLeft, true);
    }
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cGuide, {}, true, false);
    {
        // compression meter: gain reduction of the JFET compressor, 0..36 dB
        auto m = compMeter.toFloat();
        g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (m, 2.0f);
        g.setColour (ui::accent);
        g.fillRoundedRectangle (m.withWidth (jlimit (0.0f, 1.0f, compLv / 36.0f) * m.getWidth()), 2.0f);
        g.setColour (ui::textDim);
        g.setFont (F.interMed (11.0f));
        g.drawText ("COMP  " + String (roundToInt (compLv)) + " dB", m.translated (0, -18.0f).withHeight (14.0f), Justification::centredLeft);
    }
}

void RockAceEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (face.height());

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
    auto tcol = t.withSizeKeepingCentre (jmin (300, t.getWidth()), 60);
    presetArea = tcol.removeFromTop (32);
    tuner.mini.setBounds (tcol.removeFromBottom (22));
    tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (jmax (stage.getHeight(), 340)));
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    face.setBounds (stage);

    // ---- control strip
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), 640 - stage.getBottom()).reduced (14, 10);
    // in signal order: the circuit (INSIDE, CHORUS), then the speaker, then the room, then the ADVANCED tab
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (640);
    advPanel.setBounds (drawer);
    cComp = s.removeFromLeft (320); s.removeFromLeft (10);
    cGuide = s.removeFromLeft (s.getWidth() - 380 - 240 - 20); s.removeFromLeft (10);
    cCab = s.removeFromLeft (380); s.removeFromLeft (10);
    cRoom = s;
    static constexpr int kH = 100;
    {
        auto c = cComp.reduced (16, 12); c.removeFromTop (28);
        sustain.setBounds (c.removeFromLeft (80).withSizeKeepingCentre (70, kH));
        tone.setBounds (c.removeFromLeft (80).withSizeKeepingCentre (70, kH));
        c.removeFromLeft (12);
        compToggle.setBounds (c.removeFromTop (34).withSizeKeepingCentre (c.getWidth(), 24).translated (0, -4));
        compMeter = c.withSizeKeepingCentre (c.getWidth() - 10, 8).translated (0, 8);
    }
    {
        auto c = cCab.reduced (16, 12); c.removeFromTop (34);
        cabSel.setBounds (c.removeFromTop (34));
        c.removeFromTop (16);
        irButton.setBounds (c.removeFromTop (26).removeFromLeft (90));
    }
    layoutRow (layoutCardHeader (cGuide, &chorusToggle, 110, &stereoToggle, 100), { &chRate, &chDepth, &chMix }, 70, kH);
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
}
