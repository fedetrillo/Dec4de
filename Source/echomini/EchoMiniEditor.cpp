#include "EchoMiniEditor.h"
#if __has_include("EchoMiniImg.h")
 #include "EchoMiniImg.h"
 #define EM_HAS_IMG 1
#else
 #define EM_HAS_IMG 0
#endif

using namespace juce;

namespace
{
    constexpr int kW = 1320, kStageH = 330, kClosedH = 86 + kStageH + 150, kOpenH = kClosedH + 438;
    constexpr int kSlotX = 430, kSlotY = 214, kKnobY = 306;     // same px as blender/echomini/echo_front.py
    const Colour amber (0xffffb547);

    Image fromMemory (const char* name)
    {
#if EM_HAS_IMG
        int n = 0;
        if (auto* d = EchoMiniImg::getNamedResource (name, n)) return ImageCache::getFromMemory (d, n);
#endif
        ignoreUnused (name);
        return {};
    }

    // rendered pieces are opaque cells: fade their edge so the panel's own light carries on underneath
    Image fadeCells (const Image& src, int cellH, bool round)
    {
        if (! src.isValid()) return {};
        Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
        { Graphics g (im); g.drawImageAt (src, 0, 0); }
        const int w = im.getWidth(); const float cx = (float) w * 0.5f, cy = (float) cellH * 0.5f, fade = 8.0f;
        Image::BitmapData bd (im, Image::BitmapData::readWrite);
        for (int y = 0; y < im.getHeight(); ++y)
            for (int x = 0; x < w; ++x)
            {
                const float dx = std::abs ((float) x + 0.5f - cx), dy = std::abs ((float) (y % cellH) + 0.5f - cy);
                const float in = round ? cx - std::sqrt (dx * dx + dy * dy) : jmin (cx - dx, cy - dy);
                const float t = jlimit (0.0f, 1.0f, in / fade);
                if (t < 1.0f) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (t * t * (3.0f - 2.0f * t)));
            }
        return im;
    }
}

// ---------------------------------------------------------------------------------------------- EmKnob
EmKnob::EmKnob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
EmKnob::~EmKnob() { slider.setLookAndFeel (nullptr); }
void EmKnob::resized() { slider.setBounds (getLocalBounds()); }
void EmKnob::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float v = (float) slider.valueToProportionOfLength (slider.getValue());
    if (film.isValid())
    {
        const int cell = film.getWidth(), n = film.getHeight() / cell;
        g.drawImage (film.getClippedImage ({ 0, jlimit (0, n - 1, roundToInt (v * (float) (n - 1))) * cell, cell, cell }), r);
    }
    else
    {
        g.setColour (Colours::black); g.fillEllipse (r.reduced (4.0f));
        const float a = MathConstants<float>::pi * (1.25f + 1.5f * v);
        g.setColour (Colours::white); g.drawLine (Line<float> (r.getCentre(), r.getCentre().getPointOnCircumference (28.0f, a)), 3.0f);
    }
    if (slider.isMouseOverOrDragging())
    {
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (r.withSizeKeepingCentre (30.0f, 16.0f), 3.0f);
        g.setColour (Colours::white); g.setFont (ui::Fonts::get().interBold (11.0f));
        g.drawText (String (slider.getValue(), 1), r, Justification::centred);
    }
}

// ---------------------------------------------------------------------------------------------- EmKey
EmKey::EmKey (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void EmKey::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void EmKey::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    if (film.isValid())
    {
        const int h = film.getHeight() / 2;
        g.drawImage (film.getClippedImage ({ 0, on ? 0 : h, film.getWidth(), h }), r);
        if (! on) { g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.withSizeKeepingCentre (36.0f, 42.0f), 3.0f); }   // sunk into its hole
    }
    else { g.setColour (on ? Colours::red : Colours::darkred); g.fillRect (r.reduced (8.0f)); }
}

