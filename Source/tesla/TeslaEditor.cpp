#include "TeslaEditor.h"

using namespace juce;

namespace
{
    constexpr int kW = 1320, kStageH = 500, kClosedH = 86 + kStageH + 164, kOpenH = kClosedH + 438;
    const Colour plasmaCol (0xffb58cff);
    const Colour plasmaCore (0xfff1e9ff);
    const Colour copper (0xffc8743c);
    const Colour alu (0xffb9bcc0);
    const Colour ink (0xff17181a);

    // a lightning bolt from a to roughly b: midpoint displacement, plus a few forks
    void bolt (Path& p, Point<float> a, Point<float> b, float rough, int depth, Random& r)
    {
        if (depth == 0) { p.lineTo (b); return; }
        auto mid = (a + b) * 0.5f;
        const auto d = b - a;
        const float L = jmax (0.001f, d.getDistanceFromOrigin());
        const Point<float> nrm (-d.y / L, d.x / L);
        mid += nrm * (rough * (r.nextFloat() - 0.5f));
        bolt (p, a, mid, rough * 0.55f, depth - 1, r);
        bolt (p, mid, b, rough * 0.55f, depth - 1, r);
    }
}

TeslaEditor::TeslaEditor (TeslaProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      modeSel (p.apvts, "mode", { "INTERRUPTOR", "PLASMA", "CHISPERO" }),
      mainsSel (p.apvts, "mains", { "50 Hz", "60 Hz" }),
      power (p.apvts, "power", "POWER", Colour (0xff1b1c1f)),
      onTime (p.apvts, "ontime", "ON TIME", Colour (0xff1b1c1f)),
      bps (p.apvts, "bpsmax", "BPS MAX", Colour (0xff1b1c1f)),
      track (p.apvts, "track", "TRACK", Colour (0xff1b1c1f)),
      dyn (p.apvts, "dyn", "DYN", Colour (0xff1b1c1f)),
      arc (p.apvts, "arc", "ARC", Colour (0xff1b1c1f)),
      bias (p.apvts, "bias", "BIAS", Colour (0xff1b1c1f)),
      gap (p.apvts, "gap", "GAP", Colour (0xff1b1c1f)),
      distance (p.apvts, "distance", "DISTANCE", Colour (0xff1b1c1f)),
      mix (p.apvts, "mix", "MIX", Colour (0xff1b1c1f)),
      cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabmodel", { "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    cabToggle.setTooltip ("Un altavoz de guitarra delante de la bobina (o un IR). Apagado = la chispa tal cual, el aire");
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) TeslaProcessor::cabIR));
                repaint();
            });
    };

    onTime.setScaleLabels ({ "20", "", "120", "", "400" });
    bps.setScaleLabels ({ "100", "", "600", "", "2k" });
    mix.setScaleLabels ({ "DRY", "", "", "", "WET" });
    for (auto* k : { &power, &onTime, &bps, &track, &dyn, &arc, &bias, &gap, &distance, &mix })
    {
        k->setGeometry (70, 44.0f, 11.0f, 14.0f);
        k->setInk (ink.withAlpha (0.85f), ink);
    }
    power.slider.setTooltip ("Tension del bus / del transformador: tamano y fuerza de la chispa");
    onTime.slider.setTooltip ("ON TIME: lo que dura cada rafaga (el monoestable 555). Mas largo = chispa mas larga y gorda");
    bps.slider.setTooltip ("Maximo de rafagas por segundo que aguanta el puente. Las notas por encima se saltan pulsos y bajan");
    track.slider.setTooltip ("Filtro de entrada del interruptor. 0 = cada armonico dispara (caos); 10 = sigue solo la fundamental");
    dyn.slider.setTooltip ("El ON TIME sigue a la fuerza con la que tocas");
    arc.slider.setTooltip ("Ramificaciones, chisporroteo e irregularidad de la chispa");
    bias.slider.setTooltip ("PLASMA: potencia en reposo del arco. Bajo = se apaga y vuelve a prender en los valles");
    gap.slider.setTooltip ("CHISPERO: separacion del chispero. Mas ancho = menos disparos y mas fuertes");
    distance.slider.setTooltip ("Distancia entre la bobina y el micro");
    mix.slider.setTooltip ("Mezcla con la guitarra limpia");

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &modeSel, &mainsSel, &power, &onTime, &bps, &track, &dyn, &arc, &bias, &gap, &distance, &mix,
             &roomMix, &roomSize, &roomToggle, &cabToggle, &cabType, &irButton })
        addAndMakeVisible (c);
    advButton.onClick = [this] { setAdvanced (! advOpen); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);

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
    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    tuner.attach (*this);
    sparkLv = 0.85f;   // first frame shows the coil firing
    timerCallback();
    sparkLv = 0.85f;
    startTimerHz (30);
}

