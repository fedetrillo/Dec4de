#include "CenturyEditor.h"

using namespace juce;

namespace
{
    const Colour capBlack  (0xff2a2b2e);
    const Colour capChrome (0xffd2d5d9);
    const Colour capBlue   (0xff62acea);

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
}

// ============================================================ InputJacks
InputJacks::InputJacks (AudioProcessorValueTreeState& s)
    : att (*s.getParameter ("injack"), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
Rectangle<float> InputJacks::jack (int i) const
{
    const float cx = getWidth() * 0.5f;
    return Rectangle<float> (34.0f, 34.0f).withCentre ({ cx, i == 0 ? 52.0f : (float) getHeight() - 40.0f });
}
void InputJacks::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto box = getLocalBounds().toFloat().reduced (8.0f, 6.0f);
    g.setColour (Colour (0xffbfc2c6)); g.drawRoundedRectangle (box, 3.0f, 1.0f);
    g.setColour (ui::text);
    drawTracked (g, "HIGH GAIN", Rectangle<float> (0, 14.0f, (float) getWidth(), 14.0f), F.narrow (12.0f), 0.04f, Justification::centred);
    drawTracked (g, "INPUTS", Rectangle<float> (0, getHeight() * 0.5f - 8.0f, (float) getWidth(), 18.0f), F.narrow (15.0f), 0.06f, Justification::centred);
    drawTracked (g, "LOW GAIN", Rectangle<float> (0, (float) getHeight() - 22.0f, (float) getWidth(), 14.0f), F.narrow (12.0f), 0.04f, Justification::centred);
    for (int i = 0; i < 2; ++i) drawJack (g, jack (i), i == selected);
}
void InputJacks::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 2; ++i)
        if (jack (i).expanded (10.0f).contains (e.position) && i != selected)
            att.setValueAsCompleteGesture ((float) i);
}

