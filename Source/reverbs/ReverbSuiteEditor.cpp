#include "ReverbSuiteEditor.h"

using namespace juce;

namespace { constexpr int kW = 1320, kBar = 86, kRowH = 56, kStageH = 540, kStripH = 150, kClosedH = kBar + kRowH + kStageH + kStripH, kOpenH = kClosedH + 438; }

ReverbSuiteView::ReverbSuiteView (ReverbSuiteProcessor& p)
    : proc (p), inKnob (p.apvts, "input", "INPUT"), outKnob (p.apvts, "output", "OUTPUT"), lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      size (p.apvts, "lt_size", "SIZE"), tailTone (p.apvts, "lt_tone", "TONE"), wobble (p.apvts, "lt_wobble", "WOBBLE"), clock (p.apvts, "ca_clock", "CLOCK"), swirl (p.apvts, "ca_swirl", "SWIRL"), backLow (p.apvts, "ca_low", "LOW CUT"), backHigh (p.apvts, "ca_high", "HIGH CUT"), backComp (p.apvts, "ca_comp", "COMP"), limitAtt (p.apvts, "limiton", limitToggle), powerAtt (p.apvts, "power", powerToggle), sendAtt (p.apvts, "send", sendToggle), holdAtt (p.apvts, "ca_hold", holdToggle), coilsAtt (p.apvts, "pl_coils", coilsToggle),
      weSize (p.apvts, "we_size", "SIZE"), weTone (p.apvts, "we_tone", "TONE"), weDrift (p.apvts, "we_drift", "DRIFT"), weHiss (p.apvts, "we_hiss", "HISS"),
      modSize (p.apvts, "bk_size", "SIZE"), drift (p.apvts, "bk_drift", "DRIFT"), lows (p.apvts, "bk_lows", "LOWS"),
      tiles (p.apvts, "az_tiles", "TILES"), ripple (p.apvts, "az_ripple", "RIPPLE"),
      preDelay (p.apvts, "predelay", "PRE-DELAY"), tension (p.apvts, "tension", "TENSION"), decay (p.apvts, "decay", "DECAY"), kickAmt (p.apvts, "kickamt", "KICK"), width (p.apvts, "width", "WIDTH"),
      dry (p.apvts, "dry", { "PREAMP", "CLEAN", "OFF" }), outMode (p.apvts, "outmode", { "MONO", "STEREO" }), springs (p, "spring_window_jpg", true), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    limitToggle.setButtonText ("LIMIT"); powerToggle.setButtonText ("POWER"); sendToggle.setButtonText ("SEND"); holdToggle.setButtonText ("HOLD"); coilsToggle.setButtonText ("TWO COILS");
    powerToggle.setTooltip ("Off = the untouched input goes through (ADVANCED and OUTPUT stay on)");
    sendToggle.setTooltip ("What goes into the springs. Off = nothing more goes in and the tail rings out");
    preDelay.slider.setTooltip ("Time before the springs hear you, up to 200 ms. 0 = as the machine");
    tension.slider.setTooltip ("How tight the springs are: slack ones are long and slow, tight ones short and quick. 5 = the tank as it is");
    decay.slider.setTooltip ("How long the springs ring. 5 = the tank as it is");
    kickAmt.slider.setTooltip ("How hard the springs are hit when you press their window");
    size.slider.setTooltip ("How far apart the echoes of the two chips are, from half to twice. Larger is also coarser: their clock slows down. 5 = 84 and 227 ms, as the original");
    tailTone.slider.setTooltip ("How dark the tail is, and gets on every turn. 5 = the original");
    wobble.slider.setTooltip ("Moves the clock of the long chip: less metal in the tail. 0 = the original");
    clock.slider.setTooltip ("The clock of the chip, from 16 to 48 kHz. Slower is longer, darker and lower: turn it while it rings. 5 = its own crystal, 32768 Hz, up to 15 kHz of treble");
    swirl.slider.setTooltip ("How much the tail moves inside. 0 = still, a little metallic; 5 = as the program was written");
    holdToggle.setTooltip ("Keeps what is ringing, and nothing more goes in. PITCH ECHO and REVERSE have nothing to hold");
    backLow.slider.setTooltip ("Low cut of the reverb alone, 12 dB per octave. Your straight sound is not touched"); backHigh.slider.setTooltip ("High cut of the reverb alone, 12 dB per octave. Your straight sound is not touched");
    backComp.slider.setTooltip ("Compresses the reverb alone: the tail comes up between the notes. More is a lower threshold and a harder ratio, with the level made up. The lights show what it takes off, 1.5 dB each");
    weSize.slider.setTooltip ("The capacitor of the clock, from half to twice: how far DELAY reaches. Larger is also coarser and hissier. 5 = 109 ms with DELAY at 10, as drawn");
    weTone.slider.setTooltip ("How dark the reverb is, and gets on every turn. 5 = the original, 3 kHz");
    weDrift.slider.setTooltip ("Play hard and the clock slows down, then slowly comes back: the pitch of the tail wanders. 5 = the original, some 2 %; 0 = still");
    weHiss.slider.setTooltip ("The noise of the buckets. 5 = as the chip's data sheet; 0 = none");
    modSize.slider.setTooltip ("The clocks of the three chips, from half to nearly twice. Larger is also longer: turn it while it rings and the pitch follows. 5 = the module as it is sold");
    drift.slider.setTooltip ("How much the clocks wander: less metal, and at the top seasick");
    lows.slider.setTooltip ("How much bass goes round the loop. Less keeps a long tail clear, more makes it rumble");
    coilsToggle.setTooltip ("Off = as the original: one coil takes left and right together. On = a coil for each side, so a sound on the left starts on the left");
    tiles.slider.setTooltip ("How much of the walls is still tiled; the rest is plaster, which takes the bass and shortens everything. 10 = all of them");
    ripple.slider.setTooltip ("Water that moves: some of the reflections come and go, and the tail with them. 0 = still");
    dry.setTooltip ("The original sound: through the machine's preamp, untouched, or off (for an aux send)");
    outMode.setTooltip ("Mono as the machine, or two machines side by side whose springs are not quite the same");
    width.slider.setTooltip ("Width of the stereo reverb. 0 % = mono");
    for (Component* c : std::initializer_list<Component*> { &inKnob, &outKnob, &lowCut, &highCut, &limitToggle, &powerToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn, &sizeBtn, &title, &machineBar,
             &sendToggle, &preDelay, &tension, &decay, &kickAmt, &width, &dry, &outMode, &springs, &pages, &advButton, &size, &tailTone, &wobble, &clock, &swirl, &holdToggle, &coilsToggle, &backLow, &backHigh, &backComp, &weSize, &weTone, &weDrift, &weHiss, &modSize, &drift, &lows, &tiles, &ripple })
        addAndMakeVisible (c);
    pages.setMouseCursor (MouseCursor::PointingHandCursor); pages.onPick = [this] (int n) { setRoomPage (n); };
    addChildComponent (advPanel); advPanel.setWaveView (true); advButton.onClick = [this] { setAdvanced (! advOpen); };

    machineBar.onStep = [this] (int d) { const auto& o = reverbs::menuOrder(); const int at = (int) (std::find (o.begin(), o.end(), proc.model()) - o.begin()); proc.setParam ("model", (float) o[(size_t) ((at + d + reverbs::kModels) % reverbs::kModels)]); showMachine(); };
    machineBar.onOpen = [this] { machineMenu(); };
    prevBtn.getProperties().set ("flat", true); nextBtn.getProperties().set ("flat", true);
    for (int m : reverbs::menuOrder())      // machine by machine, in the order of their menu
    {
        presetBox.addSectionHeading (reverbs::modelNames()[m]);
        for (int i = 0; i < proc.getNumPrograms(); ++i) if (proc.programModel (i) == m) { presetBox.addItem (proc.getProgramName (i), i + 1); presetOrder.push_back (i); }
    }
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    presetBox.onChange = [this] { const int i = presetBox.getSelectedId() - 1; if (i >= 0 && i != proc.getCurrentProgram()) { proc.setCurrentProgram (i); showMachine(); } };
    auto step = [this] (int d) { const int n = (int) presetOrder.size(), at = (int) (std::find (presetOrder.begin(), presetOrder.end(), proc.getCurrentProgram()) - presetOrder.begin()); proc.setCurrentProgram (presetOrder[(size_t) ((at + d + n) % n)]); presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification); showMachine(); };
    prevBtn.onClick = [step] { step (-1); }; nextBtn.onClick = [step] { step (1); };
    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit about -10 dBFS"); autoBtn.onClick = [this] { proc.startAutoInput(); };
    setAdvanced ((bool) proc.apvts.state.getProperty ("advOpen", false));
    timerCallback();
    startTimerHz (30);
}
ReverbSuiteView::~ReverbSuiteView() { setLookAndFeel (nullptr); }

