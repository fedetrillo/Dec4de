#include "SportsmanEditor.h"
#if __has_include("SportsmanImg.h")
 #include "SportsmanImg.h"
 #define SP_HAS_IMG 1
#else
 #define SP_HAS_IMG 0
#endif

using namespace juce;

namespace
{
    const Colour ink (0xffeef4f5);   // white print on the blue plate

#if SP_HAS_IMG
    // a rendered film strip (JPEG, square cells stacked vertically), each cell's edge faded out in a circle
    Image loadRoundStrip (const char* name)
    {
        int n = 0;
        auto* d = SportsmanImg::getNamedResource (name, n);
        if (d == nullptr) return {};
        auto src = ImageCache::getFromMemory (d, n);
        if (! src.isValid()) return {};
        Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
        { Graphics g (im); g.drawImageAt (src, 0, 0); }
        const int cell = im.getWidth();
        const float R = (float) cell * 0.5f, fade = jmax (4.0f, (float) cell * 0.06f);
        Image::BitmapData bd (im, Image::BitmapData::readWrite);
        for (int y = 0; y < im.getHeight(); ++y)
            for (int x = 0; x < cell; ++x)
            {
                const float dx = (float) x + 0.5f - R, dy = (float) (y % cell) + 0.5f - R;
                const float t = jlimit (0.0f, 1.0f, (R - std::sqrt (dx * dx + dy * dy)) / fade);
                if (t < 1.0f) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (t * t * (3.0f - 2.0f * t)));
            }
        return im;
    }
#endif

}

// ---------------------------------------------------------------------------------------------- SpKnob
void SpKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    if (film) return;
    // fallback when the rendered art is missing
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float R = r.getWidth() * 0.5f, a = a0 + pos * (a1 - a0);
    g.setColour (Colour (0xff101012)); g.fillEllipse (r);
    g.setColour (Colour (0xffd8d9db)); g.fillEllipse (r.reduced (R * 0.4f));
    g.setColour (Colours::white); g.drawLine (Line<float> (r.getCentre().getPointOnCircumference (R * 0.65f, a), r.getCentre().getPointOnCircumference (R * 0.95f, a)), 3.0f);
}

SpKnob::SpKnob (AudioProcessorValueTreeState& s, const String& id, const String& l)
    : label (l), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
SpKnob::~SpKnob() { slider.setLookAndFeel (nullptr); }

void SpKnob::resized() { slider.setBounds (getLocalBounds().withHeight (108)); }

void SpKnob::setFilmStrip (Image strip, int frames)
{
    film = std::move (strip); filmFrames = frames; lnf.film = film.isValid(); repaint();
}

void SpKnob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    g.setFont (F.interMed (11.0f));
    if (filmFrames > 0 && film.isValid())
    {
        const int cell = film.getWidth();
        const int i = jlimit (0, filmFrames - 1, roundToInt ((float) slider.valueToProportionOfLength (slider.getValue()) * (float) (filmFrames - 1)));
        const float half = (float) cell * 0.25f;
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (half * 2.0f, half * 2.0f).withCentre (slider.getBounds().toFloat().getCentre()));
        g.setColour (ink.withAlpha (0.85f));
        g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 14.0f), Justification::centred);
        return;
    }
    g.setColour (ink);
    g.drawText (label, b.withHeight (22.0f), Justification::centred);
    g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 16.0f), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- SpJacks / SpRocker
namespace
{
    void drawCell (Graphics& g, const Image& film, int i, Point<float> c)
    {
        const int cell = film.getWidth();
        const float d = (float) cell * 0.5f;
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (d, d).withCentre (c));
    }
}

