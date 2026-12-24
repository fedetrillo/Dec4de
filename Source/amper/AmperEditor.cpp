#include "AmperEditor.h"
#if __has_include("AmperImg.h")
 #include "AmperImg.h"
 #define AM_HAS_IMG 1
#else
 #define AM_HAS_IMG 0
#endif

using namespace juce;

namespace
{
    const Colour olive      (0xff55752a);   // the Amper body (photo: olive green, glossy)
    const Colour oliveDark  (0xff2f4414);
    const Colour faceCol    (0xff2b2d31);   // charcoal textured faceplate
    const Colour cream      (0xffe9e2c8);   // key legends
    const Colour silk       (0xffd8d8d2);   // faceplate silkscreen

    void fillSpeckle (Graphics& g, Rectangle<float> r, int seed, float alpha)
    {
        Random rng (seed);
        const int n = (int) (r.getWidth() * r.getHeight() / 9.0f);
        for (int i = 0; i < n; ++i)
        {
            g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (alpha * rng.nextFloat()));
            g.fillRect (r.getX() + rng.nextFloat() * r.getWidth(), r.getY() + rng.nextFloat() * r.getHeight(), 1.0f, 1.0f);
        }
    }

    void glossyOlive (Graphics& g, const Path& p, Rectangle<float> b, bool outline = true)
    {
        ColourGradient cg (olive.brighter (0.25f), b.getX(), b.getY(), oliveDark, b.getX(), b.getBottom(), false);
        cg.addColour (0.25, olive.brighter (0.05f));
        cg.addColour (0.7, olive.darker (0.25f));
        g.setGradientFill (cg); g.fillPath (p);
        g.saveState();
        g.reduceClipRegion (p);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.22f), b.getX(), b.getY(), Colours::transparentWhite, b.getX(), b.getY() + b.getHeight() * 0.35f, false));
        g.fillRect (b);
        g.restoreState();
        if (outline) { g.setColour (Colours::black.withAlpha (0.5f)); g.strokePath (p, PathStrokeType (1.2f)); }
    }
}

// ---------------------------------------------------------------------------------------------- AmKnob
void AmKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    if (film) return;
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    const auto c = area.getCentre();
    const float R = jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillEllipse (Rectangle<float> (R * 2.0f, R * 2.0f).withCentre (c).translated (2.0f, 4.0f));
    // knurled chrome skirt
    Path sk;
    for (int i = 0; i <= 160; ++i)
    {
        const float a = (float) i * MathConstants<float>::twoPi / 160.0f + ang;
        const float rr = R * ((i % 2) == 0 ? 1.0f : 0.965f);
        const Point<float> pt (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
        if (i == 0) sk.startNewSubPath (pt); else sk.lineTo (pt);
    }
    sk.closeSubPath();
    ColourGradient cg (Colour (0xfff4f6f8), c.x - R, c.y - R, Colour (0xff4b4f55), c.x + R, c.y + R, false);
    cg.addColour (0.5, Colour (0xffa9adb3));
    g.setGradientFill (cg); g.fillPath (sk);
    // brushed cap
    const float rc = R * 0.72f;
    ColourGradient cc (Colour (0xffd9dce0), c.x, c.y - rc, Colour (0xff8a8e94), c.x, c.y + rc, false);
    g.setGradientFill (cc); g.fillEllipse (Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c));
    for (float rr = rc * 0.15f; rr < rc; rr += 1.6f)
    {
        g.setColour (Colours::white.withAlpha (0.04f + 0.04f * std::sin (rr * 1.7f)));
        g.drawEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), 0.6f);
    }
    g.setColour (Colours::black.withAlpha (0.45f)); g.drawEllipse (Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c), 0.8f);
    g.setColour (Colour (0xff141414));
    g.drawLine (Line<float> (c.getPointOnCircumference (rc * 0.2f, ang), c.getPointOnCircumference (R * 0.92f, ang)), 2.4f);
}

AmKnob::AmKnob (AudioProcessorValueTreeState& s, const String& id, const String& l)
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
AmKnob::~AmKnob() { slider.setLookAndFeel (nullptr); }

void AmKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (30);
    const int d = jmin (r.getWidth() - 20, r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void AmKnob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    auto sb = slider.getBounds().toFloat();
    const auto c = sb.getCentre();
    if (filmFrames > 0 && film.isValid())
    {
        const int cell = film.getWidth();
        const int i = jlimit (0, filmFrames - 1, roundToInt ((float) slider.valueToProportionOfLength (slider.getValue()) * (float) (filmFrames - 1)));
        const float half = (float) cell * 0.25f;
        const auto dst = Rectangle<float> (half * 2.0f, half * 2.0f).withCentre (c);
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), dst);
        if (dim > 0.0f) { g.setColour (Colours::black.withAlpha (dim)); g.fillEllipse (sb.withSizeKeepingCentre (sb.getWidth() + 4.0f, sb.getHeight() + 4.0f)); }
        return;
    }
    const float rr = sb.getWidth() * 0.5f + 5.0f;
    for (int i = 0; i <= 10; ++i)
    {
        const float a = MathConstants<float>::pi * (1.25f + 1.5f * (float) i / 10.0f);
        g.setColour (silk.withAlpha (i % 5 == 0 ? 0.9f : 0.5f));
        g.fillEllipse (Rectangle<float> (2.2f, 2.2f).withCentre (c.getPointOnCircumference (rr, a)));
    }
    g.setColour (silk);
    drawTracked (g, label, b.withTop (sb.getBottom() + 6.0f).withHeight (14.0f), F.narrow (12.0f), 0.2f, Justification::centred);
    g.setColour (silk.withAlpha (0.55f));
    g.setFont (F.interMed (10.5f));
    g.drawText (String (slider.getValue(), 1), b.withTop (sb.getBottom() + 19.0f).withHeight (12.0f), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- AmKey
AmKey::AmKey (const String& l, bool f) : legend (l), fn (f) {}

void AmKey::bind (AudioProcessorValueTreeState& s, const String& id)
{
    att = std::make_unique<ParameterAttachment> (*s.getParameter (id), [this] (float v) { state = v > 0.5f; repaint(); });
    att->sendInitialUpdate();
    isLit = [this] { return state; };
    onPress = [this] { att->setValueAsCompleteGesture (state ? 0.0f : 1.0f); };
}

void AmKey::mouseDown (const MouseEvent&) { down = true; repaint(); if (onPress) onPress(); }
void AmKey::mouseUp (const MouseEvent&) { down = false; repaint(); }

void AmKey::paint (Graphics& g)
{
    if (printed) return;
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    auto cap = fn ? b.withTrimmedTop (16.0f) : b;
    cap = cap.reduced (2.0f);
    const bool lit = isLit && isLit();
    const bool pressed = down || (fn && lit);
    if (fn)
    {
        g.setColour (silk);
        drawTracked (g, legend, b.withHeight (14.0f), F.narrow (10.5f), 0.12f, Justification::centred);
    }
    // well around the key, then the cap (sunk a little when pressed / latched)
    g.setColour (Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (cap.expanded (2.0f).translated (0, 1.0f), 5.0f);
    auto k = cap.translated (0, pressed ? 1.5f : 0.0f);
    if (! pressed) { g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (k.translated (0, 3.0f), 4.0f); }
    ColourGradient cg (Colour (0xff3a3b3e), k.getX(), k.getY(), Colour (0xff0e0e10), k.getX(), k.getBottom(), false);
    g.setGradientFill (cg); g.fillRoundedRectangle (k, 4.0f);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.16f), k.getX(), k.getY(), Colours::transparentWhite, k.getX(), k.getY() + k.getHeight() * 0.5f, false));
    g.fillRoundedRectangle (k.reduced (2.0f, 1.0f).withHeight (k.getHeight() * 0.45f), 3.0f);
    if (! fn)
    {
        const Colour ink = lit ? Colour (0xfff6c64a) : cream;
        g.setColour (ink);
        if (legend == "#")
        {   // the photo's square-ish hash key
            auto s = Rectangle<float> (13.0f, 11.0f).withCentre (k.getCentre());
            g.drawRect (s, 1.8f);
            g.drawLine (s.getX() - 3.0f, s.getY(), s.getRight() + 3.0f, s.getY(), 1.8f);
            g.drawLine (s.getX() - 3.0f, s.getBottom(), s.getRight() + 3.0f, s.getBottom(), 1.8f);
        }
        else
        {
            g.setFont (F.interBold (legend == "*" ? 22.0f : 17.0f));
            g.drawText (legend, k.translated (0, legend == "*" ? 3.0f : 0.0f), Justification::centred);
        }
    }
    else if (lit)
    {
        g.setColour (Colour (0xfff6c64a).withAlpha (0.9f));
        g.fillRoundedRectangle (Rectangle<float> (k.getWidth() * 0.4f, 2.5f).withCentre ({ k.getCentreX(), k.getBottom() - 6.0f }), 1.0f);
    }
}

