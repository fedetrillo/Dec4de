#include "B400Editor.h"
#include "B400Img.h"

using namespace juce;

namespace
{
    const Colour capChrome (0xffd2d5d9);
    const Colour frame (0xffb9bcc1);
    constexpr const char* kBandIds[6] = { "eq100", "eq300", "eq600", "eq1k2", "eq2k5", "eq5k" };
    constexpr const char* kBandLabels[6] = { "LO BASS", "HI BASS", "LO MID", "HI MID", "LO TREBLE", "HI TREBLE" };

    void drawLitRing (Graphics& g, Rectangle<float> j)
    {
        g.setColour (ui::accent.withAlpha (0.35f)); g.drawEllipse (j.expanded (3.5f), 3.0f);
        g.setColour (ui::accent); g.drawEllipse (j.expanded (2.0f), 1.5f);
    }
    Image img (const char* name)
    {
        int n = 0;
        if (auto* d = B400Img::getNamedResource (name, n)) return ImageCache::getFromMemory (d, n);
        return {};
    }
    Image filmStrip (const char* name)
    {
        int n = 0;
        if (auto* d = B400Img::getNamedResource (name, n)) return loadRoundFilmStrip (d, n);
        return {};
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
Rectangle<float> B400Strip::jack (int ch, int idx) const
{
    // same places as in b4ss_front.py: rows at 274 / 344 / 414 of the window, the box starts at 226
    const float cx = getWidth() * 0.5f;
    if (ch == 2) return Rectangle<float> (22.0f, 22.0f).withCentre ({ cx, 188.0f });
    return Rectangle<float> (22.0f, 22.0f).withCentre ({ cx + (idx == 0 ? -34.0f : 34.0f), ch == 0 ? 48.0f : 118.0f });
}
void B400Strip::paint (Graphics& g)
{
    for (int ch = 0; ch < 2; ++ch)
        if (channel == 2 || channel == ch) drawLitRing (g, jack (ch, jackSel));
    if (foot) drawLitRing (g, jack (2, 0));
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
    // rendered knobs (the scales and the labels are printed on the rendered panel)
    panelImg = img ("panel_jpg");
    {
        auto kVol = filmStrip ("knob_vol_jpg"), kDist = filmStrip ("knob_dist_jpg"), kBand = filmStrip ("knob_band_jpg");
        for (auto* k : { &vol1, &slope, &vol2, &treble, &middle, &bass }) k->setFilmStrip (kVol, 64);
        for (auto* k : { &level, &harm }) k->setFilmStrip (kDist, 64);
        for (auto& k : bands) k->setFilmStrip (kBand, 64);
    }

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
    tuner.attach (*this);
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
    // the faceplate is one Blender render (panel.expanded (4): edge, trims, boxes, printing, jacks, lamp); knobs are film strips
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    Graphics::ScopedSaveState ss (g);
    Path clip; clip.addRoundedRectangle (pf.expanded (4.0f), 9.0f);
    g.reduceClipRegion (clip);
    g.setOpacity (1.0f);
    g.drawImage (panelImg, pf.expanded (4.0f));
    paintBrand (g, Rectangle<float> (140.0f, 60.0f).withCentre ({ (float) boxBrand.getCentreX(), 176.0f }), "B4SS", 50.0f);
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
    // presets on top, the tuner strip under them
    auto tcol = t.withSizeKeepingCentre (jmin (320, t.getWidth()), 60);
    presetArea = tcol.removeFromTop (32);
    tuner.mini.setBounds (tcol.removeFromBottom (22));
    tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (jmax (stage.getHeight(), 340)));
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // ---- faceplate, laid out like the original: boxes on top; the bottom strip holds CAB and ADVANCED
    panel = stage.reduced (18, 14);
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
        b.removeFromTop (26);   // EQUALIZER plate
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
        b.removeFromTop (26);   // NORMAL plate
        auto rowB = b;
        vol2.setBounds (rowA.removeFromLeft (rowA.getWidth() / 2).withSizeKeepingCentre (118, 130));
        treble.setBounds (rowA.withSizeKeepingCentre (118, 130));
        middle.setBounds (rowB.removeFromLeft (rowB.getWidth() / 2).withSizeKeepingCentre (118, 130));
        bass.setBounds (rowB.withSizeKeepingCentre (118, 130));
    }
    // brand box: lamp, wordmark (rendered), then the input jacks
    strip.setBounds (boxBrand.withTrimmedTop (116));
    // bottom strip: CAB switch + cab selector on the left, ADVANCED under the brand box
    cabToggle.setBounds (stripArea.getX() + 12, stripArea.getCentreY() - 12, 84, 24);
    cabType.setBounds (stripArea.getX() + 104, stripArea.getCentreY() - 14, 230, 28);
    advButton.setBounds (boxBrand.getX(), stripArea.getCentreY() - 15, boxBrand.getWidth(), 30);
}
