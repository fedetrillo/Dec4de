#include "G257Editor.h"
#include "G257Images.h"

using namespace juce;
using namespace decade;


// ---------------------------------------------------------------------------------------------- sprites
namespace g257ui
{
    const Image& image (Sprite s)
    {
        static const Image imgs[] = {
            ImageCache::getFromMemory (G257Images::plate_jpg, G257Images::plate_jpgSize),
            ImageCache::getFromMemory (G257Images::reel0_jpg, G257Images::reel0_jpgSize),
            ImageCache::getFromMemory (G257Images::reel1_jpg, G257Images::reel1_jpgSize),
            ImageCache::getFromMemory (G257Images::knob_jpg,  G257Images::knob_jpgSize),
            ImageCache::getFromMemory (G257Images::eye_jpg,   G257Images::eye_jpgSize),
            ImageCache::getFromMemory (G257Images::keyred_jpg,    G257Images::keyred_jpgSize),
            ImageCache::getFromMemory (G257Images::keyyellow_jpg, G257Images::keyyellow_jpgSize),
            ImageCache::getFromMemory (G257Images::keygreen_jpg,  G257Images::keygreen_jpgSize) };
        return imgs[(int) s];
    }
    Rectangle<float> frameRect (Sprite s, int frames, Point<float> at)
    {
        const auto& img = image (s);
        return { at.x, at.y, (float) img.getWidth() * 0.5f, (float) (img.getHeight() / frames) * 0.5f };
    }
    void drawFrame (Graphics& g, Sprite s, int frames, int f, Point<float> at)
    {
        const auto& img = image (s);
        const int h = img.getHeight() / frames;
        f = jlimit (0, frames - 1, f);
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.drawImageTransformed (img.getClippedImage ({ 0, f * h, img.getWidth(), h }), AffineTransform::scale (0.5f).translated (at.x, at.y));
    }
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

// positions measured on the render (its 0 and 100 ticks), relative to this component (editor 47, 492)
float G257Scale::trackX0() const { return 352.0f * 0.72f - 47.0f; }
float G257Scale::trackX1() const { return 1675.0f * 0.72f - 47.0f; }

void G257Scale::setFromX (float x)
{
    att.setValueAsPartOfGesture (jlimit (0.0f, 100.0f, (x - trackX0()) / (trackX1() - trackX0()) * 100.0f));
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
    // the chrome strip, ticks and slot are in the render: only the needle and the read-out move
    auto& F = ui::Fonts::get();
    const float xv = trackX0() + (trackX1() - trackX0()) * value / 100.0f;
    const float slotT = 728.0f * 0.72f - 492.0f, slotB = 739.0f * 0.72f - 492.0f;
    g.setColour (Colour (0xffd8261c).withAlpha (0.10f));
    g.fillRect (Rectangle<float> (trackX0(), slotT + 2.0f, xv - trackX0(), slotB - slotT - 4.0f));
    auto nd = Rectangle<float> (9.0f, 14.0f).withCentre ({ xv, (slotT + slotB) * 0.5f });
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (nd.translated (2.0f, 2.5f).expanded (1.0f), 2.0f);
    g.setGradientFill (ColourGradient (Colour (0xffef4a3a), nd.getX(), nd.getY(), Colour (0xff8e140e), nd.getRight(), nd.getBottom(), false));
    g.fillRoundedRectangle (nd, 2.0f);
    g.setColour (Colours::white.withAlpha (0.35f)); g.drawVerticalLine ((int) nd.getX() + 2, nd.getY() + 2.0f, nd.getBottom() - 2.0f);

    auto ro = Rectangle<float> (1745.0f * 0.72f - 47.0f, 692.0f * 0.72f - 492.0f, 145.0f * 0.72f, 48.0f * 0.72f);
    const String txt (roundToInt (value));
    g.setFont (F.anton (34.0f));
    g.setColour (Colour (0xffffe9c8).withAlpha (0.18f));
    for (auto d : { Point<float> (-1.5f, 0), Point<float> (1.5f, 0), Point<float> (0, -1.5f), Point<float> (0, 1.5f) })
        g.drawText (txt, ro.translated (d.x, d.y), Justification::centred);
    g.setColour (Colour (0xfff6efe2));
    g.drawText (txt, ro, Justification::centred);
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
    // legend printed on the case (render); the key itself: frame 0 up, 1 latched
    using namespace g257ui;
    const auto pos = getPosition().toFloat();
    const Sprite sp = mode == 1 ? keyRed : mode == 2 ? keyYellow : keyGreen;
    const Point<int> o = mode == 1 ? Point<int> (2390, 86) : mode == 2 ? Point<int> (2390, 204) : Point<int> (2390, 554);
    drawFrame (g, sp, 2, isDown() ? 1 : 0, rp (o.x, o.y) - pos);
}

// ---------------------------------------------------------------------------------------------- G257Knob
void G257Knob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider&)
{
    juce::ignoreUnused (w, h);
    g257ui::drawFrame (g, g257ui::knob, 64, roundToInt (pos * 63.0f), Point<int> (x, y).toFloat());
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
    // the knob where the render has it; the label is printed above it, the value goes below
    const auto pos = getPosition().toFloat();
    slider.setBounds (g257ui::frameRect (g257ui::knob, 64, g257ui::rp (344, 240) - pos).toNearestInt());
    valueArea = Rectangle<int> (0, roundToInt (520.0f * 0.72f - pos.y) - 12, getWidth(), 24);
}
void G257Knob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    g.setColour (Colour (0xff141210));
    g.setFont (F.anton (19.0f));
    g.drawText (param->getCurrentValueAsText(), valueArea, Justification::centred);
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
      analyzer (p), eqAtt (p.apvts, "eqon", eqToggle),
      lowCut2 (p.apvts, "lowcut", "LOW CUT"), highCut2 (p.apvts, "highcut", "HIGH CUT"),
      lowSlope (p.apvts, "lowslope", { "6", "12", "18", "24" }), highSlope (p.apvts, "highslope", { "6", "12", "18", "24" }),
      limAtt2 (p.apvts, "limiton", limToggle2), limAutoAtt (p.apvts, "limauto", limAuto), limSoftAtt (p.apvts, "limsoft", limSoft),
      limGain (p.apvts, "limgain", "GAIN"), limCeil (p.apvts, "limceil", "CEILING"), limRel (p.apvts, "limrel", "RELEASE"),
      limSoftness (p.apvts, "limsoftness", "SOFTNESS"), limMode (p.apvts, "limmode", { "LIMITER", "CLIPPER" }),
      boostKnob (p.apvts, "boost", "BOOST")
{
    for (int b = 0; b < DynamicEq::kBands; ++b)
    {
        auto* on = bandOn.add (new ToggleButton (String (b + 1)));
        on->getProperties().set ("bandNumber", b);
        on->setLookAndFeel (&bandLnf);
        bandOnAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (p.apvts, G257Processor::bandId (b, "on"), *on));
        on->onClick = [this, b] { selectBand (b); };
        addChildComponent (on);
        addChildComponent (bandType.add (new Segmented (p.apvts, G257Processor::bandId (b, "type"), { "LS", "PK", "HS" })));
        const char* ids[] { "freq", "gain", "q" };
        const char* names[] { "FREQ", "GAIN", "Q" };
        for (int k = 0; k < 3; ++k)
            addChildComponent (bandKnobs.add (new MiniKnob (p.apvts, G257Processor::bandId (b, ids[k]), names[k])));
    }
    limToggle2.setButtonText ("ON");
    limAuto.setButtonText ("AUTO REL");
    limAuto.setTooltip ("Auto release: fast on short peaks, slower when the limiter is working all the time");
    limSoft.setButtonText ("SOFT CLIP");
    limSoft.setTooltip ("Rounds the peaks off ahead of the limiter (a little saturation, less pumping)");
    limGain.slider.setTooltip ("Gain into the limiter: push it for loudness");
    boostKnob.slider.setTooltip ("Boost: a one-transistor booster pedal in front of the Micro jack (LPB-1 circuit, from P1GNO1SE), up to +24 dB. Drives the first 12AX7 into clipping too: more saturation and sustain");
    addAndMakeVisible (boostKnob);
    analyzer.onSelect = [this] (int b) { selectBand (b); };
    eqToggle.setButtonText ("EQ");
    eqToggle.setTooltip ("Six-band EQ at the very end, before the limiter. Drag a point: frequency / gain. Wheel or shift-drag: Q. Double-click: 0 dB");
    advButton.setTooltip ("Advanced: spectrum analyser, six-band EQ with the output filters, limiter / clipper");
    advButton.setButtonText ("ADVANCED");
    advButton.onClick = [this] { setAdvanced (! advOpen); };
    advButton.setLookAndFeel (&tabLnf);
    addAndMakeVisible (advButton);
    for (Component* c : std::initializer_list<Component*> { &analyzer, &eqToggle, &lowCut2, &highCut2, &lowSlope, &highSlope,
                                                            &limToggle2, &limAuto, &limSoft, &limGain, &limCeil, &limRel, &limSoftness, &limMode }) addChildComponent (c);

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
    tuner.attach (*this);
    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    selectBand (0);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    // snapshot / first frame: reels already turning if the tape is on
    reelSpeed = proc.apvts.getRawParameterValue ("tape")->load() > 0.5f ? 1.0f : 0.0f;
    reelAngle = 0.35f;
    startTimerHz (30);
}

