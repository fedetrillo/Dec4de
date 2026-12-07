#include "Ps41Editor.h"

using namespace juce;

namespace
{
    const Colour ink      (0xff16171a);
    const Colour inkSoft  (0xff3a3c40);
    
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


// ============================================================ Ps41Knob
Ps41Knob::Ps41Knob (AudioProcessorValueTreeState& s, const String& id, const String& l)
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
Ps41Knob::~Ps41Knob() { slider.setLookAndFeel (nullptr); }

void Ps41Knob::resized()
{
    slider.setBounds (getLocalBounds().removeFromTop (knobDiameter + 16).withSizeKeepingCentre (knobDiameter + 16, knobDiameter + 16));
}

void Ps41Knob::paint (Graphics& g)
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

void Ps41Knob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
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

namespace
{
    const char* kKnobLabels[Ps41Processor::kNumKnobs] { "PRE-AMP", "BUZZ", "PUNCH", "CRUNCH", "DRIVE", "LOW", "HIGH", "LEVEL" };
    const char* kKnobTips[Ps41Processor::kNumKnobs] {
        "Pre-Amp: gain of the first op-amp stage, soft-clipped by its feedback diodes",
        "Buzz: low-end of the second stage (a Baxandall bass control inside its loop): the loose speaker buzz",
        "Punch: mid-band boost / cut of the third stage, from scooped to honking",
        "Crunch: treble-weighted gain into the first rail clipper (potted section, circuit guessed)",
        "Drive: gain of the second rail clipper (potted section, circuit guessed)",
        "Low: bass boost / cut of the active tone stage",
        "High: treble boost / cut of the active tone stage",
        "Level: the output level pot" };
}

Ps41Editor::Ps41Editor (Ps41Processor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuit) while playing. Exports always render in HQ. Off = about half the CPU.");
    roomToggle.setButtonText ("ROOM");

    for (int i = 0; i < Ps41Processor::kNumKnobs; ++i)
    {
        knobs[i] = std::make_unique<Ps41Knob> (p.apvts, Ps41Processor::kKnobIds[i], kKnobLabels[i]);
        knobs[i]->slider.setTooltip (kKnobTips[i]);
        addAndMakeVisible (*knobs[i]);
    }

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &roomMix, &roomSize, &roomToggle })
        addAndMakeVisible (c);

    prevBtn.getProperties().set ("flat", true);
    nextBtn.getProperties().set ("flat", true);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    presetBox.onChange = [this] { const int i = presetBox.getSelectedItemIndex(); if (i >= 0 && i != proc.getCurrentProgram()) proc.setCurrentProgram (i); };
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

    setSize (1320, 600);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    startTimerHz (30);
}

Ps41Editor::~Ps41Editor() { setLookAndFeel (nullptr); }

void Ps41Editor::setParam (const char* id, float v)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    repaint();
}

void Ps41Editor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    driveLv = jmax (proc.drive.load(), driveLv * 0.8f);
    repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2)); repaint (grRect.expanded (2));
    repaint (lampArea);
    float autoDb;
    if (proc.takeAutoResult (autoDb)) setParam ("input", autoDb);
    const bool listening = proc.isAutoInputRunning();
    if (autoBtn.getButtonText() != (listening ? "LISTEN" : "AUTO")) autoBtn.setButtonText (listening ? "LISTEN" : "AUTO");
    autoBtn.getProperties().set ("active", listening);
    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram()) presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    auto dim = [] (bool on, std::initializer_list<Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.45f); };
    dim (gateToggle.getToggleState(), { &thrKnob });
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
    const bool byp = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    for (auto& k : knobs) k->setAlpha (byp ? 0.6f : 1.0f);
}

Rectangle<float> Ps41Editor::lampRect() const
{
    return Rectangle<float> (22.0f, 22.0f).withCentre ({ (float) lampArea.getCentreX(), (float) lampArea.getY() + 64.0f });
}

Rectangle<float> Ps41Editor::mixSwitchRect() const
{
    return Rectangle<float> (40.0f, 64.0f).withCentre ({ (float) leftArea.getCentreX(), (float) leftArea.getY() + 196.0f });
}

void Ps41Editor::mouseDown (const MouseEvent& e)
{
    if (lampRect().expanded (14.0f).contains (e.position))
        setParam ("bypass", proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f ? 0.0f : 1.0f);
    else if (mixSwitchRect().expanded (6.0f).contains (e.position))
        setParam ("mix", proc.apvts.getRawParameterValue ("mix")->load() > 0.5f ? 0.0f : 1.0f);
}

