#include "SynthEditor.h"

using namespace juce;

namespace
{
    constexpr int kW = 1320, kStageH = 500, kClosedH = 86 + kStageH + 164, kOpenH = kClosedH + 438;
    const Colour panelCol (0xff1d1e21);
    const Colour cream (0xffe9e2d0);
}

// ============================================================ fader
SynthFader::SynthFader (AudioProcessorValueTreeState& s, const String& id, const String& l)
    : label (l), att (s, id, slider)
{
    slider.setSliderStyle (Slider::LinearVertical);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setMouseDragSensitivity (260);
    slider.setVelocityBasedMode (false);
    slider.setDoubleClickReturnValue (true, 5.0);
    addAndMakeVisible (slider);
}

void SynthFader::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (40);
    slider.setBounds (r.withSizeKeepingCentre (44, r.getHeight()));
    slot = slider.getBounds().reduced (0, 13);
}

void SynthFader::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const float cx = (float) slot.getCentreX();
    // scale: ticks both sides, numbers 0 / 5 / 10 on the left
    for (int i = 0; i <= 10; ++i)
    {
        const float y = (float) slot.getBottom() - (float) slot.getHeight() * (float) i / 10.0f;
        const bool major = i % 5 == 0;
        g.setColour (cream.withAlpha (major ? 0.85f : 0.45f));
        const float w = major ? 12.0f : 7.0f;
        g.fillRect (Rectangle<float> (cx - 13.0f - w, y - 0.6f, w, 1.2f));
        g.fillRect (Rectangle<float> (cx + 13.0f, y - 0.6f, w, 1.2f));
        if (major)
        {
            g.setFont (F.narrow (11.0f));
            g.drawText (String (i), Rectangle<float> (cx - 48.0f, y - 7.0f, 20.0f, 14.0f), Justification::centredRight, false);
        }
    }
    // the slot cut in the panel
    auto s = slot.toFloat().withSizeKeepingCentre (8.0f, (float) slot.getHeight() + 14.0f);
    g.setColour (Colours::black); g.fillRoundedRectangle (s, 4.0f);
    g.setColour (Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (s.translated (0, 1.0f), 4.0f, 1.0f);
    g.setColour (cream);
    auto lab = getLocalBounds().removeFromBottom (36).toFloat();
    g.setFont (F.narrow (13.0f));
    g.drawFittedText (label, lab.toNearestInt(), Justification::centredTop, 2, 1.0f);
}

