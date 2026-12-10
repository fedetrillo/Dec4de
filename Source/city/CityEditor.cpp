#include "CityEditor.h"

using namespace juce;

namespace
{
    const Colour ink      (0xff16171a);
    const Colour inkSoft  (0xff3a3c40);
    const Colour cream    (0xffe9e3d3);

    Image makeCreamTolex (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.fillAll (cream);
        Random rnd (11);
        for (int y = 0; y < h; y += 3)
            for (int x = (y / 3) % 2 ? 1 : 0; x < w; x += 3)
            {
                const float v = rnd.nextFloat();
                g.setColour (v > 0.5f ? Colour (0xfff7f3e8).withAlpha (0.6f * v) : Colour (0xffbdb5a2).withAlpha (0.5f * (1.0f - v)));
                g.fillRect (x, y, 2, 2);
            }
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), 0, 0, Colours::black.withAlpha (0.22f), 0, (float) h, false));
        g.fillAll();
        return img;
    }

    // wheat / black basket-weave grille cloth (fine rows of tan dashes, offset every row)
    Image makeCloth (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.fillAll (Colour (0xff1a1511));
        Random rnd (3);
        for (int y = 0, row = 0; y < h; y += 5, ++row)
            for (int x = (row % 2) * 3; x < w; x += 6)
            {
                const float v = 0.85f + 0.3f * rnd.nextFloat();
                g.setColour (Colour (0xffb89c72).withMultipliedBrightness (v));
                g.fillRoundedRectangle ((float) x, (float) y + 0.5f, 4.2f, 3.4f, 1.2f);
                g.setColour (Colour (0xff6e5a40).withMultipliedBrightness (v));
                g.fillRect ((float) x, (float) y + 3.0f, 4.2f, 0.9f);
            }
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.05f), 0, 0, Colours::black.withAlpha (0.30f), 0, (float) h, false));
        g.fillAll();
        return img;
    }

    Image makeBrushed (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        ColourGradient base (Colour (0xffe8eaec), 0, 0, Colour (0xffc4c8cd), 0, (float) h, false);
        base.addColour (0.45, Colour (0xffd6d9dc));
        g.setGradientFill (base);
        g.fillAll();
        Random rnd (5);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; )
            {
                const int len = 40 + rnd.nextInt (260);
                g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.012f + 0.03f * rnd.nextFloat()));
                g.drawHorizontalLine (y, (float) x, (float) jmin (w, x + len));
                x += len;
            }
        // soft sheen across the plate
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.0f), 0, 0, Colours::white.withAlpha (0.18f), (float) w * 0.35f, 0, false));
        g.fillRect (0, 0, w / 3, h);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.18f), (float) w * 0.33f, 0, Colours::white.withAlpha (0.0f), (float) w * 0.7f, 0, false));
        g.fillRect (w / 3, 0, w / 2, h);
        return img;
    }

    // chrome hex nut on a black rubber washer, as on the 70s panel
    void drawJack (Graphics& g, Rectangle<float> j, bool lit)
    {
        const auto c = j.getCentre();
        const float R = j.getWidth() * 0.5f;
        g.setColour (Colours::black.withAlpha (0.30f)); g.fillEllipse (j.expanded (R * 0.18f).translated (1.5f, 2.5f));
        g.setColour (Colour (0xff141414)); g.fillEllipse (j.expanded (R * 0.16f));
        g.setColour (Colour (0xff2c2c2c)); g.drawEllipse (j.expanded (R * 0.10f), 1.0f);
        Path hex;
        for (int i = 0; i < 6; ++i)
        {
            const float a = 0.25f + (float) i * MathConstants<float>::pi / 3.0f;
            const Point<float> pt (c.x + R * 0.92f * std::cos (a), c.y + R * 0.92f * std::sin (a));
            if (i == 0) hex.startNewSubPath (pt); else hex.lineTo (pt);
        }
        hex.closeSubPath();
        ColourGradient cg (Colour (0xfffbfcfd), c.x - R, c.y - R, Colour (0xff70757b), c.x + R, c.y + R, false);
        cg.addColour (0.45, Colour (0xffc9cdd2));
        cg.addColour (0.55, Colour (0xff9da2a8));
        g.setGradientFill (cg); g.fillPath (hex);
        g.setColour (Colour (0xff4d5156)); g.strokePath (hex, PathStrokeType (0.9f));
        // sleeve and hole
        g.setGradientFill (ColourGradient (Colour (0xff7d8288), c.x - R, c.y - R, Colour (0xfff0f2f4), c.x + R, c.y + R, false));
        g.fillEllipse (Rectangle<float> (R * 1.18f, R * 1.18f).withCentre (c));
        g.setColour (Colour (0xff040404)); g.fillEllipse (Rectangle<float> (R * 0.86f, R * 0.86f).withCentre (c));
        if (lit)
        {
            g.setColour (Colour (0xffd23a22).withAlpha (0.28f)); g.drawEllipse (j.expanded (R * 0.36f), 3.0f);
            g.setColour (Colour (0xffd23a22)); g.drawEllipse (j.expanded (R * 0.26f), 1.8f);
        }
    }
}