G257Editor::~G257Editor() { for (auto* b : bandOn) b->setLookAndFeel (nullptr); advButton.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }

void G257Editor::TabLnf::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? ui::accent : ui::card); g.fillRoundedRectangle (r, 8.0f);
    g.setColour (on ? ui::accent.brighter (0.2f) : ui::cardEdge); g.drawRoundedRectangle (r, 8.0f, 1.0f);
    if (over || down) { g.setColour (Colours::white.withAlpha (down ? 0.12f : 0.06f)); g.fillRoundedRectangle (r, 8.0f); }
}
void G257Editor::TabLnf::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    // the word runs bottom to top
    auto r = b.getLocalBounds().toFloat();
    Graphics::ScopedSaveState ss (g);
    g.addTransform (AffineTransform::rotation (-MathConstants<float>::halfPi, r.getCentreX(), r.getCentreY()));
    auto t = Rectangle<float> (r.getHeight(), r.getWidth()).withCentre (r.getCentre());
    g.setColour (b.getToggleState() ? Colour (0xff0d0e10) : ui::text);
    drawTracked (g, "ADVANCED", t, ui::Fonts::get().interBold (12.0f), 0.3f, Justification::centred);
}

void G257Editor::BandLnf::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    // the band number in its colour: filled when the band is on, an outline when it is off
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const Colour c = G257Analyzer::bandColour ((int) b.getProperties()["bandNumber"]);
    const bool on = b.getToggleState();
    if (on) { g.setColour (c); g.fillEllipse (r); }
    else { g.setColour (c.withAlpha (0.12f)); g.fillEllipse (r); g.setColour (c.withAlpha (0.7f)); g.drawEllipse (r.reduced (1.0f), 1.5f); }
    if (over) { g.setColour (Colours::white.withAlpha (0.12f)); g.fillEllipse (r); }
    g.setColour (on ? Colour (0xff101113) : c.withAlpha (0.8f));
    g.setFont (ui::Fonts::get().interBold (13.0f));
    g.drawText (b.getButtonText(), r, Justification::centred);
}