SpJacks::SpJacks (AudioProcessorValueTreeState& s, const String& id, int ch)
    : channel (ch),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr),
      chAtt (*s.getParameter ("channel"), [this] (float v) { routed = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
    chAtt.sendInitialUpdate();
}
void SpJacks::mouseDown (const MouseEvent& e)
{
    att.setValueAsCompleteGesture (e.position.getDistanceFrom (c[0]) <= e.position.getDistanceFrom (c[1]) ? 0.0f : 1.0f);
    if (routed != channel && routed != 2) chAtt.setValueAsCompleteGesture ((float) channel);
}
void SpJacks::paint (Graphics& g)
{
    const bool here = routed == channel || routed == 2;
    for (int i = 0; i < 2; ++i)
    {
        if (film.isValid()) { drawCell (g, film, here && i == selected ? 1 : 0, c[i]); continue; }
        g.setColour (Colour (0xffb9bcc0)); g.fillEllipse (Rectangle<float> (34, 34).withCentre (c[i]));
        g.setColour (here && i == selected ? Colour (0xffc03020) : Colours::black); g.fillEllipse (Rectangle<float> (16, 16).withCentre (c[i]));
    }
}

SpRocker::SpRocker (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void SpRocker::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void SpRocker::paint (Graphics& g)
{
    const auto c = getLocalBounds().toFloat().getCentre();
    if (film.isValid()) { drawCell (g, film, on ? 1 : 0, c); return; }
    g.setColour (Colours::black); g.fillRect (Rectangle<float> (50, 30).withCentre (c));
    g.setColour (ink); g.fillRect (Rectangle<float> (3, 12).withCentre (c.translated (on ? 9.0f : -9.0f, 0)));
}

// ---------------------------------------------------------------------------------------------- editor
namespace { constexpr int kW = 1320, kStageH = 300, kClosedH = 86 + kStageH + 164, kOpenH = kClosedH + 438; }

SportsmanEditor::SportsmanEditor (SportsmanProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      lid (p.apvts, "lid", "LID"),
      stdJacks (p.apvts, "stdjack", 0), fxJacks (p.apvts, "fxjack", 1),
      power (p.apvts, "power"), phase (p.apvts, "phase"), standby (p.apvts, "standby"), tremSw (p.apvts, "tremsw"), revSw (p.apvts, "revsw"),
      channel (p.apvts, "channel", { "STANDARD", "TREM-REV", "BOTH" }),
      boostKnob (p.apvts, "boost", "BOOST"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle),
      cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabmodel", { "ORIG 2x12\"", "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality while playing. The circuit runs 4x oversampled instead of 2x, for about twice the CPU. Exports always render in HQ.");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    cabToggle.setTooltip ("Speaker simulation after the amp. Off = the raw speaker output straight to the DAW, for your own cab or IR");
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) SportsmanProcessor::cabIR));
                repaint();
            });
    };
    struct K { const char *id, *label, *tip; };
    for (auto& k : std::initializer_list<K> {
             { "stdvolume", "VOLUME", "Standard channel volume. This channel is the louder and dirtier one: it breaks up from about 6" },
             { "stdtone", "TONE", "Standard channel tone: fades between a dark path and a bright one. In the middle both meet and the low mids are scooped" },
             { "volume", "VOLUME", "Tremolo-Reverb channel volume. Two pots on one shaft, as in the amp: it also sets how hard the springs are driven" },
             { "tone", "TONE", "Tremolo-Reverb channel tone. It shapes the dry sound only, the reverb is taken before it" },
             { "speed", "SPEED", "Tremolo speed: about 4 to 7 Hz, the range of the original oscillator" },
             { "intensity", "INTENSITY", "Tremolo depth. It swings the bias of the valve after the reverb, so the tails pulse too. Only on the Tremolo-Reverb channel" },
             { "reverb", "INTENSITY", "Reverb: level of the spring tank. It also loads the dry sound a little, as in the amp. Only on the Tremolo-Reverb channel" } })
    {
        auto* n = knobs.add (new SpKnob (p.apvts, k.id, k.label));
        n->slider.setTooltip (k.tip);
        addAndMakeVisible (n);
    }
    lid.slider.setTooltip ("Lid: something in front of the speaker. 0 = closed (muffled, boxy), 10 = open. Works on every cab, IR included");
    stdJacks.setTooltip ("Standard channel inputs. LOW is full range; HIGH is the treble input, with the bass cut by a small capacitor");
    fxJacks.setTooltip ("Tremolo-Reverb channel inputs. LOW is full range; HIGH is the treble input, with the bass cut by a small capacitor");
    phase.setTooltip ("With BOTH: on = the channels add up. Off = as in the real amp, where they come out in opposite phase and partly cancel");
    standby.setTooltip ("Standby: mutes the amp with the valves kept warm (the original switch grounds the signal). The lamp lights while muted");
    power.setTooltip ("Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
    tremSw.setTooltip ("Tremolo foot switch: off lets the tremolo die away");
    revSw.setTooltip ("Reverb foot switch: off stops feeding the springs, the tail rings out");
    boostKnob.slider.setTooltip ("Boost: a one-transistor silicon booster pedal in front of the amp, 0 = bypassed, up to +24 dB");
#if SP_HAS_IMG
    {
        int n = 0;
        if (auto* d = SportsmanImg::getNamedResource ("panel_jpg", n)) panelImg = ImageCache::getFromMemory (d, n);
        if (panelImg.isValid())
        {
            // the whole front is one Blender render (blender/sportsman/sp_front.py); the knobs, jacks, rockers
            // and lamps are film strips; the logo is painted live
            const auto strip = loadRoundStrip ("knob_jpg");
            for (auto* k : knobs) k->setFilmStrip (strip, 64);
            stdJacks.film = fxJacks.film = loadRoundStrip ("jack_jpg");
            power.film = phase.film = standby.film = tremSw.film = revSw.film = loadRoundStrip ("rocker_jpg");
            lampFilm = loadRoundStrip ("lamp_jpg");
        }
    }
#endif

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &stdJacks, &fxJacks, &power, &phase, &standby, &tremSw, &revSw, &channel, &lid, &boostKnob, &roomMix, &roomSize, &roomToggle,
             &cabToggle, &cabType, &irButton })
        addAndMakeVisible (c);
    advButton.onClick = [this] { setAdvanced (! advOpen); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);
    advPanel.setWaveView (true);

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
    tuner.attach (*this);
    startTimerHz (30);
}

