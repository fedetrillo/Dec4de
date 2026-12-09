#include "MastersEditor.h"

using namespace juce;

namespace
{
    // accent per model: legends band and the model name
    const Colour crunchBlue (0xff2f5fb8);
    const Colour creamBlue (0xff2c5cb4);
    const Colour metalTeal (0xff2a9fae);
    const Colour bassBlue (0xff2a4fae);
    const Colour ink (0xffeef0f2);
    const Colour capBlack (0xff1d1e20);

    const char* modelLabel (int m) { return m == 1 ? "CREAM MACHINE" : m == 2 ? "METAL MASTER" : m == 3 ? "BASS MASTER" : "CRUNCH MASTER"; }
    // the two valves behind the window
    const char* valveName (int m, int i)
    {
        if (i == 0) return "ECC83";
        return m == 1 ? "ECC82" : m == 2 ? "ECC83" : "EL84";
    }
    const char* modelBlurb (int m)
    {
        switch (m)
        {
            case 1:  return "ECC83 preamp into an ECC82 run as the power valve, output transformer and 10 ohm load. Gain and master only; it is never clean.";
            case 2:  return "Two ECC83s, all preamp: mid shaping before the valves, a James tone stack between them. Its power amp is solid state and stays clean.";
            case 3:  return "ECC83 into a single EL84 on a 260 V screen, transformer and 33 ohm load. No speaker simulator: ORIG is the line out, PRE or POST power amp.";
            default: return "ECC83 preamp with a passive tone stack into a single EL84 on a starved screen, output transformer and 10 ohm load. Saturation from the power valve.";
        }
    }
}

void RackPush::paintButton (Graphics& g, bool over, bool down)
{
    // red square push cap in a black bezel; latched in = sunk and a little darker
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Colour (0xff060606)); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (Colour (0xff2e3034)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
    const bool in = getToggleState() || down;
    auto cap = r.reduced (in ? 4.5f : 3.0f).translated (0.0f, in ? 1.0f : -1.0f);
    if (! in) { g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (cap.translated (1.0f, 3.0f), 2.5f); }
    const Colour red = in ? Colour (0xffb8231a) : Colour (0xffe8382a);
    g.setGradientFill (ColourGradient (red.brighter (0.25f), cap.getX(), cap.getY(), red.darker (0.45f), cap.getRight(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 2.5f);
    g.setColour (Colours::white.withAlpha (in ? 0.12f : 0.35f));
    g.drawHorizontalLine ((int) cap.getY() + 2, cap.getX() + 3.0f, cap.getRight() - 3.0f);
    if (over) { g.setColour (Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (r, 3.0f); }
}

void RackSlide::Lnf::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&)
{
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    auto slot = r.withSizeKeepingCentre (r.getWidth() - 10.0f, 8.0f);
    g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (slot, 3.0f);
    g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (slot, 3.0f, 0.8f);
    auto cap = Rectangle<float> (20.0f, r.getHeight() - 4.0f).withCentre ({ jlimit (slot.getX() + 6.0f, slot.getRight() - 6.0f, pos), r.getCentreY() });
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (cap.translated (1.5f, 2.0f), 3.0f);
    g.setGradientFill (ColourGradient (Colour (0xff3a3c40), cap.getX(), cap.getY(), Colour (0xff111213), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (Colours::white.withAlpha (0.85f));
    g.drawVerticalLine ((int) cap.getCentreX(), cap.getY() + 2.0f, cap.getBottom() - 2.0f);
}

RackSlide::RackSlide (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::LinearHorizontal);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    addAndMakeVisible (slider);
}
RackSlide::~RackSlide() { slider.setLookAndFeel (nullptr); }

MastersEditor::MastersEditor (MastersProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      modelSel (p.apvts, "model", { "CRUNCH", "CREAM", "METAL", "BASS" }),
      gain (p.apvts, "gain", "GAIN", capBlack), bass (p.apvts, "bass", "BASS", capBlack), mid (p.apvts, "mid", "MIDDLE", capBlack),
      treble (p.apvts, "treble", "TREBLE", capBlack), tone (p.apvts, "treble", "TONE", capBlack), master (p.apvts, "master", "MASTER", capBlack),
      brightAtt (p.apvts, "bright", bright), trebAtt (p.apvts, "treboost", trebBoost), midAtt (p.apvts, "midboost", midBoost),
      bassAtt (p.apvts, "bassboost", bassBoost), postAtt (p.apvts, "post", post),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"), lid (p.apvts, "lid"),
      cabSel (p.apvts, "cabtype", { "ORIG", "DIRECT", "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      roomAtt (p.apvts, "roomon", roomToggle)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuit) while playing. Exports always render in HQ. Off = about half the CPU.");
    roomToggle.setButtonText ("ROOM");

    for (auto* k : { &gain, &bass, &mid, &treble, &tone, &master })
    {
        k->setGeometry (62, 46.0f, 12.0f, 15.0f);
        k->setInk (ink, ink);
    }
    gain.slider.setTooltip ("Gain: the pot between the two NE5532 stages (Crunch), between the valves (Cream), in front of the first valve (Metal), into the first valve (Bass)");
    master.slider.setTooltip ("Master: how hard the power valve is driven (Crunch, Cream), the level into the second ECC83 (Metal), the line output level (Bass)");
    tone.slider.setTooltip ("Tone: the Bass Master's dual pot, dark to bright");
    bright.setTooltip ("Bright (S1): 100p + 10k across the 470k into the master (on) or to ground (off)");
    trebBoost.setTooltip ("Treble boost (S2): 100p straight past the tone network");
    midBoost.setTooltip ("Mid boost (S3): shorts the 18k at the foot of the tone network");
    bassBoost.setTooltip ("Bass boost (S4): bypasses the second valve's cathode fully (more gain in the lows)");
    post.setTooltip ("Pre / Post power amp (S1 on the back): POST = after the EL84 and its transformer, PRE = straight from the second triode");

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &modelSel, &gain, &bass, &mid, &treble, &tone, &master, &bright, &trebBoost, &midBoost, &bassBoost, &post,
             &roomMix, &roomSize, &roomToggle, &cabSel, &irButton, &lid })
        addAndMakeVisible (c);

    lid.slider.setTooltip ("Lid: a lid shut in front of the speaker (from P1GNO1SE). Left = shut, right = open. Acts on the speakers and the IR, not on ORIG / DIRECT");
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) MastersProcessor::cabIR));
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
    shownModel = (int) proc.apvts.getRawParameterValue ("model")->load();
    setSize (1320, 640);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    startTimerHz (30);
}