void G257Editor::updateLimiterMode()
{
    const bool clipper = proc.apvts.getRawParameterValue ("limmode")->load() > 0.5f;
    limRel.setVisible (advOpen && ! clipper);
    limSoftness.setVisible (advOpen && clipper);
    limAuto.setEnabled (! clipper); limSoft.setEnabled (! clipper);
    limAuto.setAlpha (clipper ? 0.35f : 1.0f); limSoft.setAlpha (clipper ? 0.35f : 1.0f);
}

void G257Editor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    for (Component* c : std::initializer_list<Component*> { &analyzer, &eqToggle, &lowCut2, &highCut2, &lowSlope, &highSlope,
                                                            &limToggle2, &limAuto, &limSoft, &limGain, &limCeil, &limRel, &limSoftness, &limMode }) c->setVisible (open);
    updateLimiterMode();
    for (auto* c : bandOn) c->setVisible (open);
    for (auto* c : bandType) c->setVisible (open);
    for (auto* c : bandKnobs) c->setVisible (open);
    setSize (1440, open ? 1168 : 730);
}

void G257Editor::selectBand (int b)
{
    analyzer.selected = b;
    analyzer.repaint();
    repaint (cBand);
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
    if (reelSpeed > 0.001f) { reelAngle += reelSpeed * 0.11f; repaint (reelL); repaint (reelR); }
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
    if (advOpen) updateLimiterMode();
    if (advOpen)
        for (int i = 0; i < bandOn.size(); ++i)
        {
            const float a = bandOn[i]->getToggleState() ? 1.0f : 0.4f;
            bandType[i]->setAlpha (a);
            for (int k = 0; k < 3; ++k) bandKnobs[i * 3 + k]->setAlpha (a);
        }
    for (auto* c : { (Component*) &roomMix, (Component*) &roomSize }) c->setAlpha (roomToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &tapeRec, (Component*) &tapeWow, (Component*) &tapeHiss }) c->setAlpha (tapeToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &echoTime, (Component*) &echoRep, (Component*) &echoMix }) c->setAlpha (echoToggle.getToggleState() ? 1.0f : 0.45f);
    const bool cabOn = cabToggle.getToggleState();
    for (auto* c : { (Component*) &cabType, (Component*) &irButton, (Component*) &lid }) c->setAlpha (cabOn ? 1.0f : 0.45f);
}

