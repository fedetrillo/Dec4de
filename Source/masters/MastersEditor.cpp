#include "MastersEditor.h"

using namespace juce;

namespace
{
    // accent per model: legends band and the model name
    const Colour crunchOrange (0xffe8862e);
    const Colour creamCream (0xffeadcb0);
    const Colour metalRed (0xffd8402a);
    const Colour bassBlue (0xff3f8fd0);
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
    auto r = getLocalBounds().toFloat();
    // LED above the button
    auto led = Rectangle<float> (9.0f, 9.0f).withCentre ({ r.getCentreX(), r.getY() + 6.0f });
    const bool on = getToggleState();
    if (on) { g.setColour (Colour (0xffff3b22).withAlpha (0.35f)); g.fillEllipse (led.expanded (5.0f)); }
    g.setColour (Colour (0xff050505)); g.fillEllipse (led.expanded (2.0f));
    g.setColour (on ? Colour (0xffff5a3a) : Colour (0xff3a0f0a)); g.fillEllipse (led);
    auto b = r.withTrimmedTop (18.0f).reduced (2.0f);
    g.setColour (Colour (0xff0a0a0b)); g.fillRoundedRectangle (b, 2.5f);
    g.setColour (Colour (0xff3a3c40)); g.drawRoundedRectangle (b, 2.5f, 1.0f);
    const bool in = on || down;
    auto cap = b.reduced (in ? 6.0f : 4.0f).translated (0.0f, in ? 1.5f : -1.0f);
    g.setColour (Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (cap.translated (1.0f, in ? 1.0f : 3.0f), 2.0f);
    g.setGradientFill (ColourGradient (Colour (in ? 0xff1d1e20 : 0xff46484d), cap.getX(), cap.getY(), Colour (0xff141516), cap.getRight(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 2.0f);
    if (! in) { g.setColour (Colours::white.withAlpha (0.2f)); g.drawHorizontalLine ((int) cap.getY() + 1, cap.getX() + 2.0f, cap.getRight() - 2.0f); }
    if (over) { g.setColour (Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (b, 2.5f); }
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
    return shownModel == 1 ? creamCream : shownModel == 2 ? metalRed : shownModel == 3 ? bassBlue : crunchOrange;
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
    repaint (valveWin.expanded (4));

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
    // dark smoked window with the two valves behind it; they glow with the drive
    auto w = valveWin.toFloat();
    g.setColour (Colour (0xff040404)); g.fillRoundedRectangle (w.expanded (3.0f), 5.0f);
    g.setGradientFill (ColourGradient (Colour (0xff17110d), w.getX(), w.getY(), Colour (0xff070605), w.getX(), w.getBottom(), false));
    g.fillRoundedRectangle (w, 4.0f);
    const float glow = jlimit (0.0f, 1.0f, 0.35f + 0.65f * std::sqrt (jlimit (0.0f, 1.0f, drvLv * 0.6f)));
    for (int i = 0; i < 2; ++i)
    {
        const bool power = i == 1 && shownModel != 2;
        auto slot = w.withTrimmedLeft (w.getWidth() * (i == 0 ? 0.08f : 0.54f)).withWidth (w.getWidth() * 0.38f).reduced (0.0f, 10.0f);
        auto bulb = slot.withSizeKeepingCentre (power ? 40.0f : 34.0f, slot.getHeight() - 22.0f).withY (slot.getY());
        // heater glow
        auto heat = Rectangle<float> (14.0f, 10.0f).withCentre ({ bulb.getCentreX(), bulb.getBottom() - bulb.getHeight() * 0.32f });
        g.setGradientFill (ColourGradient (Colour (0xffff7a26).withAlpha (0.55f * glow), heat.getCentreX(), heat.getCentreY(),
                                           Colour (0x00ff7a26), heat.getCentreX() + 34.0f, heat.getCentreY(), true));
        g.fillEllipse (heat.expanded (30.0f, 26.0f));
        // glass
        Path p; p.addRoundedRectangle (bulb.getX(), bulb.getY(), bulb.getWidth(), bulb.getHeight(), bulb.getWidth() * 0.5f, bulb.getWidth() * 0.5f, true, true, false, false);
        g.setColour (Colours::white.withAlpha (0.07f)); g.fillPath (p);
        g.setColour (Colours::white.withAlpha (0.25f)); g.strokePath (p, PathStrokeType (1.0f));
        // plates
        auto pl = bulb.reduced (bulb.getWidth() * 0.26f, bulb.getHeight() * 0.18f).withTrimmedBottom (bulb.getHeight() * 0.12f);
        g.setColour (Colour (0xff5a5d62)); g.fillRect (pl);
        g.setColour (Colour (0xff2c2e31)); g.drawRect (pl, 1.0f);
        g.setColour (Colour (0xffff8a3a).withAlpha (0.9f * glow)); g.fillRect (heat.reduced (3.0f, 3.5f));
        // base
        g.setColour (Colour (0xff15161a)); g.fillRect (bulb.withTop (bulb.getBottom()).withHeight (6.0f).reduced (2.0f, 0.0f));
        g.setColour (ink.withAlpha (0.7f));
        g.setFont (ui::Fonts::get().narrow (12.0f));
        g.drawText (valveName (shownModel, i), slot.withTop (slot.getBottom() - 14.0f).expanded (6.0f, 0.0f), Justification::centred);
    }
}

void MastersEditor::paintUnit (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const Colour ac = accent();

    // rack rails behind the unit
    auto rk = rack.toFloat();
    for (auto x : { rk.getX(), rk.getRight() - 26.0f })
    {
        auto rail = Rectangle<float> (x, rk.getY(), 26.0f, rk.getHeight());
        g.setGradientFill (ColourGradient (Colour (0xff3a3c40), rail.getX(), 0, Colour (0xff1c1d20), rail.getRight(), 0, false));
        g.fillRect (rail);
        g.setColour (Colour (0xff0d0d0e));
        for (float yy = rail.getY() + 10.0f; yy < rail.getBottom() - 6.0f; yy += 22.0f)
            g.fillRoundedRectangle (Rectangle<float> (10.0f, 6.0f).withCentre ({ rail.getCentreX(), yy }), 2.0f);
    }

    // the faceplate: black anodised, with ears and screws
    auto u = unit.toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (u.translated (0, 8).expanded (4), 6.0f);
    g.setGradientFill (ColourGradient (Colour (0xff1e1f22), u.getX(), u.getY(), Colour (0xff0e0e10), u.getX(), u.getBottom(), false));
    g.fillRoundedRectangle (u, 4.0f);
    g.setColour (Colour (0xff34363a)); g.drawRoundedRectangle (u, 4.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.05f));
    for (int i = 0; i < 40; ++i) g.drawHorizontalLine ((int) (u.getY() + 4 + i * (u.getHeight() - 8) / 40.0f), u.getX() + 4, u.getRight() - 4);
    for (auto x : { u.getX() + 20.0f, u.getRight() - 20.0f })
        for (auto y : { u.getY() + 22.0f, u.getBottom() - 22.0f })
        {
            auto s = Rectangle<float> (14.0f, 14.0f).withCentre ({ x, y });
            g.setGradientFill (ColourGradient (Colour (0xffc8ccd0), s.getX(), s.getY(), Colour (0xff55585c), s.getRight(), s.getBottom(), false));
            g.fillEllipse (s);
            g.setColour (Colour (0xff222326)); g.drawLine (s.getX() + 3, s.getCentreY(), s.getRight() - 3, s.getCentreY(), 1.6f);
        }

    // label strip: wordmark, model name, model selector
    auto ls = labelStrip.toFloat();
    g.setColour (ac); g.fillRect (ls.removeFromBottom (3.0f));
    {
        auto l = labelStrip.toFloat().reduced (8.0f, 4.0f);
        auto left = l.removeFromLeft (520.0f);
        g.setColour (ac);
        drawTracked (g, "M4ST3RS", left.removeFromLeft (190.0f), F.anton (40.0f), 0.08f, Justification::centredLeft);
        g.setColour (ink);
        drawTracked (g, modelLabel (shownModel), left, F.wide (17.0f), 0.18f, Justification::centredLeft);
        g.setColour (ink.withAlpha (0.55f));
        g.setFont (F.narrow (12.0f));
        g.drawText ("MODEL", modelSel.getBounds().toFloat().translated (-64.0f, 0.0f).withWidth (56.0f), Justification::centredRight);
    }

    // cells, split by thin printed lines
    g.setColour (ink.withAlpha (0.25f));
    for (auto* c : { &cellKnobs, &cellSw, &cellValves, &cellPower })
        if (c->getWidth() > 0) g.drawVerticalLine (c->getX(), (float) panel.getY() + 10.0f, (float) panel.getBottom() - 10.0f);

    // input jack
    {
        const auto c = cellJack.toFloat().getCentre().translated (0, 6);
        g.setColour (ink); g.setFont (F.narrow (15.0f));
        g.drawText ("INPUT", Rectangle<float> (100, 18).withCentre (c.translated (0, -54)), Justification::centred);
        g.setColour (Colour (0xff0b0b0c)); g.fillEllipse (Rectangle<float> (64, 64).withCentre (c));
        g.setGradientFill (ColourGradient (Colour (0xffe9ecef), c.x - 20, c.y - 20, Colour (0xff6c7075), c.x + 20, c.y + 20, false));
        g.fillEllipse (Rectangle<float> (50, 50).withCentre (c));
        g.setColour (Colour (0xff1a1a1b)); g.fillEllipse (Rectangle<float> (30, 30).withCentre (c));
        g.setColour (Colour (0xff050505)); g.fillEllipse (Rectangle<float> (16, 16).withCentre (c));
    }

    // switch legends
    {
        g.setColour (ink); g.setFont (F.narrow (13.0f));
        auto lab = [&] (Component& b, const String& t)
        {
            if (b.isVisible()) g.drawFittedText (t, b.getBounds().withY (b.getBottom() + 4).withHeight (30).expanded (14, 0), Justification::centredTop, 2);
        };
        lab (bright, "BRIGHT");
        lab (trebBoost, "TREBLE\nBOOST");
        lab (midBoost, "MID\nBOOST");
        lab (bassBoost, "BASS\nBOOST");
        lab (post, "PRE / POST\nPOWER AMP");
    }

    paintValves (g);

    // power LED + legend
    {
        auto c = cellPower.toFloat().getCentre();
        auto led = Rectangle<float> (12.0f, 12.0f).withCentre (c.translated (0, -14));
        g.setColour (Colour (0xff22ff55).withAlpha (0.25f)); g.fillEllipse (led.expanded (6.0f));
        g.setColour (Colour (0xff050505)); g.fillEllipse (led.expanded (2.0f));
        g.setColour (Colour (0xff3cff6a)); g.fillEllipse (led);
        g.setColour (ink); g.setFont (F.narrow (13.0f));
        g.drawText ("POWER", led.withY (led.getBottom() + 8.0f).withHeight (16.0f).expanded (30.0f, 0), Justification::centred);
    }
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
    std::vector<Component*> knobs, sws;
    switch (m)
    {
        case 1:  knobs = { &gain, &master }; break;
        case 2:  knobs = { &gain, &mid, &master, &bass, &treble }; break;
        case 3:  knobs = { &gain, &tone, &master }; sws = { &trebBoost, &midBoost, &bassBoost, &post }; break;
        default: knobs = { &gain, &bass, &mid, &treble, &master }; sws = { &bright }; break;
    }
    for (auto* c : std::initializer_list<Component*> { &gain, &bass, &mid, &treble, &tone, &master, &bright, &trebBoost, &midBoost, &bassBoost, &post })
        c->setVisible (std::find (knobs.begin(), knobs.end(), c) != knobs.end() || std::find (sws.begin(), sws.end(), c) != sws.end());

    auto pc = panel;
    cellJack = pc.removeFromLeft (130);
    cellPower = pc.removeFromRight (90);
    cellValves = pc.removeFromRight (230);
    cellSw = sws.empty() ? Rectangle<int>() : pc.removeFromRight (jmax (110, (int) sws.size() * 78));
    cellKnobs = pc;
    {
        const int kw = 108;
        auto row = cellKnobs.reduced (14, 0);
        const int total = kw * (int) knobs.size();
        row = row.withSizeKeepingCentre (jmin (row.getWidth(), total + 40 * ((int) knobs.size() - 1)), row.getHeight());
        const int slot = row.getWidth() / jmax (1, (int) knobs.size());
        for (auto* k : knobs) k->setBounds (row.removeFromLeft (slot).withSizeKeepingCentre (kw, kw + 8).translated (0, 4));
    }
    if (! sws.empty())
    {
        auto row = cellSw.reduced (10, 0);
        const int slot = row.getWidth() / (int) sws.size();
        for (auto* s : sws) s->setBounds (row.removeFromLeft (slot).withSizeKeepingCentre (40, 58).translated (0, -10));
    }
    valveWin = cellValves.reduced (20, 26);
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

    // ---- the unit: a 19" faceplate on rack rails
    rack = stage.reduced (14, 18);
    unit = rack.reduced (0, 46);
    auto ub = unit.reduced (40, 10);
    labelStrip = ub.removeFromTop (56);
    modelSel.setBounds (labelStrip.withTrimmedLeft (labelStrip.getWidth() - 400).withSizeKeepingCentre (400, 32).translated (0, -2));
    panel = ub.reduced (0, 4);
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
