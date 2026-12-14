#include "Tube2Editor.h"
#include "Tube2Img.h"

using namespace juce;

namespace
{
    constexpr int kBaseH = 494, kDrawerH = 438;   // same drawer as DIC4DE
    const Colour amber     (0xffffa23a);
    const Colour amberDark (0xffa4500e);
    const Colour chanCol[3] { Colour (0xff4fc36b), Colour (0xffffb43a), Colour (0xffff4a2e) };   // green / amber / red LEDs
    constexpr int kFrames = 64, kFrame = 132;   // knob film strip: 64 frames of 132 x 132 (66 px at 1x)

    Image loadImg (const char* name)
    {
        int size = 0;
        if (auto* data = Tube2Img::getNamedResource (name, size))
            return ImageFileFormat::loadFrom (data, (size_t) size);
        return {};
    }
    // the knob was rendered on its own and its border differs from the panel by a few levels:
    // fade each frame's outer 12 px (at 2x) into the panel so no square shows around it
    Image feather (const Image& im, int fh)
    {
        if (im.isNull()) return im;
        Image out (Image::ARGB, im.getWidth(), im.getHeight(), true);
        Image::BitmapData src (im, Image::BitmapData::readOnly), dst (out, Image::BitmapData::writeOnly);
        constexpr int kF = 12;
        const int w = im.getWidth();
        for (int y = 0; y < im.getHeight(); ++y)
        {
            const int fy = y % fh, dy = jmin (fy, fh - 1 - fy);
            for (int x = 0; x < w; ++x)
            {
                const int d = jmin (dy, jmin (x, w - 1 - x));
                const float a = d >= kF ? 1.0f : (float) d / (float) kF;
                dst.setPixelColour (x, y, src.getPixelColour (x, y).withMultipliedAlpha (a * a * (3.0f - 2.0f * a)));
            }
        }
        return out;
    }
}

// ============================================================ LID slider
void Tube2LidSlider::Lnf::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&)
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
Tube2LidSlider::Tube2LidSlider (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::LinearHorizontal);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    addAndMakeVisible (slider);
}
Tube2LidSlider::~Tube2LidSlider() { slider.setLookAndFeel (nullptr); }

Tube2Editor::Tube2Editor (Tube2Processor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      vol1 (p.apvts, "vol1"), gain2 (p.apvts, "gain2"), vol2 (p.apvts, "vol2"),
      gain3 (p.apvts, "gain3"), voice3 (p.apvts, "voice3"), vol3 (p.apvts, "vol3"),
      bass (p.apvts, "bass"), mid (p.apvts, "mid"), treble (p.apvts, "treble"),
      master (p.apvts, "master"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabmodel", { "SIM", "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      lid (p.apvts, "lid"),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuit) while playing. Exports always render in HQ. Off = about half the CPU.");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    cabToggle.setTooltip ("On: speaker emulation (SIM), a cab voicing or an IR. Off: the dry line out, for an amp + cab.");
    lid.slider.setTooltip ("Lid: left = a lid shut in front of the speaker, right = open. Works on every cab, IR included");
    voice3.setTooltip ("Lead voicing: sweeps the bridged-T in front of the lead filter (mids forward at 0, scooped and brighter at 10)");

    panelImg = loadImg ("panel_jpg");
    knobImg = feather (loadImg ("knob_strip_jpg"), kFrame);
    for (auto* k : { &vol1, &gain2, &vol2, &gain3, &voice3, &vol3, &bass, &mid, &treble, &master })
        k->onValueChange = [this, k] { repaint (k->getBounds()); };

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &vol1, &gain2, &vol2, &gain3, &voice3, &vol3, &bass, &mid, &treble, &master,
             &roomMix, &roomSize, &roomToggle, &cabToggle, &cabType, &irButton, &lid })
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
    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit about -10 dBFS");
    autoBtn.onClick = [this] { proc.startAutoInput(); };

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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) Tube2Processor::cabIR));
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
    tuner.attach (*this);
    startTimerHz (30);
}

Tube2Editor::~Tube2Editor() { setLookAndFeel (nullptr); }

void Tube2Editor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (1320, open ? kBaseH + kDrawerH : kBaseH);
}

