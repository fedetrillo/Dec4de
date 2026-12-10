#include "B400Editor.h"

using namespace juce;

namespace
{
    const Colour capChrome (0xffd2d5d9);
    const Colour frame (0xffb9bcc1);
    constexpr const char* kBandIds[6] = { "eq100", "eq300", "eq600", "eq1k2", "eq2k5", "eq5k" };
    constexpr const char* kBandLabels[6] = { "LO BASS", "HI BASS", "LO MID", "HI MID", "LO TREBLE", "HI TREBLE" };

    void drawJack (Graphics& g, Rectangle<float> j, bool lit)
    {
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillEllipse (j.translated (0, 2.0f));
        g.setGradientFill (ColourGradient (Colour (0xffeceef0), j.getX(), j.getY(), Colour (0xff6d7075), j.getRight(), j.getBottom(), false));
        g.fillEllipse (j);
        g.setColour (Colour (0xff8b8f94)); g.drawEllipse (j.reduced (j.getWidth() * 0.13f), 1.2f);
        g.setColour (Colour (0xff030303)); g.fillEllipse (j.reduced (j.getWidth() * 0.28f));
        if (lit)
        {
            g.setColour (ui::accent.withAlpha (0.35f)); g.drawEllipse (j.expanded (3.5f), 3.0f);
            g.setColour (ui::accent); g.drawEllipse (j.expanded (2.0f), 1.5f);
        }
    }

    void drawBox (Graphics& g, Rectangle<int> r)
    {
        auto f = r.toFloat();
        g.setColour (Colour (0xff141517)); g.fillRoundedRectangle (f, 4.0f);
        g.setColour (frame); g.drawRoundedRectangle (f.reduced (0.75f), 4.0f, 1.5f);
    }

    void plate (Graphics& g, Rectangle<int> r, const String& t, float size)
    {
        auto f = r.toFloat();
        g.setColour (frame); g.drawRoundedRectangle (f.reduced (0.75f), 3.0f, 1.2f);
        g.setColour (Colour (0xfff2f2f2));
        drawTracked (g, t, f, ui::Fonts::get().narrow (size), 0.12f, Justification::centred);
    }
}