void SynthFaderLnf::drawLinearSlider (Graphics& g, int x, int, int w, int, float pos, float, float, Slider::SliderStyle, Slider& s)
{
    const Colour acc = Colour::fromString (s.getProperties().getWithDefault ("accent", "ffa48cff").toString());
    auto cap = Rectangle<float> (34.0f, 22.0f).withCentre ({ (float) x + (float) w * 0.5f, pos });
    // shadow, body, top light, centre line
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (cap.translated (0, 3.0f).expanded (1.0f), 4.0f);
    g.setGradientFill (ColourGradient (Colour (0xfff4f4f2), cap.getX(), cap.getY(), Colour (0xffb3b5b8), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 3.5f);
    g.setColour (Colour (0xff7b7e83));
    for (int i = -2; i <= 2; ++i)
        if (i != 0) g.fillRect (Rectangle<float> (cap.getX() + 5.0f, cap.getCentreY() + (float) i * 3.2f - 0.5f, cap.getWidth() - 10.0f, 1.0f));
    g.setColour (acc.darker (0.2f));
    g.fillRect (Rectangle<float> (cap.getX() + 3.0f, cap.getCentreY() - 1.2f, cap.getWidth() - 6.0f, 2.4f));
    g.setColour (Colours::black.withAlpha (0.4f)); g.drawRoundedRectangle (cap, 3.5f, 1.0f);
}

// ============================================================ editor
SynthEditor::SynthEditor (SynthProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      modelSel (p.apvts, "model", { "GUITARRA", "BAJO" }),
      trigger (p.apvts, "trigger", "TRIGGER"),
      sub (p.apvts, "sub", "SUB OCTAVE"), guitar (p.apvts, "guitar", "GUITAR"), octave (p.apvts, "octave", "OCTAVE"),
      square (p.apvts, "square", "SQUARE WAVE"),
      attack (p.apvts, "attack", "ATTACK DELAY"),
      resonance (p.apvts, "resonance", "RESONANCE"), start (p.apvts, "start", "START FREQ"), stop (p.apvts, "stop", "STOP FREQ"),
      rate (p.apvts, "rate", "RATE"),
      squelch (p.apvts, "squelch", "SQUELCH", Colour (0xff1b1c1f)),
      cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabmodel", { "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    cabToggle.setTooltip ("Un altavoz de ampli detras del sinte (o un IR). Apagado = la salida del pedal en directo");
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) SynthProcessor::cabIR));
                repaint();
            });
    };

    for (auto* f : { &trigger, &sub, &guitar, &octave, &square, &attack, &resonance, &start, &stop, &rate })
        f->slider.setLookAndFeel (&faderLnf);
    trigger.slider.setTooltip ("Sensibilidad del detector de ataque: cuanto mas alto, notas mas suaves relanzan el barrido");
    sub.slider.setTooltip ("Suboctava: la guitarra multiplicada por un flip-flop que divide entre dos");
    guitar.slider.setTooltip ("La guitarra limpia (pasa tambien por el filtro)");
    octave.slider.setTooltip ("Octava arriba: rectificador de onda completa");
    square.slider.setTooltip ("Onda cuadrada a la frecuencia de la nota, con la dinamica de tu pua");
    attack.slider.setTooltip ("Retardo de ataque: el volumen entra despacio en cada nota (efecto violin)");
    resonance.slider.setTooltip ("Resonancia del filtro de 3 polos");
    start.slider.setTooltip ("Frecuencia del filtro al empezar la nota");
    stop.slider.setTooltip ("Frecuencia a la que llega el filtro");
    rate.slider.setTooltip ("Velocidad del barrido de START a STOP");
    squelch.setGeometry (62, 40.0f, 10.0f, 13.0f);
    squelch.setInk (cream.withAlpha (0.8f), cream);
    squelch.slider.setTooltip ("SQUELCH (trimmer interno): por debajo de este nivel el VCA se cierra y la octava calla");

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &modelSel, &trigger, &sub, &guitar, &octave, &square, &attack, &resonance, &start, &stop, &rate, &squelch,
             &roomMix, &roomSize, &roomToggle, &cabToggle, &cabType, &irButton })
        addAndMakeVisible (c);
    advButton.onClick = [this] { setAdvanced (! advOpen); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);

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
    // first frame: a sweep already drawn on the screen
    for (int i = 0; i < kHist; ++i)
    {
        const float t = (float) (i % 110) / 110.0f;
        const double lo = bass() ? 35.0 : 70.0, hi = bass() ? 3500.0 : 7000.0;
        const float a = (float) (std::log (lo * std::pow (hi / lo, stop.slider.getValue() / 10.0) / 30.0) / std::log (8000.0 / 30.0));
        const float b = (float) (std::log (lo * std::pow (hi / lo, start.slider.getValue() / 10.0) / 30.0) / std::log (8000.0 / 30.0));
        hist[i] = a + (b - a) * std::exp (-5.0f * t);
        vcaHist[i] = i % 110 < 100 ? 0.8f : 0.0f;
    }
    lastBass = ! bass();
    timerCallback();
    ledLv = 1.0f;
    startTimerHz (30);
}

SynthEditor::~SynthEditor()
{
    for (auto* f : { &trigger, &sub, &guitar, &octave, &square, &attack, &resonance, &start, &stop, &rate })
        f->slider.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void SynthEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH);
}

void SynthEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void SynthEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    const int tr = proc.triggers.load();
    ledLv = tr != lastTriggers ? 1.0f : ledLv * 0.75f;
    lastTriggers = tr;
    if (proc.outLevel.load() > 1.0e-4f || inLv > 1.0e-3f)
    {
        hist[histPos] = proc.cutoff.load();
        vcaHist[histPos] = proc.vcaLevel.load();
        histPos = (histPos + 1) % kHist;
    }
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (scope.expanded (2));
    repaint (ledRect.expanded (12));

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
    for (auto* c : { (Component*) &cabType, (Component*) &irButton }) c->setAlpha (cabToggle.getToggleState() ? 1.0f : 0.45f);
    if (bass() != lastBass)
    {
        lastBass = bass();
        for (auto* f : { &trigger, &sub, &guitar, &octave, &square, &attack, &resonance, &start, &stop, &rate })
            f->setAccent (accent());
        repaint();
    }
}