void Ps41Editor::paintPanel (Graphics& g)
{
    auto& F = ui::Fonts::get();

    // brushed aluminium front with screen-printed black legends (the C1TY 120B panel)
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (pf.expanded (3.0f).translated (0, -1.0f), 4.0f);
    g.drawImageAt (brushed, panel.getX(), panel.getY());
    g.setColour (Colour (0xff8d9196)); g.drawRoundedRectangle (pf.reduced (0.5f), 3.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.6f)); g.drawHorizontalLine (panel.getY() + 1, pf.getX() + 3, pf.getRight() - 3);
    for (auto pt : { pf.getTopLeft().translated (9, 9), pf.getTopRight().translated (-9, 9), pf.getBottomLeft().translated (9, -9), pf.getBottomRight().translated (-9, -9) })
    {
        g.setColour (Colour (0xff6a6e73)); g.fillEllipse (Rectangle<float> (7, 7).withCentre (pt));
        g.setColour (Colour (0xffe6e8ea)); g.drawLine (pt.x - 2.5f, pt.y, pt.x + 2.5f, pt.y, 1.0f);
    }

    // left: the INPUT jack and the MIX 50/50 bat switch
    {
        auto la = leftArea.toFloat();
        const Point<float> jc (la.getCentreX(), la.getY() + 70.0f);
        g.setColour (ink);
        g.setFont (F.interMed (15.0f));
        g.drawText ("INPUT", Rectangle<float> (100, 18).withCentre (jc.translated (0, -42.0f)), Justification::centred, false);
        drawJack (g, Rectangle<float> (44, 44).withCentre (jc), true);
        g.setColour (ink);

        const bool mix = proc.apvts.getRawParameterValue ("mix")->load() > 0.5f;
        auto sw = mixSwitchRect();
        g.setFont (F.interMed (13.0f));
        g.drawText ("MIX 50/50", Rectangle<float> (110, 16).withCentre ({ sw.getCentreX(), sw.getY() - 16.0f }), Justification::centred, false);
        g.setFont (F.interMed (11.0f));
        g.drawText ("ON", Rectangle<float> (40, 13).withCentre ({ sw.getRight() + 16.0f, sw.getY() + 10.0f }), Justification::centred, false);
        g.drawText ("OFF", Rectangle<float> (40, 13).withCentre ({ sw.getRight() + 16.0f, sw.getBottom() - 10.0f }), Justification::centred, false);
        // chrome nut and a bat lever pointing up (on) or down (off)
        const auto c = sw.getCentre();
        g.setColour (Colours::black.withAlpha (0.3f)); g.fillEllipse (Rectangle<float> (30, 30).withCentre (c.translated (1.5f, 2.5f)));
        g.setGradientFill (ColourGradient (Colour (0xfff5f6f7), c.x - 14, c.y - 14, Colour (0xff70757b), c.x + 14, c.y + 14, false));
        g.fillEllipse (Rectangle<float> (28, 28).withCentre (c));
        g.setColour (Colour (0xff4d5156)); g.drawEllipse (Rectangle<float> (28, 28).withCentre (c), 0.8f);
        g.setColour (Colour (0xff1a1a1a)); g.fillEllipse (Rectangle<float> (12, 12).withCentre (c));
        const float dir = mix ? -1.0f : 1.0f;
        const Point<float> tip (c.x, c.y + dir * 28.0f);
        Path lever;
        lever.startNewSubPath (c.x - 3.5f, c.y); lever.lineTo (tip.x - 5.0f, tip.y); lever.lineTo (tip.x + 5.0f, tip.y); lever.lineTo (c.x + 3.5f, c.y); lever.closeSubPath();
        g.setColour (Colours::black.withAlpha (0.25f)); g.fillPath (lever, AffineTransform::translation (2.0f, 3.0f));
        g.setGradientFill (ColourGradient (Colour (0xff8a8f95), c.x - 5, c.y, Colour (0xfff2f3f4), c.x + 2, c.y, false));
        g.fillPath (lever);
        g.setGradientFill (ColourGradient (Colour (0xfffafbfc), tip.x - 4, tip.y - 4, Colour (0xff7d8288), tip.x + 5, tip.y + 5, false));
        g.fillEllipse (Rectangle<float> (13, 13).withCentre (tip));
    }

    // the name above the knobs: wide 70s face, solid black, small subtitle under it
    {
        auto br = brandRect.toFloat();
        auto f = F.wide (60.0f).withHorizontalScale (1.1f).withExtraKerningFactor (0.06f);
        GlyphArrangement ga; ga.addLineOfText (f, "PS4-1", 0, 0);
        Path word; ga.createPath (word);
        auto bb = word.getBounds();
        auto top = br.withTrimmedBottom (20.0f);
        const float fit = jmin (1.0f, top.getHeight() / (bb.getHeight() + 6.0f));
        word.applyTransform (AffineTransform::scale (fit).translated (top.getCentreX() - bb.getCentreX() * fit, top.getCentreY() - bb.getCentreY() * fit));
        g.setColour (ink);
        for (float dx = 0.0f; dx <= 3.0f; dx += 0.5f)
        {
            g.fillPath (word, AffineTransform::translation (dx - 1.5f, 0.0f));
            g.strokePath (word, PathStrokeType (2.6f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (dx - 1.5f, 0.0f));
        }
        drawTracked (g, "PROGRAMMABLE  ANALOG  PREAMP", br.removeFromBottom (18.0f), F.interMed (12.5f), 0.32f, Justification::centred);
    }

    // separator lines between the gain section, the tone section and LEVEL (as grouped on the rack front)
    {
        const float y0 = (float) knobArea.getY() + 8.0f, y1 = (float) knobArea.getBottom() - 30.0f;
        const float w = (float) knobArea.getWidth() / (float) Ps41Processor::kNumKnobs;
        g.setColour (ink.withAlpha (0.35f));
        for (int after : { 5, 7 })
            g.drawVerticalLine ((int) ((float) knobArea.getX() + w * (float) after), y0, y1);
    }

    // right: BYPASS lamp (lit = active, click to bypass) and the DRIVE LED below it
    const bool bypass = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    auto led = lampRect();
    g.setColour (ink);
    g.setFont (F.interMed (13.0f));
    g.drawText ("ACTIVE", Rectangle<float> (90, 16).withCentre ({ led.getCentreX(), led.getY() - 24.0f }), Justification::centred, false);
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

    {
        auto d = Rectangle<float> (12, 12).withCentre ({ led.getCentreX(), led.getBottom() + 74.0f });
        const float lv = jlimit (0.0f, 1.0f, (driveLv - 0.45f) * 2.2f);
        const Colour c (0xffff4a2e);
        if (! bypass && lv > 0.02f) { g.setColour (c.withAlpha (0.4f * lv)); g.fillEllipse (d.expanded (6.0f * lv)); }
        g.setGradientFill (ColourGradient (c.darker (2.2f).interpolatedWith (c.brighter (0.4f), bypass ? 0.0f : lv), d.getX() + 2, d.getY() + 2,
                                           c.darker (3.0f).interpolatedWith (c, bypass ? 0.0f : lv), d.getRight(), d.getBottom(), true));
        g.fillEllipse (d);
        g.setColour (Colour (0xff2a2b2d)); g.drawEllipse (d, 1.0f);
        g.setColour (ink);
        g.setFont (F.interMed (12.0f));
        g.drawText ("DRIVE", Rectangle<float> (80, 14).withCentre ({ d.getCentreX(), d.getY() - 14.0f }), Justification::centred, false);
    }
}