// ============================================================ EqCurve
EqCurve::EqCurve (AudioProcessorValueTreeState& s)
    : low (s.getRawParameterValue ("low")), mid (s.getRawParameterValue ("paramid")),
      freq (s.getRawParameterValue ("freq")), high (s.getRawParameterValue ("high"))
{
    setInterceptsMouseClicks (false, false);
}
bool EqCurve::refresh()
{
    const float v[4] { low->load(), mid->load(), freq->load(), high->load() };
    bool changed = false;
    for (int i = 0; i < 4; ++i) if (v[i] != last[i]) { last[i] = v[i]; changed = true; }
    if (changed) repaint();
    return changed;
}
void EqCurve::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto r = getLocalBounds().toFloat();
    auto labels = r.removeFromBottom (14.0f);
    auto left = r.removeFromLeft (56.0f), right = r.removeFromRight (56.0f);
    auto plot = r.reduced (6.0f, 2.0f);

    g.setColour (Colour (0xffd9d9d9));
    g.setFont (F.narrow (11.0f));
    for (auto* side : { &left, &right })
    {
        auto s = *side;
        const auto j = side == &left ? Justification::centredRight : Justification::centredLeft;
        auto t = s.reduced (4.0f, 0);
        g.drawText ("SHELVING", t.withHeight (14.0f).withY (plot.getY() - 2.0f), j, false);
        g.drawText ("+15", t.withHeight (14.0f).withY (plot.getY() + 14.0f), j, false);
        g.drawText ("-15", t.withHeight (14.0f).withY (plot.getBottom() - 14.0f), j, false);
    }

    const double fLo = 30.0, fHi = 16000.0;
    auto xOf = [&] (double f) { return plot.getX() + (float) (std::log (f / fLo) / std::log (fHi / fLo)) * plot.getWidth(); };
    auto yOf = [&] (double db) { return plot.getCentreY() - (float) (jlimit (-16.0, 16.0, db) / 16.0) * (plot.getHeight() * 0.5f - 2.0f); };

    g.setColour (Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (plot.expanded (2.0f), 3.0f);
    g.setColour (Colours::white.withAlpha (0.25f)); g.drawHorizontalLine ((int) plot.getCentreY(), plot.getX(), plot.getRight());
    g.setColour (Colours::white.withAlpha (0.08f));
    for (double f : { 100.0, 150.0, 1500.0, 1000.0, 10000.0 }) g.drawVerticalLine ((int) xOf (f), plot.getY(), plot.getBottom());
    // the FREQUENCY sweep range
    g.setColour (ui::accent.withAlpha (0.07f));
    g.fillRect (Rectangle<float>::leftTopRightBottom (xOf (150.0), plot.getY(), xOf (1500.0), plot.getBottom()));

    decade::CenturyEq::Params p { last[0] / 10.0, last[1] / 10.0, last[2] / 10.0, last[3] / 10.0 };
    Path curve, fill;
    const int N = 160;
    for (int i = 0; i <= N; ++i)
    {
        const double f = fLo * std::pow (fHi / fLo, (double) i / N);
        const float x = xOf (f), y = yOf (decade::CenturyEq::responseDb (p, f, 96000.0));
        if (i == 0) { curve.startNewSubPath (x, y); fill.startNewSubPath (x, plot.getCentreY()); }
        else curve.lineTo (x, y);
        fill.lineTo (x, y);
    }
    fill.lineTo (plot.getRight(), plot.getCentreY()); fill.closeSubPath();
    g.setColour (ui::accent.withAlpha (0.14f)); g.fillPath (fill);
    g.setColour (ui::accent); g.strokePath (curve, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    // centre marker of the paramid band
    const double fc = decade::CenturyEq::freqHz (p.freq);
    g.setColour (Colours::white);
    g.fillEllipse (Rectangle<float> (6.0f, 6.0f).withCentre ({ xOf (fc), yOf (decade::CenturyEq::responseDb (p, fc, 96000.0)) }));

    g.setColour (Colour (0xffd9d9d9));
    g.setFont (F.narrow (11.0f));
    const std::pair<double, const char*> marks[] { { 40.0, "40 Hz" }, { 150.0, "150 Hz" }, { 600.0, "600 Hz" }, { 1500.0, "1.5 kHz" }, { 12000.0, "12 kHz" } };
    for (auto& [f, t] : marks)
        g.drawText (t, Rectangle<float> (60.0f, 14.0f).withCentre ({ xOf (f), labels.getCentreY() }), Justification::centred, false);
}

// ============================================================ GrMeter
void GrMeter::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto r = getLocalBounds().toFloat();
    g.setColour (ui::textDim);
    drawTracked (g, "GR", r.removeFromTop (14.0f), F.interBold (11.0f), 0.14f, Justification::centred);
    auto txt = r.removeFromBottom (15.0f);
    r.reduce (0, 3.0f);
    auto bar = r.withWidth (12.0f).withX (r.getX() + 14.0f);
    auto scale = r.withLeft (bar.getRight() + 6.0f);
    constexpr float maxDb = 20.0f;
    g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (bar, 2.0f);
    // reduction grows down from 0 dB; colour warms up past 10 dB
    const float f = jlimit (0.0f, 1.0f, db / maxDb);
    auto fillR = bar.withHeight (f * bar.getHeight());
    g.setGradientFill (ColourGradient (ui::accent, 0, bar.getY(), Colour (0xffe8a33c), 0, bar.getBottom(), false));
    g.fillRoundedRectangle (fillR, 2.0f);
    g.setFont (F.interMed (9.5f));
    for (float d : { 0.0f, 3.0f, 6.0f, 10.0f, 15.0f, 20.0f })
    {
        const float y = bar.getY() + d / maxDb * bar.getHeight();
        g.setColour (Colours::white.withAlpha (0.25f));
        g.drawHorizontalLine ((int) y, bar.getRight() + 1.0f, bar.getRight() + 4.0f);
        g.setColour (ui::textFaint);
        g.drawText (String ((int) d), Rectangle<float> (scale.getX(), y - 6.0f, 24.0f, 12.0f), Justification::centredLeft, false);
    }
    g.setColour (Colour (0xffd6d7d9));
    g.setFont (F.interMed (12.0f));
    g.drawText (db > 0.05f ? "-" + String (db, 1) + " dB" : "0 dB", txt, Justification::centred, false);
}