// ---------------------------------------------------------------------------------------------- AmSwitch
AmSwitch::AmSwitch (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); })
{
    att.sendInitialUpdate();
}
void AmSwitch::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (selected == 0 ? 1.0f : 0.0f); }
void AmSwitch::paint (Graphics& g)
{
    if (printed) return;
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    auto k = Rectangle<float> (30.0f, 30.0f).withCentre ({ b.getCentreX(), b.getY() + 18.0f });
    const auto c = k.getCentre();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillEllipse (k.translated (1.0f, 3.0f));
    g.setGradientFill (ColourGradient (Colour (0xff3c3d40), k.getX(), k.getY(), Colour (0xff070708), k.getRight(), k.getBottom(), false));
    g.fillEllipse (k);
    for (int i = 0; i < 18; ++i)
    {
        const float a = (float) i * MathConstants<float>::twoPi / 18.0f;
        g.setColour (Colours::white.withAlpha (0.07f));
        g.drawLine (Line<float> (c.getPointOnCircumference (k.getWidth() * 0.38f, a), c.getPointOnCircumference (k.getWidth() * 0.5f, a)), 1.0f);
    }
    const float ang = selected == 0 ? -0.6f : 0.6f;
    g.setColour (cream);
    g.drawLine (Line<float> (c.getPointOnCircumference (3.0f, ang), c.getPointOnCircumference (12.0f, ang)), 2.0f);
    g.setFont (F.narrow (10.5f));
    g.setColour (silk);
    g.drawText ("RLL / TF", b.withTop (k.getBottom() + 4.0f).withHeight (13.0f), Justification::centred);
}

// ---------------------------------------------------------------------------------------------- AmHandset
AmHandset::AmHandset (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); })
{
    att.sendInitialUpdate();
}
void AmHandset::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (selected == 0 ? 1.0f : 0.0f); }
bool AmHandset::hitTest (int x, int y) { return shape (getLocalBounds().toFloat().reduced (8.0f, 4.0f)).contains ((float) x, (float) y); }

Path AmHandset::shape (Rectangle<float> r) const
{
    // standing: earpiece cup on top, mouthpiece cup at the bottom, the handle between
    const float cupR = r.getWidth() * 0.5f;
    Path p;
    p.addEllipse (Rectangle<float> (cupR * 2.0f, cupR * 2.0f).withPosition (r.getX(), r.getY()));
    p.addEllipse (Rectangle<float> (cupR * 2.0f, cupR * 2.0f).withPosition (r.getX(), r.getBottom() - cupR * 2.0f));
    p.addRoundedRectangle (Rectangle<float> (r.getCentreX() - cupR * 0.42f, r.getY() + cupR, cupR * 0.84f, r.getHeight() - cupR * 2.0f), cupR * 0.3f);
    return p;
}