void SynthEditor::paintScope (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto s = scope.toFloat();
    const Colour ph = accent().brighter (0.3f);
    g.setColour (Colours::black); g.fillRoundedRectangle (s.expanded (5.0f), 8.0f);
    g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (s.expanded (5.0f).translated (0, 1.0f), 8.0f, 1.0f);
    g.setGradientFill (ColourGradient (Colour (0xff0c0f12), s.getCentreX(), s.getCentreY(), Colour (0xff050607), s.getX(), s.getY(), true));
    g.fillRoundedRectangle (s, 5.0f);
    auto plot = s.reduced (10.0f, 12.0f).withTrimmedBottom (10.0f);
    // grid: octaves 100 Hz .. 6.4 kHz
    auto yOf = [&] (float norm) { return plot.getBottom() - jlimit (0.0f, 1.0f, norm) * plot.getHeight(); };
    auto norm = [] (double hz) { return (float) (std::log (hz / 30.0) / std::log (8000.0 / 30.0)); };
    g.setFont (F.narrow (9.0f));
    for (double hz : { 100.0, 400.0, 1600.0, 6400.0 })
    {
        const float y = yOf (norm (hz));
        g.setColour (ph.withAlpha (0.12f)); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (ph.withAlpha (0.4f));
        g.drawText (hz >= 1000.0 ? String (hz / 1000.0, 1) + "k" : String ((int) hz), Rectangle<float> (plot.getRight() - 30.0f, y - 11.0f, 30.0f, 10.0f), Justification::centredRight);
    }
    // START / STOP marks from the sliders
    const bool b = bass();
    const double lo = b ? 35.0 : 70.0, hi = b ? 3500.0 : 7000.0;
    const float ys = yOf (norm (lo * std::pow (hi / lo, start.slider.getValue() / 10.0)));
    const float ye = yOf (norm (lo * std::pow (hi / lo, stop.slider.getValue() / 10.0)));
    const float dash[] { 4.0f, 4.0f };
    g.setColour (ph.withAlpha (0.45f));
    g.drawDashedLine ({ plot.getX(), ys, plot.getRight() - 34.0f, ys }, dash, 2, 1.0f);
    g.drawDashedLine ({ plot.getX(), ye, plot.getRight() - 34.0f, ye }, dash, 2, 1.0f);
    g.drawText ("START", Rectangle<float> (plot.getX() + 2.0f, ys - 12.0f, 50.0f, 10.0f), Justification::centredLeft);
    g.drawText ("STOP", Rectangle<float> (plot.getX() + 2.0f, ye + 2.0f, 50.0f, 10.0f), Justification::centredLeft);
    // trace: the cutoff, bright where the VCA is open
    Path p;
    for (int i = 0; i < kHist; ++i)
    {
        const int k = (histPos + i) % kHist;
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) (kHist - 1);
        const float y = yOf (hist[k]);
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    g.setColour (ph.withAlpha (0.18f)); g.strokePath (p, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
    g.setColour (ph.withAlpha (0.9f)); g.strokePath (p, PathStrokeType (1.6f, PathStrokeType::curved, PathStrokeType::rounded));
    // VCA bar along the bottom
    for (int i = 0; i < kHist; ++i)
    {
        const int k = (histPos + i) % kHist;
        const float x = plot.getX() + plot.getWidth() * (float) i / (float) (kHist - 1);
        g.setColour (ph.withAlpha (0.12f + 0.6f * vcaHist[k]));
        g.fillRect (Rectangle<float> (x, s.getBottom() - 12.0f, plot.getWidth() / (float) kHist + 0.5f, 4.0f * jlimit (0.0f, 1.0f, vcaHist[k]) + 0.5f));
    }
    g.setColour (cream.withAlpha (0.9f));
    drawTracked (g, "CUTOFF", Rectangle<float> (s.getX(), s.getY() - 30.0f, s.getWidth(), 16.0f), F.narrow (13.0f), 0.2f, Justification::centred);
}

void SynthEditor::paintPanel (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto pf = panel.toFloat();
    const Colour acc = accent();
    // enclosure: dark anodised with a fine vertical brush, rounded like a pedal
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (pf.translated (0, 6.0f).expanded (2.0f), 14.0f);
    g.setGradientFill (ColourGradient (panelCol.brighter (0.12f), pf.getX(), pf.getY(), panelCol.darker (0.3f), pf.getX(), pf.getBottom(), false));
    g.fillRoundedRectangle (pf, 12.0f);
    Random r (7);
    for (int i = 0; i < 700; ++i)
    {
        g.setColour ((r.nextBool() ? Colours::white : Colours::black).withAlpha (0.035f));
        const float x = pf.getX() + 6.0f + r.nextFloat() * (pf.getWidth() - 12.0f);
        g.drawVerticalLine ((int) x, pf.getY() + 6.0f, pf.getBottom() - 6.0f);
    }
    g.setColour (Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (pf.reduced (1.0f), 12.0f, 1.2f);
    g.setColour (Colours::black.withAlpha (0.7f)); g.drawRoundedRectangle (pf, 12.0f, 1.2f);

    // logo: S1NT3 with three accent bars (a nod to the 70s synth graphics, our own)
    auto lr = logoRect.toFloat();
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (acc.withAlpha (0.85f - 0.25f * (float) i));
        g.fillRoundedRectangle (Rectangle<float> (lr.getX(), lr.getY() + 6.0f + (float) i * 11.0f, 34.0f - (float) i * 8.0f, 6.0f), 2.0f);
    }
    g.setColour (cream);
    drawTracked (g, "S1NT3", lr.withTrimmedLeft (48.0f).withHeight (40.0f), F.wide (30.0f), 0.14f, Justification::centredLeft);
    g.setColour (cream.withAlpha (0.65f));
    drawTracked (g, bass() ? "ANALOG BASS SYNTHESIZER" : "ANALOG GUITAR SYNTHESIZER",
                 Rectangle<float> (lr.getX() + 50.0f, lr.getY() + 40.0f, 330.0f, 14.0f), F.narrow (11.0f), 0.3f, Justification::centredLeft);

    // model selector plate + label
    {
        auto b = modelSel.getBounds().toFloat().expanded (5.0f);
        g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (b, 6.0f);
        g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (b.translated (0, 1.0f), 6.0f, 1.0f);
        g.setColour (cream.withAlpha (0.85f));
        drawTracked (g, "MODELO", modelSel.getBounds().toFloat().translated (-96.0f, 0).withWidth (84.0f), F.narrow (13.0f), 0.25f, Justification::centredRight);
    }
    // attack LED: blinks on every new note the trigger catches
    {
        auto led = ledRect.toFloat();
        const Colour lc (0xffff3a24);
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillEllipse (led.expanded (2.5f));
        g.setColour (lc.withAlpha (0.4f * ledLv)); g.fillEllipse (led.expanded (9.0f * ledLv));
        g.setColour (lc.withMultipliedBrightness (0.25f + 0.75f * ledLv)); g.fillEllipse (led);
        g.setColour (Colours::white.withAlpha (0.5f * ledLv + 0.15f)); g.fillEllipse (led.reduced (3.5f).translated (-1.0f, -1.0f));
        g.setColour (cream.withAlpha (0.8f)); g.setFont (F.narrow (10.0f));
        g.drawText ("ATTACK", led.withSizeKeepingCentre (70.0f, 12.0f).translated (0, 17.0f), Justification::centred);
    }

    // group frames: printed brackets with the section names, like a silkscreen
    auto group = [&] (std::initializer_list<SynthFader*> fs, const String& name)
    {
        int x0 = 1 << 20, x1 = -(1 << 20), y0 = 0, y1 = 0;
        for (auto* f : fs) { x0 = jmin (x0, f->getX()); x1 = jmax (x1, f->getRight()); y0 = f->getY(); y1 = f->getBottom(); }
        auto fr = Rectangle<float> ((float) x0 + 4.0f, (float) y0 - 30.0f, (float) (x1 - x0) - 8.0f, (float) (y1 - y0) + 38.0f);
        g.setColour (cream.withAlpha (0.55f));
        g.drawRoundedRectangle (fr, 6.0f, 1.2f);
        auto head = fr.removeFromTop (24.0f);
        g.setColour (cream.withAlpha (0.10f)); g.fillRoundedRectangle (head.reduced (1.5f), 5.0f);
        g.setColour (cream);
        drawTracked (g, name, head, F.narrow (13.0f), 0.28f, Justification::centred);
    };
    group ({ &trigger }, "TRIG.");
    group ({ &sub, &guitar, &octave, &square }, "VOICE MIX");
    group ({ &attack }, "ATTACK");
    group ({ &resonance, &start, &stop, &rate }, "FILTER SWEEP");
    paintScope (g);
}

void SynthEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, 0, Colour (0xff141517), 0, (float) topBar.getBottom(), false));
    g.fillRect (topBar);
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth());
    paintMakerLogo (g, Rectangle<float> (20, 8, 128, 70));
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

    g.setGradientFill (ColourGradient (Colour (0xff1b1c1f), 0, (float) stage.getY(), Colour (0xff0d0e10), 0, (float) stage.getBottom(), false));
    g.fillRect (stage);
    paintPanel (g);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    {
        const String ir = proc.getIrName();
        g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
        g.setFont (ui::Fonts::get().interMed (12.0f));
        g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
    }
    paintCard (g, cInfo, bass() ? "MODELO BAJO" : "MODELO GUITARRA", true, false);
    auto& F = ui::Fonts::get();
    const String info = bass()
        ? "Placa de bajo: envolvente mas lenta (condensadores de alisado 2,2 / 1 / 0,1 uF) para que el seguimiento no tiemble en las notas graves, y barrido mas grave y mas lento."
        : "Placa de guitarra: envolvente rapida (1 / 0,47 / 0,056 uF) y barrido de 70 Hz a 7 kHz. TRIGGER decide que nota relanza el barrido; el LED ATTACK parpadea en cada una.";
    g.setColour (ui::textDim); g.setFont (F.interMed (13.0f));
    g.drawFittedText (info, cInfo.reduced (16, 10).withTrimmedTop (28), Justification::topLeft, 4);
}

void SynthEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (kStageH);

    auto t = topBar.reduced (20, 8);
    t.removeFromLeft (128);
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
    t.removeFromRight (26);
    {
        auto tcol = t.withSizeKeepingCentre (jmin (300, t.getWidth()), 60);
        auto pa = tcol.removeFromTop (32);
        tuner.mini.setBounds (tcol.removeFromBottom (22));
        tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (jmax (stage.getHeight(), 340)));
        prevBtn.setBounds (pa.removeFromLeft (32));
        nextBtn.setBounds (pa.removeFromRight (32));
        presetBox.setBounds (pa.reduced (4, 0));
    }

    // ---- stage: the synth's panel
    panel = stage.reduced (22, 18);
    auto pr = panel.reduced (28, 18);
    auto head = pr.removeFromTop (60);
    logoRect = head.removeFromLeft (420);
    ledRect = Rectangle<int> (12, 12).withCentre ({ head.getRight() - 30, head.getCentreY() - 6 });
    head.removeFromRight (80);
    modelSel.setBounds (head.removeFromRight (240).withSizeKeepingCentre (240, 30));
    pr.removeFromTop (44);

    auto scopeCol = pr.removeFromRight (250);
    pr.removeFromRight (24);
    scope = scopeCol.removeFromTop (176).withTrimmedTop (6);
    squelch.setBounds (scopeCol.withSizeKeepingCentre (110, 126).translated (0, 4));

    const int gap = 18, fw = (pr.getWidth() - 3 * gap) / 10;
    auto fh = pr.withTrimmedBottom (2);
    auto place = [&] (SynthFader& f) { f.setBounds (fh.removeFromLeft (fw)); };
    place (trigger); fh.removeFromLeft (gap);
    place (sub); place (guitar); place (octave); place (square); fh.removeFromLeft (gap);
    place (attack); fh.removeFromLeft (gap);
    place (resonance); place (start); place (stop); place (rate);

    // ---- strip: model notes | CAB | ROOM | ADVANCED tab
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kClosedH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (kClosedH);
    advPanel.setBounds (drawer);
    cRoom = s.removeFromRight (230); s.removeFromRight (10);
    cCab = s.removeFromRight (440); s.removeFromRight (10);
    cInfo = s;
    {
        auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
        cb.removeFromTop (12);
        cabType.setBounds (cb.removeFromTop (30));
        cb.removeFromTop (14);
        auto irRow = cb.removeFromTop (26);
        irButton.setBounds (irRow.removeFromLeft (84));
        irNameRect = irRow.withTrimmedLeft (8);
    }
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, 100);
}