SportsmanEditor::~SportsmanEditor() { setLookAndFeel (nullptr); }

void SportsmanEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH);
}

void SportsmanEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void SportsmanEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    driveLv = jmax (proc.drive.load(), driveLv * 0.8f);
    vA = proc.supply.load();
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (powerLamp); repaint (standbyLamp);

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

    phase.setAlpha (proc.apvts.getRawParameterValue ("channel")->load() > 1.5f ? 1.0f : 0.5f);
    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &roomMix, (Component*) &roomSize }) c->setAlpha (roomToggle.getToggleState() ? 1.0f : 0.45f);
    const bool cabOn = cabToggle.getToggleState();
    for (auto* c : { (Component*) &cabType, (Component*) &irButton, (Component*) &lid }) c->setAlpha (cabOn ? 1.0f : 0.45f);
    boostKnob.setAlpha (proc.apvts.getRawParameterValue ("boost")->load() > 0.05f ? 1.0f : 0.6f);
}

void SportsmanEditor::paintAmp (Graphics& g)
{
    if (panelImg.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (panelImg, stage.toFloat());
        paintBrand (g, brandRect.toFloat(), "SP0RTSM4N", 60.0f);
        paintLamps (g);
        return;
    }
    g.setColour (Colour (0xff0a86ac)); g.fillRect (24, 100, 1272, 274);
    g.setColour (Colour (0xff101012)); g.fillRect (24, 322, 1272, 52);
    paintBrand (g, brandRect.toFloat(), "SP0RTSM4N", 60.0f);
    paintLamps (g);
}