void G257Editor::paintCase (Graphics& g)
{
    // the Blender plate (2880 x 910 at 2x) across the stage, then whatever moves on top of it
    const auto& pl = g257ui::image (g257ui::plate);
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    g.drawImageTransformed (pl, AffineTransform::scale (0.5f).translated (0.0f, g257ui::kTop));
    // the stage is a few pixels taller than the render: stretch its first and last rows over the gaps
    const float bottom = g257ui::kTop + (float) pl.getHeight() * 0.5f;
    g.drawImageTransformed (pl.getClippedImage ({ 0, 0, pl.getWidth(), 1 }),
                            AffineTransform::scale (0.5f, g257ui::kTop - (float) stage.getY() + 0.5f).translated (0.0f, (float) stage.getY()));
    g.drawImageTransformed (pl.getClippedImage ({ 0, pl.getHeight() - 1, pl.getWidth(), 1 }),
                            AffineTransform::scale (0.5f, (float) stage.getBottom() - bottom + 0.5f).translated (0.0f, bottom - 0.5f));
    constexpr float third = MathConstants<float>::twoPi / 3.0f;   // three windows: the flange repeats every 120 degrees
    auto frameFor = [] (float a) { const float m = std::fmod (a, third); return (int) ((m < 0 ? m + third : m) / third * 16.0f) % 16; };
    g257ui::drawFrame (g, g257ui::reel0, 16, frameFor (reelAngle), g257ui::rp (708, 50));
    g257ui::drawFrame (g, g257ui::reel1, 16, frameFor (reelAngle * 1.12f), g257ui::rp (1485, 50));
    g257ui::drawFrame (g, g257ui::eye, 16, roundToInt (jlimit (0.0f, 1.0f, eyeLv) * 15.0f), g257ui::rp (160, 128));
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
    if (advOpen)
    {
        g.setColour (Colour (0xff0f1012)); g.fillRect (drawer);
        g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (drawer.getY(), 0, (float) getWidth());
        for (auto c : { cGraph, cBand, cLim }) paintCard (g, c, {}, true, false);
        // band columns: colour strip on top, the selected one lit
        for (int k = 0; k < 8; ++k)
        {
            auto col = cols[(size_t) k].toFloat();
            const bool band = k >= 1 && k <= 6;
            const Colour c = band ? G257Analyzer::bandColour (k - 1) : Colour (0xffd9dcdf);
            if (band && analyzer.selected == k - 1) { g.setColour (c.withAlpha (0.08f)); g.fillRoundedRectangle (col, 6.0f); }
            g.setColour (c.withAlpha (0.9f)); g.fillRoundedRectangle (col.withHeight (4.0f).reduced (6.0f, 0.0f), 2.0f);
            if (! band)
            {
                g.setFont (F.interMed (10.5f)); g.setColour (ui::textFaint);
                g.drawText ("dB/oct", col.withTop (col.getBottom() - 16.0f), Justification::centred);
            }
            if (k > 0) { g.setColour (Colours::white.withAlpha (0.05f)); g.drawVerticalLine ((int) col.getX() - 1, col.getY() + 10.0f, col.getBottom() - 6.0f); }
        }
        // limiter gain reduction
        {
            g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (grBig.toFloat(), 3.0f);
            const float grDb = -Decibels::gainToDecibels (1.0f - jlimit (0.0f, 0.99f, grLv));
            g.setColour (Colour (0xffff9d3d));
            g.fillRoundedRectangle (grBig.toFloat().withWidth (jlimit (0.0f, 1.0f, grDb / 12.0f) * (float) grBig.getWidth()), 3.0f);
            g.setColour (ui::textDim); g.setFont (F.interMed (11.0f));
            g.drawText (String (proc.apvts.getRawParameterValue ("limmode")->load() > 0.5f ? "CLIP " : "GR ") + String (grDb, 1) + " dB", grBig.translated (0, 14).withHeight (14), Justification::centredLeft);
        }
    }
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
        auto col = t.withSizeKeepingCentre (jmin (300, t.getWidth()), 60);   // presets on top, the tuner strip under them
        auto pa = col.removeFromTop (32);
        tuner.mini.setBounds (col.removeFromBottom (22));
        tuner.big.setBounds (stage);
        prevBtn.setBounds (pa.removeFromLeft (32));
        nextBtn.setBounds (pa.removeFromRight (32));
        presetBox.setBounds (pa.reduced (4, 0));
    }

    // ---- the recorder: Blender render, every rectangle below is measured on it
    caseRect = stage;
    reelL   = g257ui::frameRect (g257ui::reel0, 16, g257ui::rp (708, 50)).getSmallestIntegerContainer();
    reelR   = g257ui::frameRect (g257ui::reel1, 16, g257ui::rp (1485, 50)).getSmallestIntegerContainer();
    eyeRect = g257ui::frameRect (g257ui::eye, 16, g257ui::rp (160, 128)).getSmallestIntegerContainer();
    deck    = reelL.getUnion (reelR);
    scaleRect = { 47, 492, 1346, 47 };
    volume.setBounds (scaleRect);
    keyTape.setBounds  (g257ui::frameRect (g257ui::keyRed,    2, g257ui::rp (2390, 86)).getSmallestIntegerContainer().withRight (1312));
    keyEcho.setBounds  (g257ui::frameRect (g257ui::keyYellow, 2, g257ui::rp (2390, 204)).getSmallestIntegerContainer().withRight (1312));
    keyAudio.setBounds (g257ui::frameRect (g257ui::keyGreen,  2, g257ui::rp (2390, 554)).getSmallestIntegerContainer().withRight (1312));
    headRect = Rectangle<int> (150, 200, 190, 200);
    boostKnob.setBounds (headRect);

    // ---- control strip: TAPE | ECHO | CAB | ROOM
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), 170).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));      // vertical ADVANCED tab at the right end of the strip
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (stage.getBottom() + 170);
    {
        auto d = drawer.reduced (14, 10);
        cLim = d.removeFromRight (270); d.removeFromRight (10);
        cBand = d.removeFromBottom (180); d.removeFromBottom (10);
        cGraph = d;
        {
            auto gh = cGraph.reduced (16, 8);
            eqToggle.setBounds (gh.removeFromTop (28).withWidth (84));
            analyzer.setBounds (cGraph.withTrimmedTop (34).reduced (6, 2));
        }
        auto bb = cBand.reduced (10, 8);
        const int cutW = 116;
        cols[0] = bb.removeFromLeft (cutW);
        cols[7] = bb.removeFromRight (cutW);
        const int bw = bb.getWidth() / DynamicEq::kBands;
        for (int i = 0; i < DynamicEq::kBands; ++i) cols[(size_t) i + 1] = bb.removeFromLeft (bw);
        for (int k : { 0, 7 })
        {
            auto c = cols[(size_t) k].reduced (8, 0);
            c.removeFromTop (30);
            auto sl = c.removeFromBottom (18); juce::ignoreUnused (sl);
            (k == 0 ? lowSlope : highSlope).setBounds (c.removeFromBottom (24));
            c.removeFromBottom (4);
            (k == 0 ? lowCut2 : highCut2).setBounds (c.withSizeKeepingCentre (jmin (c.getWidth(), 76), c.getHeight()));
        }
        for (int i = 0; i < DynamicEq::kBands; ++i)
        {
            auto c = cols[(size_t) i + 1].reduced (8, 0);
            c.removeFromTop (12);
            auto top = c.removeFromTop (26);
            bandOn[i]->setBounds (top.removeFromLeft (30).withSizeKeepingCentre (26, 26));
            top.removeFromLeft (4);
            bandType[i]->setBounds (top);
            c.removeFromTop (10);
            layoutRow (c, { bandKnobs[i * 3], bandKnobs[i * 3 + 1], bandKnobs[i * 3 + 2] }, 62, jmin (c.getHeight(), 100));
        }
        auto l = cLim.reduced (16, 14);
        {
            auto h = l.removeFromTop (28);
            limToggle2.setBounds (h.removeFromLeft (78));
            h.removeFromLeft (6);
            limMode.setBounds (h);
        }
        l.removeFromTop (8);
        grBig = l.removeFromTop (8);
        l.removeFromTop (30);
        layoutRow (l.removeFromTop (100), { &limGain, &limCeil, &limRel }, 76, 100);
        limSoftness.setBounds (limRel.getBounds());
        l.removeFromTop (16);
        limAuto.setBounds (l.removeFromTop (28).withWidth (150));
        l.removeFromTop (8);
        limSoft.setBounds (l.removeFromTop (28).withWidth (150));
    }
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

