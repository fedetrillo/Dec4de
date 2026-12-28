#include "EchoSuiteEditor.h"

using namespace juce;

namespace { static constexpr int kW = 1320, kBar = 86, kRowH = 56, kStageH = 540, kStripH = 150, kClosedH = kBar + kRowH + kStageH + kStripH, kOpenH = kClosedH + 438; bool hasInput2 (int m) { return m == echoes::mini || m == echoes::super62 || m == echoes::duette; } }

EchoSuiteView::EchoSuiteView (EchoSuiteProcessor& p)
    : proc (p), inKnob (p.apvts, "input", "INPUT"), outKnob (p.apvts, "output", "OUTPUT"), lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      limitAtt (p.apvts, "limiton", limitToggle), syncAtt (p.apvts, "sync", syncToggle), sendAtt (p.apvts, "send", sendToggle), motorAtt (p.apvts, "tape", motorToggle),
      division (p.apvts, "div", echotime::divisionNames()), length (p.apvts, "long", { "ORIGINAL", "LONG x4" }), dry (p.apvts, "dry", { "PREAMP", "CLEAN", "OFF" }),
      outMini (p.apvts, "mi_out", { "MONO", "STEREO", "PING-PONG" }), outMode (p.apvts, "outmode", { "MONO", "STEREO" }), in2 (p.apvts, "in2", { "SAME AS I", "SIDECHAIN" }), tapeModel (p.apvts, "tapemodel", { "CLASSIC", "MAGNET" }),
      wow (p.apvts, "wow", "WOW"), wear (p.apvts, "wear", "WEAR"), hiss (p.apvts, "hiss", "HISS"), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    limitToggle.setButtonText ("LIMIT"); syncToggle.setButtonText ("SYNC"); sendToggle.setButtonText ("SEND"); motorToggle.setButtonText ("MOTOR");
    syncToggle.setTooltip ("Echo time from the host's tempo. On a machine with several heads the last echo falls on the division and the others keep their places");
    sendToggle.setTooltip ("The machine's echo footswitch. Off = nothing more goes to tape and the last echo rings out (on 3C0 B4BY it silences the echo at once, as its plan has it)");
    motorToggle.setTooltip ("Tape motor. Off = the tape runs down and the echo dies with it. What was on the tape is still there if you start it again within 3 seconds");
    length.setTooltip ("Original: the times of the machine. Long: a tape path four times as long");
    dry.setTooltip ("The original sound: through the machine's preamp, untouched, or off (for an aux send)");
    outMini.setTooltip ("Mono as the machine, two tracks side by side, or echoes that cross from left to right"); outMode.setTooltip ("Mono as the machine, or two machines side by side");
    in2.setTooltip ("What the second input of the machine hears");
    wow.slider.setTooltip ("Speed drift of the motor, the roller and the loop. 0 = a perfect transport");
    wear.slider.setTooltip ("Age of the tape: duller, dirtier, with drop-outs and the bump of the splice each time the loop comes round");
    hiss.slider.setTooltip ("Tape hiss. 0 = none"); tapeModel.setTooltip ("Which tape. CLASSIC: the one this plugin always had. MAGNET: the oxide holds on to its magnetism (hysteresis), so soft notes also take some of the tape's colour");
    for (Component* c : std::initializer_list<Component*> { &inKnob, &outKnob, &lowCut, &highCut, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn, &sizeBtn, &title, &machineBar, &compare,
             &syncToggle, &sendToggle, &motorToggle, &division, &length, &dry, &outMini, &outMode, &in2, &wow, &wear, &hiss, &tapeModel, &advButton })
        addAndMakeVisible (c);
    addChildComponent (advPanel); advPanel.setWaveView (true); advButton.onClick = [this] { setAdvanced (! advOpen); };

    machineBar.onStep = [this] (int d) { const auto& o = echoes::menuOrder(); const int at = (int) (std::find (o.begin(), o.end(), proc.model()) - o.begin()); proc.chooseModel (o[(size_t) ((at + d + echoes::kModels) % echoes::kModels)]); showMachine(); };
    machineBar.onOpen = [this] { machineMenu(); };
    prevBtn.getProperties().set ("flat", true); nextBtn.getProperties().set ("flat", true);
    for (int m : echoes::menuOrder())      // machine by machine, in the order of their menu
    {
        presetBox.addSectionHeading (echoes::modelNames()[m]);
        for (int i = 0; i < proc.getNumPrograms(); ++i) if (proc.programModel (i) == m) { presetBox.addItem (proc.getProgramName (i), i + 1); presetOrder.push_back (i); }
    }
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { const int i = presetBox.getSelectedId() - 1; if (i >= 0 && i != proc.getCurrentProgram()) { proc.choosePreset (i); showMachine(); } };
    auto step = [this] (int d) { const int n = (int) presetOrder.size(), at = (int) (std::find (presetOrder.begin(), presetOrder.end(), proc.getCurrentProgram()) - presetOrder.begin()); proc.choosePreset (presetOrder[(size_t) ((at + d + n) % n)]); presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification); showMachine(); };
    prevBtn.onClick = [step] { step (-1); }; nextBtn.onClick = [step] { step (1); };
    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit about -10 dBFS"); autoBtn.onClick = [this] { proc.startAutoInput(); };
    setAdvanced ((bool) proc.apvts.state.getProperty ("advOpen", false));
    timerCallback();
    startTimerHz (30);
}
EchoSuiteView::~EchoSuiteView() { setLookAndFeel (nullptr); }