// ============================================================ CityKnob
CityKnob::CityKnob (AudioProcessorValueTreeState& s, const String& id, const String& l)
    : label (l), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.addMouseListener (this, false);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
CityKnob::~CityKnob() { slider.setLookAndFeel (nullptr); }

void CityKnob::resized()
{
    slider.setBounds (getLocalBounds().removeFromTop (knobDiameter + 16).withSizeKeepingCentre (knobDiameter + 16, knobDiameter + 16));
}

void CityKnob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const auto k = slider.getBounds().toFloat();
    // the little white dot printed at zero
    const float a0 = MathConstants<float>::pi * 1.2f;
    auto dot = k.getCentre().getPointOnCircumference (knobDiameter * 0.5f + 7.0f, a0);
    g.setColour (ink); g.drawEllipse (Rectangle<float> (6.0f, 7.0f).withCentre (dot), 1.6f);

    auto lab = getLocalBounds().toFloat().withTop (k.getBottom() + 2.0f);
    g.setColour (ink);
    g.setFont (F.interMed (14.5f).withExtraKerningFactor (0.03f));
    g.drawFittedText (label, lab.withHeight (32.0f).toNearestInt(), Justification::centredTop, 2, 1.0f);
    if (hover || slider.isMouseButtonDown())
    {
        g.setColour (inkSoft);
        g.setFont (F.interMed (11.5f));
        g.drawText (String (slider.getValue(), 1), lab.withTrimmedTop (34.0f).withHeight (14.0f), Justification::centredTop, false);
    }
}

void CityKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (8.0f);
    const auto c = area.getCentre();
    const float R = area.getWidth() * 0.5f;
    const float ang = a0 + pos * (a1 - a0);

    // body: a round skirt with a tapered pointer (the classic pointer knob of the era)
    auto shape = [&] (float r)
    {
        Path p;
        p.addEllipse (Rectangle<float> (r * 1.48f, r * 1.48f).withCentre (c));
        Path beak;
        beak.startNewSubPath (c.x - r * 0.42f, c.y);
        beak.quadraticTo (c.x - r * 0.30f, c.y - r * 0.78f, c.x - r * 0.10f, c.y - r * 0.99f);
        beak.quadraticTo (c.x, c.y - r * 1.04f, c.x + r * 0.10f, c.y - r * 0.99f);
        beak.quadraticTo (c.x + r * 0.30f, c.y - r * 0.78f, c.x + r * 0.42f, c.y);
        beak.closeSubPath();
        p.addPath (beak);
        p.applyTransform (AffineTransform::rotation (ang, c.x, c.y));
        return p;
    };

    // contact shadow on the panel
    {
        auto sh = shape (R);
        sh.applyTransform (AffineTransform::translation (3.5f, 6.0f));
        g.setColour (Colours::black.withAlpha (0.32f));
        g.fillPath (sh);
        auto sh2 = shape (R * 1.03f);
        sh2.applyTransform (AffineTransform::translation (1.5f, 3.0f));
        g.setColour (Colours::black.withAlpha (0.25f));
        g.fillPath (sh2);
    }
    // skirt (lower, wider) then the moulded top
    auto skirt = shape (R);
    g.setGradientFill (ColourGradient (Colour (0xff3a3b3d), c.x - R, c.y - R, Colour (0xff050505), c.x + R * 0.6f, c.y + R, false));
    g.fillPath (skirt);
    g.setColour (Colour (0xff000000)); g.strokePath (skirt, PathStrokeType (1.0f));

    Path top; top.addEllipse (Rectangle<float> (R * 1.18f, R * 1.18f).withCentre (c));
    ColourGradient tg (Colour (0xff2c2d30), c.x - R * 0.7f, c.y - R * 0.8f, Colour (0xff0a0a0b), c.x + R * 0.5f, c.y + R * 0.7f, false);
    tg.addColour (0.35, Colour (0xff1c1d1f));
    g.setGradientFill (tg);
    g.fillPath (top);
    g.setColour (Colours::white.withAlpha (0.10f)); g.strokePath (top, PathStrokeType (1.0f));

    // glossy bakelite highlights
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.34f), c.x - R * 0.35f, c.y - R * 0.45f,
                                       Colours::transparentWhite, c.x - R * 0.05f, c.y - R * 0.05f, true));
    g.fillEllipse (Rectangle<float> (R * 0.85f, R * 0.55f).withCentre ({ c.x - R * 0.22f, c.y - R * 0.28f }));
    g.setColour (Colours::white.withAlpha (0.06f));
    g.fillEllipse (Rectangle<float> (R * 0.70f, R * 0.70f).withCentre (c));

    // engraved white line along the pointer
    const auto tip = c.getPointOnCircumference (R * 0.80f, ang), inner = c.getPointOnCircumference (R * 0.30f, ang);
    g.setColour (Colour (0xffe9e6dc));
    g.drawLine ({ inner, tip }, 2.4f);
}

CityEditor::CityEditor (CityProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      normal (p.apvts, "normal", "NORMAL\nVOLUME"), brilliant (p.apvts, "brilliant", "BRILLIANT\nVOLUME"),
      bass (p.apvts, "bass", "BASS"), middle (p.apvts, "middle", "MIDDLE"),
      treble (p.apvts, "treble", "TREBLE"), presence (p.apvts, "presence", "PRESENCE"),
      sag (p.apvts, "sag", "SAG"), roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      ratDist (p.apvts, "ratdist", "DISTORTION"), ratFilt (p.apvts, "ratfilter", "FILTER"), ratVol (p.apvts, "ratvol", "VOLUME"),
      roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle), ratAtt (p.apvts, "raton", ratToggle),
      cabGuitar (p.apvts, "cabtype", { "1x12", "2x12", "4x12", "4x12 V30" }, 0),
      cabBass (p.apvts, "cabtype", { "1x15", "2x10", "4x10", "8x10" }, 4),
      cabIr (p.apvts, "cabtype", { "IR" }, 8),
      ratMode (p.apvts, "ratmode", { "RAT2", "TURBO", "DIRTY" }),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    ratToggle.setButtonText ("RAT");
    sag.slider.setTooltip ("How much the supply droops when you dig in (the 450 V rail feeding six EL34s)");


    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &normal, &brilliant, &bass, &middle, &treble, &presence, &sag, &roomMix, &roomSize, &roomToggle, &cabToggle, &ratToggle, &ratMode, &ratDist, &ratFilt, &ratVol, &cabGuitar, &cabBass, &cabIr, &irButton })
        addAndMakeVisible (c);

    prevBtn.getProperties().set ("flat", true);
    nextBtn.getProperties().set ("flat", true);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    presetBox.onChange = [this] { const int i = presetBox.getSelectedItemIndex(); if (i >= 0) proc.setCurrentProgram (i); };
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
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            auto f = fc.getResult();
            if (! f.existsAsFile()) return;
            proc.loadImpulseResponse (f);
            setParam ("cabtype", (float) CityProcessor::cabIR);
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
    startTimerHz (30);
}