// ---------------------------------------------------------------------------------------------- G257Analyzer
namespace
{
    constexpr double kFMin = 20.0, kFMax = 20000.0, kEqRange = 20.0, kSpecTop = 0.0, kSpecBottom = -96.0;
}

Colour G257Analyzer::bandColour (int b)
{
    static const Colour c[] { Colour (0xffe8604c), Colour (0xffeea33b), Colour (0xffe9d64a), Colour (0xff5fd08a), Colour (0xff4fb3e8), Colour (0xffb183f0) };
    return c[jlimit (0, 5, b)];
}

G257Analyzer::G257Analyzer (G257Processor& p) : proc (p)
{
    work.assign ((size_t) kN * 2, 0.0f);
    startTimerHz (30);
}

void G257Analyzer::resized()
{
    plot = getLocalBounds().toFloat().reduced (40.0f, 14.0f).withTrimmedBottom (14.0f);
    specPre.assign ((size_t) jmax (1, (int) plot.getWidth()), (float) kSpecBottom);
    specPost = specPre;
    primed = false;
    updateSpectrum();
}

float G257Analyzer::xForFreq (double f) const { return plot.getX() + plot.getWidth() * (float) (std::log (f / kFMin) / std::log (kFMax / kFMin)); }
double G257Analyzer::freqForX (float x) const { return kFMin * std::pow (kFMax / kFMin, jlimit (0.0, 1.0, (double) ((x - plot.getX()) / plot.getWidth()))); }
float G257Analyzer::yForEq (double db) const { return plot.getCentreY() - (float) (db / kEqRange) * plot.getHeight() * 0.5f; }
float G257Analyzer::yForSpec (double db) const { return plot.getBottom() - plot.getHeight() * (float) ((db - kSpecBottom) / (kSpecTop - kSpecBottom)); }
RangedAudioParameter* G257Analyzer::bp (int b, const char* what) const { return proc.apvts.getParameter (G257Processor::bandId (b, what)); }

