#include "SupremEditor.h"
#if __has_include("SupremImg.h")
 #include "SupremImg.h"
 #define SU_HAS_IMG 1
#else
 #define SU_HAS_IMG 0
#endif

using namespace juce;

namespace
{
    const Colour ink (0xff141416);   // black silkscreen on the aluminium

#if SU_HAS_IMG
    // a rendered film strip (JPEG, square cells stacked vertically), each cell's edge faded out in a circle
    Image loadRoundStrip (const char* name)
    {
        int n = 0;
        auto* d = SupremImg::getNamedResource (name, n);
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

// ---------------------------------------------------------------------------------------------- SuKnob
void SuKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    if (film) return;
    // fallback when the rendered art is missing
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float R = r.getWidth() * 0.5f, a = a0 + pos * (a1 - a0);
    g.setColour (Colour (0xff101012)); g.fillEllipse (r);
    g.setColour (Colour (0xffd8d9db)); g.fillEllipse (r.reduced (R * 0.4f));
    g.setColour (Colours::white); g.drawLine (Line<float> (r.getCentre().getPointOnCircumference (R * 0.65f, a), r.getCentre().getPointOnCircumference (R * 0.95f, a)), 3.0f);
}

SuKnob::SuKnob (AudioProcessorValueTreeState& s, const String& id)
    : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
SuKnob::~SuKnob() { slider.setLookAndFeel (nullptr); }

void SuKnob::resized() { slider.setBounds (getLocalBounds().withSizeKeepingCentre (72, 72).withY (20)); }   // centre at y = 56

void SuKnob::setFilmStrip (Image strip, int frames)
{
    film = std::move (strip); filmFrames = frames; lnf.film = film.isValid(); repaint();
}

void SuKnob::paint (Graphics& g)
{
    if (filmFrames > 0 && film.isValid())
    {
        const int cell = film.getWidth();
        const int i = jlimit (0, filmFrames - 1, roundToInt ((float) slider.valueToProportionOfLength (slider.getValue()) * (float) (filmFrames - 1)));
        const float d = (float) cell * 0.5f;
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (d, d).withCentre (slider.getBounds().toFloat().getCentre()));
    }
    g.setFont (ui::Fonts::get().interMed (10.5f));
    g.setColour (ink.withAlpha (0.8f));
    g.drawText (valueText ? valueText (slider.getValue()) : String (slider.getValue(), 1), getLocalBounds().withTop (getHeight() - 15), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- SuToggle
namespace
{
    void drawCell (Graphics& g, const Image& film, int i, Point<float> c)
    {
        const int cell = film.getWidth();
        const float d = (float) cell * 0.5f;
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), Rectangle<float> (d, d).withCentre (c));
    }
}

SuToggle::SuToggle (AudioProcessorValueTreeState& s, const String& id, bool inv)
    : invert (inv), att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void SuToggle::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void SuToggle::paint (Graphics& g)
{
    const bool up = on != invert;
    const auto c = getLocalBounds().toFloat().getCentre();
    if (film.isValid()) { drawCell (g, film, up ? 0 : 1, c); return; }
    g.setColour (Colour (0xffb9bcc0)); g.fillEllipse (Rectangle<float> (34, 34).withCentre (c));
    g.setColour (Colours::black); g.drawLine (Line<float> (c, c.translated (0, up ? -22.0f : 22.0f)), 7.0f);
}

// ---------------------------------------------------------------------------------------------- editor
namespace { constexpr int kW = 1320, kStageH = 240, kClosedH = 86 + kStageH + 164, kOpenH = kClosedH + 438; }