CityEditor::~CityEditor() { setLookAndFeel (nullptr); }

void CityEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kBaseW, open ? kBaseH + kDrawerH : kBaseH);
}

void CityEditor::setParam (const char* id, float v)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    repaint();
}

void CityEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2)); repaint (grRect.expanded (2));
    float autoDb;
    if (proc.takeAutoResult (autoDb)) setParam ("input", autoDb);
    const bool listening = proc.isAutoInputRunning();
    if (autoBtn.getButtonText() != (listening ? "LISTEN" : "AUTO")) autoBtn.setButtonText (listening ? "LISTEN" : "AUTO");
    autoBtn.getProperties().set ("active", listening);
    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram()) presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    repaint (toggleRect().expanded (16).toNearestInt());
    auto dim = [] (bool on, std::initializer_list<Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.45f); };
    dim (gateToggle.getToggleState(), { &thrKnob });
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
    dim (ratToggle.getToggleState(), { &ratMode, &ratDist, &ratFilt, &ratVol });
    dim (cabToggle.getToggleState(), { &cabGuitar, &cabBass, &cabIr, &irButton });
    const int jack = (int) proc.apvts.getRawParameterValue ("jack")->load();
    normal.setAlpha (jack == CityProcessor::jackBrilliant ? 0.55f : 1.0f);
    brilliant.setAlpha (jack == CityProcessor::jackNormal ? 0.55f : 1.0f);
}

// jack grid: col 0 = SLAVE (decorative), 1 = ATTEN INPUT, 2 = INPUT; row 0 = NORMAL, 1 = BRILLIANT
Rectangle<float> CityEditor::jackRect (int col, int row) const
{
    // col 3 = the lone jack to the right (decorative), between the rows
    const float d = 44.0f;
    const float cx = (float) jackArea.getX() + 26.0f + (float) col * 76.0f - (col == 3 ? 18.0f : 0.0f);
    const float cy = (float) jackArea.getCentreY() + 4.0f + (col == 3 ? 16.0f : (row == 0 ? -50.0f : 50.0f));
    return Rectangle<float> (d, d).withCentre ({ cx, cy });
}

Rectangle<float> CityEditor::toggleRect() const
{
    return Rectangle<float> (22.0f, 22.0f).withCentre ({ (float) bypassArea.getCentreX(), (float) bypassArea.getCentreY() - 26.0f });
}

void CityEditor::mouseDown (const MouseEvent& e)
{
    const int jack = (int) proc.apvts.getRawParameterValue ("jack")->load();
    const bool atten = proc.apvts.getRawParameterValue ("atten")->load() > 0.5f;
    bool n = jack != CityProcessor::jackBrilliant, b = jack != CityProcessor::jackNormal;
    for (int col = 1; col <= 2; ++col)
        for (int row = 0; row < 2; ++row)
            if (jackRect (col, row).expanded (8.0f).contains (e.position))
            {
                const bool wantAtten = col == 1;
                if (wantAtten != atten) { n = row == 0; b = row == 1; setParam ("atten", wantAtten ? 1.0f : 0.0f); }
                else if (row == 0) n = ! n || ! b;   // toggle this channel, never leave both unplugged
                else               b = ! b || ! n;
                setParam ("jack", (float) (n && b ? CityProcessor::jackBridged : (n ? CityProcessor::jackNormal : CityProcessor::jackBrilliant)));
                return;
            }
    if (toggleRect().expanded (12.0f).contains (e.position))
        setParam ("bypass", proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f ? 0.0f : 1.0f);
}