void AmHandset::paint (Graphics& g)
{
    if (printed) return;
    const bool lifted = selected == 1;
    auto r = getLocalBounds().toFloat().reduced (8.0f, 4.0f);
    if (lifted) r = r.translated (6.0f, -6.0f);
    const auto p = shape (r);
    const float cupR = r.getWidth() * 0.5f;
    g.setColour (Colours::black.withAlpha (lifted ? 0.35f : 0.55f));
    g.fillPath (p, AffineTransform::translation (lifted ? 10.0f : 4.0f, lifted ? 14.0f : 6.0f));
    glossyOlive (g, p, r, false);
    auto holes = [&g] (Point<float> c, float spread, int rings)
    {
        g.setColour (Colour (0xff10160a));
        g.fillEllipse (Rectangle<float> (4.4f, 4.4f).withCentre (c));
        for (int ring = 1; ring <= rings; ++ring)
            for (int i = 0; i < ring * 6; ++i)
            {
                const float a = (float) i * MathConstants<float>::twoPi / (float) (ring * 6);
                g.fillEllipse (Rectangle<float> (4.4f, 4.4f).withCentre (c.getPointOnCircumference (spread * (float) ring, a)));
            }
    };
    holes ({ r.getCentreX(), r.getY() + cupR }, 10.0f, 1);
    holes ({ r.getCentreX(), r.getBottom() - cupR }, 13.0f, 3);
}

// ---------------------------------------------------------------------------------------------- editor
namespace { constexpr int kW = 1320, kStageH = 500, kClosedH = 86 + kStageH + 164, kOpenH = kClosedH + 438; }

AmperEditor::AmperEditor (AmperProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      volume (p.apvts, "volume", "VOLUMEN"), gain (p.apvts, "gain", "GANANCIA"),
      rate (p.apvts, "rate", "VELOCIDAD"), depth (p.apvts, "depth", "PROFUND."),
      conKey ("CON", true), silKey ("SILENC", true), desKey ("DES", true),
      rllTf (p.apvts, "outsel"), handset (p.apvts, "outsel"),
      wear (p.apvts, "wear", "DESGASTE"), micLevel (p.apvts, "miclevel", "NIVEL"),
      micAtt (p.apvts, "micro", micToggle),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle),
      cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabmodel", { "ORIGINAL", "IR" }),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality while playing. At 44.1 / 48 kHz the amp always runs 2x oversampled, so HQ only changes anything at 88.2 kHz and up. Exports always render in HQ.");
    roomToggle.setButtonText ("ROOM");
    micToggle.setButtonText ("MICRO");
    micToggle.setTooltip ("MICRO: el auricular del telefono usado como microfono delante del intercomunicador, en vez de la guitarra directa. Sirve tambien para voces");
    micLevel.slider.setTooltip ("Nivel: lo fuerte que llega el sonido al auricular-micro");
    cabToggle.setButtonText ("ALTAVOZ");
    cabToggle.setTooltip ("Altavoz / auricular del telefono. Apagado = la salida del intercomunicador directa");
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) AmperProcessor::cabIR));
                repaint();
            });
    };
    volume.slider.setTooltip ("Volumen: el potenciometro de la guitarra hacia el transformador de entrada del intercomunicador");
    gain.slider.setTooltip ("Ganancia: R1, la realimentacion del BC548 (330k a 3M3). Arriba mas ganancia y mas corte");
    rate.slider.setTooltip ("Velocidad del tremolo (1 a 11 Hz)");
    depth.slider.setTooltip ("Profundidad del tremolo; arriba se vuelve mas entrecortado");
    conKey.bind (p.apvts, "power");   conKey.setTooltip ("CON: ampli encendido. Apagado = la senal pasa limpia");
    silKey.bind (p.apvts, "trem");    silKey.setTooltip ("SILENC: tremolo encendido / apagado");
    desKey.bind (p.apvts, "des");     desKey.setTooltip ("DES: fuente gastada. Menos tension y mas caida: la etapa en clase A corta antes (DESGASTE, abajo)");
    rllTf.setTooltip ("RLL: el altavoz de manos libres. TF: el auricular (banda telefonica 300-3400 Hz)");
    handset.setTooltip ("Descuelga el auricular (TF) o cuelgalo (RLL, altavoz)");
    wear.slider.setTooltip ("Desgaste de la fuente con DES puesto: 0 = casi sana, 10 = a punto de morir");

    const char* legends[] { "1", "2", "3", "4", "5", "6", "7", "8", "9", "*", "0", "#" };
    for (int i = 0; i < 12; ++i)
    {
        auto* k = keys.add (new AmKey (legends[i], false));
        k->onPress = [this, i] { proc.setCurrentProgram (i); presetBox.setSelectedItemIndex (i, dontSendNotification); repaint (display); };
        k->isLit = [this, i] { return proc.getCurrentProgram() == i; };
        k->setTooltip (proc.getProgramName (i));
        addAndMakeVisible (k);
    }

