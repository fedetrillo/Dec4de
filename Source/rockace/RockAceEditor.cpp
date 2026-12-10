#include "RockAceEditor.h"

using namespace juce;

namespace
{
    constexpr int kDrawerH = 438;   // same drawer as DIC4DE (900 - 462)
    const Colour metalBlue (0xff2a8fc0);
    const Colour guitarRed (0xffd8402a);
    const Colour mockPurple (0xff8a56a8);
    const Colour fetGold (0xffc49a2c);
    const Colour x100Silver (0xffaab0b8);
    const Colour ink (0xfff4f8fa);
    const Colour capBlack (0xff1d1e20);
}

void AcePush::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    // black bezel
    g.setColour (Colour (0xff0a0a0b)); g.fillRoundedRectangle (r, 2.5f);
    g.setColour (Colour (0xff3a3c40)); g.drawRoundedRectangle (r, 2.5f, 1.0f);
    // cap: proud of the bezel when out, sunk into it when latched in
    const bool in = getToggleState() || down;
    if (in)
    {
        auto well = r.reduced (3.0f);
        g.setColour (Colour (0xff000000)); g.fillRoundedRectangle (well, 2.0f);
        auto cap = well.reduced (5.0f).translated (0.0f, 2.0f);
        g.setGradientFill (ColourGradient (Colour (0xff1a1b1d), cap.getX(), cap.getY(), Colour (0xff0c0c0d), cap.getRight(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 1.5f);
        g.setColour (Colours::black.withAlpha (0.8f));
        for (int i = 1; i < 5; ++i)
            g.drawHorizontalLine ((int) (cap.getY() + cap.getHeight() * (float) i / 5.0f), cap.getX() + 2.0f, cap.getRight() - 2.0f);
        g.setColour (Colours::black); g.drawRoundedRectangle (well.reduced (1.0f), 2.0f, 2.5f);   // shadow of the bezel over the sunk cap
    }
    else
    {
        auto cap = r.reduced (3.0f).translated (0.0f, -2.0f);
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (cap.translated (1.5f, 4.0f), 2.0f);
        g.setGradientFill (ColourGradient (Colour (0xff4a4c51), cap.getX(), cap.getY(), Colour (0xff1c1d1f), cap.getRight(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 2.0f);
        g.setColour (Colours::black.withAlpha (0.55f));
        for (int i = 1; i < 5; ++i)
            g.drawHorizontalLine ((int) (cap.getY() + cap.getHeight() * (float) i / 5.0f), cap.getX() + 3.0f, cap.getRight() - 3.0f);
        g.setColour (Colours::white.withAlpha (0.22f)); g.drawHorizontalLine ((int) cap.getY() + 1, cap.getX() + 2.0f, cap.getRight() - 2.0f);
    }
    if (over) { g.setColour (Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 2.5f); }
}

void LidSlide::Lnf::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&)
{
    // a black slot with a ribbed black cap, the way a slide pot sits in a panel
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    auto slot = r.withSizeKeepingCentre (r.getWidth() - 10.0f, 8.0f);
    g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (slot, 3.0f);
    g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (slot, 3.0f, 0.8f);
    auto cap = Rectangle<float> (22.0f, r.getHeight() - 4.0f).withCentre ({ jlimit (slot.getX() + 6.0f, slot.getRight() - 6.0f, pos), r.getCentreY() });
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (cap.translated (1.5f, 2.0f), 3.0f);
    g.setGradientFill (ColourGradient (Colour (0xff3a3c40), cap.getX(), cap.getY(), Colour (0xff111213), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (Colours::black.withAlpha (0.7f));
    for (int i = 1; i < 5; ++i) g.drawVerticalLine ((int) (cap.getX() + cap.getWidth() * (float) i / 5.0f), cap.getY() + 3.0f, cap.getBottom() - 3.0f);
    g.setColour (Colours::white.withAlpha (0.85f));
    g.drawVerticalLine ((int) cap.getCentreX(), cap.getY() + 2.0f, cap.getBottom() - 2.0f);
}

LidSlide::LidSlide (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::LinearHorizontal);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    addAndMakeVisible (slider);
}
LidSlide::~LidSlide() { slider.setLookAndFeel (nullptr); }

RockAceEditor::RockAceEditor (RockAceProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      modelSel (p.apvts, "model", { "GUITAR ACE", "METAL ACE", "MOCKMAN", "FETMAN", "X100" }),
      distAtt (p.apvts, "dist", distBtn), heavyAtt (p.apvts, "heavy", heavyBtn),
      volume (p.apvts, "volume", {}, capBlack), lid (p.apvts, "lid"),
      sustain (p.apvts, "sustain", "SUSTAIN"), tone (p.apvts, "tone", "TONE"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      cabSel (p.apvts, "cabtype", { "ORIG", "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      chRate (p.apvts, "chrate", "RATE"), chDepth (p.apvts, "chdepth", "DEPTH"), chMix (p.apvts, "chmix", "MIX"),
      chorusAtt (p.apvts, "chorus", chorusToggle), stereoAtt (p.apvts, "chstereo", stereoToggle),
      roomAtt (p.apvts, "roomon", roomToggle), compAtt (p.apvts, "comp", compToggle),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuit) while playing. Exports always render in HQ. Off = about half the CPU.");
    roomToggle.setButtonText ("ROOM");
    compToggle.setButtonText ("TJ1");
    chorusToggle.setButtonText ("CHORUS");
    stereoToggle.setButtonText ("STEREO");
    chorusToggle.setTooltip ("X100-style chorus: one bucket-brigade line with a slow triangle sweep");
    stereoToggle.setTooltip ("Stereo: dry on the left, chorus on the right (the Rockman spread). Off: both mixed on both sides");
    compToggle.setTooltip ("TJ1: the jumper that connects the compressor's detector. Off = no compression, the first stage stays at full gain (the way some players run it)");
    distBtn.setTooltip ("CLN (out) / DIST (in): clean path or the diode clipper");
    heavyBtn.setTooltip ("SEMI (out) / HVY (in): with DIST, HVY lets more mids into the compressor and takes the fuller filter into the clipper");
    volume.slider.setTooltip ("Volume: the pot in front of the LM386 headphone amp (it distorts too when cranked)");
    sustain.slider.setTooltip ("Sustain trim: the internal TP1 trimmer, the compressor's detector gain. Up = it squeezes earlier and harder");

    volume.setGeometry (64, 44.0f, 11.0f, 14.0f);
    volume.setScaleLabels ({ " ", " " });
    volume.setInk (ink, ink);

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &modelSel, &distBtn, &heavyBtn, &volume, &lid,
             &sustain, &tone, &compToggle, &chorusToggle, &stereoToggle, &chRate, &chDepth, &chMix, &roomMix, &roomSize, &roomToggle, &cabSel, &irButton })
        addAndMakeVisible (c);

    lid.slider.setTooltip ("Lid: a lid shut in front of the speaker (from P1GNO1SE). Left = shut (muffled, boxy), right = open. Acts on every cab and the IR, not on ORIG");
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
    shownModel = (int) proc.apvts.getRawParameterValue ("model")->load();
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

Colour RockAceEditor::panelColour() const
{
    const int m = (int) proc.apvts.getRawParameterValue ("model")->load();
    return m == 1 ? guitarRed : m == 2 ? mockPurple : m == 3 ? fetGold : m == 4 ? x100Silver : metalBlue;   // Fede: Guitar blue, Metal red, Mockman purple, Fetman gold, X100 silver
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
    ledLv = jmax (proc.led.load(), ledLv * 0.8f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (ledRect.expanded (12)); repaint (compMeter.expanded (4, 20));

    const int model = (int) proc.apvts.getRawParameterValue ("model")->load();
    if (model != shownModel) { shownModel = model; repaint(); }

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
    lid.setAlpha ((int) proc.apvts.getRawParameterValue ("cabtype")->load() == 0 ? 0.45f : 1.0f);
    distBtn.setAlpha (model == 2 ? 0.45f : 1.0f);
    sustain.setAlpha (compToggle.getToggleState() && model < 2 ? 1.0f : 0.45f);
    tone.setAlpha (model >= 2 || ! distBtn.getToggleState() ? 0.45f : 1.0f);
    compToggle.setAlpha (model == 2 ? 0.45f : 1.0f);
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
    dim (chorusToggle.getToggleState(), { &chRate, &chDepth, &chMix, &stereoToggle });
}

void RockAceEditor::paintUnit (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const Colour pc = panelColour();
    const Colour pInk = shownModel == 4 ? Colour (0xff22252a) : shownModel == 3 ? Colour (0xff0d0d0e) : ink;   // dark legends on the silver X100 and the gold Fetman
    const bool mock = shownModel == 2, fetm = shownModel == 3, xh = shownModel == 4;

    // shadow + black ABS box
    auto u = unit.toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (u.translated (0, 10).expanded (6), 18.0f);
    g.setGradientFill (ColourGradient (Colour (0xff1c1d1f), u.getX(), u.getY(), Colour (0xff09090a), u.getX(), u.getBottom(), false));
    g.fillRoundedRectangle (u, 16.0f);
    g.setColour (Colour (0xff2c2d30)); g.drawRoundedRectangle (u, 16.0f, 1.2f);

    // lid (seen from the front edge): silkscreened logo
    auto l = lidArea.toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff131415), l.getX(), l.getY(), Colour (0xff1e1f21), l.getX(), l.getBottom(), false));
    g.fillRoundedRectangle (l, 10.0f);
    g.setColour (Colours::white.withAlpha (0.06f)); g.drawRoundedRectangle (l, 10.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (l.reduced (10.0f, 8.0f), 4.0f, 0.8f);
    {
        auto lr = l.reduced (36.0f, 12.0f);
        auto left = lr.removeFromLeft (lr.getWidth() * 0.55f);
        g.setColour (pc);
        drawTracked (g, "R0CK 4CE", left.removeFromTop (left.getHeight() * 0.58f), F.anton (44.0f), 0.08f, Justification::centredLeft);
        g.setColour (ink);
        drawTracked (g, shownModel == 1 ? "METAL ACE" : mock ? "MOCKMAN 2.0" : fetm ? "FETMAN" : xh ? "X100" : "GUITAR ACE", left, F.wide (17.0f), 0.18f, Justification::centredLeft);
        g.setColour (ink.withAlpha (0.55f));
        g.setFont (F.narrow (12.0f));
        g.drawText ("MODEL", modelSel.getBounds().toFloat().translated (0, -18.0f).withHeight (14.0f), Justification::centred);
    }

    // front panel: coloured plate in a black frame, split in cells
    auto pf = panel.toFloat();
    g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (pf.expanded (8.0f), 8.0f);
    g.setGradientFill (ColourGradient (pc.brighter (0.12f), pf.getX(), pf.getY(), pc.darker (0.12f), pf.getX(), pf.getBottom(), false));
    g.fillRect (pf);
    g.setColour (Colour (0xff050505));
    for (auto* c : { &cellSw, &cellVol, &cellLed, &cellLid })
        g.fillRect (Rectangle<float> ((float) c->getX() - 3.0f, pf.getY(), 6.0f, pf.getHeight()));
    for (auto* c : { &cellInput, &cellSw, &cellVol, &cellLed, &cellLid })
    {
        g.setColour (pInk.withAlpha (0.9f));
        g.drawRect (c->toFloat().reduced (8.0f), 1.2f);
    }

    auto title = [&] (Rectangle<int> c, const String& t)
    {
        g.setColour (pInk);
        g.drawFittedText (t, c.reduced (12).removeFromTop (40), Justification::centred, 2, 0.9f);
    };
    g.setFont (F.narrow (16.0f));
    title (cellInput, "GUITAR\nINPUT");
    title (cellVol, "VOLUME");
    title (cellLed, "SUSTAIN");
    title (cellLid, "LID");
    {
        auto lb = lid.getBounds().toFloat();
        g.setColour (pInk);
        for (int i = 0; i <= 10; ++i)
        {
            const float xx = lb.getX() + 16.0f + (lb.getWidth() - 32.0f) * (float) i / 10.0f;
            g.drawVerticalLine ((int) xx, lb.getBottom() + 2.0f, lb.getBottom() + (i % 5 == 0 ? 12.0f : 7.0f));
        }
        g.setFont (F.narrow (14.0f));
        g.drawText ("SHUT", lb.withY (lb.getBottom() + 14.0f).withHeight (16.0f).removeFromLeft (60.0f), Justification::centredLeft);
        g.drawText ("OPEN", lb.withY (lb.getBottom() + 14.0f).withHeight (16.0f).removeFromRight (60.0f), Justification::centredRight);
    }

    // input jack
    {
        const auto c = cellInput.toFloat().withTrimmedTop (36.0f).getCentre();
        g.setColour (Colour (0xff0b0b0c)); g.fillEllipse (Rectangle<float> (74, 74).withCentre (c));
        g.setGradientFill (ColourGradient (Colour (0xffe9ecef), c.x - 24, c.y - 24, Colour (0xff6c7075), c.x + 24, c.y + 24, false));
        g.fillEllipse (Rectangle<float> (58, 58).withCentre (c));
        g.setColour (Colour (0xff1a1a1b)); g.fillEllipse (Rectangle<float> (34, 34).withCentre (c));
        g.setColour (Colour (0xff050505)); g.fillEllipse (Rectangle<float> (18, 18).withCentre (c));
    }

    // switch legends: CLN / DIST and SEMI / HVY with the out / in symbols
    {
        auto legend = [&] (Rectangle<float> r, const String& top, const String& bottom)
        {
            auto sym = [&] (Rectangle<float> s, bool in)
            {
                Path p;   // button outline: tall when out, short when in
                const float h = in ? s.getHeight() * 0.45f : s.getHeight();
                p.startNewSubPath (s.getX(), s.getBottom());
                p.lineTo (s.getX() + 3.0f, s.getBottom()); p.lineTo (s.getX() + 3.0f, s.getBottom() - h);
                p.lineTo (s.getRight() - 3.0f, s.getBottom() - h); p.lineTo (s.getRight() - 3.0f, s.getBottom()); p.lineTo (s.getRight(), s.getBottom());
                g.strokePath (p, PathStrokeType (1.3f));
            };
            g.setColour (pInk);
            g.setFont (F.narrow (15.0f));
            auto a = r.removeFromTop (r.getHeight() * 0.5f);
            sym (a.removeFromLeft (20.0f).withSizeKeepingCentre (18.0f, 14.0f), false);
            g.drawText (top, a.withTrimmedLeft (5.0f), Justification::centredLeft);
            sym (r.removeFromLeft (20.0f).withSizeKeepingCentre (18.0f, 14.0f), true);
            g.drawText (bottom, r.withTrimmedLeft (5.0f), Justification::centredLeft);
        };
        if (mock) g.setOpacity (0.4f);
        legend (distBtn.getBounds().toFloat().withY ((float) cellSw.getY() + 16.0f).withHeight (44.0f).expanded (8.0f, 0), fetm ? "EDGE" : "CLN", fetm ? "FULL" : xh ? "DRIVE" : "DIST");
        g.setOpacity (1.0f);
        legend (heavyBtn.getBounds().toFloat().withY ((float) cellSw.getY() + 16.0f).withHeight (44.0f).expanded (8.0f, 0), mock ? "CLASSIC" : fetm ? "FAT" : xh ? "1 EDGE" : "SEMI", mock ? "MODERN" : fetm ? "TIGHT" : xh ? "2 DIST" : "HVY");
        // the bracket: SEMI / HVY only acts on DIST
        g.setColour (pInk.withAlpha (0.8f));
        const float bx = (float) (distBtn.getRight() + heavyBtn.getX()) * 0.5f;
        Path br;
        br.startNewSubPath (bx + 4.0f, (float) cellSw.getY() + 24.0f);
        br.quadraticTo (bx - 4.0f, (float) cellSw.getY() + 38.0f, bx + 4.0f, (float) cellSw.getY() + 52.0f);
        g.strokePath (br, PathStrokeType (1.2f));
    }

    // volume: sunburst ticks and MIN / MAX
    {
        auto vb = volume.getBounds().toFloat();
        const Point<float> c (vb.getCentreX(), vb.getY() + vb.getWidth() * 0.5f);
        g.setColour (pInk);
        for (int i = 0; i < 7; ++i)
        {
            const float a = MathConstants<float>::pi * (1.25f + 1.5f * (float) i / 6.0f);
            g.drawLine (Line<float> (c.getPointOnCircumference (38.0f, a), c.getPointOnCircumference (48.0f, a)), 1.4f);
        }
        g.setFont (F.narrow (14.0f));
        g.drawText ("MIN", Rectangle<float> (40, 16).withCentre (c.getPointOnCircumference (52.0f, MathConstants<float>::pi * 1.25f).translated (-14, 6)), Justification::centred);
        g.drawText ("MAX", Rectangle<float> (40, 16).withCentre (c.getPointOnCircumference (52.0f, MathConstants<float>::pi * 2.75f).translated (14, 6)), Justification::centred);
    }

    // LED1: on the compressor's detector, lights on the peaks
    {
        auto led = ledRect.toFloat();
        const float lv = jlimit (0.0f, 1.0f, ledLv * 2.5f);
        const Colour c = Colour (0xffff3b22);
        if (lv > 0.02f) { g.setColour (c.withAlpha (0.45f * lv)); g.fillEllipse (led.expanded (8.0f * lv)); }
        g.setColour (Colour (0xff050505)); g.fillEllipse (led.expanded (3.0f));
        g.setGradientFill (ColourGradient (c.darker (2.0f).interpolatedWith (c.brighter (0.5f), lv), led.getX() + 3, led.getY() + 3,
                                           c.darker (3.0f).interpolatedWith (c, lv), led.getRight(), led.getBottom(), true));
        g.fillEllipse (led);
        g.setColour (pInk);
        g.setFont (F.narrow (13.0f));
        g.drawText ("COMP", led.withY (led.getBottom() + 10.0f).withHeight (16.0f).expanded (30.0f, 0), Justification::centred);
    }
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

    g.setGradientFill (ColourGradient (Colour (0xff202124), 0, (float) stage.getY(), Colour (0xff121315), 0, (float) stage.getBottom(), false));
    g.fillRect (stage);
    paintUnit (g);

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
    stage = r.removeFromTop (400);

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
    presetArea = t.withSizeKeepingCentre (jmin (300, t.getWidth()), 36);
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // ---- the unit: lid with the logo and model selector, then the front panel in four cells
    unit = stage.reduced (14, 26);   // same side margins as the strip below
    auto ub = unit.reduced (14, 18);
    lidArea = ub.removeFromTop (118);
    modelSel.setBounds (lidArea.reduced (30, 0).removeFromRight (540).withSizeKeepingCentre (540, 34).translated (0, 8));
    ub.removeFromTop (22);
    panel = ub.reduced (8, 6);
    auto pc = panel;
    const int w = pc.getWidth();
    cellInput = pc.removeFromLeft (w * 16 / 100);
    cellSw = pc.removeFromLeft (w * 26 / 100);
    cellVol = pc.removeFromLeft (w * 18 / 100);
    cellLed = pc.removeFromLeft (w * 13 / 100);
    cellLid = pc;
    lid.setBounds (cellLid.reduced (30, 0).withTrimmedTop (60).removeFromTop (34).translated (0, 16));
    {
        auto s = cellSw.reduced (20, 14);
        s.removeFromTop (54);
        const int half = s.getWidth() / 2;
        distBtn.setBounds (s.removeFromLeft (half).withSizeKeepingCentre (50, 50).translated (0, 6));
        heavyBtn.setBounds (s.withSizeKeepingCentre (50, 50).translated (0, 6));
    }
    volume.setBounds (cellVol.withTrimmedTop (44).withSizeKeepingCentre (64, 70).translated (0, -6));
    ledRect = Rectangle<int> (16, 16).withCentre (cellLed.withTrimmedTop (40).getCentre().translated (0, -8));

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
    constexpr int kH = 100;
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