// ============================================================ strip
B400Strip::B400Strip (AudioProcessorValueTreeState& s)
    : chAtt (*s.getParameter ("channel"), [this] (float v) { channel = roundToInt (v); repaint(); }, nullptr),
      jackAtt (*s.getParameter ("injack"), [this] (float v) { jackSel = roundToInt (v); repaint(); }, nullptr),
      footAtt (*s.getParameter ("harmon"), [this] (float v) { foot = v > 0.5f; repaint(); }, nullptr)
{
    chAtt.sendInitialUpdate(); jackAtt.sendInitialUpdate(); footAtt.sendInitialUpdate();
    setTooltip ("Click a jack to plug in (1 = high, 2 = low). Shift-click the other channel to use both. FOOTSWITCH engages the harmonics.");
}
void B400Strip::setColumns (int a, int b, int c, int d, int e, int f, int g, int h)
{
    int v[8] { a, b, c, d, e, f, g, h };
    std::copy (v, v + 8, cols);
    repaint();
}
Rectangle<float> B400Strip::jack (int ch, int idx) const
{
    const float cy = getHeight() * 0.5f;
    if (ch == 2) return Rectangle<float> (22.0f, 22.0f).withCentre ({ (float) (cols[6] + cols[7] - 40), cy });
    const int x = ch == 0 ? cols[0] : cols[4], w = ch == 0 ? cols[1] : cols[5];
    const float cx = (float) x + w * 0.5f + (idx == 0 ? -46.0f : 46.0f);
    return Rectangle<float> (22.0f, 22.0f).withCentre ({ cx, cy });
}
void B400Strip::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const float h = (float) getHeight();
    auto text = [&] (const String& t, float cx, float size, float track, bool bold = false)
    {
        g.setColour (Colour (0xffe9e9e9));
        drawTracked (g, t, Rectangle<float> (cx - 80.0f, 0, 160.0f, h), bold ? F.anton (size) : F.narrow (size), track, Justification::centred);
    };
    for (int ch = 0; ch < 2; ++ch)
    {
        const int x = ch == 0 ? cols[0] : cols[4], w = ch == 0 ? cols[1] : cols[5];
        const bool plugged = channel == 2 || channel == ch;
        text ("INPUTS", (float) x + w * 0.5f, 11.0f, 0.12f);
        for (int i = 0; i < 2; ++i)
        {
            auto j = jack (ch, i);
            drawJack (g, j, plugged && jackSel == i);
            g.setColour (Colour (0xffe9e9e9));
            g.setFont (F.narrow (15.0f));
            g.drawText (i == 0 ? "1" : "2", j.translated (i == 0 ? -24.0f : 24.0f, 0).withSizeKeepingCentre (14.0f, 18.0f), Justification::centred, false);
        }
    }
    text ("400 SERIES", (float) cols[2] + cols[3] * 0.5f, 19.0f, 0.18f, true);
    text ("FOOTSWITCH", (float) cols[6] + (cols[7] - 60) * 0.5f, 11.0f, 0.12f);
    drawJack (g, jack (2, 0), foot);
}
void B400Strip::mouseDown (const MouseEvent& e)
{
    if (jack (2, 0).expanded (8.0f).contains (e.position)) { footAtt.setValueAsCompleteGesture (foot ? 0.0f : 1.0f); return; }
    for (int ch = 0; ch < 2; ++ch)
        for (int i = 0; i < 2; ++i)
            if (jack (ch, i).expanded (8.0f).contains (e.position))
            {
                int next = ch;
                if (e.mods.isShiftDown() && channel != ch && channel != 2) next = 2;    // add the other channel
                else if (e.mods.isShiftDown() && channel == 2) next = 1 - ch;           // unplug this one
                if (next != channel) chAtt.setValueAsCompleteGesture ((float) next);
                if (i != jackSel) jackAtt.setValueAsCompleteGesture ((float) i);
                return;
            }
}

// ============================================================ editor
B400Editor::B400Editor (B400Processor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      vol1 (p.apvts, "vol1", "VOLUME", capChrome), slope (p.apvts, "slope", "SLOPE", capChrome),
      level (p.apvts, "level", "LEVELS", capChrome), harm (p.apvts, "harm", "HARMONICS", capChrome),
      vol2 (p.apvts, "vol2", "VOLUME", capChrome), treble (p.apvts, "treble", "TREBLE", capChrome),
      middle (p.apvts, "middle", "MIDDLE", capChrome), bass (p.apvts, "bass", "BASS", capChrome),
      cabType (p.apvts, "cabtype", { "1x15", "2x10", "4x10", "8x10" }),
      cabAtt (p.apvts, "cabon", cabToggle), strip (p.apvts),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuits) while playing. Exports always render in HQ. Off = about half the CPU.");
    addAndMakeVisible (hqToggle);
    cabToggle.setButtonText ("CAB");

    for (int k = 0; k < 6; ++k)
    {
        bands[(size_t) k] = std::make_unique<FaceKnob> (p.apvts, kBandIds[k], kBandLabels[k], capChrome);
        bands[(size_t) k]->setGeometry (64, 40.0f, 11.0f, 12.5f);
        bands[(size_t) k]->setVintage (true);
        bands[(size_t) k]->setScaleLabels ({ "-12", "", "", "0", "", "", "+12" });
        bands[(size_t) k]->setLabelOnTop (true);
    }
    for (auto* k : { &vol1, &slope, &vol2, &treble, &middle, &bass }) k->setGeometry (70, 44.0f, 11.5f, 14.0f);
    for (auto* k : { &level, &harm }) k->setGeometry (76, 46.0f, 12.0f, 15.0f);
    for (auto* k : { &vol1, &slope, &vol2, &treble, &middle, &bass, &level, &harm }) k->setVintage (true);

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &vol1, &slope, &level, &harm, &vol2, &treble, &middle, &bass, &cabType, &cabToggle, &strip })
        addAndMakeVisible (c);
    for (auto& k : bands) addAndMakeVisible (*k);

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
    startTimerHz (30);
}