void ReverbSuiteView::Pages::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f); const auto half = r.withWidth (0.5f * r.getWidth());
    g.setColour (Colour (0xff1d1e21)); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (ui::accent); g.fillRoundedRectangle (page == 0 ? half : half.translated (half.getWidth(), 0), 6.0f);
    g.setColour (Colour (0xff3a3c42)); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    const char* names[] { "SPEAKER / ROOM / MICS", "PREAMP / COMPRESSOR / GATE" };
    for (int i = 0; i < 2; ++i) { g.setColour (i == page ? Colour (0xff0d0e10) : ui::text); drawTracked (g, names[i], i == 0 ? half : half.translated (half.getWidth(), 0), ui::Fonts::get().interBold (12.0f), 0.1f, Justification::centred); }
}
void ReverbSuiteView::setRoomPage (int n)
{
    pages.page = n; pages.repaint(); proc.apvts.state.setProperty ("roomPage", n, nullptr);
    if (auto* f = static_cast<RoomFace*> (faces[reverbs::room].get())) f->body.setPage (n);
}

void ReverbSuiteView::showMachine()
{
    const int m = proc.model(); if (m == shown) return;
    shown = m; machineBar.show (reverbs::modelNames()[m], false); const bool hasSprings = reverbs::hasSprings (m), hasOutput = reverbs::hasOutput (m);
    auto& f = faces[(size_t) m];
    if (! f)
    {
        f = makeReverbFace (m, proc); addChildComponent (*f);
        const float k = hasOutput ? jmin (1.0f, (float) kStageH / (float) f->getHeight(), (float) kW / (float) f->getWidth()) : 1.0f;      // the room is taller: it has no strip under it
        f->setTransform (AffineTransform::scale (k).translated (0.5f * ((float) kW - k * (float) f->getWidth()), (float) stage.getY() + (hasOutput ? 0.5f * ((float) kStageH - k * (float) f->getHeight()) : 0.0f)));
        if (! hasOutput) setRoomPage ((int) proc.apvts.state.getProperty ("roomPage", 0));
    }
    for (auto& o : faces) if (o) o->setVisible (o == f);
    for (Component* c : std::initializer_list<Component*> { &tension, &springs }) c->setVisible (hasSprings);
    const bool plate = reverbs::hasPlate (m); coilsToggle.setVisible (plate); for (Component* c : std::initializer_list<Component*> { &sendToggle, &kickAmt }) c->setVisible (hasSprings || plate);
    const bool hasTail = reverbs::hasTail (m); for (Component* c : std::initializer_list<Component*> { &size, &tailTone, &wobble }) c->setVisible (hasTail);
    const bool hasFog = reverbs::hasFog (m), hasChip = reverbs::hasChip (m); for (Component* c : std::initializer_list<Component*> { &clock, &swirl, &holdToggle, &backLow, &backHigh, &backComp }) c->setVisible (hasChip);
    const bool buckets = reverbs::hasBuckets (m); for (Component* c : std::initializer_list<Component*> { &weSize, &weTone, &weDrift, &weHiss }) c->setVisible (buckets);
    const bool hasModule = reverbs::hasModule (m); for (Component* c : std::initializer_list<Component*> { &modSize, &drift, &lows }) c->setVisible (hasModule);
    const bool tiled = reverbs::hasTiles (m); tiles.setVisible (tiled); ripple.setVisible (tiled);
    preDelay.setVisible (hasSprings || hasTail || hasChip || hasFog || buckets || plate || hasModule || tiled); decay.setVisible (hasSprings || hasTail || tiled);
    if (hasTail) layoutRow (cTail.reduced (24, 0).withTrimmedTop (32).withHeight (92), { &preDelay, &size, &decay, &tailTone, &wobble }, 74, 88);
    else if (hasChip) { layoutRow (cChip.withTrimmedRight (108).reduced (8, 0).withTrimmedTop (32).withHeight (92), { &preDelay, &clock, &swirl }, 74, 88); layoutRow (cBack.withTrimmedRight (62).reduced (8, 0).withTrimmedTop (32).withHeight (92), { &backLow, &backHigh, &backComp }, 74, 88); }
    else if (hasModule) layoutRow (cTail.reduced (24, 0).withTrimmedTop (32).withHeight (92), { &preDelay, &modSize, &drift, &lows }, 74, 88);
    else if (plate)
    {
        auto a = cTail.reduced (24, 0).withTrimmedTop (32).withHeight (92); layoutRow (a.removeFromLeft (190), { &preDelay, &kickAmt }, 74, 88);
        coilsToggle.setBounds (a.removeFromRight (128).withSizeKeepingCentre (128, 28)); a.removeFromRight (20); sendToggle.setBounds (a.removeFromRight (82).withSizeKeepingCentre (82, 28));
    }
    else if (hasFog) layoutRow (cTail.reduced (24, 0).withTrimmedTop (32).withHeight (92), { &preDelay }, 74, 88);
    else if (buckets) layoutRow (cTail.reduced (24, 0).withTrimmedTop (32).withHeight (92), { &preDelay, &weSize, &weTone, &weDrift, &weHiss }, 74, 88);
    else if (tiled) layoutRow (cTail.reduced (24, 0).withTrimmedTop (32).withHeight (92), { &preDelay, &decay, &tiles, &ripple }, 74, 88);
    else layoutRow (cSprings.withTrimmedRight (82).reduced (10, 0).withTrimmedTop (32).withHeight (92), { &preDelay, &tension, &decay }, 74, 88);
    if (hasSprings) placeSprings();
    sendToggle.setTooltip (plate ? "What goes to the plate. Off = nothing more goes in and the tail rings out" : "What goes into the springs. Off = nothing more goes in and the tail rings out");
    kickAmt.slider.setTooltip (plate ? "How hard the steel is hit when you press it" : "How hard the springs are hit when you press their window");
    preDelay.slider.setTooltip (tiled ? "A tape before the loudspeaker: time before the room hears you, up to 200 ms" : plate ? "Time before the plate hears you, up to 200 ms. 0 = the original" : hasChip || buckets ? "Time before the chip hears you, up to 200 ms" : hasModule ? "Time before the module hears you, up to 200 ms" : hasFog ? "Time before the chips hear you, up to 200 ms" : hasTail ? "Time before the chips hear you, up to 200 ms. 0 = the original" : "Time before the springs hear you, up to 200 ms. 0 = as the machine");
    decay.slider.setTooltip (tiled ? "How long the room rings, from a quarter to twice. 5 = what a room of that size with those walls does" : hasTail ? "How much of the echoes goes back in: how long the tail is. 5 = the original" : "How long the springs ring. 5 = the tank as it is");
    for (Component* c : std::initializer_list<Component*> { &width, &dry, &outMode }) c->setVisible (hasOutput);
    pages.setVisible (! hasOutput); advButton.setBounds (Rectangle<int> (kW - 54, stage.getBottom(), 40, kStripH).withTrimmedTop (hasOutput ? 10 : 47).withTrimmedBottom (hasOutput ? 10 : 4)); f->tick(); repaint();
}
void ReverbSuiteView::machineMenu()
{
    PopupMenu menu; int last = -1;
    for (int m : reverbs::menuOrder())
    {
        if (const int k = (int) reverbs::kindOf (m); k != last) { last = k; menu.addSectionHeader (reverbs::kindName ((reverbs::Kind) k)); }
        menu.addItem (m + 1, reverbs::modelNames()[m] + "    " + reverbs::modelNotes()[m], true, m == shown);
    }
    menu.setLookAndFeel (&lnf); machineBar.show (reverbs::modelNames()[shown], true);
    menu.showMenuAsync (PopupMenu::Options().withTargetComponent (&machineBar).withParentComponent (this), [safe = SafePointer<ReverbSuiteView> (this)] (int r)
    { if (! safe) return; if (r > 0) safe->proc.setParam ("model", (float) (r - 1)); safe->machineBar.show (reverbs::modelNames()[safe->shown], false); safe->showMachine(); });
}
void ReverbSuiteView::setAdvanced (bool open)
{
    advOpen = open; proc.apvts.state.setProperty ("advOpen", open, nullptr); advButton.setToggleState (open, dontSendNotification); advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH); if (onHeight) onHeight();
}