MastersEditor::~MastersEditor() { setLookAndFeel (nullptr); }

Colour MastersEditor::accent() const
{
    return shownModel == 1 ? creamBlue : shownModel == 2 ? metalTeal : shownModel == 3 ? bassBlue : crunchBlue;
}

void MastersEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void MastersEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    drvLv = proc.drive.load() * 0.3f + drvLv * 0.7f;
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (lidArea); repaint (ledRect.expanded (12));

    const int model = (int) proc.apvts.getRawParameterValue ("model")->load();
    if (model != shownModel) { shownModel = model; layoutPanel(); repaint(); }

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
    const int cabType = (int) proc.apvts.getRawParameterValue ("cabtype")->load();
    lid.setAlpha (cabType <= 1 ? 0.45f : 1.0f);
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
}

void MastersEditor::paintValves (Graphics& g)
{
    // the steel lid seen from the front: white silkscreened block diagram, the vent grille with the
    // valves glowing under it
    auto& F = ui::Fonts::get();
    const auto L = lidArea.toFloat();
    const float inset = 46.0f;
    Path lid;
    lid.startNewSubPath (L.getX() + inset, L.getY());
    lid.lineTo (L.getRight() - inset, L.getY());
    lid.lineTo (L.getRight(), L.getBottom());
    lid.lineTo (L.getX(), L.getBottom());
    lid.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xff111214), 0, L.getY(), Colour (0xff1d1e21), 0, L.getBottom(), false));
    g.fillPath (lid);
    g.setColour (Colour (0xff2e3034)); g.strokePath (lid, PathStrokeType (1.2f));

    // grille: rows of holes in the middle of the lid, lit from below by the heaters
    auto gr = Rectangle<float> (L.getCentreX() - 120.0f, L.getY() + 10.0f, 240.0f, L.getHeight() * 0.42f);
    const float glow = jlimit (0.0f, 1.0f, 0.3f + 0.7f * std::sqrt (jlimit (0.0f, 1.0f, drvLv * 0.6f)));
    g.setGradientFill (ColourGradient (Colour (0xffff7a26).withAlpha (0.55f * glow), gr.getCentreX(), gr.getBottom(),
                                       Colour (0x00ff7a26), gr.getCentreX(), gr.getY() - 10.0f, true));
    g.fillEllipse (gr.expanded (10.0f, 6.0f));
    for (int row = 0; row < 6; ++row)
    {
        const float yy = gr.getY() + 4.0f + (float) row * (gr.getHeight() - 8.0f) / 5.0f;
        const float shrink = (5 - row) * 3.0f;
        for (float xx = gr.getX() + 8.0f + shrink; xx < gr.getRight() - 6.0f - shrink; xx += 11.0f)
        {
            g.setColour (Colour (0xff050505)); g.fillEllipse (xx - 3.0f, yy - 2.2f, 6.0f, 4.4f);
            g.setColour (Colour (0xffff8a3a).withAlpha (0.35f * glow)); g.fillEllipse (xx - 2.0f, yy - 1.2f, 4.0f, 2.4f);
        }
    }

    // silkscreen: a block diagram of the inside (input, valve stages, power stage, outputs), in white line art
    g.setColour (Colours::white.withAlpha (0.62f));
    const PathStrokeType st (1.1f);
    const float y0 = L.getY() + 12.0f, h = L.getHeight() - 24.0f;
    {
        Path d;
        auto box = [&] (float x, float y, float w, float hh) { d.addRectangle (x, y, w, hh); };
        const float lx = L.getX() + inset + 30.0f;
        box (lx, y0 + 6.0f, 70.0f, 24.0f);
        box (lx + 100.0f, y0 + 6.0f, 90.0f, 24.0f);
        d.startNewSubPath (lx + 70.0f, y0 + 18.0f); d.lineTo (lx + 100.0f, y0 + 18.0f);
        d.startNewSubPath (lx + 190.0f, y0 + 18.0f); d.lineTo (gr.getX() - 14.0f, y0 + 18.0f);
        d.startNewSubPath (lx - 10.0f, y0 + 40.0f); d.lineTo (gr.getX() - 14.0f, y0 + 40.0f);
        const float rx = gr.getRight() + 14.0f;
        d.startNewSubPath (rx, y0 + 40.0f); d.lineTo (L.getRight() - inset - 20.0f, y0 + 40.0f);
        // outputs dropping to the front edge, with small speaker / desk symbols
        for (int i = 0; i < 4; ++i)
        {
            const float ox = rx + 30.0f + (float) i * 70.0f;
            d.startNewSubPath (ox, y0 + 40.0f); d.lineTo (ox, y0 + h - 22.0f);
            box (ox - 22.0f, y0 + h - 22.0f, 44.0f, 18.0f);
            d.addEllipse (ox - 15.0f, y0 + h - 18.0f, 10.0f, 10.0f);
            d.addEllipse (ox + 5.0f, y0 + h - 18.0f, 10.0f, 10.0f);
        }
        // a speaker cabinet and a footswitch on the left
        box (lx, y0 + h - 34.0f, 56.0f, 30.0f);
        d.addEllipse (lx + 6.0f, y0 + h - 30.0f, 20.0f, 20.0f);
        d.addEllipse (lx + 30.0f, y0 + h - 30.0f, 20.0f, 20.0f);
        d.startNewSubPath (lx + 90.0f, y0 + 40.0f); d.lineTo (lx + 90.0f, y0 + h - 14.0f);
        d.addEllipse (lx + 80.0f, y0 + h - 18.0f, 20.0f, 10.0f);
        g.strokePath (d, st);
    }
    g.setFont (F.narrow (11.0f));
    g.drawText ("Schematic Diagram", Rectangle<float> (L.getX() + inset + 150.0f, y0 + h - 22.0f, 150.0f, 14.0f), Justification::centredLeft);
}