Point<float> G257Analyzer::nodePos (int b) const
{
    if (b >= DynamicEq::kBands)
    {
        auto* prm = proc.apvts.getParameter (b == DynamicEq::kBands ? "lowcut" : "highcut");
        return { xForFreq (prm->convertFrom0to1 (prm->getValue())), yForEq (0.0) };
    }
    const double f = bp (b, "freq")->convertFrom0to1 (bp (b, "freq")->getValue());
    const double g = bp (b, "gain")->convertFrom0to1 (bp (b, "gain")->getValue());
    return { xForFreq (f), yForEq (g) };
}

void G257Analyzer::updateSpectrum()
{
    if (specPre.empty()) return;
    const double fs = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    const int w = proc.scope.write.load();
    auto run = [&] (const std::array<float, G257Processor::kScopeSize>& src, std::vector<float>& out)
    {
        for (int i = 0; i < kN; ++i) work[(size_t) i] = src[(size_t) ((w - kN + i) & (G257Processor::kScopeSize - 1))];
        std::fill (work.begin() + kN, work.end(), 0.0f);
        window.multiplyWithWindowingTable (work.data(), (size_t) kN);
        fft.performFrequencyOnlyForwardTransform (work.data(), true);
        const float norm = 4.0f / (float) kN;   // Hann: coherent gain 0.5
        for (size_t c = 0; c < out.size(); ++c)
        {
            // average the bins under this column (at least one, interpolated in the low end)
            const double f0 = freqForX (plot.getX() + (float) c), f1 = freqForX (plot.getX() + (float) c + 1.0f);
            const double b0 = f0 * kN / fs, b1 = f1 * kN / fs;
            float mag;
            if (b1 - b0 < 1.0)
            {
                const int i = jlimit (0, kN / 2 - 2, (int) b0); const float t = (float) (b0 - i);
                mag = work[(size_t) i] + t * (work[(size_t) i + 1] - work[(size_t) i]);
            }
            else
            {
                mag = 0.0f;
                for (int i = (int) b0; i <= jmin ((int) b1, kN / 2 - 1); ++i) mag = jmax (mag, work[(size_t) i]);
            }
            // +3 dB / octave tilt so a guitar reads flat-ish, like most analysers
            const float db = Decibels::gainToDecibels (mag * norm, -140.0f) + 3.0f * (float) std::log2 (jmax (20.0, (f0 + f1) * 0.5) / 1000.0);
            float& o = out[c];
            o = primed ? (db > o ? 0.5f * (o + db) : jmax (db, o - 1.6f)) : db;
        }
    };
    run (proc.scope.pre, specPre);
    run (proc.scope.post, specPost);
    primed = true;
}