SupremEditor::SupremEditor (SupremProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      volume (p.apvts, "volume"), bass (p.apvts, "bass"), treble (p.apvts, "treble"), hall (p.apvts, "hall"), master (p.apvts, "master"),
      vibrato (p.apvts, "vibrato"), tempo (p.apvts, "tempo"), lid (p.apvts, "lid", "LID"),
      vibOn (p.apvts, "vibon", false), standby (p.apvts, "standby", true), power (p.apvts, "power", false),
      modelSel (p.apvts, "model", { "SUPER 80", "LUXOR 30" }), syncAtt (p.apvts, "vibsync", syncBtn),
      boostKnob (p.apvts, "boost", "BOOST"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle),
      cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabmodel", { "2x12\"", "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) SupremProcessor::cabIR));
                repaint();
            });
    };
    volume.slider.setTooltip (String::fromUTF8 ("Lautst\xc3\xa4rke: channel volume, right after the first valve and the tone controls. The SUPER 80 has a lot of gain: it breaks up early"));
    bass.slider.setTooltip ("Bass: low end");
    treble.slider.setTooltip (String::fromUTF8 ("H\xc3\xb6hen: treble. On the SUPER 80 it brings in the full-range path, so it adds level too"));
    hall.slider.setTooltip ("Echo-Hall: the LUXOR 30's valve-driven spring reverb, lent to the SUPER 80 (its schematic leaves it out)");
    master.slider.setTooltip (String::fromUTF8 ("Gesamtlautst\xc3\xa4rke: master volume, SUPER 80 only. As on the real amp it does not go down to silence"));
    vibrato.slider.setTooltip ("Vibrato: depth of the tremolo. The SUPER 80 modulates the driver valves, the LUXOR 30 the bias of the EL34s (deeper)");
    tempo.slider.setTooltip ("Tempo: speed of the vibrato, 2 to 10 Hz");
    vibOn.setTooltip ("Vibrato on / off (the footswitch on the real amps)");
    syncBtn.setTooltip ("Sync: the vibrato follows the DAW's tempo. TEMPO then picks a note length, one per mark, from 1/1 to 1/16T, and the loudest point falls on the beat while the DAW plays");
    syncBtn.setClickingTogglesState (true);
    syncBtn.setLookAndFeel (&syncLnf);
    syncBtn.onStateChange = [this] { tempo.repaint(); };
    tempo.valueText = [this] (double v) { return syncBtn.getToggleState() ? String (SupremProcessor::divName (SupremProcessor::divIndex ((float) v))) : String (v, 1); };
    lid.slider.setTooltip ("Lid: something in front of the speaker. 0 = closed (muffled, boxy), 10 = open. Works on every cab, IR included");
    standby.setTooltip ("Vollbetrieb / Standby: lever down cuts the high tension. The note dies away as the capacitors drain, and swells back when you lift it");
    power.setTooltip ("Power: off = the amp is bypassed and the untouched input goes through (ROOM, ADVANCED and OUTPUT stay on)");
    boostKnob.slider.setTooltip ("Boost: a one-transistor silicon booster pedal in front of the amp, 0 = bypassed, up to +24 dB");
#if SU_HAS_IMG
    {
        // the fronts are Blender renders (blender/suprem/sup_front.py); knobs and levers are film strips,
        // the lamps, the logo and the values are painted live
        const char* names[2] { "panel_super_jpg", "panel_luxor_jpg" };
        for (int i = 0; i < 2; ++i) { int n = 0; if (auto* d = SupremImg::getNamedResource (names[i], n)) panelImg[i] = ImageCache::getFromMemory (d, n); }
        const auto strip = loadRoundStrip ("knob_jpg");
        for (auto* k : { &volume, &bass, &treble, &hall, &master, &vibrato, &tempo }) k->setFilmStrip (strip, 64);
        standby.film = power.film = loadRoundStrip ("toggle_jpg");
        vibOn.film = loadRoundStrip ("toggle_vib_jpg");
    }
#endif

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &volume, &bass, &treble, &hall, &master, &vibrato, &tempo, &vibOn, &syncBtn, &standby, &power, &modelSel, &lid, &boostKnob, &roomMix, &roomSize, &roomToggle,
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
    showModel();
    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    tuner.attach (*this);
    startTimerHz (30);
}

SupremEditor::~SupremEditor() { syncBtn.setLookAndFeel (nullptr); setLookAndFeel (nullptr); }

void SupremEditor::showModel()
{
    const int m = proc.apvts.getRawParameterValue ("model")->load() > 0.5f ? 1 : 0;
    if (m == shownModel) return;
    shownModel = m;
    master.setVisible (m == 0);      // the LUXOR 30 has neither
    standby.setVisible (m == 0);
    repaint();
}

void SupremEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH);
}

void SupremEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void SupremEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    driveLv = jmax (proc.drive.load(), driveLv * 0.8f);
    vA = proc.supply.load();
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (lampRect);
    showModel();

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

    for (auto* k : { &vibrato, &tempo }) k->setAlpha (vibOn.isOn() ? 1.0f : 0.75f);
    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &roomMix, (Component*) &roomSize }) c->setAlpha (roomToggle.getToggleState() ? 1.0f : 0.45f);
    const bool cabOn = cabToggle.getToggleState();
    for (auto* c : { (Component*) &cabType, (Component*) &irButton, (Component*) &lid }) c->setAlpha (cabOn ? 1.0f : 0.45f);
    boostKnob.setAlpha (proc.apvts.getRawParameterValue ("boost")->load() > 0.05f ? 1.0f : 0.6f);
}

