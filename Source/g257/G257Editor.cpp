#include "G257Editor.h"

using namespace juce;
using namespace decade;

namespace
{
    const Colour creamHi  (0xfff1eadb);
    const Colour creamLo  (0xffd9cfb8);
    const Colour creamInk (0xff3a352c);    // dark print on the cream plastic
    const Colour deckC    (0xffe4dbc6);
}

// ---------------------------------------------------------------------------------------------- G257Scale
G257Scale::G257Scale (AudioProcessorValueTreeState& s, const String& id)
    : param (s.getParameter (id)),
      att (*s.getParameter (id), [this] (float v) { value = v; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
    setRepaintsOnMouseActivity (false);
    setMouseCursor (MouseCursor::LeftEdgeResizeCursor);
}

Rectangle<float> G257Scale::track() const
{
    auto b = getLocalBounds().toFloat();
    return b.withTrimmedLeft (190.0f).withTrimmedRight (170.0f).reduced (18.0f, 0.0f);
}

void G257Scale::setFromX (float x)
{
    auto t = track();
    att.setValueAsPartOfGesture (jlimit (0.0f, 100.0f, (x - t.getX()) / t.getWidth() * 100.0f));
}
void G257Scale::mouseDown (const MouseEvent& e) { att.beginGesture(); setFromX ((float) e.x); }
void G257Scale::mouseDrag (const MouseEvent& e) { setFromX ((float) e.x); }
void G257Scale::mouseUp (const MouseEvent&) { att.endGesture(); }
void G257Scale::mouseDoubleClick (const MouseEvent&) { att.setValueAsCompleteGesture (param->convertFrom0to1 (param->getDefaultValue())); }
void G257Scale::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    att.setValueAsCompleteGesture (jlimit (0.0f, 100.0f, value + (w.deltaY > 0 ? 1.0f : -1.0f) * (w.isReversed ? -1.0f : 1.0f)));
}

void G257Scale::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    // chrome strip
    ColourGradient cg (Colour (0xfff7f8f9), 0, b.getY(), Colour (0xff8d9298), 0, b.getBottom(), false);
    cg.addColour (0.18, Colour (0xffdfe2e5));
    cg.addColour (0.5, Colour (0xffb4b9be));
    cg.addColour (0.62, Colour (0xffeef0f2));
    g.setGradientFill (cg); g.fillRoundedRectangle (b, 8.0f);
    g.setColour (Colour (0xff6b7075)); g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);
    // brushed lines
    for (float y = b.getY() + 3.0f; y < b.getBottom() - 3.0f; y += 2.0f)
    {
        g.setColour (Colours::black.withAlpha (0.025f + 0.02f * std::sin (y * 1.7f)));
        g.drawHorizontalLine ((int) y, b.getX() + 4.0f, b.getRight() - 4.0f);
    }

    const Colour ink (0xff15171a);
    g.setColour (ink);
    drawTracked (g, "VOLUME", b.withWidth (190.0f).reduced (22.0f, 0.0f), F.anton (34.0f), 0.08f, Justification::centredLeft);

    auto t = track();
    const float yNum = b.getY() + b.getHeight() * 0.34f;
    const float yTick = b.getY() + b.getHeight() * 0.58f;
    g.setFont (F.anton (30.0f));
    for (int i = 0; i <= 100; i += 2)
    {
        const float x = t.getX() + t.getWidth() * (float) i / 100.0f;
        const bool major = i % 10 == 0;
        g.setColour (ink.withAlpha (major ? 0.95f : 0.55f));
        g.fillRect (Rectangle<float> (major ? 2.2f : 1.2f, major ? 12.0f : 7.0f).withCentre ({ x, yTick - (major ? 0.0f : 2.5f) }));
        if (major)
            g.drawText (String (i), Rectangle<float> (70.0f, 34.0f).withCentre ({ x, yNum }), Justification::centred);
    }
    // the indicator band: black up to the value, red needle at the end
    auto band = Rectangle<float> (t.getX(), yTick + 10.0f, t.getWidth(), 14.0f);
    g.setColour (Colour (0xff3c3f43)); g.fillRect (band);
    g.setColour (Colours::white.withAlpha (0.5f)); g.drawHorizontalLine ((int) band.getBottom(), band.getX(), band.getRight());
    const float xv = t.getX() + t.getWidth() * value / 100.0f;
    g.setColour (Colour (0xff0b0b0c)); g.fillRect (band.withRight (xv));
    g.setColour (Colour (0xffd8261c)); g.fillRect (Rectangle<float> (7.0f, band.getHeight() + 14.0f).withCentre ({ xv, band.getCentreY() - 3.0f }));

    // read-out at the right end (where the real one has its power switch)
    auto ro = b.withLeft (b.getRight() - 170.0f).reduced (24.0f, 16.0f);
    g.setColour (Colour (0xff15171a)); g.fillRoundedRectangle (ro, 6.0f);
    g.setColour (Colour (0xfff2ece0));
    g.setFont (F.anton (40.0f));
    g.drawText (String (roundToInt (value)), ro, Justification::centred);
}