// ---------------------------------------------------------------------------------------------- EmTape
EmTape::EmTape (EchoMiniProcessor& p)
    : proc (p), time (*p.apvts.getParameter ("time"), [this] (float) { repaint(); }, nullptr),
      div (*p.apvts.getParameter ("div"), [this] (float) { repaint(); }, nullptr)
{
    shown = wanted();
}
bool EmTape::synced() const { return proc.apvts.getRawParameterValue ("sync")->load() > 0.5f; }
float EmTape::wanted() const
{
    const bool longTape = proc.apvts.getRawParameterValue ("long")->load() > 0.5f;
    float ms = proc.apvts.getRawParameterValue ("time")->load();
    if (synced())
        ms = (float) EchoMiniProcessor::syncedMs ((int) proc.apvts.getRawParameterValue ("div")->load(), proc.hostBpm.load()) / (longTape ? EchoMiniProcessor::kLong : 1.0f);
    return jlimit (0.0f, 1.0f, (ms - EchoMiniProcessor::kMinMs) / (EchoMiniProcessor::kMaxMs - EchoMiniProcessor::kMinMs));
}
void EmTape::refresh()
{
    const float w = wanted();
    if (std::abs (w - shown) < 5.0e-4f) return;
    shown = dragging && ! synced() ? w : shown + 0.45f * (w - shown);     // the hand moves it, not a jump
    repaint();
}
void EmTape::moveTo (float x)
{
    x = jlimit (0.0f, 1.0f, x);
    if (synced())
    {   // nearest division under the mouse
        const float k = proc.apvts.getRawParameterValue ("long")->load() > 0.5f ? EchoMiniProcessor::kLong : 1.0f;
        const float ms = k * (EchoMiniProcessor::kMinMs + x * (EchoMiniProcessor::kMaxMs - EchoMiniProcessor::kMinMs));
        int best = 0; double err = 1.0e9;
        for (int i = 0; i < EchoMiniProcessor::kDivs; ++i)
        {
            const double e = std::abs (std::log (EchoMiniProcessor::syncedMs (i, proc.hostBpm.load()) / ms));
            if (e < err) { err = e; best = i; }
        }
        div.setValueAsPartOfGesture ((float) best);
    }
    else time.setValueAsPartOfGesture (EchoMiniProcessor::kMinMs + x * (EchoMiniProcessor::kMaxMs - EchoMiniProcessor::kMinMs));
}
bool EmTape::hitTest (int x, int y) { return std::abs ((float) x - ((float) kMargin + shown * (float) kTravel)) < 22.0f || std::abs (y - (getHeight() / 2 - 8)) < 14; }
void EmTape::mouseDown (const MouseEvent& e)
{
    const float x = (e.position.x - (float) kMargin) / (float) kTravel;
    grab = std::abs (x - shown) * (float) kTravel < 22.0f ? shown - x : 0.0f;
    dragging = true;
    if (synced()) div.beginGesture(); else time.beginGesture();
    if (grab == 0.0f) moveTo (x);
}
void EmTape::mouseDrag (const MouseEvent& e) { moveTo ((e.position.x - (float) kMargin) / (float) kTravel + grab); }
void EmTape::mouseUp (const MouseEvent&) { dragging = false; if (synced()) div.endGesture(); else time.endGesture(); }
void EmTape::mouseDoubleClick (const MouseEvent&) { if (! synced()) time.setValueAsCompleteGesture (210.0f); }
void EmTape::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    if (synced() || std::abs (w.deltaY) < 1.0e-4f) return;
    time.setValueAsCompleteGesture (jlimit (EchoMiniProcessor::kMinMs, EchoMiniProcessor::kMaxMs, proc.apvts.getRawParameterValue ("time")->load() + w.deltaY * 40.0f));
}
void EmTape::paint (Graphics& g)
{
    const auto r = Rectangle<float> (68.0f, 120.0f).withCentre ({ (float) kMargin + shown * (float) kTravel, (float) getHeight() * 0.5f });
    if (handle.isValid()) g.drawImage (handle, r);
    else { g.setColour (Colours::silver); g.fillRect (r.reduced (20.0f, 16.0f)); }
}