TeslaEditor::~TeslaEditor() { setLookAndFeel (nullptr); }

void TeslaEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH);
}

void TeslaEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void TeslaEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    sparkLv = jmax (jmin (1.0f, proc.spark.load()), sparkLv * 0.6f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (coilArea);
    repaint (ledRect.expanded (12));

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

    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &roomMix, (Component*) &roomSize }) c->setAlpha (roomToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &cabType, (Component*) &irButton }) c->setAlpha (cabToggle.getToggleState() ? 1.0f : 0.45f);
    const int md = mode();
    if (md != lastMode)
    {
        lastMode = md;
        const float off = 0.3f;
        for (auto* k : { &onTime, &bps, &track, &dyn }) k->setAlpha (md == 0 ? 1.0f : off);
        bias.setAlpha (md == 1 ? 1.0f : off);
        gap.setAlpha (md == 2 ? 1.0f : off);
        mainsSel.setAlpha (md == 2 ? 1.0f : off);
        repaint();
    }
}

void TeslaEditor::paintCoil (Graphics& g)
{
    auto a = coilArea.toFloat();
    // night backdrop with a faint purple haze that breathes with the sparks
    g.setGradientFill (ColourGradient (Colour (0xff0b0b12), a.getCentreX(), a.getY() + 120.0f, Colour (0xff050507), a.getX(), a.getBottom(), true));
    g.fillRect (a);
    const float s = sparkLv;
    g.setGradientFill (ColourGradient (plasmaCol.withAlpha (0.18f * s), a.getCentreX(), a.getY() + 110.0f,
                                       Colours::transparentBlack, a.getCentreX() + 220.0f, a.getY() + 110.0f, true));
    g.fillRect (a);

    const float cx = a.getCentreX();
    const float baseY = a.getBottom() - 30.0f;
    // base box
    auto base = Rectangle<float> (150.0f, 46.0f).withCentre ({ cx, baseY - 23.0f });
    g.setGradientFill (ColourGradient (Colour (0xff2a2b2f), base.getX(), base.getY(), Colour (0xff111214), base.getX(), base.getBottom(), false));
    g.fillRoundedRectangle (base, 4.0f);
    // primary: a few fat copper turns
    for (int i = 0; i < 4; ++i)
    {
        auto e = Rectangle<float> (130.0f - i * 4.0f, 16.0f).withCentre ({ cx, base.getY() - 8.0f - i * 9.0f });
        g.setColour (copper.darker (0.3f)); g.drawEllipse (e, 4.0f);
        g.setColour (copper.brighter (0.2f).withAlpha (0.6f)); g.drawEllipse (e.translated (0, -1.0f), 1.2f);
    }
    // secondary: a tall wound tube
    auto sec = Rectangle<float> (46.0f, 230.0f).withCentre ({ cx, base.getY() - 125.0f });
    g.setGradientFill (ColourGradient (copper.brighter (0.4f), sec.getX(), 0, copper.darker (0.6f), sec.getRight(), 0, false));
    g.fillRect (sec);
    g.setColour (Colours::black.withAlpha (0.25f));
    for (float y = sec.getY(); y < sec.getBottom(); y += 2.0f) g.drawHorizontalLine ((int) y, sec.getX(), sec.getRight());
    // toroid
    auto tor = Rectangle<float> (170.0f, 46.0f).withCentre ({ cx, sec.getY() - 10.0f });
    g.setGradientFill (ColourGradient (Colour (0xffeef0f2), tor.getX(), tor.getY(), Colour (0xff55585e), tor.getX(), tor.getBottom(), false));
    g.fillEllipse (tor);
    g.setColour (Colours::white.withAlpha (0.35f)); g.drawEllipse (tor.reduced (6.0f, 4.0f).translated (0, -4.0f), 1.5f);

    // arcs: count and reach follow the spark activity; CHISPERO arcs are fewer and thicker
    g.saveState();
    g.reduceClipRegion (coilArea);
    if (s > 0.02f)
    {
        const int md = mode();
        const int n = md == 2 ? 1 + (int) (s * 3.0f) : 2 + (int) (s * 7.0f);
        const float reach = 60.0f + 190.0f * s;
        for (int i = 0; i < n; ++i)
        {
            const bool left = rng.nextBool();
            const float ang = (left ? MathConstants<float>::pi : 0.0f) + (rng.nextFloat() - 0.5f) * 1.6f;
            const Point<float> st (cx + (left ? -1.0f : 1.0f) * tor.getWidth() * 0.45f, tor.getCentreY());
            const float len = reach * (0.5f + 0.5f * rng.nextFloat());
            const Point<float> en (st.x + std::cos (ang) * len, st.y + std::sin (ang) * len * 0.8f);
            Path p; p.startNewSubPath (st);
            bolt (p, st, en, len * 0.45f, 6, rng);
            const float w = md == 2 ? 3.2f : 1.8f;
            g.setColour (plasmaCol.withAlpha (0.25f)); g.strokePath (p, PathStrokeType (w * 5.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (plasmaCol.withAlpha (0.6f));  g.strokePath (p, PathStrokeType (w * 2.0f));
            g.setColour (plasmaCore);                   g.strokePath (p, PathStrokeType (w * 0.6f));
        }
    }
    g.restoreState();
}

void TeslaEditor::paintPanel (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto pf = panel.toFloat();
    // brushed aluminium front panel of the interrupter box
    g.setGradientFill (ColourGradient (alu.brighter (0.15f), pf.getX(), pf.getY(), alu.darker (0.25f), pf.getX(), pf.getBottom(), false));
    g.fillRoundedRectangle (pf, 6.0f);
    Random r (11);
    for (int i = 0; i < 900; ++i)
    {
        g.setColour ((r.nextBool() ? Colours::white : Colours::black).withAlpha (0.04f));
        const float y = pf.getY() + r.nextFloat() * pf.getHeight();
        g.drawHorizontalLine ((int) y, pf.getX() + 4.0f, pf.getRight() - 4.0f);
    }
    g.setColour (Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (pf, 6.0f, 1.2f);
    for (auto c : { pf.getTopLeft().translated (14, 14), pf.getTopRight().translated (-14, 14),
                    pf.getBottomLeft().translated (14, -14), pf.getBottomRight().translated (-14, -14) })
    {
        g.setColour (Colour (0xff6c6f74)); g.fillEllipse (Rectangle<float> (9.0f, 9.0f).withCentre (c));
        g.setColour (Colour (0xff2c2d30)); g.drawLine (c.x - 3, c.y, c.x + 3, c.y, 1.2f);
    }
    g.setColour (ink);
    drawTracked (g, "T3SL4", Rectangle<float> (pf.getX() + 34.0f, pf.getY() + 20.0f, 300.0f, 40.0f), F.wide (30.0f), 0.12f, Justification::centredLeft);
    g.setColour (ink.withAlpha (0.7f));
    drawTracked (g, "MUSICAL TESLA INTERRUPTER", Rectangle<float> (pf.getX() + 36.0f, pf.getY() + 58.0f, 320.0f, 14.0f), F.narrow (11.0f), 0.25f, Justification::centredLeft);
    // lines splitting the sections
    g.setColour (ink.withAlpha (0.35f));
    g.drawHorizontalLine (modeRect.getBottom() + 12, pf.getX() + 26.0f, pf.getRight() - 26.0f);
    g.drawHorizontalLine (power.getBottom() + 4, pf.getX() + 26.0f, pf.getRight() - 26.0f);

    // dark recessed plates behind the selectors
    for (auto* c : { (Component*) &modeSel, (Component*) &mainsSel })
    {
        auto b = c->getBounds().toFloat().expanded (5.0f);
        g.setColour (Colour (0xff1a1b1e)); g.fillRoundedRectangle (b, 6.0f);
        g.setColour (Colours::white.withAlpha (0.35f)); g.drawRoundedRectangle (b.translated (0, 1.0f), 6.0f, 1.0f);
    }
    g.setColour (ink.withAlpha (0.8f));
    drawTracked (g, "BOBINA", modeSel.getBounds().toFloat().translated (-110.0f, 0).withWidth (100.0f), F.narrow (13.0f), 0.25f, Justification::centredRight);
    drawTracked (g, "RED", mainsSel.getBounds().toFloat().translated (0, -26.0f).withHeight (18.0f), F.narrow (12.0f), 0.25f, Justification::centred);

    // fibre-optic TX LED: flickers with the bursts
    auto led = ledRect.toFloat();
    const Colour lc (0xffff3a24);
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillEllipse (led.expanded (2.5f));
    g.setColour (lc.withAlpha (0.35f * sparkLv)); g.fillEllipse (led.expanded (8.0f * sparkLv));
    g.setColour (lc.withMultipliedBrightness (0.3f + 0.7f * sparkLv)); g.fillEllipse (led);
    g.setColour (ink.withAlpha (0.8f)); g.setFont (F.narrow (10.0f));
    g.drawText ("FIBRE TX", led.withSizeKeepingCentre (70.0f, 12.0f).translated (0, 16.0f), Justification::centred);
}

void TeslaEditor::paint (Graphics& g)
{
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

    g.setGradientFill (ColourGradient (Colour (0xff1d1e21), 0, (float) stage.getY(), Colour (0xff0e0f11), 0, (float) stage.getBottom(), false));
    g.fillRect (stage);
    paintCoil (g);
    paintPanel (g);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    {
        const String ir = proc.getIrName();
        g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
        g.setFont (ui::Fonts::get().interMed (12.0f));
        g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
    }
    paintCard (g, cInfo, "BOBINA", true, false);
    auto& F = ui::Fonts::get();
    static const char* info[] {
        "INTERRUPTOR - DRSSTC con interruptor musical: el 555 dispara una rafaga de ON TIME por cada ciclo de la nota.",
        "PLASMA - la chispa como altavoz: la potencia del arco sigue la onda alrededor de BIAS.",
        "CHISPERO - Tesla clasica (NST 3 kV, C1 6 nF, chispero): dispara con la red; la guitarra solo abre el variac." };
    g.setColour (ui::textDim); g.setFont (F.interMed (13.0f));
    g.drawFittedText (info[mode()], cInfo.reduced (16, 10).withTrimmedTop (28), Justification::topLeft, 3);
}

void TeslaEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (kStageH);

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
    t.removeFromRight (26);
    {
        auto tcol = t.withSizeKeepingCentre (jmin (300, t.getWidth()), 60);
        auto pa = tcol.removeFromTop (32);
        tuner.mini.setBounds (tcol.removeFromBottom (22));
        tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (jmax (stage.getHeight(), 340)));
        prevBtn.setBounds (pa.removeFromLeft (32));
        nextBtn.setBounds (pa.removeFromRight (32));
        presetBox.setBounds (pa.reduced (4, 0));
    }

    // ---- stage: the coil (left), the interrupter panel (right)
    auto st = stage;
    coilArea = st.removeFromLeft (470);
    panel = st.reduced (24, 22);
    auto pr = panel.reduced (30, 20);
    pr.removeFromTop (64);
    modeRect = pr.removeFromTop (36);
    modeSel.setBounds (modeRect.withTrimmedLeft (340).withTrimmedRight (110));
    ledRect = Rectangle<int> (10, 10).withCentre ({ modeRect.getRight() - 40, modeRect.getY() - 30 });
    pr.removeFromTop (24);
    const int kw = 104, kh = 140;
    auto row1 = pr.removeFromTop (kh);
    layoutRow (row1, { &power, &onTime, &bps, &track, &dyn, &arc }, kw, kh);
    pr.removeFromTop (14);
    auto row2 = pr.removeFromTop (kh);
    auto mainsArea = row2.removeFromRight (150);
    layoutRow (row2, { &bias, &gap, &distance, &mix }, kw, kh);
    mainsSel.setBounds (mainsArea.withSizeKeepingCentre (130, 30));

    // ---- strip: what the mode is | ROOM | ADVANCED tab
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kClosedH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (kClosedH);
    advPanel.setBounds (drawer);
    cRoom = s.removeFromRight (230); s.removeFromRight (10);
    cCab = s.removeFromRight (440); s.removeFromRight (10);
    cInfo = s;
    {
        auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
        cb.removeFromTop (12);
        cabType.setBounds (cb.removeFromTop (30));
        cb.removeFromTop (14);
        auto irRow = cb.removeFromTop (26);
        irButton.setBounds (irRow.removeFromLeft (84));
        irNameRect = irRow.withTrimmedLeft (8);
    }
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, 100);
}