void CityEditor::paintPanel (Graphics& g)
{
    auto& F = ui::Fonts::get();

    // brushed aluminium control panel with screen-printed black legends
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (pf.expanded (3.0f).translated (0, -1.0f), 4.0f);
    g.setColour (Colour (0xffd6d9dc)); g.fillRect (panel);
    g.setOpacity (1.0f);
    g.drawImageAt (brushed, panel.getX(), panel.getY());
    g.setColour (Colour (0xff8d9196)); g.drawRoundedRectangle (pf.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.6f)); g.drawHorizontalLine (panel.getY() + 1, pf.getX() + 3, pf.getRight() - 3);
    for (auto pt : { pf.getTopLeft().translated (9, 9), pf.getTopRight().translated (-9, 9), pf.getBottomLeft().translated (9, -9), pf.getBottomRight().translated (-9, -9) })
    {
        g.setColour (Colour (0xff6a6e73)); g.fillEllipse (Rectangle<float> (7, 7).withCentre (pt));
        g.setColour (Colour (0xffe6e8ea)); g.drawLine (pt.x - 2.5f, pt.y, pt.x + 2.5f, pt.y, 1.0f);
    }

    // jacks with the screen-printed legend: NORMAL above, BRILLIANT below, SLAVE / INPUT written downwards
    const int jack = (int) proc.apvts.getRawParameterValue ("jack")->load();
    const bool atten = proc.apvts.getRawParameterValue ("atten")->load() > 0.5f;
    const bool n = jack != CityProcessor::jackBrilliant, b = jack != CityProcessor::jackNormal;
    {
        auto J = [this] (int c, int r) { return jackRect (c, r); };
        g.setColour (ink);
        g.setFont (F.interMed (16.0f));
        auto top = Point<float> (J (1, 0).getCentreX(), J (1, 0).getY() - 22.0f), bot = Point<float> (J (1, 1).getCentreX(), J (1, 1).getBottom() + 22.0f);
        g.drawText ("NORMAL", Rectangle<float> (90, 18).withCentre (top), Justification::centred, false);
        g.drawText ("BRILLIANT", Rectangle<float> (100, 18).withCentre (bot), Justification::centred, false);
        g.drawLine (top.x - 38, top.y, J (0, 0).getCentreX() + 12, J (0, 0).getY() + 2, 1.0f);
        g.drawLine (top.x + 38, top.y, J (2, 0).getCentreX() - 12, J (2, 0).getY() + 2, 1.0f);
        g.drawLine (bot.x - 44, bot.y, J (0, 1).getCentreX() + 12, J (0, 1).getBottom() - 2, 1.0f);
        g.drawLine (bot.x + 44, bot.y, J (2, 1).getCentreX() - 12, J (2, 1).getBottom() - 2, 1.0f);
        // ATTEN INPUT between the middle jacks, with short ticks
        const float midY = (J (1, 0).getCentreY() + J (1, 1).getCentreY()) * 0.5f;
        g.setFont (F.interMed (13.0f));
        g.drawText ("ATTEN", Rectangle<float> (70, 15).withCentre ({ J (1, 0).getCentreX(), midY - 8 }), Justification::centred, false);
        g.drawText ("INPUT", Rectangle<float> (70, 15).withCentre ({ J (1, 0).getCentreX(), midY + 7 }), Justification::centred, false);
        g.drawVerticalLine ((int) J (1, 0).getCentreX(), J (1, 0).getBottom() + 4, midY - 16);
        g.drawVerticalLine ((int) J (1, 0).getCentreX(), midY + 15, J (1, 1).getY() - 4);
        // vertical words
        auto vertical = [&] (const String& w, float x)
        {
            g.setFont (F.interMed (12.0f));
            const float step = 12.0f, y0 = midY - step * (float) (w.length() - 1) * 0.5f;
            for (int i = 0; i < w.length(); ++i)
                g.drawText (String::charToString (w[i]), Rectangle<float> (14, 13).withCentre ({ x, y0 + step * (float) i }), Justification::centred, false);
        };
        vertical ("SLAVE", (J (0, 0).getRight() + J (1, 0).getX()) * 0.5f + 2.0f);
        vertical ("INPUT", (J (1, 0).getRight() + J (2, 0).getX()) * 0.5f + 2.0f);
    }
    for (int col = 0; col < 3; ++col)
        for (int row = 0; row < 2; ++row)
        {
            const bool plugged = col > 0 && (col == 1) == atten && (row == 0 ? n : b);
            drawJack (g, jackRect (col, row), plugged);
        }

    // name above the knobs: wide 70s face, solid black
    {
        auto br = brandRect.toFloat();
        auto f = F.wide (62.0f).withHorizontalScale (1.1f).withExtraKerningFactor (0.03f);
        GlyphArrangement ga; ga.addLineOfText (f, String (CharPointer_UTF8 ("S\xc3\x98UND  C1TY  120B")), 0, 0);
        Path word; ga.createPath (word);
        auto bb = word.getBounds();
        const float fit = jmin (1.0f, br.getWidth() / (bb.getWidth() + 8.0f));
        word.applyTransform (AffineTransform::scale (fit).translated (br.getCentreX() - bb.getCentreX() * fit, br.getCentreY() - bb.getCentreY() * fit));
        g.setColour (ink);
        for (float dx = 0.0f; dx <= 3.0f; dx += 0.5f)     // faux bold: widen the stems sideways, keep the S open
        {
            g.fillPath (word, AffineTransform::translation (dx - 1.5f, 0.0f));
            g.strokePath (word, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (dx - 1.5f, 0.0f));
        }
    }

    // pilot lamp (click to bypass) and the model plate
    const bool bypass = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    auto led = toggleRect();
    g.setColour (Colours::black.withAlpha (0.3f)); g.fillEllipse (led.expanded (7.0f).translated (1.0f, 2.0f));
    g.setGradientFill (ColourGradient (Colour (0xfff3f4f5), led.getX() - 6, led.getY() - 6, Colour (0xff6a6e73), led.getRight() + 6, led.getBottom() + 6, false));
    g.fillEllipse (led.expanded (7.0f));
    g.setGradientFill (ColourGradient (Colour (0xff6a6e73), led.getX() - 3, led.getY() - 3, Colour (0xffe9ebed), led.getRight() + 3, led.getBottom() + 3, false));
    g.fillEllipse (led.expanded (3.0f));
    if (! bypass)
    {
        g.setColour (Colour (0xffff4a2e).withAlpha (0.30f)); g.fillEllipse (led.expanded (12.0f));
        g.setGradientFill (ColourGradient (Colour (0xffffc8b8), led.getX() + 4, led.getY() + 4, Colour (0xffb81a0a), led.getRight(), led.getBottom(), true));
    }
    else
        g.setGradientFill (ColourGradient (Colour (0xff7a3028), led.getX() + 4, led.getY() + 4, Colour (0xff2e0a06), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colours::white.withAlpha (0.6f)); g.fillEllipse (Rectangle<float> (6.0f, 4.5f).withCentre ({ led.getX() + 7.0f, led.getY() + 6.5f }));
    g.setColour (ink);
    g.setFont (F.interMed (12.5f));
    g.drawFittedText ("MARK 4\nCUSTOM\nBUILT", Rectangle<float> (90, 48).withCentre ({ led.getCentreX(), led.getBottom() + 46.0f }).toNearestInt(), Justification::centred, 3, 1.0f);
}

