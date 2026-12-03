#include "B400Editor.h"

using namespace juce;

namespace
{
    const Colour capBlack  (0xff2a2b2e);
    const Colour capChrome (0xffd2d5d9);
    const Colour capBlue   (0xff62acea);
    constexpr const char* kBandIds[6] = { "eq100", "eq300", "eq600", "eq1k2", "eq2k5", "eq5k" };
    constexpr const char* kBandLabels[6] = { "100", "300", "600", "1.2K", "2.5K", "5K" };

    void drawJack (Graphics& g, Rectangle<float> j, bool lit)
    {
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillEllipse (j.translated (0, 2.5f));
        g.setGradientFill (ColourGradient (Colour (0xffeceef0), j.getX(), j.getY(), Colour (0xff6d7075), j.getRight(), j.getBottom(), false));
        g.fillEllipse (j);
        g.setColour (Colour (0xff8b8f94)); g.drawEllipse (j.reduced (j.getWidth() * 0.13f), 1.5f);
        g.setColour (Colour (0xff030303)); g.fillEllipse (j.reduced (j.getWidth() * 0.27f));
        if (lit)
        {
            g.setColour (ui::accent.withAlpha (0.35f)); g.drawEllipse (j.expanded (4.0f), 3.0f);
            g.setColour (ui::accent); g.drawEllipse (j.expanded (2.5f), 1.5f);
        }
    }

    // ┌──── TITLE ────┐ bracket over a group of knobs
    void drawBracket (Graphics& g, Rectangle<float> r, const String& t, float fontSize)
    {
        auto f = ui::Fonts::get().narrow (fontSize).withExtraKerningFactor (0.04f);
        const float tw = GlyphArrangement::getStringWidth (f, t) + 14.0f, y = r.getCentreY() + 1.0f;
        g.setColour (Colour (0xffe6e6e6));
        Path p;
        p.startNewSubPath (r.getX(), y + 6.0f); p.lineTo (r.getX(), y); p.lineTo (r.getCentreX() - tw * 0.5f, y);
        p.startNewSubPath (r.getCentreX() + tw * 0.5f, y); p.lineTo (r.getRight(), y); p.lineTo (r.getRight(), y + 6.0f);
        g.strokePath (p, PathStrokeType (1.4f));
        g.setFont (f);
        g.drawText (t, r.withSizeKeepingCentre (tw, 20.0f).translated (0, -1), Justification::centred, false);
    }
}

// ============================================================ jacks
B400Jacks::B400Jacks (AudioProcessorValueTreeState& s)
    : att (*s.getParameter ("injack"), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
Rectangle<float> B400Jacks::jack (int i) const
{
    return Rectangle<float> (34.0f, 34.0f).withCentre ({ getWidth() * 0.5f, i == 0 ? getHeight() * 0.30f : getHeight() * 0.70f });
}
void B400Jacks::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto box = getLocalBounds().toFloat().reduced (8.0f, 4.0f);
    g.setColour (Colour (0xffbfc2c6)); g.drawRoundedRectangle (box, 3.0f, 1.0f);
    g.setColour (ui::text);
    drawTracked (g, "INPUTS", Rectangle<float> (0, 14.0f, (float) getWidth(), 16.0f), F.narrow (14.0f), 0.06f, Justification::centred);
    drawTracked (g, "HIGH", Rectangle<float> (0, jack (0).getBottom() + 6.0f, (float) getWidth(), 14.0f), F.narrow (12.0f), 0.04f, Justification::centred);
    drawTracked (g, "LOW", Rectangle<float> (0, jack (1).getBottom() + 6.0f, (float) getWidth(), 14.0f), F.narrow (12.0f), 0.04f, Justification::centred);
    for (int i = 0; i < 2; ++i) drawJack (g, jack (i), i == selected);
}
void B400Jacks::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 2; ++i)
        if (jack (i).expanded (10.0f).contains (e.position) && i != selected)
            att.setValueAsCompleteGesture ((float) i);
}