void Ps41Editor::paint (Graphics& g)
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
    if (grLv > 0.0f)
    {
        g.setColour (ui::led);
        g.fillRoundedRectangle (grRect.toFloat().withWidth ((float) grRect.getWidth() * jlimit (0.0f, 1.0f, grLv / 12.0f)), 1.5f);
    }
    g.setColour (ui::hair);
    g.drawVerticalLine (gateToggle.getX() - 20, (float) topBar.getY() + 20, (float) topBar.getBottom() - 20);

    g.setGradientFill (ColourGradient (Colour (0xff1b1c1f), 0, (float) stage.getY(), Colour (0xff121315), 0, (float) stage.getBottom(), false));
    g.fillRect (stage);
    paintPanel (g);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cGuide, "THE CIRCUIT", true, false);
    auto gb = cGuide.reduced (18, 0).withTrimmedTop (36).withTrimmedBottom (10).toFloat();
    g.setColour (ui::textDim);
    g.setFont (F.interMed (13.5f));
    g.drawFittedText ("Three diode-limited op-amp stages (PRE-AMP, BUZZ, PUNCH) into two op-amps driven onto their rails (CRUNCH, DRIVE), "
                      "speaker filters, an active LOW / HIGH stage and LEVEL. The CRUNCH / DRIVE section is potted on the real unit: "
                      "its circuit here is an educated guess. MIX 50/50 blends in the dry signal; the lamp bypasses.",
                      gb.toNearestInt(), Justification::topLeft, 4, 1.0f);
}

void Ps41Editor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (350);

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

    panel = stage.reduced (18, 16);
    brushed = makeBrushed (panel.getWidth(), panel.getHeight());
    auto pp = panel.reduced (20, 14);
    leftArea = pp.removeFromLeft (130);
    pp.removeFromLeft (6);
    lampArea = pp.removeFromRight (96);
    pp.removeFromRight (6);
    knobArea = pp;
    brandRect = knobArea.removeFromTop (96);
    knobArea.removeFromTop (8);
    const int w = knobArea.getWidth() / Ps41Processor::kNumKnobs;
    auto ka = knobArea;
    for (auto& k : knobs)
    {
        k->knobDiameter = jmin (112, w - 22);
        k->setBounds (ka.removeFromLeft (w).withHeight (ka.getHeight()));
    }

    auto st = getLocalBounds().withTop (stage.getBottom()).reduced (14, 10);
    cRoom = st.removeFromLeft (240); st.removeFromLeft (10);
    cGuide = st;
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, 100);
}