B400Editor::~B400Editor() { setLookAndFeel (nullptr); }

void B400Editor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kBaseW, open ? kBaseH + kDrawerH : kBaseH);
}

void B400Editor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void B400Editor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));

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

    // the channel with nothing plugged in is dimmed
    const int ch = (int) proc.apvts.getRawParameterValue ("channel")->load();
    const bool foot = proc.apvts.getRawParameterValue ("harmon")->load() > 0.5f;
    const float a1 = ch == 1 ? 0.4f : 1.0f, a2 = ch == 0 ? 0.4f : 1.0f;
    for (Component* c : std::initializer_list<Component*> { &vol1, &slope }) c->setAlpha (a1);
    for (auto& k : bands) k->setAlpha (a1);
    for (Component* c : std::initializer_list<Component*> { &level, &harm }) c->setAlpha (foot ? a1 : 0.4f);
    for (Component* c : std::initializer_list<Component*> { &vol2, &treble, &middle, &bass }) c->setAlpha (a2);
    cabType.setAlpha (cabToggle.getToggleState() ? 1.0f : 0.45f);
    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
}

void B400Editor::paintPanel (Graphics& g)
{
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    g.setColour (Colour (0xff080808)); g.fillRoundedRectangle (pf.expanded (4.0f), 9.0f);
    g.setColour (ui::silver); g.fillRoundedRectangle (pf.expanded (1.5f), 7.5f);
    g.setColour (Colour (0xff1b1c1e)); g.fillRoundedRectangle (pf, 6.0f);

    for (auto r : { boxLeft, boxDist, boxEq, boxNorm, boxBrand }) drawBox (g, r);
    // silver rail above the inputs strip
    g.setColour (frame);
    g.fillRect (Rectangle<float> (pf.getX() + 8.0f, (float) strip.getY() - 5.0f, pf.getWidth() - 16.0f, 2.0f));

    auto& F = ui::Fonts::get();
    plate (g, boxDist.reduced (16, 10).removeFromTop (30), "DISTORTION", 19.0f);
    plate (g, eqTitle, "EQUALIZER", 17.0f);
    plate (g, normTitle, "NORMAL", 17.0f);

    // brand box
    auto led = ledRect.toFloat();
    g.setColour (Colour (0xffff3b26).withAlpha (0.35f)); g.fillEllipse (led.expanded (4.0f));
    g.setGradientFill (ColourGradient (Colour (0xffffb3a8), led.getX() + 2, led.getY() + 2, Colour (0xffd81e10), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.2f);
    paintBrand (g, wordRect.toFloat(), "B4SS", 50.0f);
    g.setColour (ui::text);
    drawTracked (g, "SOLID STATE BASS", wordRect.toFloat().translated (0, 52.0f).withHeight (14.0f), F.narrow (11.0f), 0.2f, Justification::centred);
}

void B400Editor::paint (Graphics& g)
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

    g.drawImageAt (tolex, stage.getX(), stage.getY());
    paintPanel (g);
}