// ---------------------------------------------------------------------------------------------- editor
EchoMiniEditor::EchoMiniEditor (EchoMiniProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), outKnob (p.apvts, "output", "OUTPUT"), lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      limitAtt (p.apvts, "limiton", limitToggle),
      vol1 (p.apvts, "vol1"), tone (p.apvts, "tone"), strength (p.apvts, "strength"), duration (p.apvts, "duration"), echoTone (p.apvts, "echotone"), vol2 (p.apvts, "vol2"),
      tape (p.apvts, "tape"), power (p.apvts, "power"), slider (p),
      syncAtt (p.apvts, "sync", syncToggle), hallAtt (p.apvts, "hall", hallToggle),
      division (p.apvts, "div", EchoMiniProcessor::divisionNames()), length (p.apvts, "long", { "ORIGINAL", "LONG x4" }),
      dry (p.apvts, "dry", { "PREAMP", "CLEAN", "OFF" }), outMode (p.apvts, "outmode", { "MONO", "STEREO", "PING-PONG" }), in2 (p.apvts, "in2", { "SAME AS I", "SIDECHAIN" }),
      wow (p.apvts, "wow", "WOW"), wear (p.apvts, "wear", "WEAR"), hiss (p.apvts, "hiss", "HISS"),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    limitToggle.setButtonText ("LIMIT");
    syncToggle.setButtonText ("SYNC");
    hallToggle.setButtonText ("SEND");

    vol1.slider.setTooltip ("Volume I: gain of the first input. Past 6 the transistors and the tape start to break up");
    vol2.slider.setTooltip ("Volume II: gain of the second input. It takes the same signal as input I (more drive) or the side-chain, see INPUT II below");
    tone.slider.setTooltip ("Tone of the original sound, and of what goes to tape: bass to the left, treble to the right. As on the machine, the middle is not flat but scooped around 1 kHz");
    strength.slider.setTooltip ("Echo: how loud the echo is");
    duration.slider.setTooltip ("Repeats: about 10 echoes at 5, 20 at 7. Past 8.5 it feeds on itself, held by the tape");
    echoTone.slider.setTooltip ("Tone of the echo alone: darker to the left. It does not change the repeats inside the loop");
    tape.setTooltip ("Tape motor: pressed in, the tape runs down and the echo dies with it. What was on the tape is still there if you start it again within 3 seconds");
    power.setTooltip ("Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)");
    slider.setTooltip ("Slides the record head along the tape: the echo time. Move it while playing and the next echo bends in pitch. In SYNC it steps through the divisions");
    syncToggle.setTooltip ("Echo time from the host's tempo");
    hallToggle.setTooltip ("The machine's echo footswitch. Off = nothing more goes to tape; the last echo rings out");
    length.setTooltip ("Original: 60 to 360 ms. Long: a tape path four times as long, 240 to 1440 ms");
    dry.setTooltip ("The original sound: through the machine's preamp and TONE, untouched, or off (for an aux send)");
    outMode.setTooltip ("Mono as the machine, two tracks side by side, or echoes that cross from left to right");
    in2.setTooltip ("What input II hears");
    wow.slider.setTooltip ("Speed drift of the motor, the roller and the loop. 0 = a perfect transport");
    wear.slider.setTooltip ("Age of the tape: duller, dirtier, with drop-outs and the bump of the splice each time the loop comes round");
    hiss.slider.setTooltip ("Tape hiss. 0 = none");

    panelImg = fromMemory ("panel_jpg");
    {
        const auto black = fromMemory ("knob_black_jpg"), silver = fromMemory ("knob_silver_jpg"), kg = fromMemory ("key_grey_jpg"), kr = fromMemory ("key_red_jpg"), sl = fromMemory ("slider_png");
        const auto fb = fadeCells (black, black.getWidth(), true), fs = fadeCells (silver, silver.getWidth(), true);
        for (auto* k : { &vol1, &tone, &echoTone, &vol2 }) k->film = fb;
        for (auto* k : { &strength, &duration }) k->film = fs;
        tape.film = fadeCells (kg, kg.getHeight() / 2, false);
        power.film = fadeCells (kr, kr.getHeight() / 2, false);
        slider.handle = sl;
    }

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &outKnob, &lowCut, &highCut, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn, &sizeBtn,
             &vol1, &tone, &strength, &duration, &echoTone, &vol2, &tape, &power, &slider,
             &syncToggle, &hallToggle, &division, &length, &dry, &outMode, &in2, &wow, &wear, &hiss, &advButton })
        addAndMakeVisible (c);
    addChildComponent (advPanel);
    advPanel.setWaveView (true);
    advButton.onClick = [this] { setAdvanced (! advOpen); };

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
    sizeBtn.getScale = [this] { return (float) proc.apvts.state.getProperty ("uiScale", 1.0f); };
    sizeBtn.setScale = [this] (float sc) { proc.apvts.state.setProperty ("uiScale", sc, nullptr); setScaleFactor (sc); };

    timerCallback();
    setAdvanced ((bool) proc.apvts.state.getProperty ("advOpen", false));
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    startTimerHz (30);
}