#if AM_HAS_IMG
    {
        auto load = [] (const char* name) { int n = 0; auto* d = AmperImg::getNamedResource (name, n); return d != nullptr ? ImageCache::getFromMemory (d, n) : Image(); };
        panelImg = load ("panel_jpg"); panelOn = load ("panel_on_jpg"); panelTf = load ("panel_tf_jpg");
        if (panelImg.isValid() && panelOn.isValid() && panelTf.isValid())
        {
            // the knob strip: square cells, each faded out in a circle at its edge
            if (auto src = load ("knob_jpg"); src.isValid())
            {
                Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
                { Graphics gi (im); gi.drawImageAt (src, 0, 0); }
                const int cell = im.getWidth();
                const float R = (float) cell * 0.5f, fade = jmax (4.0f, (float) cell * 0.07f);
                Image::BitmapData bd (im, Image::BitmapData::readWrite);
                for (int y = 0; y < im.getHeight(); ++y)
                    for (int x = 0; x < cell; ++x)
                    {
                        const float dx = (float) x + 0.5f - R, dy = (float) (y % cell) + 0.5f - R;
                        const float t = jlimit (0.0f, 1.0f, (R - std::sqrt (dx * dx + dy * dy)) / fade);
                        if (t < 1.0f) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (t * t * (3.0f - 2.0f * t)));
                    }
                for (auto* k : { &volume, &gain, &rate, &depth }) k->setFilmStrip (im, 64);
            }
            for (auto* k : keys) k->printed = true;
            conKey.printed = silKey.printed = desKey.printed = true;
            rllTf.printed = handset.printed = true;
        }
        else panelImg = {};
    }
#endif

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &volume, &gain, &rate, &depth, &conKey, &silKey, &desKey, &rllTf, &handset, &wear, &micLevel, &micToggle, &roomMix, &roomSize, &roomToggle,
             &cabToggle, &cabType, &irButton })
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
    startTimerHz (30);
}

AmperEditor::~AmperEditor() { setLookAndFeel (nullptr); }

void AmperEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH);
}

void AmperEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void AmperEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    driveLv = jmax (proc.drive.load(), driveLv * 0.8f);
    vBat = proc.supply.load();
    lfoLv = proc.lfo.load();
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (ledRect.expanded (24, 14));
    repaint (display);
    if (handset.selected != lastTf) { lastTf = handset.selected; repaint (stage); }

    float autoDb;
    if (proc.takeAutoResult (autoDb))
        if (auto* prm = proc.apvts.getParameter ("input"))
            prm->setValueNotifyingHost (prm->convertTo0to1 (autoDb));
    const bool listening = proc.isAutoInputRunning();
    const String autoText = listening ? "LISTEN" : "AUTO";
    if (autoBtn.getButtonText() != autoText) autoBtn.setButtonText (autoText);
    autoBtn.getProperties().set ("active", listening);
    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram())
    {
        presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
        for (auto* k : keys) k->repaint();
    }

    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &roomMix, (Component*) &roomSize }) c->setAlpha (roomToggle.getToggleState() ? 1.0f : 0.45f);
    const bool cabOn = cabToggle.getToggleState();
    for (auto* c : { (Component*) &cabType, (Component*) &irButton }) c->setAlpha (cabOn ? 1.0f : 0.45f);
    const bool tremOn = proc.apvts.getRawParameterValue ("trem")->load() > 0.5f;
    for (auto* k : { &rate, &depth })
        if (k->hasFilm()) { k->setAlpha (1.0f); k->setDim (tremOn ? 0.0f : 0.45f); }
        else k->setAlpha (tremOn ? 1.0f : 0.55f);
    wear.setAlpha (proc.apvts.getRawParameterValue ("des")->load() > 0.5f ? 1.0f : 0.45f);
    micLevel.setAlpha (micToggle.getToggleState() ? 1.0f : 0.45f);
}