// ============================================================ editor
CenturyEditor::CenturyEditor (CenturyProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle), powerAtt (p.apvts, "poweramp", powerToggle),
      jacks (p.apvts),
      pre (p.apvts, "pre", "PRE", capBlack), sat (p.apvts, "sat", "SATURATION", capBlack),
      low (p.apvts, "low", "LOW", capBlack), paramid (p.apvts, "paramid", "PARAMID", capBlack),
      freq (p.apvts, "freq", "FREQUENCY", capChrome), high (p.apvts, "high", "HIGH", capBlack),
      post (p.apvts, "post", "POST", capBlue), curve (p.apvts),
      octAtt (p.apvts, "octon", octToggle), fuzzAtt (p.apvts, "fuzzon", fuzzToggle), compAtt (p.apvts, "compon", compToggle),
      blendAtt (p.apvts, "blendon", blendToggle), cabAtt (p.apvts, "cabon", cabToggle),
      octPos (p.apvts, "octpos", { "PRE", "POST" }), fuzzRoute (p.apvts, "fuzzroute", { "SERIES", "PARALLEL" }), cabType (p.apvts, "cabtype", { "1x15", "2x10", "4x10", "8x10", "IR" }),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      down1 (p.apvts, "down1", "-1"), up (p.apvts, "up", "+1"), dry (p.apvts, "dry", "DRY"),
      fzDrive (p.apvts, "fuzzdrive", "DRIVE"), fzGate (p.apvts, "fuzzgate", "GATE"), fzStab (p.apvts, "fuzzstab", "STAB"), fzMix (p.apvts, "fuzzmix", "MIX"),
      squeeze (p.apvts, "squeeze", "SQUEEZE"), attack (p.apvts, "attack", "ATTACK"),
      blend (p.apvts, "blend", "BLEND"), xover (p.apvts, "dicut", "HIGH CUT"),
      advPanel (p.apvts, p.adv, p.limitGR)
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
    fuzzToggle.setButtonText ("FUZZ");
    fuzzToggle.onStateChange = [this] { repaint (cFuzz.expanded (2)); };
    compToggle.setButtonText ("COMP");
    blendToggle.setButtonText ("DI BLEND");
    cabToggle.setButtonText ("CAB");

    pre.setGeometry (60, 37.0f, 11.0f, 13.5f);
    sat.setGeometry (60, 37.0f, 11.0f, 13.5f);
    for (auto* k : { &low, &paramid, &high }) k->setGeometry (64, 41.0f, 12.0f, 15.0f);
    freq.setGeometry (72, 45.0f, 12.0f, 15.0f);
    post.setGeometry (80, 49.0f, 13.0f, 17.0f);

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &jacks, &pre, &sat, &low, &paramid, &freq, &high, &post, &curve,
             &octToggle, &fuzzToggle, &compToggle, &blendToggle, &cabToggle, &octPos, &fuzzRoute, &cabType,
             &lowCut, &highCut, &fzDrive, &fzGate, &fzStab, &fzMix, &down1, &up, &dry, &squeeze, &attack, &grMeter, &blend, &xover, &irButton })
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

    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit -6 dBFS");
    autoBtn.onClick = [this] { proc.startAutoInput(); };

    irButton.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Load a bass cab impulse response (.wav / .aif)", File(), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
            [this] (const FileChooser& fc)
            {
                auto f = fc.getResult();
                if (! f.existsAsFile()) return;
                proc.loadImpulseResponse (f);
                if (auto* prm = proc.apvts.getParameter ("cabtype"))
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) CenturyProcessor::cabIR));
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
    curve.refresh();
    startTimerHz (30);
}

CenturyEditor::~CenturyEditor() { setLookAndFeel (nullptr); }

void CenturyEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kBaseW, open ? kBaseH + kDrawerH : kBaseH);
}

void CenturyEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void CenturyEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    compLv = jmax (proc.compGR.load(), compLv * 0.85f);
    grMeter.setDb (compLv);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    curve.refresh();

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
    dim (octToggle.getToggleState(), { &octPos, &down1, &up, &dry });
    dim (fuzzToggle.getToggleState(), { &fuzzRoute, &fzDrive, &fzGate, &fzStab, &fzMix });
    dim (compToggle.getToggleState(), { &squeeze, &attack, &grMeter });
    dim (blendToggle.getToggleState(), { &blend, &xover });
    dim (cabToggle.getToggleState(), { &cabType, &irButton });
    dim (gateToggle.getToggleState(), { &thrKnob });
}

void CenturyEditor::paintPanel (Graphics& g)
{
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    g.setColour (Colour (0xff080808)); g.fillRoundedRectangle (pf.expanded (4.0f), 9.0f);
    g.setColour (ui::silver); g.fillRoundedRectangle (pf.expanded (1.5f), 7.5f);
    g.setGradientFill (ColourGradient (Colour (0xff2c2d30), pf.getCentreX(), pf.getY(), Colour (0xff1d1e20), pf.getCentreX(), pf.getBottom(), false));
    g.fillRoundedRectangle (pf, 6.0f);

    g.setColour (Colour (0xffbfc2c6));
    for (auto x : { secGain.getX(), secEq.getX(), secPost.getX(), secBrand.getX() })
        g.drawVerticalLine (x, pf.getY() + 4.0f, pf.getBottom() - 4.0f);

    auto& F = ui::Fonts::get();
    // EQUALIZATION bracket
    {
        auto r = secEq.toFloat().reduced (20.0f, 0).withY (pf.getY() + 10.0f).withHeight (20.0f);
        auto f = F.narrow (16.5f).withExtraKerningFactor (0.04f);
        const String t ("EQUALIZATION");
        const float tw = GlyphArrangement::getStringWidth (f, t) + 16.0f, y = r.getCentreY() + 1.0f;
        g.setColour (Colour (0xffe6e6e6));
        Path p;
        p.startNewSubPath (r.getX(), y + 7.0f); p.lineTo (r.getX(), y); p.lineTo (r.getCentreX() - tw * 0.5f, y);
        p.startNewSubPath (r.getCentreX() + tw * 0.5f, y); p.lineTo (r.getRight(), y); p.lineTo (r.getRight(), y + 7.0f);
        g.strokePath (p, PathStrokeType (1.5f));
        g.setFont (f);
        g.drawText (t, r.withSizeKeepingCentre (tw, 22.0f).translated (0, -1), Justification::centred, false);
    }

    // PRE OUT / AMP IN jacks under POST (decorative, like the panel)
    for (int i = 0; i < 2; ++i)
    {
        auto j = Rectangle<float> (28.0f, 28.0f).withCentre ({ (float) outJacks.getCentreX() + (i == 0 ? -26.0f : 26.0f), (float) outJacks.getY() + 16.0f });
        drawJack (g, j, false);
        g.setColour (ui::text);
        drawTracked (g, i == 0 ? "PRE OUT" : "AMP IN", Rectangle<float> (60.0f, 14.0f).withCentre ({ j.getCentreX(), j.getBottom() + 11.0f }),
                     F.narrow (11.0f), 0.04f, Justification::centred);
    }

    // brand
    auto br = secBrand.toFloat();
    auto led = ledRect.toFloat();
    g.setColour (Colour (0xffff3b26).withAlpha (0.35f)); g.fillEllipse (led.expanded (4.0f));
    g.setGradientFill (ColourGradient (Colour (0xffffb3a8), led.getX() + 2, led.getY() + 2, Colour (0xffd81e10), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.2f);
    paintBrand (g, br.withSizeKeepingCentre (br.getWidth(), 60.0f).translated (0, -12.0f), "C3NTURY", 54.0f);
    g.setColour (ui::text);
    drawTracked (g, "EXTENDED RANGE", br.withSizeKeepingCentre (br.getWidth(), 14.0f).translated (0, 30.0f), F.narrow (11.0f), 0.14f, Justification::centred);
    drawTracked (g, "BASS PREAMP", br.withSizeKeepingCentre (br.getWidth(), 14.0f).translated (0, 45.0f), F.narrow (11.0f), 0.14f, Justification::centred);
}

void CenturyEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    auto& F = ui::Fonts::get();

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

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    for (auto r : { cOct, cComp, cBlend, cCab }) paintCard (g, r, {}, true, false);
    paintCard (g, cFuzz, {}, true, fuzzToggle.getToggleState());

    g.setColour (ui::textFaint);
    g.setFont (F.interMed (10.0f));
    g.drawText ("bass cabinet", cCab.reduced (14, 10).removeFromTop (24), Justification::centredRight, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void CenturyEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (276);
    if (tolex.getWidth() != stage.getWidth() || tolex.getHeight() != stage.getHeight())
        tolex = makeTolex (stage.getWidth(), stage.getHeight());

    // ---- top bar (same as DIC4DE)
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

    // ---- faceplate: INPUTS | PRE / SATURATION | EQUALIZATION | POST | brand
    panel = stage.reduced (18, 16);
    auto pnl = panel;
    secInput = pnl.removeFromLeft (100);
    secGain  = pnl.removeFromLeft (112);
    secBrand = pnl.removeFromRight (196);
    secPost  = pnl.removeFromRight (128);
    secEq    = pnl;

    jacks.setBounds (secInput.reduced (4, 10));

    auto gcol = secGain.reduced (6, 6);
    pre.setBounds (gcol.removeFromTop (gcol.getHeight() / 2).withSizeKeepingCentre (96, 110).translated (0, 2));
    sat.setBounds (gcol.withSizeKeepingCentre (96, 110).translated (0, 2));

    auto eqr = secEq.reduced (16, 0).withTrimmedTop (34);
    auto knobs = eqr.removeFromTop (124);
    const int kw = knobs.getWidth() / 4;
    low.setBounds (knobs.removeFromLeft (kw).withSizeKeepingCentre (104, 118).withY (knobs.getY() + 6));
    paramid.setBounds (knobs.removeFromLeft (kw).withSizeKeepingCentre (104, 118).withY (knobs.getY() + 6));
    freq.setBounds (knobs.removeFromLeft (kw).withSizeKeepingCentre (112, 124).withY (knobs.getY()));
    high.setBounds (knobs.withSizeKeepingCentre (104, 118).withY (knobs.getY() + 6));
    curve.setBounds (eqr.withTrimmedTop (4).withTrimmedBottom (8));

    auto pc = secPost.reduced (4, 8);
    post.setBounds (pc.removeFromTop (148).withSizeKeepingCentre (126, 144));
    outJacks = pc.withSizeKeepingCentre (pc.getWidth(), 48);

    ledRect = Rectangle<int> (9, 9).withCentre ({ secBrand.getX() + 26, secBrand.getY() + 26 });

    // ---- deck in signal order: DI BLEND (split) | COMP | OCTAVE | FUZZ | (amp) | CAB  (switch + selector on top, knobs below)
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (kBaseH);
    advPanel.setBounds (drawer);
    cBlend = s.removeFromLeft (164); s.removeFromLeft (10);
    cComp = s.removeFromLeft (228); s.removeFromLeft (10);
    cOct = s.removeFromLeft (232); s.removeFromLeft (10);
    cFuzz = s.removeFromLeft (300); s.removeFromLeft (10);
    cCab = s;

    constexpr int kW = 66, kH = 100;
    layoutRow (layoutCardHeader (cOct, &octToggle, 104, &octPos, 92), { &down1, &up, &dry }, kW, kH);
    layoutRow (layoutCardHeader (cFuzz, &fuzzToggle, 84, &fuzzRoute, 150), { &fzDrive, &fzGate, &fzStab, &fzMix }, kW, kH);
    {
        auto body = layoutCardHeader (cComp, &compToggle, 92, nullptr, 0);
        grMeter.setBounds (body.removeFromRight (70).withSizeKeepingCentre (70, kH));
        layoutRow (body, { &squeeze, &attack }, kW, kH);
    }
    layoutRow (layoutCardHeader (cBlend, &blendToggle, 104, nullptr, 0), { &blend, &xover }, kW, kH);

    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (14);
    auto irRow = cb.removeFromTop (26);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (8);
}