// ---------------------------------------------------------------------------------------------- G257Key
G257Key::G257Key (AudioProcessorValueTreeState& s, const String& id, int md, Colour c, const String& l)
    : mode (md), colour (c), legend (l),
      att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}

void G257Key::mouseDown (const MouseEvent&)
{
    if (mode == 0) att.setValueAsCompleteGesture (0.0f);
    else if (mode == 1) att.setValueAsCompleteGesture (1.0f);
    else att.setValueAsCompleteGesture (on ? 0.0f : 1.0f);
}

void G257Key::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    const bool down = isDown();
    // legend to the left of the key, the key at the right
    auto key = b.removeFromRight (96.0f).reduced (4.0f, 3.0f);
    g.setColour (down ? creamInk : creamInk.withAlpha (0.45f));
    g.setFont (F.anton (30.0f));
    g.drawText (legend, b.withTrimmedRight (16.0f), Justification::centredRight);

    // the slot in the case
    g.setColour (Colour (0xff2a2622)); g.fillRoundedRectangle (key.expanded (3.0f), 6.0f);
    auto cap = key.reduced (2.0f).translated (0.0f, down ? 2.0f : -1.0f).withTrimmedBottom (down ? 2.0f : 0.0f);
    const Colour c = down ? colour.darker (0.1f) : colour;
    g.setGradientFill (ColourGradient (c.brighter (0.35f), cap.getX(), cap.getY(), c.darker (0.35f), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 5.0f);
    g.setColour (Colours::white.withAlpha (down ? 0.15f : 0.45f));
    g.drawHorizontalLine ((int) cap.getY() + 3, cap.getX() + 6.0f, cap.getRight() - 6.0f);
    if (! down) { g.setColour (Colours::black.withAlpha (0.35f)); g.fillRect (cap.withTop (cap.getBottom() - 4.0f).reduced (3.0f, 0.0f)); }
    // a small lamp line on the latched key
    if (down) { g.setColour (Colours::white.withAlpha (0.8f)); g.fillRoundedRectangle (Rectangle<float> (cap.getWidth() * 0.4f, 3.0f).withCentre (cap.getCentre()), 1.5f); }
}

// ---------------------------------------------------------------------------------------------- G257Knob
void G257Knob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const auto c = area.getCentre();
    const float R = jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    auto disc = Rectangle<float> (R * 2.0f, R * 2.0f).withCentre (c);
    g.setColour (Colours::black.withAlpha (0.25f)); g.fillEllipse (disc.translated (2.0f, 5.0f));
    // fluted skirt
    Path skirt;
    const int fl = 24;
    for (int i = 0; i < fl * 2; ++i)
    {
        const float a = (float) i * MathConstants<float>::pi / (float) fl + ang;
        const float rr = R * (i % 2 == 0 ? 1.0f : 0.93f);
        const Point<float> pt (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
        if (i == 0) skirt.startNewSubPath (pt); else skirt.lineTo (pt);
    }
    skirt.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xfff6f0e2), c.x - R, c.y - R, Colour (0xffbdb197), c.x + R, c.y + R, false));
    g.fillPath (skirt);
    g.setColour (Colour (0xff9c917a)); g.strokePath (skirt, PathStrokeType (1.0f));
    auto cap = disc.reduced (R * 0.16f);
    g.setGradientFill (ColourGradient (Colour (0xfffbf7ee), cap.getX(), cap.getY(), Colour (0xffd5cab2), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);
    g.setColour (Colour (0xffa99f86)); g.drawEllipse (cap, 1.0f);
    // red index line
    const auto p0 = c.getPointOnCircumference (R * 0.25f, ang), p1 = c.getPointOnCircumference (R * 0.80f, ang);
    g.setColour (Colour (0xffd8261c)); g.drawLine (p0.x, p0.y, p1.x, p1.y, 4.0f);
}