void ReverbSuiteView::timerCallback()
{
    showMachine(); faces[(size_t) shown]->tick(); springs.tick();
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f); outLv = jmax (proc.outLevel.load(), outLv * 0.85f); grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    for (auto& r : { grRect, inMeter, outMeter }) repaint (r.expanded (2));
    if (const float now = proc.squeeze.load(); std::abs (now - reduced) > 0.05f) { reduced = now; repaint (reduceRect); }
    if (float db; proc.takeAutoResult (db)) proc.setParam ("input", db);
    const bool listening = proc.isAutoInputRunning(); if (const String t = listening ? "LISTEN" : "AUTO"; autoBtn.getButtonText() != t) autoBtn.setButtonText (t);
    autoBtn.getProperties().set ("active", listening);
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    width.setAlpha (proc.apvts.getRawParameterValue ("outmode")->load() > 0.5f ? 1.0f : 0.45f);      // in mono there is nothing to widen
}

void ReverbSuiteView::paint (Graphics& g)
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

    g.setGradientFill (ColourGradient (Colour (0xff1c1a19), 0, (float) stage.getY(), Colour (0xff0c0b0b), 0, (float) stage.getBottom(), false)); g.fillRect (getLocalBounds().withTop (stage.getY()));
    if (shown < 0) return;
    if (reverbs::hasOutput (shown)) { g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom())); g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) kW); }
    if (reverbs::hasSprings (shown)) { paintCard (g, cSprings, "SPRINGS", true, false); paintCard (g, cKick, "HIT THE SPRINGS", true, false); }
    if (reverbs::hasTail (shown)) paintCard (g, cTail, "THE TAIL", true, false);
    if (reverbs::hasChip (shown)) 
    {
        paintCard (g, cChip, "THE CHIP", true, false); paintCard (g, cBack, "FILTERS + COMPRESSOR", true, false); g.setColour (ui::text.withAlpha (0.7f)); drawTracked (g, "GR", reduceRect.toFloat().withTop ((float) reduceRect.getY() - 18.0f).withHeight (14.0f).expanded (10.0f, 0), ui::Fonts::get().interBold (10.0f), 0.1f, Justification::centred);
        const float h = (float) reduceRect.getHeight() / 10.0f; for (int i = 0; i < 10; ++i) { g.setColour (reduced > 1.5f * (float) i + 0.5f ? (i < 6 ? ui::accent : Colour (0xffe8873a)) : Colour (0xff2b2c30)); g.fillRoundedRectangle (reduceRect.toFloat().withHeight (h - 2.0f).translated (0, h * (float) i), 1.0f); }      // a light every 1.5 dB, downwards
    }
    if (reverbs::hasModule (shown)) paintCard (g, cTail, "THE MODULE", true, false);
    if (reverbs::hasFog (shown)) paintCard (g, cTail, "THE CHIPS", true, false);
    if (reverbs::hasPlate (shown)) paintCard (g, cTail, "THE PLATE", true, false);
    if (reverbs::hasBuckets (shown)) paintCard (g, cTail, "THE BUCKETS", true, false);
    if (reverbs::hasTiles (shown)) paintCard (g, cTail, "THE WALLS AND THE WATER", true, false);
    if (reverbs::hasOutput (shown)) { paintCard (g, cDry, "DRY", true, false); paintCard (g, cOut, "STEREO", true, false); }
}