void SupremEditor::paintAmp (Graphics& g)
{
    const auto& img = panelImg[jmax (0, shownModel)];
    if (img.isValid()) { g.setOpacity (1.0f); g.drawImage (img, stage.toFloat()); }
    else { g.setColour (Colour (0xffc4c4c2)); g.fillRect (plate); }
    g.setColour (Colour (0xff17181a)); g.fillRoundedRectangle (modelSel.getBounds().toFloat().expanded (1.0f), 6.0f);
    paintBrand (g, brandRect.toFloat(), "SUPR3M", 30.0f);
    paintLamps (g);
}

// a small black key printed on the front, lit in the accent colour when on
void SupremEditor::SyncLnf::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (b.getToggleState() ? ui::accent : Colour (over ? 0xff2a2b2e : 0xff17181a)); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (r, 3.0f, 1.0f);
}
void SupremEditor::SyncLnf::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setColour (b.getToggleState() ? Colour (0xff101113) : Colour (0xffd6d7d9));
    g.setFont (ui::Fonts::get().interMed (10.0f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), Justification::centred);
}

// square jewels: green = high tension up (it dips as the supply sags), red = mains
void SupremEditor::paintLamps (Graphics& g)
{
    const bool on = proc.apvts.getRawParameterValue ("power")->load() > 0.5f;
    const float ht = on ? jlimit (0.06f, 1.0f, (vA - 250.0f) / 200.0f) : 0.0f;
    auto jewel = [&g] (Point<float> c, Colour col, float lv)
    {
        const auto r = Rectangle<float> (24, 24).withCentre (c);
        g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (r.expanded (3.0f).translated (0.5f, 2.0f), 3.0f);
        g.setGradientFill (ColourGradient (Colour (0xfff0f1f2), r.getX(), r.getY(), Colour (0xff6d7074), r.getRight(), r.getBottom(), false));
        g.fillRoundedRectangle (r.expanded (2.5f), 3.0f);
        g.setGradientFill (ColourGradient (col.brighter (0.7f * lv).withMultipliedBrightness (0.28f + 0.72f * lv), c.x - 3, c.y - 4, col.darker (1.2f).withMultipliedBrightness (0.4f + 0.6f * lv), r.getRight(), r.getBottom(), true));
        g.fillRoundedRectangle (r, 1.5f);
        g.setColour (Colours::white.withAlpha (0.10f + 0.12f * lv)); g.fillRoundedRectangle (r.reduced (3.0f).withHeight (6.0f), 1.5f);
        g.setColour (Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (r, 1.5f, 1.0f);
        if (lv > 0.0f) { g.setGradientFill (ColourGradient (col.withAlpha (0.30f * lv), c, col.withAlpha (0.0f), c.translated (30.0f, 0), true)); g.fillEllipse (Rectangle<float> (60, 60).withCentre (c)); }
    };
    if (shownModel == 0) jewel ({ 1026.0f, 145.0f }, Colour (0xff18c860), ht);
    jewel ({ 1092.0f, 145.0f }, Colour (0xffff2a1c), on ? 1.0f : 0.0f);
}

void SupremEditor::paint (Graphics& g)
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
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (12.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void SupremEditor::resized()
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

    // ---- the amp's front (Blender: blender/suprem/sup_front.py, same px)
    plate = Rectangle<int> (24, 100, 1272, 166);
    brandRect = Rectangle<int> (560, 278, 200, 30);
    lampRect = Rectangle<int> (994, 112, 132, 66);
    {
        SuKnob* k[] { &volume, &bass, &treble, &hall, &master, &vibrato, &tempo };
        const int x[] { 198, 302, 406, 510, 632, 754, 858 };
        for (int i = 0; i < 7; ++i) k[i]->setBounds (x[i] - 48, 110, 96, 116);
    }
    vibOn.setBounds (942 - 26, 166 - 30, 52, 60);
    syncBtn.setBounds (942 - 24, 203, 48, 17);
    standby.setBounds (1168 - 26, 152 - 30, 52, 60);
    power.setBounds (1250 - 26, 152 - 30, 52, 60);
    modelSel.setBounds (1034, 280, 224, 26);

    // ---- strip: BOOST | CAB | ROOM | ADVANCED tab (signal order), the drawer under it
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kClosedH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (kClosedH);
    advPanel.setBounds (drawer);
    cBoost = s.removeFromLeft (150); s.removeFromLeft (10);
    cRoom = s.removeFromRight (210); s.removeFromRight (10);
    cCab = s;
    constexpr int kH = 100;
    {
        auto bb = cBoost.reduced (10, 8);
        bb.removeFromTop (26);
        boostKnob.setBounds (bb.withSizeKeepingCentre (80, kH));
    }
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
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