G257Knob::G257Knob (AudioProcessorValueTreeState& s, const String& id, const String& l)
    : label (l), param (s.getParameter (id)), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) param->convertFrom0to1 (param->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
G257Knob::~G257Knob() { slider.setLookAndFeel (nullptr); }
void G257Knob::resized()
{
    // label to the left, value to the right, the knob as big as the height allows
    auto r = getLocalBounds();
    const int d = jmin (r.getHeight(), r.getWidth() - 180);
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}
void G257Knob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    auto k = slider.getBounds().toFloat();
    g.setColour (creamInk);
    g.setFont (F.anton (30.0f));
    g.drawText (label, b.withRight (k.getX() - 8.0f), Justification::centredRight);
    g.setFont (F.anton (24.0f));
    g.drawText (param->getCurrentValueAsText(), b.withLeft (k.getRight() + 8.0f), Justification::centredLeft);
}

// ---------------------------------------------------------------------------------------------- G257Slide
void G257Slide::Lnf::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider&)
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

G257Slide::G257Slide (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::LinearHorizontal);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    addAndMakeVisible (slider);
}
G257Slide::~G257Slide() { slider.setLookAndFeel (nullptr); }

// ---------------------------------------------------------------------------------------------- editor
G257Editor::G257Editor (G257Processor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      volume (p.apvts, "volume"),
      keyAudio (p.apvts, "tape", 0, Colour (0xff1f8a4c), "AUDIZIONE"),
      keyTape (p.apvts, "tape", 1, Colour (0xffd8281f), "NASTRO"),
      keyEcho (p.apvts, "echoon", 2, Colour (0xffeec21b), "ECO"),
      tapeRec (p.apvts, "taperec", "REC"), tapeWow (p.apvts, "tapewow", "WOW"), tapeHiss (p.apvts, "tapehiss", "HISS"),
      tapeAtt (p.apvts, "tape", tapeToggle),
      echoTime (p.apvts, "echotime", "TIME"), echoRep (p.apvts, "echorep", "REPEATS"), echoMix (p.apvts, "echomix", "MIX"),
      echoAtt (p.apvts, "echoon", echoToggle),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle),
      cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabtype", { "ORIG", "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      lid (p.apvts, "lid"),
      advPanel (p.apvts, p.adv, p.limitGR),
      boostKnob (p.apvts, "boost", "BOOST")
{
    boostKnob.slider.setTooltip ("Boost: a one-transistor booster pedal in front of the Micro jack (LPB-1 circuit, from P1GNO1SE), up to +24 dB. Drives the first 12AX7 into clipping too: more saturation and sustain");
    addAndMakeVisible (boostKnob);
    advButton.onClick = [this] { setAdvanced (! advOpen); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);

    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality: the valves run at 4x instead of 2x. Exports always render in HQ");
    tapeToggle.setButtonText ("TAPE");
    tapeToggle.setTooltip ("Record the guitar onto the G257's tape between the two halves of the amp and play it back: oxide saturation, slow-speed treble loss, head bump, wow and flutter, hiss");
    echoToggle.setButtonText ("ECHO");
    echoToggle.setTooltip ("Tape echo after the speaker, ahead of the room");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    cabToggle.setTooltip ("Off = the output transformer's secondary straight to the DAW, no speaker");
    keyAudio.setTooltip ("AUDIZIONE: the amp alone (Posizione Audio)");
    keyTape.setTooltip ("NASTRO: through the tape (record and play back)");
    keyEcho.setTooltip ("ECO: tape echo on / off");
    volume.setTooltip ("Volume: the 0.5M pot between the two 12AX7 halves, so it is the gain too. Past 60 the second triode and the EL95 clip: a fuzz at 100");
    tapeRec.slider.setTooltip ("Record level into the tape: more = more oxide saturation and squash");
    tapeWow.slider.setTooltip ("Wow and flutter of the transport");
    tapeHiss.slider.setTooltip ("Tape hiss");
    lid.slider.setTooltip ("Lid: left = a lid shut in front of the speaker, right = open. Works on every cab, IR included");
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) G257Processor::cabIR));
                repaint();
            });
    };

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &volume, &keyAudio, &keyTape, &keyEcho,
             &tapeRec, &tapeWow, &tapeHiss, &tapeToggle, &echoTime, &echoRep, &echoMix, &echoToggle,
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

    addAndMakeVisible (sizeBtn);
    sizeBtn.getScale = [this] { return (float) proc.apvts.state.getProperty ("uiScale", 1.0f); };
    sizeBtn.setScale = [this] (float sc) { proc.apvts.state.setProperty ("uiScale", sc, nullptr); setScaleFactor (sc); };
    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    // snapshot / first frame: reels already turning if the tape is on
    reelSpeed = proc.apvts.getRawParameterValue ("tape")->load() > 0.5f ? 1.0f : 0.0f;
    reelAngle = 0.35f;
    startTimerHz (30);
}