void MastersEditor::paintUnit (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const Colour ac = accent();

    // shadow under the box
    auto u = unit.toFloat();
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (u.translated (0, 10).expanded (8, 2), 10.0f);
    paintValves (g);

    // front panel: black steel with the folded edge of the case around it
    auto fp = panel.toFloat();
    g.setColour (Colour (0xff060607)); g.fillRoundedRectangle (fp.expanded (6.0f), 5.0f);
    g.setGradientFill (ColourGradient (Colour (0xff1b1c1f), fp.getX(), fp.getY(), Colour (0xff0d0d0f), fp.getX(), fp.getBottom(), false));
    g.fillRect (fp);

    // the stripe band across the lower part of the panel
    auto band = fp.withTrimmedTop (fp.getHeight() * 0.56f).withTrimmedBottom (12.0f);
    {
        const int n = 9;
        const float sh = band.getHeight() / (float) n;
        for (int i = 0; i < n; ++i)
        {
            auto sRow = band.withY (band.getY() + sh * (float) i).withHeight (sh * 0.62f);
            g.setColour (ac.withMultipliedBrightness (0.92f + 0.03f * (float) i));
            g.fillRect (sRow);
        }
    }

    // screws in the corners
    for (auto x : { fp.getX() + 14.0f, fp.getRight() - 14.0f })
        for (auto y : { fp.getY() + 14.0f, fp.getBottom() - 14.0f })
        {
            auto sc = Rectangle<float> (11.0f, 11.0f).withCentre ({ x, y });
            g.setGradientFill (ColourGradient (Colour (0xff6a6d72), sc.getX(), sc.getY(), Colour (0xff1c1d20), sc.getRight(), sc.getBottom(), false));
            g.fillEllipse (sc);
            g.setColour (Colour (0xff0b0b0c));
            g.drawLine (sc.getX() + 2.5f, sc.getCentreY(), sc.getRight() - 2.5f, sc.getCentreY(), 1.4f);
            g.drawLine (sc.getCentreX(), sc.getY() + 2.5f, sc.getCentreX(), sc.getBottom() - 2.5f, 1.4f);
        }

    // maker's script at top left, input jack below it
    g.setColour (ink);
    g.setFont (F.anton (19.0f));
    g.drawText ("ZURR4", Rectangle<float> (fp.getX() + 30.0f, fp.getY() + 14.0f, 110.0f, 22.0f), Justification::centredLeft);
    {
        const auto c = jackPos.toFloat();
        g.setFont (F.narrow (15.0f));
        g.drawText ("INPUT", Rectangle<float> (90, 18).withCentre (c.translated (0, -40)), Justification::centred);
        g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (Rectangle<float> (50, 50).withCentre (c), 4.0f);
        g.setGradientFill (ColourGradient (Colour (0xffd9dcdf), c.x - 16, c.y - 16, Colour (0xff55585c), c.x + 16, c.y + 16, false));
        g.fillEllipse (Rectangle<float> (40, 40).withCentre (c));
        g.setColour (Colour (0xff1a1a1b)); g.fillEllipse (Rectangle<float> (24, 24).withCentre (c));
        g.setColour (Colour (0xff050505)); g.fillEllipse (Rectangle<float> (13, 13).withCentre (c));
    }

    // red LED (lights with the valve drive, like the clip LED of the units)
    {
        auto led = ledRect.toFloat();
        const float lv = jlimit (0.0f, 1.0f, drvLv * 0.5f);
        if (lv > 0.05f) { g.setColour (Colour (0xffff3b22).withAlpha (0.4f * lv)); g.fillEllipse (led.expanded (7.0f * lv)); }
        g.setColour (Colour (0xff050505)); g.fillEllipse (led.expanded (2.0f));
        g.setColour (Colour (0xff4a0d08).interpolatedWith (Colour (0xffff4a2e), lv)); g.fillEllipse (led);
    }

    // BOOSTS bracket (Bass), BRIGHT label (Crunch), pre / post legend
    g.setColour (ink);
    if (shownModel == 3)
    {
        auto a = bassBoost.getBounds().toFloat(), b = trebBoost.getBounds().toFloat();
        const float yy = a.getY() - 12.0f;
        Path br;
        br.startNewSubPath (a.getCentreX(), a.getY() - 3.0f); br.lineTo (a.getCentreX(), yy); br.lineTo (b.getCentreX(), yy); br.lineTo (b.getCentreX(), b.getY() - 3.0f);
        g.strokePath (br, PathStrokeType (1.3f));
        g.setColour (Colour (0xff1b1c1f));
        g.fillRect (Rectangle<float> (80.0f, 14.0f).withCentre ({ (a.getCentreX() + b.getCentreX()) * 0.5f, yy }));
        g.setColour (ink);
        g.setFont (F.narrow (13.0f));
        g.drawText ("BOOSTS", Rectangle<float> (80.0f, 14.0f).withCentre ({ (a.getCentreX() + b.getCentreX()) * 0.5f, yy }), Justification::centred);
        auto lab = [&] (Component& c, const String& t)
        { g.drawText (t, c.getBounds().toFloat().withY ((float) c.getBottom() + 3.0f).withHeight (14.0f).expanded (20.0f, 0), Justification::centred); };
        lab (bassBoost, "BASS"); lab (midBoost, "MID"); lab (trebBoost, "TREBLE");
        // pre / post legend with the out / in symbols
        auto pr = post.getBounds().toFloat();
        auto leg = Rectangle<float> (pr.getRight() + 10.0f, pr.getY() - 6.0f, 190.0f, pr.getHeight() + 12.0f);
        auto sym = [&] (Rectangle<float> sR, bool inSym)
        {
            Path pp; const float hh = inSym ? sR.getHeight() * 0.45f : sR.getHeight();
            pp.startNewSubPath (sR.getX(), sR.getBottom()); pp.lineTo (sR.getX() + 3.0f, sR.getBottom()); pp.lineTo (sR.getX() + 3.0f, sR.getBottom() - hh);
            pp.lineTo (sR.getRight() - 3.0f, sR.getBottom() - hh); pp.lineTo (sR.getRight() - 3.0f, sR.getBottom()); pp.lineTo (sR.getRight(), sR.getBottom());
            g.strokePath (pp, PathStrokeType (1.2f));
        };
        g.setFont (F.narrow (12.0f));
        auto top = leg.removeFromTop (leg.getHeight() * 0.5f);
        sym (top.removeFromLeft (16.0f).withSizeKeepingCentre (14.0f, 10.0f), false);
        g.drawText ("LINE PRE POWERAMP", top.withTrimmedLeft (6.0f), Justification::centredLeft);
        sym (leg.removeFromLeft (16.0f).withSizeKeepingCentre (14.0f, 10.0f), true);
        g.drawText ("LINE POST POWERAMP", leg.withTrimmedLeft (6.0f), Justification::centredLeft);
    }
    else if (shownModel == 0)
    {
        g.setFont (F.narrow (13.0f));
        g.drawText ("BRIGHT", bright.getBounds().toFloat().withY ((float) bright.getY() - 18.0f).withHeight (16.0f).expanded (20.0f, 0), Justification::centred);
    }

    // model logo in the stripe band: white letters with a black outline
    {
        auto lr = logoArea.toFloat();
        const String w1 = shownModel == 1 ? "CREAM" : shownModel == 2 ? "METAL" : shownModel == 3 ? "BASS" : "CRUNCH";
        const String w2 = shownModel == 1 ? "MACHINE" : "MASTER";
        auto line = [&] (const String& t, Rectangle<float> r)
        {
            // italic heavy letters, white with a black outline, as big as the area allows
            Font f = F.anton (r.getHeight() * 1.18f);
            const float w = GlyphArrangement::getStringWidth (f, t);
            if (w > r.getWidth()) f = f.withHorizontalScale (r.getWidth() / w);
            Path p; GlyphArrangement ga;
            ga.addLineOfText (f, t, 0.0f, 0.0f);
            ga.createPath (p);
            p.applyTransform (AffineTransform::shear (-0.12f, 0.0f));
            auto pb = p.getBounds();
            p.applyTransform (AffineTransform::translation (r.getCentreX() - pb.getCentreX(), r.getCentreY() - pb.getCentreY()));
            g.setColour (Colours::black); g.strokePath (p, PathStrokeType (7.0f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (Colours::white); g.fillPath (p);
            g.setColour (Colours::black.withAlpha (0.8f)); g.strokePath (p, PathStrokeType (1.0f));
        };
        auto top = lr.removeFromTop (lr.getHeight() * 0.6f);
        line (w1, top);
        line (w2, lr.withSizeKeepingCentre (lr.getWidth() * 0.8f, lr.getHeight()));
    }

    // power rocker
    {
        auto pw = powerArea.toFloat();
        g.setColour (ink); g.setFont (F.narrow (14.0f));
        g.drawText ("ON", pw.withHeight (18.0f).translated (0, -22.0f), Justification::centred);
        g.drawText ("POWER", pw.withY (pw.getBottom() + 6.0f).withHeight (18.0f).expanded (20.0f, 0), Justification::centred);
        auto pled = Rectangle<float> (6.0f, 6.0f).withCentre ({ pw.getX() + 4.0f, pw.getY() - 13.0f });
        g.setColour (Colour (0xffff3b22)); g.fillEllipse (pled);
        g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (pw, 3.0f);
        auto rock = pw.reduced (5.0f);
        g.setGradientFill (ColourGradient (Colour (0xff3a3c40), rock.getX(), rock.getY(), Colour (0xff0e0e10), rock.getX(), rock.getBottom(), false));
        g.fillRoundedRectangle (rock, 2.0f);
        g.setColour (Colours::white.withAlpha (0.15f)); g.drawHorizontalLine ((int) rock.getCentreY(), rock.getX() + 3.0f, rock.getRight() - 3.0f);
    }

    // model selector label on the lid
    g.setColour (ink.withAlpha (0.55f));
    g.setFont (F.narrow (12.0f));
    g.drawText ("MODEL", modelSel.getBounds().toFloat().translated (-64.0f, 0.0f).withWidth (56.0f), Justification::centredRight);
}

void MastersEditor::paint (Graphics& g)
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
    paintCard (g, cInfo, "INSIDE", true, false);
    {
        g.setColour (ui::textDim); g.setFont (F.interMed (12.0f));
        g.drawFittedText (modelBlurb (shownModel), cInfo.reduced (16, 12).withTrimmedTop (32), Justification::topLeft, 5, 1.0f);
    }
    paintCard (g, cCab, "CAB", true, false);
    {
        const String ir = proc.getIrName();
        g.setColour (ui::textDim); g.setFont (F.interMed (11.5f));
        g.drawText (ir.isEmpty() ? String ("no IR loaded") : ir, irButton.getBounds().translated (irButton.getWidth() + 12, 0).withWidth (150),
                    Justification::centredLeft, true);
        auto lb = lid.getBounds();
        g.setFont (F.interBold (10.0f));
        g.drawText ("LID", lb.withX (lb.getX() - 40).withWidth (34), Justification::centredRight);
        g.setFont (F.interMed (10.5f));
        g.drawText ("SHUT", lb.withY (lb.getBottom()).withHeight (14).removeFromLeft (40), Justification::centredLeft);
        g.drawText ("OPEN", lb.withY (lb.getBottom()).withHeight (14).removeFromRight (40), Justification::centredRight);
    }
    paintCard (g, cRoom, {}, true, false);
}

void MastersEditor::layoutPanel()
{
    const int m = shownModel;
    // big knobs (with their 0-10 scale) and small ones (no scale), the way each panel has them
    std::vector<FaceKnob*> knobs;
    std::vector<bool> big;
    std::vector<Component*> sws;
    switch (m)
    {
        case 1:  knobs = { &gain, &master };                      big = { true, true }; break;
        case 2:  knobs = { &gain, &mid, &bass, &treble, &master }; big = { true, false, false, false, true }; break;
        case 3:  knobs = { &gain, &tone, &master };                big = { true, true, true }; sws = { &bassBoost, &midBoost, &trebBoost, &post }; break;
        default: knobs = { &gain, &bass, &mid, &treble, &master }; big = { true, false, false, false, true }; sws = { &bright }; break;
    }
    for (auto* c : std::initializer_list<Component*> { &gain, &bass, &mid, &treble, &tone, &master, &bright, &trebBoost, &midBoost, &bassBoost, &post })
        c->setVisible (std::find (knobs.begin(), knobs.end(), c) != knobs.end() || std::find (sws.begin(), sws.end(), c) != sws.end());

    auto pc = panel.reduced (24, 0);
    jackPos = pc.removeFromLeft (100).getCentre().withY (panel.getY() + panel.getHeight() * 66 / 100);
    powerArea = Rectangle<int> (34, 50).withCentre (pc.removeFromRight (90).getCentre().translated (0, 10));
    logoArea = pc.removeFromRight (m == 3 ? 260 : 300).withTrimmedTop (panel.getHeight() * 56 / 100).withTrimmedBottom (16).reduced (6, 4);
    if (m == 3) pc.removeFromRight (0);
    // knob row
    const int knobY = panel.getY() + panel.getHeight() * 52 / 100;
    int x = pc.getX();
    // spread the row over the free width (the Bass keeps room for its PRE / POST legend)
    int used = 0;
    for (size_t i = 0; i < knobs.size(); ++i) used += big[i] ? (m == 1 ? 230 : 168) : 112;
    const int spare = pc.getWidth() - used - (m == 3 ? 250 : 0);
    const int extra = jlimit (0, 90, spare / jmax (1, (int) knobs.size()));
    x += extra / 2;
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto* k = knobs[i];
        if (big[i])
        {
            k->setGeometry (92, 64.0f, 14.0f, 17.0f);
            k->setScaleLabels (k == &tone ? StringArray { "LOW", " ", " ", " ", " ", "0", " ", " ", " ", " ", "HI" } : StringArray { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" });
            k->setBounds (Rectangle<int> (150, 160).withCentre ({ x + 75, knobY }));
            x += (m == 1 ? 230 : 168) + extra;
        }
        else
        {
            k->setGeometry (62, 40.0f, 0.1f, 15.0f);
            k->setScaleLabels ({ " ", " " });
            k->setBounds (Rectangle<int> (100, 108).withCentre ({ x + 50, knobY + 14 }));
            x += 112 + extra;
        }
        if (i == 0) ledRect = Rectangle<int> (10, 10).withCentre ({ x - (m == 1 ? 40 : 18), panel.getY() + 34 });
    }
    if (m == 3)
    {
        // boosts above the three knobs, pre / post button beside them
        const int by = panel.getY() + 30;
        int i = 0;
        for (auto* s : { &bassBoost, &midBoost, &trebBoost })
            s->setBounds (Rectangle<int> (26, 26).withCentre ({ knobs[(size_t) i++]->getBounds().getCentreX(), by + 6 }));
        post.setBounds (Rectangle<int> (26, 26).withCentre ({ x + 10 - extra / 2, by + 6 }));
        ledRect = Rectangle<int> (10, 10).withCentre ({ gain.getBounds().getX() - 6, panel.getY() + 28 });
    }
    else if (m == 0)
        bright.setBounds (Rectangle<int> (26, 26).withCentre ({ (mid.getBounds().getCentreX() + treble.getBounds().getCentreX()) / 2, panel.getY() + 34 }));
}

void MastersEditor::resized()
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

    // ---- the unit: the portable half-rack box, lid seen from the front, then the front panel
    unit = stage.reduced (28, 12);
    lidArea = unit.withHeight (96);
    panel = unit.withTrimmedTop (lidArea.getHeight() + 6).reduced (0, 4);
    modelSel.setBounds (lidArea.withTrimmedLeft (lidArea.getWidth() - 470).withWidth (400).withHeight (30).translated (0, 4));
    layoutPanel();

    // ---- control strip
    auto s = getLocalBounds().withTop (stage.getBottom()).reduced (14, 10);
    cInfo = s.removeFromLeft (360); s.removeFromLeft (10);
    cRoom = s.removeFromRight (250); s.removeFromRight (10);
    cCab = s;
    {
        auto c = cCab.reduced (16, 12); c.removeFromTop (34);
        cabSel.setBounds (c.removeFromTop (32));
        c.removeFromTop (14);
        auto row = c.removeFromTop (28);
        irButton.setBounds (row.removeFromLeft (90).withSizeKeepingCentre (90, 26));
        lid.setBounds (row.removeFromRight (240).withTrimmedLeft (44).withSizeKeepingCentre (196, 24));
    }
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, 100);
}