EchoMiniEditor::~EchoMiniEditor() { setLookAndFeel (nullptr); }

void EchoMiniEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH);
}

void EchoMiniEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void EchoMiniEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    recLv = jmax (proc.recLevel.load(), recLv * 0.88f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2)); repaint (recMeter.expanded (4));
    slider.refresh();

    const bool sync = proc.apvts.getRawParameterValue ("sync")->load() > 0.5f, longTape = proc.apvts.getRawParameterValue ("long")->load() > 0.5f;
    const int d = (int) proc.apvts.getRawParameterValue ("div")->load();
    const double ms = sync ? EchoMiniProcessor::syncedMs (d, proc.hostBpm.load())
                           : proc.apvts.getRawParameterValue ("time")->load() * (longTape ? EchoMiniProcessor::kLong : 1.0f);
    const String txt = String (roundToInt (ms)) + " ms" + (sync ? "   " + EchoMiniProcessor::divisionNames()[d] : String());
    if (txt != readoutText) { readoutText = txt; repaint (readout); }
    if (power.isOn() != powerOn) { powerOn = power.isOn(); repaint (stage); }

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
    division.setAlpha (sync ? 1.0f : 0.45f);
    in2.setAlpha (vol2.slider.getValue() > 0.05 ? 1.0f : 0.6f);
}

void EchoMiniEditor::paintFront (Graphics& g)
{
    auto& F = ui::Fonts::get();
    g.setOpacity (1.0f);
    if (panelImg.isValid()) g.drawImage (panelImg, stage.toFloat());
    else { g.setColour (Colour (0xffb9bcc0)); g.fillRect (stage.reduced (26, 16)); g.setColour (Colour (0xff141517)); g.fillRect (160, 138, 1000, 230); }

    const Rectangle<float> panel (160.0f, 138.0f, 1000.0f, 230.0f);
    if (powerOn)
    {   // the two lamps behind the printed panel
        for (float x : { 380.0f, 940.0f })
        {
            g.setGradientFill (ColourGradient (Colour (0x12ffe2b0), x, 172.0f, Colour (0x00ffe2b0), x + 330.0f, 172.0f, true));
            g.fillRect (panel);
        }
    }
    else { g.setColour (Colours::black.withAlpha (0.42f)); g.fillRect (panel); }

    paintBrand (g, brandRect.toFloat(), "3CH0 M1N1", 24.0f);

    const float on = powerOn ? 1.0f : 0.35f;
    g.setColour (amber.withAlpha (on)); g.setFont (F.interBold (21.0f));
    g.drawText (readoutText, readout, Justification::centredRight);

    // record level: green to where the tape starts to round off, red at the zeners
    g.setFont (F.interBold (9.5f)); g.setColour (Colours::white.withAlpha (0.75f * on));
    g.drawText ("REC", recMeter.withX (recMeter.getX() - 34).withWidth (28).expanded (0, 4), Justification::centredRight);
    const int n = 11;
    const float db = Decibels::gainToDecibels (recLv, -60.0f);
    for (int i = 0; i < n; ++i)
    {
        const float at = -27.0f + 2.8f * (float) i;
        const Colour c = i < 7 ? Colour (0xff5fd36a) : i < 9 ? amber : Colour (0xffff4a2e);
        g.setColour (powerOn && db > at ? c : c.withMultipliedBrightness (0.28f).withAlpha (0.8f));
        g.fillRect (Rectangle<float> ((float) recMeter.getX() + 10.0f * (float) i, (float) recMeter.getY(), 7.5f, (float) recMeter.getHeight()));
    }
}

void EchoMiniEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, 0, Colour (0xff141517), 0, (float) topBar.getBottom(), false));
    g.fillRect (topBar);
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth());
    paintMakerLogo (g, Rectangle<float> (20.0f, 8.0f, 128.0f, 70.0f));
    paintMeter (g, inMeter, inLv);
    paintMeter (g, outMeter, outLv);
    {
        g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (grRect.toFloat(), 1.5f);
        const float grDb = -Decibels::gainToDecibels (1.0f - jlimit (0.0f, 0.99f, grLv));
        g.setColour (ui::accent);
        g.fillRoundedRectangle (grRect.toFloat().withWidth (jlimit (0.0f, 1.0f, grDb / 6.0f) * (float) grRect.getWidth()), 1.5f);
    }
    paintFront (g);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cTime, {}, true, false);
    paintCard (g, cTape, "TAPE", true, false);
    paintCard (g, cOut, {}, true, false);
    paintCard (g, cIn2, "INPUT II", true, false);
    auto cap = [&g] (const String& s, Rectangle<int> r) { g.setColour (ui::textDim); drawTracked (g, s, r.toFloat(), ui::Fonts::get().interBold (11.0f), 0.14f, Justification::centredLeft); };
    cap ("DRY", dry.getBounds().withX (cOut.getX() + 14).withWidth (60));
    cap ("ECHO", outMode.getBounds().withX (cOut.getX() + 14).withWidth (60));
    cap ("LENGTH", length.getBounds().withX (length.getX() - 72).withWidth (70));
}

void EchoMiniEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (kStageH);

    auto t = topBar.reduced (20, 8);
    t.removeFromLeft (148);
    inMeter = t.removeFromLeft (4).withSizeKeepingCentre (4, 56);
    t.removeFromLeft (10);
    inKnob.setBounds (t.removeFromLeft (64).withSizeKeepingCentre (64, 76));
    t.removeFromLeft (6);
    autoBtn.setBounds (t.removeFromLeft (52).withSizeKeepingCentre (52, 22));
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
    {
        auto pa = Rectangle<int> (300, 32).withCentre ({ kW / 2, topBar.getCentreY() });
        prevBtn.setBounds (pa.removeFromLeft (32));
        nextBtn.setBounds (pa.removeFromRight (32));
        presetBox.setBounds (pa.reduced (4, 0));
    }

    // ---- the front (Blender: blender/echomini/echo_front.py, same px)
    EmKnob* k[] { &vol1, &tone, &strength, &duration, &echoTone, &vol2 };
    const int x[] { 224, 336, 448, 872, 984, 1096 };
    for (int i = 0; i < 6; ++i) k[i]->setBounds (x[i] - 36, kKnobY - 36, 72, 72);
    tape.setBounds (628 - 28, kKnobY - 30, 56, 60);
    power.setBounds (692 - 28, kKnobY - 30, 56, 60);
    slider.setBounds (kSlotX - EmTape::kMargin, kSlotY + 8 - 60, EmTape::kTravel + 2 * EmTape::kMargin, 120);
    brandRect = Rectangle<int> (980, 106, 180, 28);
    readout = Rectangle<int> (960, 158, 182, 28);
    recMeter = Rectangle<int> (210, 168, 110, 8);

    // ---- strip: TIME | TAPE | DRY + ECHO | INPUT II | ADVANCED tab, the drawer under it
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kClosedH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (kClosedH);
    advPanel.setBounds (drawer);
    cIn2 = s.removeFromRight (200); s.removeFromRight (10);
    cOut = s.removeFromRight (330); s.removeFromRight (10);
    cTape = s.removeFromRight (236); s.removeFromRight (10);
    cTime = s;
    auto a = cTime.reduced (14, 16);
    {
        auto top = a.removeFromTop (28);
        syncToggle.setBounds (top.removeFromLeft (78));
        top.removeFromLeft (12);
        division.setBounds (top);
        auto bot = a.removeFromBottom (28);
        hallToggle.setBounds (bot.removeFromLeft (84));
        length.setBounds (bot.removeFromRight (210));
    }
    layoutRow (cTape.reduced (8, 6).withTrimmedTop (22), { &wow, &wear, &hiss }, 66, 88);
    auto o = cOut.reduced (14, 16);
    dry.setBounds (o.removeFromTop (28).withTrimmedLeft (58));
    outMode.setBounds (o.removeFromBottom (28).withTrimmedLeft (58));
    in2.setBounds (cIn2.reduced (12, 0).withSizeKeepingCentre (cIn2.getWidth() - 24, 28).translated (0, 10));
}