G257Editor::~G257Editor() { setLookAndFeel (nullptr); }

void G257Editor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (1440, open ? 1168 : 730);
}

void G257Editor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void G257Editor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    eyeLv = jmax (proc.eye.load(), eyeLv * 0.88f);
    const bool tapeOn = proc.apvts.getRawParameterValue ("tape")->load() > 0.5f;
    reelSpeed += ((tapeOn ? 1.0f : 0.0f) - reelSpeed) * 0.12f;
    if (reelSpeed > 0.001f) { reelAngle += reelSpeed * 0.11f; repaint (deck); }
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (eyeRect.expanded (6));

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

    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &roomMix, (Component*) &roomSize }) c->setAlpha (roomToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &tapeRec, (Component*) &tapeWow, (Component*) &tapeHiss }) c->setAlpha (tapeToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &echoTime, (Component*) &echoRep, (Component*) &echoMix }) c->setAlpha (echoToggle.getToggleState() ? 1.0f : 0.45f);
    const bool cabOn = cabToggle.getToggleState();
    for (auto* c : { (Component*) &cabType, (Component*) &irButton, (Component*) &lid }) c->setAlpha (cabOn ? 1.0f : 0.45f);
}

void G257Editor::paintReel (Graphics& g, Rectangle<float> r, float angle, float fill)
{
    const auto c = r.getCentre();
    const float R = r.getWidth() * 0.5f;
    // clear plastic flange
    g.setColour (Colours::black.withAlpha (0.18f)); g.fillEllipse (r.translated (3.0f, 5.0f));
    g.setColour (Colour (0xffcfd3d4).withAlpha (0.55f)); g.fillEllipse (r);
    g.setColour (Colour (0xff8c9293)); g.drawEllipse (r.reduced (1.0f), 2.0f);
    // tape pack: oxide brown-red
    const float rp = R * fill;
    auto pack = Rectangle<float> (rp * 2.0f, rp * 2.0f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xff6a2a2e), c.x, c.y, Colour (0xff3b1518), c.x + rp, c.y + rp, true));
    g.fillEllipse (pack);
    for (float rr = R * 0.30f; rr < rp; rr += 3.0f)
    {
        g.setColour (Colours::black.withAlpha (0.06f));
        g.drawEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), 0.8f);
    }
    // flange windows (three wide cut-outs show the pack, the plastic between them catches the light)
    for (int k = 0; k < 3; ++k)
    {
        const float a = angle + (float) k * MathConstants<float>::twoPi / 3.0f;
        Path spoke;
        spoke.addRectangle (-R * 0.07f, -R * 0.96f, R * 0.14f, R * 0.66f);
        spoke.applyTransform (AffineTransform::rotation (a).translated (c.x, c.y));
        g.setColour (Colours::white.withAlpha (0.35f)); g.fillPath (spoke);
        g.setColour (Colour (0xff8c9293).withAlpha (0.7f)); g.strokePath (spoke, PathStrokeType (1.0f));
    }
    // hub
    const float rh = R * 0.30f;
    auto hub = Rectangle<float> (rh * 2.0f, rh * 2.0f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xfff4f4f2), hub.getX(), hub.getY(), Colour (0xffb7b9b6), hub.getRight(), hub.getBottom(), false));
    g.fillEllipse (hub);
    g.setColour (Colour (0xff7c8082)); g.drawEllipse (hub, 1.2f);
    for (int k = 0; k < 3; ++k)
    {
        const float a = angle + (float) k * MathConstants<float>::twoPi / 3.0f;
        const auto p = c.getPointOnCircumference (rh * 0.62f, a);
        g.setColour (Colour (0xff595d60)); g.fillEllipse (Rectangle<float> (rh * 0.34f, rh * 0.34f).withCentre (p));
    }
    g.setColour (Colour (0xff2c2e30)); g.fillEllipse (Rectangle<float> (rh * 0.42f, rh * 0.42f).withCentre (c));
}