void AmperEditor::paintDisplay (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto d = display.toFloat();
    // the window above the grille: smoked glass, here a dim green LCD with the preset and the supply
    if (panelImg.isNull())
    {
        g.setColour (Colours::black.withAlpha (0.8f)); g.fillRoundedRectangle (d.expanded (3.0f), 3.0f);
        g.setGradientFill (ColourGradient (Colour (0xff4a5d4c), d.getX(), d.getY(), Colour (0xff2c3a2e), d.getX(), d.getBottom(), false));
        g.fillRoundedRectangle (d, 2.0f);
    }
    const bool on = proc.apvts.getRawParameterValue ("power")->load() > 0.5f;
    const Colour seg = panelImg.isValid() ? (on ? Colour (0xff1c1e22) : Colour (0xff6a6d72))
                                          : (on ? Colour (0xffbfe8b0) : Colour (0xff5b6e5c));
    auto t = d.reduced (6.0f, 1.0f);
    g.setColour (seg);
    g.setFont (F.interBold (panelImg.isValid() ? 11.5f : 15.0f));
    const int pr = proc.getCurrentProgram();
    g.drawText (proc.getProgramName (pr).toUpperCase(), t, Justification::centredLeft);
    g.setFont (F.interMed (panelImg.isValid() ? 10.0f : 12.0f));
    g.drawText (String (vBat, 1) + " V", t, Justification::centredRight);
    if (panelImg.isNull())
    {
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), d.getX(), d.getY(), Colours::transparentWhite, d.getX(), d.getCentreY(), false));
        g.fillRoundedRectangle (d.withHeight (d.getHeight() * 0.5f), 2.0f);
    }
}