// ============================================================ editor
B400Editor::B400Editor (B400Processor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      jacks (p.apvts),
      vol1 (p.apvts, "vol1", "VOLUME", capChrome), harm (p.apvts, "harm", "HARMONICS", capBlack),
      level (p.apvts, "level", "LEVEL", capBlack), slope (p.apvts, "slope", "SLOPE", capBlack),
      vol2 (p.apvts, "vol2", "VOLUME", capChrome), middle (p.apvts, "middle", "MIDDLE", capBlack),
      bass (p.apvts, "bass", "BASS", capBlack), treble (p.apvts, "treble", "TREBLE", capBlack),
      channel (p.apvts, "channel", { "1", "2", "1+2" }), cabType (p.apvts, "cabtype", { "1x15", "2x10", "4x10", "8x10" }),
      harmAtt (p.apvts, "harmon", harmToggle), cabAtt (p.apvts, "cabon", cabToggle)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    harmToggle.setButtonText ("HARMONICS");
    cabToggle.setButtonText ("CAB");

    for (int k = 0; k < 6; ++k)
        bands[(size_t) k] = std::make_unique<FaceKnob> (p.apvts, kBandIds[k], kBandLabels[k], capBlack);

    for (auto* k : { &vol1, &harm, &level, &slope, &vol2, &middle, &bass, &treble }) k->setGeometry (60, 39.0f, 11.5f, 14.0f);
    for (auto& k : bands) k->setGeometry (60, 39.0f, 11.5f, 14.0f);

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &jacks, &vol1, &harm, &level, &slope, &vol2, &middle, &bass, &treble, &channel, &cabType, &harmToggle, &cabToggle })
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

    setSize (1180, 436);
    startTimerHz (30);
}

B400Editor::~B400Editor() { setLookAndFeel (nullptr); }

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

    // dim the channel that is not in use
    const int ch = (int) proc.apvts.getRawParameterValue ("channel")->load();
    const float a1 = ch == 1 ? 0.4f : 1.0f, a2 = ch == 0 ? 0.4f : 1.0f;
    for (Component* c : std::initializer_list<Component*> { &vol1, &harm, &level, &slope }) c->setAlpha (a1);
    for (auto& k : bands) k->setAlpha (a1);
    for (Component* c : std::initializer_list<Component*> { &vol2, &middle, &bass, &treble }) c->setAlpha (a2);
    harm.setAlpha (harmToggle.getToggleState() ? a1 : 0.4f);
    level.setAlpha (harmToggle.getToggleState() ? a1 : 0.4f);
    cabType.setAlpha (cabToggle.getToggleState() ? 1.0f : 0.45f);
    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
}