void Tube2Editor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void Tube2Editor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (valveRect.expanded (6));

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
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
    dim (cabToggle.getToggleState(), { &cabType, &irButton, &lid });

    const int ch = jlimit (0, 2, (int) proc.apvts.getRawParameterValue ("channel")->load());
    if (ch != shownCh)
    {
        shownCh = ch;
        repaint (body);
    }
}

void Tube2Editor::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 3; ++i)
        if (headRect[i].contains (e.getPosition()))
            if (auto* prm = proc.apvts.getParameter ("channel"))
            {
                prm->beginChangeGesture();
                prm->setValueNotifyingHost (prm->convertTo0to1 ((float) i));
                prm->endChangeGesture();
                repaint (body);
            }
}

void Tube2Editor::mouseMove (const MouseEvent& e)
{
    bool over = false;
    for (int i = 0; i < 3; ++i) over = over || headRect[i].contains (e.getPosition());
    setMouseCursor (over ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

void Tube2Editor::paintValve (Graphics& g, Rectangle<float> r)
{
    // a 12AX7 behind a window in the panel: glows warmer with the output level
    g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (r.expanded (5.0f), 8.0f);
    const float lv = jlimit (0.0f, 1.0f, outLv * 2.5f);
    auto glass = r.reduced (r.getWidth() * 0.22f, 4.0f);
    const float glow = 0.55f + 0.45f * lv;
    g.setGradientFill (ColourGradient (amber.withAlpha (0.55f * glow), glass.getCentreX(), glass.getBottom() - glass.getHeight() * 0.35f,
                                       Colours::transparentBlack, glass.getCentreX(), glass.getY(), true));
    g.fillRoundedRectangle (glass.expanded (glass.getWidth() * 0.5f, 0.0f), glass.getWidth() * 0.5f);
    g.setColour (Colour (0x30ffffff)); g.fillRoundedRectangle (glass, glass.getWidth() * 0.45f);
    g.setColour (Colour (0x80ffffff)); g.drawRoundedRectangle (glass, glass.getWidth() * 0.45f, 1.0f);
    // plates and heaters
    auto plates = glass.reduced (glass.getWidth() * 0.18f, glass.getHeight() * 0.22f);
    g.setColour (Colour (0xff4a4b4e)); g.fillRect (plates.removeFromLeft (plates.getWidth() * 0.42f));
    g.fillRect (plates.removeFromRight (plates.getWidth() * 0.72f));
    for (int i = 0; i < 2; ++i)
    {
        const float x = glass.getX() + glass.getWidth() * (0.35f + 0.3f * (float) i);
        g.setColour (amber.withMultipliedBrightness (glow)); g.fillEllipse (x - 2.5f, glass.getBottom() - glass.getHeight() * 0.3f, 5.0f, 5.0f);
    }
}

void Tube2Editor::paintBody (Graphics& g)
{
    // front panel: the Blender render (brushed steel, printing, LED bezels), then the live parts
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (panelF.translated (0, 6), 10.0f);
    if (panelImg.isValid())
    {
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (panelF, 9.0f);
        g.reduceClipRegion (clip);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (panelImg, panelF);
    }
    paintValve (g, valveRect.toFloat());

    // channel LED: the lens of the active channel lights up
    const int ch = jlimit (0, 2, (int) proc.apvts.getRawParameterValue ("channel")->load());
    {
        auto led = ledRect[ch].toFloat();
        const Colour c = chanCol[ch];
        g.setGradientFill (ColourGradient (c.withAlpha (0.45f), led.getCentreX(), led.getCentreY(),
                                           c.withAlpha (0.0f), led.getCentreX() + 11.0f, led.getCentreY(), true));
        g.fillEllipse (led.expanded (6.0f));
        g.setGradientFill (ColourGradient (c.brighter (0.6f), led.getX() + 3, led.getY() + 3, c, led.getRight(), led.getBottom(), true));
        g.fillEllipse (led);
    }

    // knobs: the film-strip frame for each value
    if (knobImg.isValid())
    {
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        for (auto* k : { &vol1, &gain2, &vol2, &gain3, &voice3, &vol3, &bass, &mid, &treble, &master })
        {
            const int i = jlimit (0, kFrames - 1, roundToInt ((float) k->valueToProportionOfLength (k->getValue()) * (float) (kFrames - 1)));
            g.drawImage (knobImg.getClippedImage ({ 0, i * kFrame, kFrame, kFrame }), k->getBounds().toFloat());
        }
    }
}

void Tube2Editor::paint (Graphics& g)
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

    g.drawImageAt (tolex, stage.getX(), stage.getY());
    paintBody (g);

    // strip
    g.setColour (Colour (0xff111214)); g.fillRect (Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
    g.setColour (ui::textDim);
    drawTracked (g, "LID", lidLabel.toFloat(), F.interBold (11.0f), 0.2f, Justification::centredLeft);
    g.setFont (F.interMed (10.5f));
    g.drawText ("SHUT", lid.getBounds().withY (lid.getBottom() + 2).withHeight (14), Justification::centredLeft);
    g.drawText ("OPEN", lid.getBounds().withY (lid.getBottom() + 2).withHeight (14), Justification::centredRight);
}

void Tube2Editor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (244);
    if (tolex.getWidth() != stage.getWidth() || tolex.getHeight() != stage.getHeight())
        tolex = makeTolex (stage.getWidth(), stage.getHeight());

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
    // presets on top, the tuner strip under them
    auto tcol = t.withSizeKeepingCentre (jmin (320, t.getWidth()), 60);
    presetArea = tcol.removeFromTop (32);
    tuner.mini.setBounds (tcol.removeFromBottom (22));
    tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (jmax (stage.getHeight(), 340)));
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // ---- the preamp: brand, valve window and channel switch on the left, four knob groups
    body = stage.reduced (18, 14).withTrimmedBottom (4);
    auto bb = body.reduced (16, 14);
    auto left = bb.removeFromLeft (170);
    brandRect = left.removeFromTop (84).withSizeKeepingCentre (170, 84);
    left.removeFromTop (10);
    valveRect = left.reduced (0, 10).withSizeKeepingCentre (60, jmin (left.getHeight() - 20, 100));
    bb.removeFromLeft (16);
    controlPlate = bb;
    panelF = body.toFloat().expanded (4.0f);   // the render covers body.expanded (4): 1292 x 220 (2584 x 440 at 2x)

    // groups: CLEAN (1 knob), CRUNCH (2), LEAD (3), EQ (4) -> 10 knob slots plus the gaps
    auto k = controlPlate;
    const int gap = 12, slot = (k.getWidth() - 3 * gap) / 10;
    Tube2Knob* groups[4][4] { { &vol1 }, { &gain2, &vol2 }, { &gain3, &voice3, &vol3 }, { &bass, &mid, &treble, &master } };
    const int counts[4] { 1, 2, 3, 4 };
    for (int i = 0; i < 4; ++i)
    {
        auto gr = k.removeFromLeft (slot * counts[i]);
        if (i < 3) k.removeFromLeft (gap);
        groupRect[i] = gr.reduced (2, 0);
        auto inner = gr.reduced (0, 8);
        headRect[i] = inner.removeFromTop (30).reduced (8, 0);
        if (i < 3) ledRect[i] = Rectangle<int> (10, 10).withCentre ({ headRect[i].getX() + 15, headRect[i].getCentreY() });
        inner.removeFromTop (4);
        for (int j = 0; j < counts[i]; ++j)
        {
            auto sl = inner.removeFromLeft (slot);
            groups[i][j]->setBounds (Rectangle<int> (66, 66).withCentre ({ sl.getCentreX(), sl.getY() + jmin (slot, 120) / 2 }));
        }
    }

    // ---- control strip
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    advPanel.setBounds (getLocalBounds().withTop (kBaseH));
    cRoom = s.removeFromLeft (300); s.removeFromLeft (10);
    cCab = s;
    constexpr int kH = 100;
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (14);
    auto irRow = cb.removeFromTop (26);
    irButton.setBounds (irRow.removeFromLeft (84));
    irRow.removeFromLeft (8);
    auto lidArea = irRow.removeFromRight (jmin (220, irRow.getWidth() / 2));
    irNameRect = irRow;
    lidLabel = lidArea.removeFromLeft (34);
    lid.setBounds (lidArea);
}