void G257Analyzer::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (plot.expanded (2.0f), 6.0f);

    // grid
    g.setFont (F.interMed (11.0f));
    for (double f : { 30.0, 50.0, 100.0, 200.0, 300.0, 500.0, 1000.0, 2000.0, 3000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = xForFreq (f);
        g.setColour (Colours::white.withAlpha (0.06f)); g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (ui::textFaint);
        g.drawText (f >= 1000.0 ? String (f / 1000.0, 0) + "k" : String ((int) f), Rectangle<float> (40.0f, 14.0f).withCentre ({ x, plot.getBottom() + 10.0f }), Justification::centred);
    }
    for (int db = -18; db <= 18; db += 6)
    {
        const float y = yForEq (db);
        g.setColour (Colours::white.withAlpha (db == 0 ? 0.16f : 0.06f)); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (ui::textFaint);
        g.drawText ((db > 0 ? "+" : "") + String (db), Rectangle<float> (34.0f, 14.0f).withCentre ({ plot.getX() - 20.0f, y }), Justification::centred);
    }

    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (plot.toNearestInt());
    // spectra
    auto curve = [&] (const std::vector<float>& s, bool close)
    {
        Path p;
        for (size_t c = 0; c < s.size(); ++c)
        {
            const float x = plot.getX() + (float) c, y = jlimit (plot.getY(), plot.getBottom(), yForSpec (s[c]));
            if (c == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        if (close) { p.lineTo (plot.getRight(), plot.getBottom()); p.lineTo (plot.getX(), plot.getBottom()); p.closeSubPath(); }
        return p;
    };
    g.setColour (Colour (0xff8a8f96).withAlpha (0.22f)); g.fillPath (curve (specPre, true));
    g.setColour (Colour (0xff8a8f96).withAlpha (0.6f)); g.strokePath (curve (specPre, false), PathStrokeType (1.0f));
    g.setGradientFill (ColourGradient (ui::accent.withAlpha (0.35f), 0, plot.getY(), ui::accent.withAlpha (0.05f), 0, plot.getBottom(), false));
    g.fillPath (curve (specPost, true));
    g.setColour (ui::accent); g.strokePath (curve (specPost, false), PathStrokeType (1.6f));

    // EQ: static curve, and the live one when bands are moving
    const bool eqOn = proc.apvts.getRawParameterValue ("eqon")->load() > 0.5f;
    auto eqPath = [&] (bool dyn)
    {
        Path p;
        for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
        {
            const float y = yForEq (proc.eq.responseDb (freqForX (x), dyn));
            if (x == plot.getX()) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };
    const float a = eqOn ? 1.0f : 0.35f;
    // each band's own shape, filled in its colour (from the 0 dB line)
    if (eqOn)
        for (int b = 0; b < DynamicEq::kBands; ++b)
        {
            if (bp (b, "on")->getValue() < 0.5f) continue;
            Path p; const float y0 = yForEq (0.0);
            p.startNewSubPath (plot.getX(), y0);
            for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f) p.lineTo (x, yForEq (proc.eq.bandResponseDb (b, freqForX (x), true)));
            p.lineTo (plot.getRight(), y0); p.closeSubPath();
            const Colour c = bandColour (b);
            g.setColour (c.withAlpha (b == selected ? 0.42f : 0.26f)); g.fillPath (p);
            g.setColour (c.withAlpha (b == selected ? 0.95f : 0.6f)); g.strokePath (p, PathStrokeType (1.2f));
        }
    // the cut filters, shaded grey
    {
        Path p; const float y0 = yForEq (0.0);
        p.startNewSubPath (plot.getX(), y0);
        for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f) p.lineTo (x, jmin (plot.getBottom() + 4.0f, yForEq (proc.cuts.responseDb (freqForX (x)))));
        p.lineTo (plot.getRight(), y0); p.closeSubPath();
        g.setColour (Colours::white.withAlpha (0.05f)); g.fillPath (p);
    }
    // the sum: EQ (when on) + cuts
    auto total = [&] (bool dyn)
    {
        Path p;
        for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
        {
            const double f = freqForX (x);
            const float y = jmin (plot.getBottom() + 4.0f, yForEq ((eqOn ? proc.eq.responseDb (f, dyn) : 0.0) + proc.cuts.responseDb (f)));
            if (x == plot.getX()) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };
    g.setColour (Colours::white.withAlpha (0.95f)); g.strokePath (total (false), PathStrokeType (2.4f));

    for (int b = 0; b < DynamicEq::kBands; ++b)
    {
        const bool on = bp (b, "on")->getValue() > 0.5f;
        const auto c = nodePos (b);
        const float r = b == selected ? 13.0f : 10.0f;
        const Colour col = bandColour (b).withAlpha (on && eqOn ? 1.0f : 0.4f);
        if (b == selected) { g.setColour (col.withAlpha (0.25f)); g.fillEllipse (Rectangle<float> (r * 2.0f + 10.0f, r * 2.0f + 10.0f).withCentre (c)); }
        g.setColour (col); g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        g.setColour (Colour (0xff101113)); g.setFont (F.interBold (12.0f));
        g.drawText (String (b + 1), Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), Justification::centred);
    }
    for (int k = 0; k < 2; ++k)
    {
        const int idx = DynamicEq::kBands + k;
        const auto c = nodePos (idx);
        auto r = Rectangle<float> (30.0f, 20.0f).withCentre ({ jlimit (plot.getX() + 15.0f, plot.getRight() - 15.0f, c.x), c.y });
        g.setColour (Colour (0xffd9dcdf).withAlpha (dragging == idx ? 1.0f : 0.85f)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (Colour (0xff101113)); g.setFont (F.interBold (11.0f));
        g.drawText (k == 0 ? "LC" : "HC", r, Justification::centred);
    }
    // legend
    g.setFont (F.interMed (11.5f));
    g.setColour (Colour (0xff8a8f96)); g.drawText ("IN", Rectangle<float> (plot.getRight() - 120.0f, plot.getY() + 6.0f, 40.0f, 14.0f), Justification::centredRight);
    g.setColour (ui::accent); g.drawText ("OUT", Rectangle<float> (plot.getRight() - 76.0f, plot.getY() + 6.0f, 40.0f, 14.0f), Justification::centredRight);
}

void G257Analyzer::mouseDown (const MouseEvent& e)
{
    dragging = -1;
    float best = 22.0f;
    for (int b = 0; b < DynamicEq::kBands + 2; ++b)
    {
        auto p = nodePos (b);
        if (b >= DynamicEq::kBands) p.x = jlimit (plot.getX() + 15.0f, plot.getRight() - 15.0f, p.x);
        const float d = p.getDistanceFrom (e.position);
        if (d < best) { best = d; dragging = b; }
    }
    if (dragging >= DynamicEq::kBands)
    {
        proc.apvts.getParameter (dragging == DynamicEq::kBands ? "lowcut" : "highcut")->beginChangeGesture();
        repaint();
    }
    else if (dragging >= 0)
    {
        selected = dragging;
        if (onSelect) onSelect (selected);
        bp (dragging, "freq")->beginChangeGesture(); bp (dragging, "gain")->beginChangeGesture(); bp (dragging, "q")->beginChangeGesture();
        lastY = e.position.y;
        repaint();
    }
}
void G257Analyzer::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    if (dragging >= DynamicEq::kBands)
    {
        auto* c = proc.apvts.getParameter (dragging == DynamicEq::kBands ? "lowcut" : "highcut");
        c->setValueNotifyingHost (c->convertTo0to1 ((float) freqForX (e.position.x)));
        repaint();
        return;
    }
    if (e.mods.isShiftDown())
    {
        auto* q = bp (dragging, "q");
        q->setValueNotifyingHost (jlimit (0.0f, 1.0f, q->getValue() - (float) e.getDistanceFromDragStartY() * 0.0f - (e.position.y - lastY) * 0.004f));
        lastY = e.position.y;
        repaint();
        return;
    }
    lastY = e.position.y;
    auto* f = bp (dragging, "freq"); auto* gn = bp (dragging, "gain");
    f->setValueNotifyingHost (f->convertTo0to1 ((float) freqForX (e.position.x)));
    const double db = jlimit (-18.0, 18.0, (plot.getCentreY() - e.position.y) / (plot.getHeight() * 0.5) * kEqRange);
    gn->setValueNotifyingHost (gn->convertTo0to1 ((float) db));
    repaint();
}
void G257Analyzer::mouseUp (const MouseEvent&)
{
    if (dragging >= DynamicEq::kBands) proc.apvts.getParameter (dragging == DynamicEq::kBands ? "lowcut" : "highcut")->endChangeGesture();
    else if (dragging >= 0) { bp (dragging, "freq")->endChangeGesture(); bp (dragging, "gain")->endChangeGesture(); bp (dragging, "q")->endChangeGesture(); }
    dragging = -1;
}
void G257Analyzer::mouseDoubleClick (const MouseEvent&)
{
    auto* gn = bp (selected, "gain");
    gn->beginChangeGesture(); gn->setValueNotifyingHost (gn->convertTo0to1 (0.0f)); gn->endChangeGesture();
}
void G257Analyzer::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    auto* q = bp (selected, "q");
    q->beginChangeGesture();
    q->setValueNotifyingHost (jlimit (0.0f, 1.0f, q->getValue() + (w.deltaY > 0 ? 0.03f : -0.03f)));
    q->endChangeGesture();
}