void B400Editor::paintPanel (Graphics& g)
{
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    g.setColour (Colour (0xff080808)); g.fillRoundedRectangle (pf.expanded (4.0f), 9.0f);
    g.setColour (ui::silver); g.fillRoundedRectangle (pf.expanded (1.5f), 7.5f);
    g.setGradientFill (ColourGradient (Colour (0xff2c2d30), pf.getCentreX(), pf.getY(), Colour (0xff1d1e20), pf.getCentreX(), pf.getBottom(), false));
    g.fillRoundedRectangle (pf, 6.0f);

    auto& F = ui::Fonts::get();
    g.setColour (Colour (0xffbfc2c6));
    g.drawVerticalLine (secInputs.getRight(), pf.getY() + 4.0f, pf.getBottom() - 4.0f);
    g.drawHorizontalLine (row1.getBottom() + 4, (float) row1.getX() + 6.0f, pf.getRight() - 6.0f);
    g.drawVerticalLine (secSwitch.getX(), (float) row2.getY() + 6.0f, pf.getBottom() - 4.0f);
    g.drawVerticalLine (secBrand.getX(), (float) row2.getY() + 6.0f, pf.getBottom() - 4.0f);

    // channel tags
    auto tag = [&] (Rectangle<int> row, const String& t)
    {
        auto r = Rectangle<float> ((float) row.getX() + 10.0f, (float) row.getY() + 6.0f, 22.0f, (float) row.getHeight() - 14.0f);
        g.setColour (Colour (0xffe6e6e6)); g.fillRoundedRectangle (r, 3.0f);
        g.setColour (Colour (0xff1d1e20));
        g.setFont (F.anton (19.0f));
        g.drawText (t, r, Justification::centred, false);
    };
    tag (row1, "1");
    tag (row2, "2");

    drawBracket (g, brHarm.toFloat(), "HARMONICS", 15.0f);
    drawBracket (g, brEq.toFloat(), "EQUALIZATION", 15.0f);
    drawBracket (g, brCh2.toFloat(), "TONE", 15.0f);

    g.setColour (ui::text);
    drawTracked (g, "CHANNEL", chLabel.toFloat(), F.narrow (13.0f), 0.06f, Justification::centredLeft);
    drawTracked (g, "FOOTSWITCH", chLabel.toFloat().translated (0, 52.0f), F.narrow (13.0f), 0.06f, Justification::centredLeft);

    // brand
    auto br = secBrand.toFloat();
    auto led = ledRect.toFloat();
    g.setColour (Colour (0xffff3b26).withAlpha (0.35f)); g.fillEllipse (led.expanded (4.0f));
    g.setGradientFill (ColourGradient (Colour (0xffffb3a8), led.getX() + 2, led.getY() + 2, Colour (0xffd81e10), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.2f);
    paintBrand (g, br.withSizeKeepingCentre (br.getWidth(), 60.0f).translated (0, -14.0f), "B4SS 400", 50.0f);
    g.setColour (ui::text);
    drawTracked (g, "SERIES", br.withSizeKeepingCentre (br.getWidth(), 14.0f).translated (0, 26.0f), F.narrow (12.0f), 0.3f, Justification::centred);
}

void B400Editor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, 0, Colour (0xff141517), 0, (float) topBar.getBottom(), false));
    g.fillRect (topBar);
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth());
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
    stage = r;
    if (tolex.getWidth() != stage.getWidth() || tolex.getHeight() != stage.getHeight())
        tolex = makeTolex (stage.getWidth(), stage.getHeight());

    // ---- top bar (same as the other two)
    auto t = topBar.reduced (20, 8);
    logoSlot = t.removeFromLeft (150);
    t.removeFromLeft (24);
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
    t.removeFromRight (20);
    presetArea = t.withSizeKeepingCentre (360, 36);
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // ---- faceplate: INPUTS | channel 1 row / channel 2 row
    panel = stage.reduced (18, 16);
    auto pnl = panel;
    secInputs = pnl.removeFromLeft (96);
    jacks.setBounds (secInputs.reduced (2, 8));
    row1 = pnl.removeFromTop (pnl.getHeight() / 2 - 4);
    pnl.removeFromTop (8);
    row2 = pnl;

    constexpr int kKnobW = 96, kKnobH = 112;
    // row 1: VOLUME | HARMONICS (amount, LEVEL) | SLOPE | six bands
    {
        auto rr = row1.withTrimmedLeft (40);
        auto brackets = rr.removeFromTop (22);
        auto knobs = rr;
        auto place = [&] (Component& c, int w) { c.setBounds (knobs.removeFromLeft (w).withSizeKeepingCentre (w, kKnobH)); };
        place (vol1, kKnobW);
        const int hx = knobs.getX();
        place (harm, kKnobW); place (level, kKnobW);
        brHarm = Rectangle<int> (hx + 12, brackets.getY(), 2 * kKnobW - 24, 20);
        place (slope, kKnobW);
        knobs.removeFromLeft (8);
        const int ex = knobs.getX(), bw = knobs.getWidth() / 6;
        for (auto& k : bands) place (*k, bw);
        brEq = Rectangle<int> (ex + 10, brackets.getY(), 6 * bw - 20, 20);
    }
    // row 2: VOLUME MIDDLE BASS TREBLE | channel + footswitch + cab | brand
    {
        auto rr = row2.withTrimmedLeft (40);
        secBrand = rr.removeFromRight (250);
        secSwitch = rr.removeFromRight (300);
        auto brackets = rr.removeFromTop (22);
        auto knobs = rr;
        auto place = [&] (Component& c) { c.setBounds (knobs.removeFromLeft (kKnobW).withSizeKeepingCentre (kKnobW, kKnobH)); };
        place (vol2);
        const int tx = knobs.getX();
        place (middle); place (bass); place (treble);
        brCh2 = Rectangle<int> (tx + 12, brackets.getY(), 3 * kKnobW - 24, 20);

        auto sw = secSwitch.reduced (22, 18);
        chLabel = sw.withHeight (16);
        channel.setBounds (sw.getX() + 92, sw.getY() - 5, 156, 26);
        auto r2 = sw.withTrimmedTop (52);
        harmToggle.setBounds (r2.getX() + 92, r2.getY() - 6, 130, 24);
        auto r3 = sw.withTrimmedTop (100);
        cabToggle.setBounds (r3.getX(), r3.getY() - 4, 84, 24);
        cabType.setBounds (r3.getX() + 92, r3.getY() - 5, 164, 26);

        ledRect = Rectangle<int> (9, 9).withCentre ({ secBrand.getX() + 26, secBrand.getY() + 24 });
    }
}