void EchoSuiteView::showMachine()
{
    const int m = jlimit (0, (int) echoes::kModels - 1, proc.model()); if (m == shown) return;
    shown = m; machineBar.show (echoes::modelNames()[m], false);
    auto& f = faces[(size_t) m];
    if (! f) { f = makeEchoFace (m, proc); f->setBounds (0, stage.getY() + (kStageH - f->height()) / 2, kW, f->height()); addChildComponent (*f); }
    for (auto& o : faces) if (o) o->setVisible (o == f);
    f->tick(); outMini.setVisible (m == echoes::mini); outMode.setVisible (m != echoes::mini); in2.setEnabled (hasInput2 (m)); tapeModel.setVisible (m != echoes::oilcan && m != echoes::slapback && m != echoes::duette); repaint();      // those three have oil or a chip in the place of tape
}
void EchoSuiteView::machineMenu()
{
    PopupMenu menu; int last = -1;
    for (int m : echoes::menuOrder())
    {
        if (const int k = (int) echoes::kindOf (m); k != last) { last = k; menu.addSectionHeader (echoes::kindName ((echoes::Kind) k)); }
        menu.addItem (m + 1, echoes::modelNames()[m] + "    " + echoes::modelNotes()[m], true, m == shown);
    }
    menu.setLookAndFeel (&lnf); machineBar.show (echoes::modelNames()[shown], true);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&machineBar).withParentComponent (this), [safe = SafePointer<EchoSuiteView> (this)] (int r)
    { if (! safe) return; if (r > 0) safe->proc.chooseModel (r - 1); safe->machineBar.show (echoes::modelNames()[safe->shown], false); safe->showMachine(); });
}
void EchoSuiteView::setAdvanced (bool open)
{
    advOpen = open; proc.apvts.state.setProperty ("advOpen", open, nullptr); advButton.setToggleState (open, dontSendNotification); advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH); if (onHeight) onHeight();
}

void EchoSuiteView::timerCallback()
{
    showMachine(); faces[(size_t) shown]->tick();
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f); outLv = jmax (proc.outLevel.load(), outLv * 0.85f); grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    for (auto& r : { grRect, inMeter, outMeter }) repaint (r.expanded (2));
    if (float db; proc.takeAutoResult (db)) proc.setParam ("input", db);
    const bool listening = proc.isAutoInputRunning(); if (const String t = listening ? "LISTEN" : "AUTO"; autoBtn.getButtonText() != t) autoBtn.setButtonText (t);
    autoBtn.getProperties().set ("active", listening);
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    auto v = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const bool sync = v ("sync") > 0.5f; division.setAlpha (sync ? 1.0f : 0.45f);
    length.setAlpha (sync && shown != echoes::mini ? 0.45f : 1.0f);
    in2.setAlpha (! hasInput2 (shown) ? 0.3f : shown == echoes::duette || v (shown == echoes::mini ? "mi_vol2" : "su_vol2") > 0.05f ? 1.0f : 0.6f);
}