void ReverbSuiteView::placeSprings()      // SEND and KICK are lent to the plate
{
    auto a = cSprings.reduced (10, 0).withTrimmedTop (32); sendToggle.setBounds (a.removeFromRight (82).withSizeKeepingCentre (82, 28));
    auto k = cKick.reduced (14, 0).withTrimmedTop (32); kickAmt.setBounds (k.removeFromRight (78).withHeight (88)); springs.setBounds (k.withTrimmedRight (10).withHeight (84));
}
void ReverbSuiteView::resized()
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
    title.setBounds (18, row.getY(), 170, row.getHeight()); machineBar.setBounds (row.withSizeKeepingCentre (440, 40)); powerToggle.setBounds (kW - 20 - 92, row.getY() + 16, 92, 24);

    // ---- strip: SPRINGS | HIT THE SPRINGS | DRY | STEREO | ADVANCED tab, the drawer under it
    auto s = Rectangle<int> (0, stage.getBottom(), kW, kStripH).reduced (14, 10); advButton.setBounds (s.removeFromRight (40)); s.removeFromRight (10);
    cOut = s.removeFromRight (304); s.removeFromRight (10); cDry = s.removeFromRight (214); s.removeFromRight (10); cTail = s; cSprings = s.removeFromLeft (342); s.removeFromLeft (10); cKick = s;
    cBack = cTail; cChip = cBack.removeFromLeft (374); cBack.removeFromLeft (10); reduceRect = cBack.withTrimmedLeft (cBack.getWidth() - 44).withWidth (16).withTrimmedTop (48).withHeight (70);
    holdToggle.setBounds (cChip.withTrimmedLeft (cChip.getWidth() - 108).withTrimmedTop (32).withHeight (92).withSizeKeepingCentre (86, 28));
    placeSprings();
    dry.setBounds (cDry.reduced (12, 0).withTrimmedTop (58).withHeight (30));
    auto o = cOut.reduced (12, 0).withTrimmedTop (32); width.setBounds (o.removeFromRight (78).withHeight (88)); outMode.setBounds (o.withTrimmedRight (12).withTrimmedTop (26).withHeight (30));
    pages.setBounds (Rectangle<int> (560, 36).withCentre ({ kW / 2, stage.getY() + RoomFace::kH + (kStageH + kStripH - RoomFace::kH) / 2 }));
    advPanel.setBounds (getLocalBounds().withTop (kClosedH));
}