void AmperEditor::paintLed (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto led = ledRect.toFloat();
    const bool on = proc.apvts.getRawParameterValue ("power")->load() > 0.5f;
    const bool trem = proc.apvts.getRawParameterValue ("trem")->load() > 0.5f;
    // LINEA: lit with the amp on, pulses with the tremolo, flares when the chip clips
    float lv = on ? 0.55f + 0.45f * jlimit (0.0f, 1.0f, (driveLv - 0.7f) * 3.0f) : 0.0f;
    if (on && trem) lv *= 0.35f + 0.65f * lfoLv;
    const Colour c (0xffff2a18);
    g.setColour (Colours::black.withAlpha (0.7f)); g.fillEllipse (led.expanded (2.5f));
    g.setColour (c.withAlpha (0.35f * lv)); g.fillEllipse (led.expanded (7.0f * lv));
    g.setGradientFill (ColourGradient (c.brighter (0.7f).withMultipliedBrightness (0.35f + 0.65f * lv), led.getX() + 2, led.getY() + 2,
                                       Colour (0xff3a0904), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    if (panelImg.isValid()) return;
    g.setColour (silk);
    g.setFont (F.narrow (10.5f));
    g.drawText ("LINEA", led.withSizeKeepingCentre (60.0f, 13.0f).translated (0, 15.0f), Justification::centred);
}

void AmperEditor::paintPhone (Graphics& g)
{
    auto& F = ui::Fonts::get();
    if (panelImg.isValid())
    {
        const bool tf = handset.selected == 1;
        g.setOpacity (1.0f);
        g.drawImage (tf ? panelTf : panelImg, stage.toFloat());
        // pressed / lit keys: cut from the render with every key down and lit
        auto cut = [&] (Rectangle<int> r)
        {
            r = r.expanded (3);
            const auto src = r.translated (-stage.getX(), -stage.getY()) * 2;
            g.drawImage (panelOn, r.getX(), r.getY(), r.getWidth(), r.getHeight(), src.getX(), src.getY(), src.getWidth(), src.getHeight());
        };
        for (auto* k : keys) if (k->lit()) cut (k->getBounds());
        for (auto* k : { &conKey, &silKey, &desKey }) if (k->lit()) cut (k->getBounds().withTrimmedTop (16));
        paintDisplay (g);
        paintBrand (g, brandRect.toFloat(), "4MPER", 40.0f);
        paintLed (g);
        return;
    }
    auto bf = body.toFloat();
    // cradle horns behind the body
    for (float cx : { bf.getX() + bf.getWidth() * 0.27f, bf.getRight() - bf.getWidth() * 0.27f })
    {
        auto horn = Rectangle<float> (150.0f, 60.0f).withCentre ({ cx, bf.getY() + 4.0f });
        Path hp; hp.addRoundedRectangle (horn, 22.0f);
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillPath (hp, AffineTransform::translation (2, 4));
        glossyOlive (g, hp, horn);
        g.setColour (Colour (0xff1a2409));
        g.fillRoundedRectangle (Rectangle<float> (28.0f, 16.0f).withCentre ({ cx - 42.0f, horn.getY() + 14.0f }), 3.0f);
        g.fillRoundedRectangle (Rectangle<float> (28.0f, 16.0f).withCentre ({ cx + 42.0f, horn.getY() + 14.0f }), 3.0f);
    }
    // the coiled cord, from the handset round the left side
    {
        Path cord;
        const float x0 = bf.getX() + 20.0f, y0 = bf.getBottom() + 30.0f;
        cord.startNewSubPath (x0, y0);
        for (int i = 1; i <= 120; ++i)
        {
            const float t = (float) i / 120.0f;
            const float x = bf.getX() - 30.0f + 14.0f * std::sin (t * 3.0f) + 9.0f * std::sin (t * MathConstants<float>::twoPi * 22.0f);
            const float y = y0 - t * (bf.getHeight() * 0.8f) + 5.0f * std::cos (t * MathConstants<float>::twoPi * 22.0f);
            cord.lineTo (x, y);
        }
        g.setColour (Colour (0xff0c0c0d)); g.strokePath (cord, PathStrokeType (3.2f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colours::white.withAlpha (0.12f)); g.strokePath (cord, PathStrokeType (1.0f), AffineTransform::translation (-0.8f, -0.8f));
    }
    // body
    Path bp; bp.addRoundedRectangle (bf, 34.0f);
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillPath (bp, AffineTransform::translation (4, 10));
    glossyOlive (g, bp, bf);
    // input jack on the right flank
    {
        const auto c = Point<float> (bf.getRight() - 14.0f, bf.getCentreY() - 20.0f);
        g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), c.x - 12, c.y - 12, Colour (0xff5d6166), c.x + 12, c.y + 12, false));
        g.fillEllipse (Rectangle<float> (24.0f, 24.0f).withCentre (c));
        g.setColour (Colour (0xff0b0b0b)); g.fillEllipse (Rectangle<float> (11.0f, 11.0f).withCentre (c));
        g.setColour (cream.withAlpha (0.8f)); g.setFont (F.narrow (10.0f));
        g.drawText ("IN", Rectangle<float> (24.0f, 12.0f).withCentre (c.translated (0, 20.0f)), Justification::centred);
    }
    // faceplate: charcoal, fine texture, bevel
    auto ff = face.toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (ff.expanded (3.0f).translated (0, 2.0f), 12.0f);
    g.setGradientFill (ColourGradient (faceCol.brighter (0.12f), ff.getX(), ff.getY(), faceCol.darker (0.3f), ff.getX(), ff.getBottom(), false));
    g.fillRoundedRectangle (ff, 10.0f);
    fillSpeckle (g, ff.reduced (4.0f), 7, 0.10f);
    g.setColour (Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (ff.reduced (1.0f), 10.0f, 1.0f);
    // the small indicator notch at the top edge (photo)
    g.setColour (Colour (0xff121314)); g.fillRect (Rectangle<float> (10.0f, 7.0f).withCentre ({ ff.getCentreX() - 20.0f, ff.getY() + 3.0f }));

    paintDisplay (g);

    // speaker grille: a recessed rounded field with horizontal slots
    auto gr = grille.toFloat();
    g.setColour (Colour (0xff1c1d20)); g.fillRoundedRectangle (gr, 16.0f);
    g.setColour (Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (gr, 16.0f, 1.5f);
    const int slots = 13;
    for (int i = 0; i < slots; ++i)
    {
        const float y = gr.getY() + 12.0f + (float) i * (gr.getHeight() - 24.0f) / (float) (slots - 1);
        const float inset = 18.0f + 14.0f * std::pow (std::abs ((float) i - (slots - 1) * 0.5f) / ((slots - 1) * 0.5f), 3.0f);
        auto s = Rectangle<float> (gr.getX() + inset, y - 2.2f, gr.getWidth() - 2.0f * inset, 4.4f);
        g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (s, 2.2f);
        g.setColour (Colours::white.withAlpha (0.07f)); g.drawHorizontalLine ((int) s.getBottom(), s.getX() + 2.0f, s.getRight() - 2.0f);
    }

    // brand above the knobs
    paintBrand (g, Rectangle<float> ((float) volume.getX(), ff.getY() + 12.0f, (float) (depth.getRight() - volume.getX()), 34.0f), "4MPER", 30.0f);

    paintLed (g);
}

void AmperEditor::paint (Graphics& g)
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

    // the desk the phone sits on
    g.setGradientFill (ColourGradient (Colour (0xff1d1e21), 0, (float) stage.getY(), Colour (0xff0e0f11), 0, (float) stage.getBottom(), false));
    g.fillRect (stage);
    paintPhone (g);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cPila, "FUENTE", true, false);
    paintCard (g, cMic, {}, true, false);
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (12.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void AmperEditor::resized()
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

    // ---- the phone seen from above like Fede's reference photo: handset face up on the left, the empty cradle
    // on top with the knobs on its ear rests. Same px as blender/4mper/amper_front.py.
    body = Rectangle<int> (526, 236, 440, 330);
    face = Rectangle<int> (546, 252, 400, 284);
    display = Rectangle<int> (598, 274, 136, 20);
    grille = Rectangle<int> (588, 312, 156, 150);
    rllTf.setBounds (565, 481, 30, 30);
    auto knobAt = [] (AmKnob& k, int cx, int cy) { k.setBounds (cx - 32, cy - 22, 64, 74); };
    knobAt (volume, 578, 160); knobAt (gain, 650, 160);
    knobAt (rate, 842, 160);   knobAt (depth, 914, 160);
    const int keyW = 42, keyH = 30, gapX = 10, gapY = 8, keyX = 782, keyY = 278;
    for (int i = 0; i < 12; ++i)
        keys[i]->setBounds (keyX + (i % 3) * (keyW + gapX), keyY + (i / 3) * (keyH + gapY), keyW, keyH);
    const int fy = keyY + 4 * (keyH + gapY) + 18;
    conKey.setBounds (keyX, fy - 16, keyW, 24 + 16);
    silKey.setBounds (keyX + keyW + gapX, fy - 16, keyW, 24 + 16);
    desKey.setBounds (keyX + 2 * (keyW + gapX), fy - 16, keyW, 24 + 16);
    ledRect = Rectangle<int> (10, 10).withCentre ({ keyX + keyW + gapX + keyW / 2, fy + 40 });
    handset.setBounds (346, 108, 140, 452);
    brandRect = Rectangle<int> (1040, 500, 240, 56);

    // ---- strip: PILA | ALTAVOZ (cab) | ROOM | ADVANCED tab
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kClosedH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    drawer = getLocalBounds().withTop (kClosedH);
    advPanel.setBounds (drawer);
    cPila = s.removeFromLeft (150); s.removeFromLeft (10);
    cMic = s.removeFromLeft (170); s.removeFromLeft (10);
    cRoom = s.removeFromRight (210); s.removeFromRight (10);
    cCab = s;
    constexpr int kH = 100;
    {
        auto bb = cPila.reduced (10, 8);
        bb.removeFromTop (26);
        wear.setBounds (bb.withSizeKeepingCentre (80, kH));
    }
    {
        auto mb = layoutCardHeader (cMic, &micToggle, 100, nullptr, 0);
        micLevel.setBounds (mb.withSizeKeepingCentre (80, kH));
    }
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 70, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 100, nullptr, 0);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30).withWidth (jmin (cb.getWidth(), 360)));
    cb.removeFromTop (14);
    auto irRow = cb.removeFromTop (26);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (8);
}