void G257Editor::paintEye (Graphics& g, Rectangle<float> r)
{
    // the DM70 window: a dark slot with the green fluorescent bar, longer the harder the EL95 grid is driven
    g.setColour (Colour (0xff2a2622)); g.fillRoundedRectangle (r.expanded (4.0f), 10.0f);
    g.setGradientFill (ColourGradient (Colour (0xff0c1210), r.getCentreX(), r.getY(), Colour (0xff040605), r.getCentreX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 8.0f);
    const float lv = jlimit (0.0f, 1.0f, eyeLv);
    const float len = r.getHeight() * (0.18f + 0.72f * lv);
    auto bar = Rectangle<float> (r.getWidth() * 0.42f, len).withCentre ({ r.getCentreX(), r.getBottom() - 10.0f - len * 0.5f });
    const Colour green (0xff3dfca0);
    g.setColour (green.withAlpha (0.18f)); g.fillRoundedRectangle (bar.expanded (8.0f, 6.0f), 10.0f);
    g.setGradientFill (ColourGradient (green.withAlpha (0.95f), bar.getCentreX(), bar.getY(), Colour (0xff169a5c), bar.getCentreX(), bar.getBottom(), false));
    g.fillRoundedRectangle (bar, bar.getWidth() * 0.5f);
    g.setColour (Colours::white.withAlpha (0.08f));
    g.fillRoundedRectangle (r.withWidth (r.getWidth() * 0.3f).reduced (3.0f, 6.0f), 4.0f);
}

void G257Editor::paintCase (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto cr = caseRect.toFloat();
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (cr.translated (0, 8).expanded (2), 26.0f);
    g.setGradientFill (ColourGradient (creamHi, 0, cr.getY(), creamLo, 0, cr.getBottom(), false));
    g.fillRoundedRectangle (cr, 24.0f);
    g.setColour (Colours::white.withAlpha (0.6f)); g.drawRoundedRectangle (cr.reduced (2.0f), 22.0f, 1.5f);
    g.setColour (Colour (0xffa99f86)); g.drawRoundedRectangle (cr, 24.0f, 1.2f);

    // deck: the recessed tray with the reels
    auto dk = deck.toFloat();
    g.setColour (deckC.darker (0.06f)); g.fillRoundedRectangle (dk, 18.0f);
    g.setColour (Colours::black.withAlpha (0.12f)); g.drawRoundedRectangle (dk.reduced (1.0f), 18.0f, 2.0f);
    g.setColour (Colours::white.withAlpha (0.5f)); g.drawHorizontalLine ((int) dk.getBottom() - 1, dk.getX() + 20.0f, dk.getRight() - 20.0f);

    // head cover between the reels
    {
        auto hc = headRect.toFloat();
        g.setColour (Colours::black.withAlpha (0.12f)); g.fillRoundedRectangle (hc.translated (0, 4), 14.0f);
        g.setGradientFill (ColourGradient (creamHi, 0, hc.getY(), creamLo.darker (0.05f), 0, hc.getBottom(), false));
        g.fillRoundedRectangle (hc, 14.0f);
        g.setColour (Colour (0xffb2a88f)); g.drawRoundedRectangle (hc, 14.0f, 1.0f);
    }

    {   // the tape: off the left pack, round the head cover, onto the right pack
        auto L = reelL.toFloat(), R = reelR.toFloat();
        const float yb = dk.getBottom() - 6.0f;
        Path tp;
        tp.startNewSubPath (L.getCentreX() - L.getWidth() * 0.06f, L.getCentreY() + L.getHeight() * 0.30f);
        tp.lineTo (L.getRight() - 8.0f, yb);
        tp.lineTo (R.getX() + 8.0f, yb);
        tp.lineTo (R.getCentreX() + R.getWidth() * 0.06f, R.getCentreY() + R.getHeight() * 0.25f);
        g.setColour (Colour (0xff4a1d20)); g.strokePath (tp, PathStrokeType (3.0f));
    }
    const float full = 0.62f + 0.06f * std::sin (reelAngle * 0.01f);
    paintReel (g, reelL.toFloat(), reelAngle, full);
    paintReel (g, reelR.toFloat(), reelAngle * 1.12f, 0.52f);

    // nameplate: dark enamel shield with a chrome rim
    {
        auto bd = badge.toFloat();
        Path p;
        p.startNewSubPath (bd.getX() + 22.0f, bd.getY());
        p.lineTo (bd.getRight() - 22.0f, bd.getY());
        p.lineTo (bd.getRight(), bd.getCentreY());
        p.lineTo (bd.getRight() - 22.0f, bd.getBottom());
        p.lineTo (bd.getX() + 22.0f, bd.getBottom());
        p.lineTo (bd.getX(), bd.getCentreY());
        p.closeSubPath();
        g.setColour (Colours::black.withAlpha (0.25f)); g.fillPath (p, AffineTransform::translation (0, 3));
        g.setGradientFill (ColourGradient (Colour (0xffe9ecee), bd.getX(), bd.getY(), Colour (0xff7d8287), bd.getRight(), bd.getBottom(), false));
        g.fillPath (p);
        Path in (p);
        in.applyTransform (AffineTransform::scale (0.95f, 0.86f, bd.getCentreX(), bd.getCentreY()));
        g.setGradientFill (ColourGradient (Colour (0xff4a5058), 0, bd.getY(), Colour (0xff23272c), 0, bd.getBottom(), false));
        g.fillPath (in);
        g.setColour (Colour (0xfff2f2f0));
        g.setFont (F.anton (44.0f));
        g.drawText ("G2S7", bd.withTrimmedBottom (bd.getHeight() * 0.28f), Justification::centredBottom);
        drawTracked (g, "REGISTRATORE A NASTRO", bd.withTrimmedTop (bd.getHeight() * 0.68f).withTrimmedBottom (8.0f), F.narrow (12.5f), 0.22f, Justification::centred);
    }

    paintEye (g, eyeRect.toFloat());

    // louvred grille over the speaker
    {
        auto gr = grille.toFloat();
        g.setColour (Colours::black.withAlpha (0.10f)); g.fillRoundedRectangle (gr.translated (0, 3), 10.0f);
        g.setGradientFill (ColourGradient (creamHi, 0, gr.getY(), creamLo, 0, gr.getBottom(), false));
        g.fillRoundedRectangle (gr, 10.0f);
        g.setColour (Colour (0xffb2a88f)); g.drawRoundedRectangle (gr, 10.0f, 1.2f);
        auto holes = gr.reduced (16.0f, 10.0f);
        const int rows = 6;
        const float rh = holes.getHeight() / (float) rows;
        for (int rIdx = 0; rIdx < rows; ++rIdx)
        {
            const float y = holes.getY() + rh * ((float) rIdx + 0.5f);
            for (float x = holes.getX(); x < holes.getRight() - 10.0f; x += 15.0f)
            {
                auto h = Rectangle<float> (10.0f, rh * 0.48f).withCentre ({ x + 5.0f, y });
                g.setColour (Colour (0xff2b2620)); g.fillRoundedRectangle (h, 1.5f);
                g.setColour (Colours::white.withAlpha (0.5f)); g.drawHorizontalLine ((int) h.getBottom(), h.getX(), h.getRight());
            }
        }
    }
}

void G257Editor::paint (Graphics& g)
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

    g.setColour (Colour (0xff101113)); g.fillRect (stage);
    paintCase (g);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    for (auto c : { cTape, cEcho, cCab, cRoom }) paintCard (g, c, {}, true, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (12.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
    g.setColour (ui::textDim);
    drawTracked (g, "LID", lidLabel.toFloat(), F.interBold (11.0f), 0.2f, Justification::centredLeft);
    g.setFont (F.interMed (10.5f));
    g.drawText ("SHUT", lid.getBounds().withY (lid.getBottom() + 2).withHeight (14), Justification::centredLeft);
    g.drawText ("OPEN", lid.getBounds().withY (lid.getBottom() + 2).withHeight (14), Justification::centredRight);
}

void G257Editor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (474);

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
    {
        auto pa = t.withSizeKeepingCentre (jmin (300, t.getWidth()), 36);
        prevBtn.setBounds (pa.removeFromLeft (32));
        nextBtn.setBounds (pa.removeFromRight (32));
        presetBox.setBounds (pa.reduced (4, 0));
    }

    // ---- the recorder seen from the front, flat: deck with the reels, keys at the right,
    //      the louvred grille, then the chrome VOLUME scale along the bottom edge
    caseRect = stage.reduced (24, 16);
    auto in = caseRect.reduced (22, 18);
    scaleRect = in.removeFromBottom (96);
    volume.setBounds (scaleRect);
    in.removeFromBottom (12);
    grille = in.removeFromBottom (70);
    in.removeFromBottom (12);
    auto keys = in.removeFromRight (330);
    in.removeFromRight (16);
    deck = in;
    {
        const int kh = (keys.getHeight() - 2 * 10) / 3;
        keyAudio.setBounds (keys.removeFromTop (kh)); keys.removeFromTop (10);
        keyTape.setBounds (keys.removeFromTop (kh)); keys.removeFromTop (10);
        keyEcho.setBounds (keys.removeFromTop (kh));
    }
    auto d = deck.reduced (20, 14);
    eyeRect = d.removeFromLeft (52).withSizeKeepingCentre (52, jmin (d.getHeight() - 20, 150));
    d.removeFromLeft (20);
    const int rd = d.getHeight();
    reelL = d.removeFromLeft (rd + 40).withSizeKeepingCentre (rd, rd);
    reelR = d.removeFromRight (rd + 40).withSizeKeepingCentre (rd, rd);
    {
        const int hw = 330, hh = deck.getHeight() - 92;
        headRect = Rectangle<int> (hw, hh).withCentre ({ deck.getCentreX(), deck.getBottom() - hh / 2 - 10 });
        boostKnob.setBounds (headRect.reduced (10, 6));
    }
    badge = d.withHeight (70).withSizeKeepingCentre (jmin (d.getWidth(), 300), 70).withY (d.getY() - 4);

    // ---- control strip: TAPE | ECHO | CAB | ROOM
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), 170).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));      // vertical ADVANCED tab at the right end of the strip
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (stage.getBottom() + 170);
    advPanel.setBounds (drawer);
    cTape = s.removeFromLeft (300); s.removeFromLeft (10);
    cEcho = s.removeFromLeft (300); s.removeFromLeft (10);
    cRoom = s.removeFromRight (230); s.removeFromRight (10);
    cCab = s;
    constexpr int kH = 100;
    layoutRow (layoutCardHeader (cTape, &tapeToggle, 84, nullptr, 0), { &tapeRec, &tapeWow, &tapeHiss }, 76, kH);
    layoutRow (layoutCardHeader (cEcho, &echoToggle, 90, nullptr, 0), { &echoTime, &echoRep, &echoMix }, 76, kH);
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (16);
    auto row = cb.removeFromTop (28);
    irButton.setBounds (row.removeFromLeft (84));
    row.removeFromLeft (10);
    auto lidArea = row.removeFromRight (jmin (260, row.getWidth() / 2));
    irNameRect = row;
    lidLabel = lidArea.removeFromLeft (34);
    lid.setBounds (lidArea);
}