void SportsmanEditor::paintLamps (Graphics& g)
{
    // the power lamp follows the high tension (it dips as the supply sags); the other is the standby neon
    const bool on = proc.apvts.getRawParameterValue ("power")->load() > 0.5f, sby = proc.apvts.getRawParameterValue ("standby")->load() > 0.5f;
    auto lamp = [&] (Rectangle<int> r, float lv)
    {
        const auto c = r.toFloat().getCentre();
        if (! lampFilm.isValid())
        {
            g.setColour (Colour (0xff40250a).interpolatedWith (Colour (0xffffb040), lv));
            g.fillRect (Rectangle<float> (44, 16).withCentre (c));
            return;
        }
        drawCell (g, lampFilm, 0, c);
        g.saveState(); g.setOpacity (lv); drawCell (g, lampFilm, 1, c); g.restoreState();
    };
    lamp (powerLamp, on ? jlimit (0.3f, 1.0f, 0.3f + 0.7f * (vA - 270.0f) / 100.0f) : 0.0f);
    lamp (standbyLamp, on && sby ? 1.0f : 0.0f);
}

void SportsmanEditor::paint (Graphics& g)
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
    paintAmp (g);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cBoost, "BOOST", true, false);
    paintCard (g, cInput, "INPUT", true, false);
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (12.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void SportsmanEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (kStageH);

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
        auto tcol = t.withSizeKeepingCentre (jmin (300, t.getWidth()), 60);
        auto pa = tcol.removeFromTop (32);
        tuner.mini.setBounds (tcol.removeFromBottom (22));
        tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (jmax (stage.getHeight(), 340)));
        prevBtn.setBounds (pa.removeFromLeft (32));
        nextBtn.setBounds (pa.removeFromRight (32));
        presetBox.setBounds (pa.reduced (4, 0));
    }

    // ---- the amp front (Blender: blender/sportsman/sp_front.py, same px)
    brandRect = Rectangle<int> (531, 180, 274, 76);
    {
        const int x[] = { 110, 220, 365, 475, 865, 975, 1160 };
        for (int i = 0; i < knobs.size(); ++i) knobs[i]->setBounds (x[i] - 54, 218 - 54, 108, 120);
    }
    constexpr int by = 348;
    stdJacks.setBounds (80, by - 25, 170, 50);
    fxJacks.setBounds (335, by - 25, 170, 50);
    for (auto* j : { &stdJacks, &fxJacks }) { j->c[0] = { 30.0f, 25.0f }; j->c[1] = { 140.0f, 25.0f }; }
    {
        SpRocker* r[] = { &power, &phase, &standby, &tremSw, &revSw };
        const int x[] = { 600, 690, 845, 1040, 1160 };
        for (int i = 0; i < 5; ++i) r[i]->setBounds (x[i] - 30, by - 30, 60, 60);
    }
    powerLamp = Rectangle<int> (64, 64).withCentre ({ 765, by });
    standbyLamp = Rectangle<int> (64, 64).withCentre ({ 920, by });

    // ---- strip: BOOST | INPUT | CAB | ROOM | ADVANCED tab (signal order), the drawer under it
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kClosedH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (kClosedH);
    advPanel.setBounds (drawer);
    cBoost = s.removeFromLeft (110); s.removeFromLeft (10);
    cInput = s.removeFromLeft (290); s.removeFromLeft (10);
    channel.setBounds (cInput.withSizeKeepingCentre (cInput.getWidth() - 28, 30).withY (cInput.getY() + 58));
    cRoom = s.removeFromRight (180); s.removeFromRight (10);
    cCab = s;
    constexpr int kH = 100;
    {
        auto bb = cBoost.reduced (10, 8);
        bb.removeFromTop (26);
        boostKnob.setBounds (bb.withSizeKeepingCentre (80, kH));
    }
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 64, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    lid.setBounds (cb.removeFromRight (74).withSizeKeepingCentre (70, kH));
    cb.removeFromRight (10);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (14);
    auto irRow = cb.removeFromTop (26);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (8);
}
