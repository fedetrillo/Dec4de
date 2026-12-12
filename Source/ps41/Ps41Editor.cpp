#include "Ps41Editor.h"
#include <Ps41Data.h>

using namespace juce;

namespace
{
    // the front as rendered in Blender at 2x: plate 2164 x 576 (panel 1082 x 288), knob strip 128 frames of 212 x 212
    const Image& plateImage()
    {
        static const Image img = ImageCache::getFromMemory (Ps41Data::ps41_plate_jpg, Ps41Data::ps41_plate_jpgSize);
        return img;
    }
    const Image& knobStrip()
    {
        static const Image img = ImageCache::getFromMemory (Ps41Data::ps41_knob_strip_png, Ps41Data::ps41_knob_strip_pngSize);
        return img;
    }
    constexpr int kKnobFrames = 128, kKnobFramePx = 212;

    const Colour ink      (0xff16171a);
    const Colour inkSoft  (0xff3a3c40);
    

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
    // legend and the zero dot are printed on the rendered plate; only the value on hover
    if (hover || slider.isMouseButtonDown())
    {
        auto& F = ui::Fonts::get();
        const auto k = slider.getBounds().toFloat();
        auto lab = getLocalBounds().toFloat().withTop (k.getBottom() + 2.0f);
        g.setColour (inkSoft);
        g.setFont (F.interMed (11.5f));
        g.drawText (String (slider.getValue(), 1), lab.withTrimmedTop (34.0f).withHeight (14.0f), Justification::centredTop, false);
    }
}

void Ps41Knob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider&)
{
    // one frame of the Blender knob (shadow included), centred on the slider
    const auto& strip = knobStrip();
    const int frame = jlimit (0, kKnobFrames - 1, roundToInt (pos * (float) (kKnobFrames - 1)));
    const auto dst = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).withSizeKeepingCentre (106.0f, 106.0f);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImage (strip, dst.getX(), dst.getY(), dst.getWidth(), dst.getHeight(), 0, frame * kKnobFramePx, kKnobFramePx, kKnobFramePx);
}

namespace
{
    constexpr int kBaseH = 406, kDrawerH = 438;   // same drawer as DIC4DE / B1-15R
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
      roomAtt (p.apvts, "roomon", roomToggle),
      advPanel (p.apvts, p.adv, p.limitGR)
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

Ps41Editor::~Ps41Editor() { setLookAndFeel (nullptr); }

void Ps41Editor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (1320, open ? kBaseH + kDrawerH : kBaseH);
}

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

void Ps41Editor::mouseDown (const MouseEvent& e)
{
    if (lampRect().expanded (14.0f).contains (e.position))
        setParam ("bypass", proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f ? 0.0f : 1.0f);
}

void Ps41Editor::paintPanel (Graphics& g)
{
    // the front rendered in Blender (aluminium, legends, jack, lamp bezel); lamp and LED states drawn on top
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (pf.expanded (3.0f).translated (0, -1.0f), 4.0f);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.setOpacity (1.0f);   // drawImage uses the current colour's alpha
    g.drawImage (plateImage(), pf, RectanglePlacement::stretchToFit);

    // ACTIVE lamp: the render shows it lit; bypassed = dark jewel
    const bool bypass = proc.apvts.getRawParameterValue ("bypass")->load() > 0.5f;
    auto led = lampRect();
    if (bypass)
    {
        auto j = led.reduced (1.0f);
        g.setGradientFill (ColourGradient (Colour (0xff6a2a22), j.getX() + 5, j.getY() + 5, Colour (0xff230805), j.getRight(), j.getBottom(), true));
        g.fillEllipse (j);
        g.setColour (Colours::white.withAlpha (0.35f)); g.fillEllipse (Rectangle<float> (5.0f, 3.5f).withCentre ({ j.getX() + 7.0f, j.getY() + 6.0f }));
    }
    else
    {
        g.setColour (Colour (0xffff4a2e).withAlpha (0.18f)); g.fillEllipse (led.expanded (9.0f));
    }

    // DRIVE LED glows with the clipping
    {
        auto d = Rectangle<float> (11, 11).withCentre ({ led.getCentreX(), led.getBottom() + 74.0f });
        const float lv = bypass ? 0.0f : jlimit (0.0f, 1.0f, (driveLv - 0.45f) * 2.2f);
        if (lv > 0.02f)
        {
            const Colour c (0xffff4a2e);
            g.setColour (c.withAlpha (0.4f * lv)); g.fillEllipse (d.expanded (6.0f * lv));
            g.setGradientFill (ColourGradient (Colour (0xffffc8b8).withAlpha (lv), d.getX() + 3, d.getY() + 3, c.withAlpha (lv), d.getRight(), d.getBottom(), true));
            g.fillEllipse (d);
        }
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

    paintCard (g, cRoom, {}, true, false);
}

void Ps41Editor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (320);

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
    // presets on top, the tuner strip under them
    auto tcol = t.withSizeKeepingCentre (jmin (320, t.getWidth()), 60);
    auto pa = tcol.removeFromTop (32);
    tuner.mini.setBounds (tcol.removeFromBottom (22));
    tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (jmax (stage.getHeight(), 340)));
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    auto sg = stage.reduced (18, 16);
    advButton.setBounds (sg.removeFromRight (40));
    sg.removeFromRight (10);
    cRoom = sg.removeFromRight (140);
    sg.removeFromRight (12);
    advPanel.setBounds (getLocalBounds().withTop (kBaseH));
    panel = sg;
    auto pp = panel.reduced (16, 14);
    leftArea = pp.removeFromLeft (100);
    lampArea = pp.removeFromRight (84);
    knobArea = pp;
    brandRect = knobArea.removeFromTop (96);
    knobArea.removeFromTop (8);
    const int w = knobArea.getWidth() / Ps41Processor::kNumKnobs;
    auto ka = knobArea;
    for (auto& k : knobs)
    {
        k->knobDiameter = jmin (112, w - 18);
        k->setBounds (ka.removeFromLeft (w).withHeight (ka.getHeight()));
    }

    // ROOM as a vertical card to the right of the front
    auto rb = cRoom.reduced (12, 12);
    roomToggle.setBounds (rb.removeFromTop (30).withSizeKeepingCentre (96, 26));
    rb.removeFromTop (14);
    roomMix.setBounds (rb.removeFromTop (110).withSizeKeepingCentre (80, 100));
    rb.removeFromTop (10);
    roomSize.setBounds (rb.removeFromTop (110).withSizeKeepingCentre (80, 100));
}