void CityEditor::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    g.fillAll (ui::bg);
    g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, 0, Colour (0xff141517), 0, (float) topBar.getBottom(), false));
    g.fillRect (topBar);
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth());
    paintMakerLogo (g, logoSlot.toFloat());
    paintMeter (g, inMeter, inLv);
    paintMeter (g, outMeter, outLv);
    g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (grRect.toFloat(), 1.5f);
    g.setColour (ui::hair);
    g.drawVerticalLine (gateToggle.getX() - 20, (float) topBar.getY() + 20, (float) topBar.getBottom() - 20);

    g.setGradientFill (ColourGradient (Colour (0xff1b1c1f), 0, (float) stage.getY(), Colour (0xff121315), 0, (float) stage.getBottom(), false));
    g.fillRect (stage);
    paintPanel (g);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cRat, {}, true, false);
    paintCard (g, cPower, "POWER", true, false);
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    g.setColour (ui::textDim);
    g.setFont (F.interMed (12.0f));

    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
    g.setColour (ui::textDim);
    drawTracked (g, "GUITAR", guitarLabel.toFloat(), F.interBold (10.5f), 0.1f, Justification::centredLeft);
    drawTracked (g, "BASS", bassLabel.toFloat(), F.interBold (10.5f), 0.1f, Justification::centredLeft);
}

void CityEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (330);

    auto t = topBar.reduced (20, 8);
    logoSlot = t.removeFromLeft (128);
    t.removeFromLeft (20);
    sizeBtn.setBounds (t.removeFromRight (20).withSizeKeepingCentre (18, 18));
    t.removeFromRight (10);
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
    t.removeFromRight (12);
    highCut.setBounds (t.removeFromRight (66).withSizeKeepingCentre (66, 76));
    lowCut.setBounds (t.removeFromRight (66).withSizeKeepingCentre (66, 76));
    t.removeFromRight (12);
    hqToggle.setBounds (t.removeFromRight (70).withSizeKeepingCentre (70, 24));
    t.removeFromRight (14);
    auto pa = t.withSizeKeepingCentre (jmin (320, t.getWidth()), 36);
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // the aluminium front panel fills the stage
    panel = stage.reduced (18, 16);
    brushed = makeBrushed (panel.getWidth(), panel.getHeight());
    auto pp = panel.reduced (20, 12);
    jackArea = pp.removeFromLeft (250);
    pp.removeFromLeft (6);
    bypassArea = pp.removeFromRight (92);
    pp.removeFromRight (10);
    knobArea = pp;
    brandRect = knobArea.removeFromTop (84);
    knobArea.removeFromTop (2);
    const int w = knobArea.getWidth() / 6;
    for (auto* k : { &normal, &brilliant, &bass, &middle, &treble, &presence })
    {
        k->knobDiameter = jmin (128, w - 20);
        k->setBounds (knobArea.removeFromLeft (w).withHeight (knobArea.getHeight()));
    }

    auto st = Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (st.removeFromRight (40));
    st.removeFromRight (10);
    drawer = getLocalBounds().withTop (kBaseH);
    advPanel.setBounds (drawer);
    cRat = st.removeFromLeft (330); st.removeFromLeft (10);
    cPower = st.removeFromLeft (120); st.removeFromLeft (10);
    cRoom = st.removeFromLeft (210); st.removeFromLeft (10);
    cCab = st;
    constexpr int kH = 100;
    {
        auto b = layoutCardHeader (cPower, nullptr, 0, nullptr, 0);
        sag.setBounds (b.withSizeKeepingCentre (76, kH));
    }
    layoutRow (layoutCardHeader (cRat, &ratToggle, 84, &ratMode, 190), { &ratDist, &ratFilt, &ratVol }, 84, kH);
    {
    }
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    cb.removeFromTop (4);
    auto gRow = cb.removeFromTop (28);
    guitarLabel = gRow.removeFromLeft (62);
    cabGuitar.setBounds (gRow);
    cb.removeFromTop (8);
    auto bRow = cb.removeFromTop (28);
    bassLabel = bRow.removeFromLeft (62);
    cabBass.setBounds (bRow);
    cb.removeFromTop (8);
    auto irRow = cb.removeFromTop (28);
    irRow.removeFromLeft (62);
    cabIr.setBounds (irRow.removeFromLeft (70));
    irRow.removeFromLeft (8);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (10);
}