void B400Editor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (kBaseH - 86);
    drawer = r;
    advPanel.setBounds (drawer);
    if (tolex.getWidth() != stage.getWidth() || tolex.getHeight() != stage.getHeight())
        tolex = makeTolex (stage.getWidth(), stage.getHeight());

    // ---- top bar (same as the other two)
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

    // ---- faceplate, laid out like the original: boxes on top, inputs strip below
    panel = stage.reduced (18, 14);
    // ADVANCED tab: right of the faceplate, level with the inputs strip and the cab
    advButton.setBounds (panel.removeFromRight (40).removeFromBottom (170));
    panel.removeFromRight (10);
    auto pnl = panel.reduced (10, 10);
    auto stripArea = pnl.removeFromBottom (40);
    pnl.removeFromBottom (10);
    constexpr int gap = 10;
    boxLeft  = pnl.removeFromLeft (128); pnl.removeFromLeft (gap);
    boxDist  = pnl.removeFromLeft (250); pnl.removeFromLeft (gap);
    boxEq    = pnl.removeFromLeft (338); pnl.removeFromLeft (gap);
    boxNorm  = pnl.removeFromLeft (232); pnl.removeFromLeft (gap);
    boxBrand = pnl;

    // VOLUME over SLOPE
    {
        auto b = boxLeft.reduced (8, 6);
        vol1.setBounds (b.removeFromTop (b.getHeight() / 2).withSizeKeepingCentre (118, 132));
        slope.setBounds (b.withSizeKeepingCentre (118, 132));
    }
    // DISTORTION: LEVELS, HARMONICS
    {
        auto b = boxDist.reduced (12, 10);
        b.removeFromTop (34);
        b.removeFromBottom (24);
        level.setBounds (b.removeFromLeft (b.getWidth() / 2).withSizeKeepingCentre (112, 132));
        harm.setBounds (b.withSizeKeepingCentre (112, 132));
    }
    // EQUALIZER: 3 x 2, title plate between the rows
    {
        auto b = boxEq.reduced (8, 4);
        auto rowA = b.removeFromTop ((b.getHeight() - 26) / 2);
        eqTitle = b.removeFromTop (26).withSizeKeepingCentre (150, 24);
        auto rowB = b;
        for (int k = 0; k < 6; ++k)
        {
            const auto& row = k < 3 ? rowA : rowB;
            const int cw = row.getWidth() / 3;
            bands[(size_t) k]->setBounds (Rectangle<int> (row.getX() + (k % 3) * cw, row.getY(), cw, row.getHeight())
                                              .withSizeKeepingCentre (114, 134));
        }
    }
    // NORMAL: VOLUME TREBLE / plate / MIDDLE BASS
    {
        auto b = boxNorm.reduced (8, 4);
        auto rowA = b.removeFromTop ((b.getHeight() - 26) / 2);
        normTitle = b.removeFromTop (26).withSizeKeepingCentre (150, 24);
        auto rowB = b;
        vol2.setBounds (rowA.removeFromLeft (rowA.getWidth() / 2).withSizeKeepingCentre (118, 130));
        treble.setBounds (rowA.withSizeKeepingCentre (118, 130));
        middle.setBounds (rowB.removeFromLeft (rowB.getWidth() / 2).withSizeKeepingCentre (118, 130));
        bass.setBounds (rowB.withSizeKeepingCentre (118, 130));
    }
    // brand box: LED, wordmark, cab
    {
        auto b = boxBrand.reduced (14, 12);
        ledRect = Rectangle<int> (10, 10).withCentre ({ b.getRight() - 8, b.getY() + 8 });
        wordRect = b.withHeight (70).translated (0, 26);
        auto cab = b.removeFromBottom (64);
        cabToggle.setBounds (cab.removeFromTop (26).withWidth (84));
        cab.removeFromTop (8);
        cabType.setBounds (cab.removeFromTop (28));
    }

    strip.setBounds (stripArea);
    const int ox = stripArea.getX();
    strip.setColumns (boxLeft.getX() - ox, boxDist.getRight() - boxLeft.getX(),
                      boxEq.getX() - ox, boxEq.getWidth(),
                      boxNorm.getX() - ox, boxNorm.getWidth(),
                      boxBrand.getX() - ox, boxBrand.getWidth());
}