void EchoSuiteView::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, 0, Colour (0xff141517), 0, (float) topBar.getBottom(), false)); g.fillRect (topBar);
    g.setColour (Colour (0xff131416)); g.fillRect (row);
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) kW); g.drawHorizontalLine (row.getBottom() - 1, 0, (float) kW);
    paintMakerLogo (g, { 20, 8, 128, 70 });
    paintMeter (g, inMeter, inLv); paintMeter (g, outMeter, outLv);
    g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (grRect.toFloat(), 1.5f);
    const float grDb = -Decibels::gainToDecibels (1.0f - jlimit (0.0f, 0.99f, grLv));
    g.setColour (ui::accent); g.fillRoundedRectangle (grRect.toFloat().withWidth (jlimit (0.0f, 1.0f, grDb / 6.0f) * (float) grRect.getWidth()), 1.5f);

    g.setGradientFill (ColourGradient (Colour (0xff1c1a19), 0, (float) stage.getY(), Colour (0xff0c0b0b), 0, (float) stage.getBottom(), false)); g.fillRect (stage);     // what a lower front leaves free
    if (shown >= 0 && faces[(size_t) shown]) DropShadow (Colours::black.withAlpha (0.7f), 26, { 0, 10 }).drawForRectangle (g, faces[(size_t) shown]->getBounds().reduced (24, 14));

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom())); g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) kW);
    paintCard (g, cTime, {}, true, false); paintCard (g, cTape, "TAPE", true, false); paintCard (g, cOut, {}, true, false); paintCard (g, cIn2, "INPUT II", true, false);
    auto cap = [&g] (const String& s, Rectangle<int> r) { g.setColour (ui::textDim); drawTracked (g, s, r.toFloat(), ui::Fonts::get().interBold (11.0f), 0.14f, Justification::centredLeft); };
    cap ("DRY", dry.getBounds().withX (cOut.getX() + 14).withWidth (60)); cap ("ECHO", outMini.getBounds().withX (cOut.getX() + 14).withWidth (60)); cap ("LENGTH", length.getBounds().withX (length.getX() - 66).withWidth (64));
}

void EchoSuiteView::resized()
{
    auto r = getLocalBounds(); topBar = r.removeFromTop (kBar); row = r.removeFromTop (kRowH); stage = r.removeFromTop (kStageH);
    auto t = topBar.reduced (20, 8); t.removeFromLeft (148);
    inMeter = t.removeFromLeft (4).withSizeKeepingCentre (4, 56); t.removeFromLeft (10);
    inKnob.setBounds (t.removeFromLeft (64).withSizeKeepingCentre (64, 76)); t.removeFromLeft (6);
    autoBtn.setBounds (t.removeFromLeft (52).withSizeKeepingCentre (52, 22));
    sizeBtn.setBounds (t.removeFromRight (20).withSizeKeepingCentre (18, 18)); t.removeFromRight (10);
    outMeter = t.removeFromRight (4).withSizeKeepingCentre (4, 56); t.removeFromRight (10);
    outKnob.setBounds (t.removeFromRight (64).withSizeKeepingCentre (64, 76)); t.removeFromRight (14);
    auto lim = t.removeFromRight (84); limitToggle.setBounds (lim.withSizeKeepingCentre (84, 24).translated (0, -6)); grRect = { lim.getX(), lim.getCentreY() + 12, 84, 3 }; t.removeFromRight (12);
    highCut.setBounds (t.removeFromRight (66).withSizeKeepingCentre (66, 76)); lowCut.setBounds (t.removeFromRight (66).withSizeKeepingCentre (66, 76));
    auto pa = Rectangle<int> (300, 32).withCentre ({ kW / 2, topBar.getCentreY() }); prevBtn.setBounds (pa.removeFromLeft (32)); nextBtn.setBounds (pa.removeFromRight (32)); presetBox.setBounds (pa.reduced (4, 0));
    title.setBounds (18, row.getY(), 132, row.getHeight()); machineBar.setBounds (row.withSizeKeepingCentre (440, 40)); compare.setBounds (row.withTrimmedRight (20).removeFromRight (compare.width()).withSizeKeepingCentre (compare.width(), compare.kHeight));

    // ---- strip: TIME | TAPE | DRY + ECHO | INPUT II | ADVANCED tab, the drawer under it
    auto s = Rectangle<int> (0, stage.getBottom(), kW, kStripH).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40)); s.removeFromRight (10); advPanel.setBounds (getLocalBounds().withTop (kClosedH));
    cIn2 = s.removeFromRight (200); s.removeFromRight (10); cOut = s.removeFromRight (330); s.removeFromRight (10); cTape = s.removeFromRight (236); s.removeFromRight (10); cTime = s;
    auto a = cTime.reduced (14, 16); auto top = a.removeFromTop (28), bot = a.removeFromBottom (28);
    syncToggle.setBounds (top.removeFromLeft (78)); top.removeFromLeft (12); division.setBounds (top);
    sendToggle.setBounds (bot.removeFromLeft (78)); bot.removeFromLeft (14); motorToggle.setBounds (bot.removeFromLeft (88)); length.setBounds (bot.removeFromRight (154));
    layoutRow (cTape.reduced (8, 6).withTrimmedTop (22), { &wow, &wear, &hiss }, 66, 88); tapeModel.setBounds (cTape.reduced (12, 6).removeFromTop (22).removeFromRight (136));
    auto o = cOut.reduced (14, 16); dry.setBounds (o.removeFromTop (28).withTrimmedLeft (58)); const auto e = o.removeFromBottom (28).withTrimmedLeft (58); outMini.setBounds (e); outMode.setBounds (e);
    in2.setBounds (cIn2.reduced (12, 0).withSizeKeepingCentre (cIn2.getWidth() - 24, 28).translated (0, 10));
}
