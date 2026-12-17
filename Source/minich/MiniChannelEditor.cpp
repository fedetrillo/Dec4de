#include "MiniChannelEditor.h"
#if __has_include("MiniChImg.h")
 #include "MiniChImg.h"
 #define MC_HAS_IMG 1
#else
 #define MC_HAS_IMG 0
#endif

using namespace juce;

// The faceplate is a Blender render at 2x (blender/minich.py). Every position below is in those render px;
// P() maps them into the editor. The moving parts (knobs, fader cap, switch levers, keys, reel hubs, the REC
// LED) are opaque crops of the same scene; the VU needle, counter digits and speed readout are drawn live.
namespace
{
    constexpr int kW = 1336, kTop = 86, kStageW = 1280, kStageH = 380, kClosedH = kTop + kStageH, kOpenH = kClosedH + 438;
    const Colour ink (0xff16171a), lcd (0xff3df08a), silk (0xffd8d9dc);

    struct KnobSpot { const char* id; const char* file; int px, py; float r; };
    const KnobSpot knobSpots[] {
        { "trim", "k_TRIM_jpg", 560, 200, 0.5f },  { "pan", "k_PAN_jpg", 780, 200, 0.42f },
        { "high", "k_HIGH_jpg", 560, 470, 0.42f }, { "low", "k_LOW_jpg", 780, 470, 0.42f },
        { "pitch", "k_PITCH_jpg", 2370, 210, 0.55f },
        { "wow", "k_WOW_jpg", 1800, 392, 0.27f },  { "flutter", "k_FLUTTER_jpg", 1950, 392, 0.27f },
        { "hiss", "k_HISS_jpg", 2100, 392, 0.27f }, { "age", "k_AGE_jpg", 2250, 392, 0.27f },
    };
    int knobHalf (float r) { return (int) (r * 100.0f * 1.12f + 24.0f); }

    // keys REC PLAY REW FF STOP: 140 px wide, every 150 px from x = 1745
    Rectangle<int> keyRect (int i) { const int x = 1745 + i * 150; return { x - 4, 506, 148, 120 }; }
    const Rectangle<int> keysCrop (1735, 496, 745, 144);
    const Rectangle<int> ledCrop (90, 440, 60, 60);
    const Rectangle<int> hubCrop[2] { { 1197, 291, 134, 134 }, { 1406, 291, 134, 134 } };
    constexpr int kHubFrames = 15;   // 4 degree steps over the hub's 60 degree symmetry

    Image loadImg (const char* name)
    {
#if MC_HAS_IMG
        int n = 0;
        if (auto* d = MiniChImg::getNamedResource (name, n)) return ImageCache::getFromMemory (d, n);
#else
        ignoreUnused (name);
#endif
        return {};
    }

    // square cells, each faded out in a circle at its edge so the crop melts into the faceplate
    Image roundFaded (const Image& src)
    {
        if (src.isNull()) return {};
        Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
        { Graphics gi (im); gi.drawImageAt (src, 0, 0); }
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

    // VU scale: dB -> position 0..1 along the arc (as printed on the meter face)
    float vuPosition (float db)
    {
        static const float t[][2] { { -20, 0.0f }, { -10, 0.22f }, { -7, 0.36f }, { -5, 0.48f }, { -3, 0.6f }, { -1, 0.72f }, { 0, 0.8f }, { 1, 0.9f }, { 3, 1.0f } };
        if (db <= t[0][0]) return -0.04f * jlimit (0.0f, 1.0f, (-20.0f - db) / 10.0f);   // resting on the stop
        for (int i = 1; i < 9; ++i)
            if (db <= t[i][0]) return t[i - 1][1] + (t[i][1] - t[i - 1][1]) * (db - t[i - 1][0]) / (t[i][0] - t[i - 1][0]);
        return jmin (1.05f, 1.0f + (db - 3.0f) * 0.02f);
    }
}

// ---------------------------------------------------------------------------------------------- McKnob
McKnob::McKnob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setPopupDisplayEnabled (true, true, nullptr);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void McKnob::paint (Graphics& g)
{
    const float prop = (float) slider.valueToProportionOfLength (slider.getValue());
    auto b = getLocalBounds().toFloat();
    if (filmFrames > 0 && film.isValid())
    {
        const int cell = film.getWidth();
        const int i = jlimit (0, filmFrames - 1, roundToInt (prop * (float) (filmFrames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * cell, cell, cell }), b);
        return;
    }
    const auto c = b.getCentre();
    const float R = b.getWidth() * 0.3f, a = MathConstants<float>::pi * (1.25f + 1.5f * prop);
    g.setColour (Colour (0xff0b0b0c)); g.fillEllipse (Rectangle<float> (R * 2, R * 2).withCentre (c));
    g.setColour (Colours::white); g.drawLine (Line<float> (c, c.getPointOnCircumference (R * 0.9f, a)), 2.0f);
}

// ---------------------------------------------------------------------------------------------- McFader
McFader::McFader (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::LinearVertical);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setSliderSnapsToMousePosition (false);
    slider.setLookAndFeel (&lnf);
    slider.setPopupDisplayEnabled (true, true, nullptr);
    slider.setDoubleClickReturnValue (true, 7.5);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
void McFader::resized() { slider.setBounds (getLocalBounds()); }
void McFader::paint (Graphics& g)
{
    const float prop = (float) slider.valueToProportionOfLength (slider.getValue());
    auto b = getLocalBounds().toFloat();
    if (filmFrames > 0 && film.isValid())
    {
        const int fh = film.getHeight() / filmFrames;
        const int i = jlimit (0, filmFrames - 1, roundToInt (prop * (float) (filmFrames - 1)));
        g.drawImage (film.getClippedImage ({ 0, i * fh, film.getWidth(), fh }), b);
        return;
    }
    // cap centre: 640 px (0) .. 110 px (10) in the render, the crop starts at 40
    const float y = ((640.0f - 530.0f * prop) - 40.0f) * 0.5f;
    g.setColour (Colour (0xff0b0b0c)); g.fillRoundedRectangle (Rectangle<float> (30.0f, 44.0f).withCentre ({ b.getCentreX(), y }), 3.0f);
    g.setColour (Colours::white); g.fillRect (Rectangle<float> (30.0f, 2.0f).withCentre ({ b.getCentreX(), y }));
}

// ---------------------------------------------------------------------------------------------- McSwitch
McSwitch::McSwitch (AudioProcessorValueTreeState& s, const String& id, int positions, bool invert)
    : n (positions), inv (invert),
      att (*s.getParameter (id), [this] (float v) { selected = inv ? (v > 0.5f ? 0 : 1) : roundToInt (v); repaint(); })
{
    att.sendInitialUpdate();
}
void McSwitch::mouseDown (const MouseEvent& e)
{
    // the lever travels over the middle of the crop (14 px margin at the top, 16 at the bottom, at 2x)
    const float top = 7.0f, h = (float) getHeight() - 15.0f;
    const int k = jlimit (0, n - 1, (int) ((e.position.y - top) / (h / (float) n)));
    const int pos = k == selected ? (selected + 1) % n : k;
    att.setValueAsCompleteGesture (inv ? (pos == 0 ? 1.0f : 0.0f) : (float) pos);
}
void McSwitch::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    if (film.isValid())
    {
        const int fh = film.getHeight() / n;
        g.drawImage (film.getClippedImage ({ 0, selected * fh, film.getWidth(), fh }), b);
        return;
    }
    const float h = (b.getHeight() - 15.0f) / (float) n;
    g.setColour (Colour (0xffcfd2d6));
    g.fillRoundedRectangle (Rectangle<float> (11.0f, h * 0.9f).withCentre ({ b.getCentreX(), 7.0f + h * ((float) selected + 0.5f) }), 2.0f);
}

// ---------------------------------------------------------------------------------------------- editor
MiniChannelEditor::MiniChannelEditor (MiniChannelProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), limitAtt (p.apvts, "limiton", limitToggle),
      trim (p.apvts, "trim"), pan (p.apvts, "pan"), high (p.apvts, "high"), low (p.apvts, "low"), pitch (p.apvts, "pitch"),
      wow (p.apvts, "wow"), flutter (p.apvts, "flutter"), hiss (p.apvts, "hiss"), age (p.apvts, "age"),
      fader (p.apvts, "fader"),
      inSel (p.apvts, "insel", 2), dbx (p.apvts, "dbx", 2, true), monitor (p.apvts, "monitor", 3),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality while playing. At 44.1 / 48 kHz the input amp always runs 2x oversampled, so HQ only changes anything at 88.2 kHz and up. Exports always render in HQ.");

    trim.setTooltip ("TRIM: ganancia del previo de entrada (0-40 dB). Arriba los opamps a 10 V llegan al limite y saturan");
    pan.setTooltip ("PAN del canal");
    high.setTooltip ("HIGH: shelving de agudos a 10 kHz, +-10 dB");
    low.setTooltip ("LOW: shelving de graves a 100 Hz, +-10 dB");
    pitch.setTooltip ("PITCH: velocidad de la cinta +-15 %. Cambia el tono y la respuesta de la cinta");
    wow.setTooltip ("WOW: variacion lenta de velocidad (cabrestante y bobinas)");
    flutter.setTooltip ("FLUTTER: variacion rapida (rodillo y roce en los cabezales)");
    hiss.setTooltip ("HISS: soplido de la cinta (el dbx lo baja mucho)");
    age.setTooltip ("AGE: cinta gastada. Menos agudos, caidas de nivel, mas wow; el dbx \"respira\" al no seguir bien");
    fader.setTooltip ("FADER del canal: nivel de grabacion a la cinta (0 dB en 7,5)");
    inSel.setTooltip ("MIC: +20 dB con el previo de transistor. LINE: entrada de linea (-10 dBV)");
    dbx.setTooltip ("dbx NR: reduccion de ruido dbx II (codifica al grabar, decodifica al reproducir)");
    monitor.setTooltip ("MONITOR: INPUT (el canal sin cinta), TAPE (lo grabado en la cinta), CUE (la cinta por el ampli de auriculares)");

    const auto knobs = std::array<McKnob*, 9> { &trim, &pan, &high, &low, &pitch, &wow, &flutter, &hiss, &age };
    panelImg = loadImg ("panel_jpg");
    if (panelImg.isValid())
    {
        for (int i = 0; i < 9; ++i) knobs[(size_t) i]->setFilmStrip (roundFaded (loadImg (knobSpots[i].file)), 64);
        fader.setFilmStrip (loadImg ("fader_jpg"), 64);
        inSel.setFilmStrip (loadImg ("s_insel_jpg"));
        dbx.setFilmStrip (loadImg ("s_dbx_jpg"));
        monitor.setFilmStrip (loadImg ("s_monitor_jpg"));
        keysDown = loadImg ("keys_down_jpg");
        ledOn = loadImg ("led_on_jpg");
        hubImg[0] = loadImg ("h_hub29_jpg");
        hubImg[1] = loadImg ("h_hub71_jpg");
    }

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &outKnob, &lowCut, &highCut, &hqToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &trim, &pan, &high, &low, &pitch, &wow, &flutter, &hiss, &age, &fader, &inSel, &dbx, &monitor })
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
    counter = (double) proc.apvts.state.getProperty ("counter", 127.0);
    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    tuner.attach (*this);
    lastTick = Time::getMillisecondCounterHiRes();
    startTimerHz (30);
}

MiniChannelEditor::~MiniChannelEditor()
{
    proc.apvts.state.setProperty ("counter", counter, nullptr);
    setLookAndFeel (nullptr);
}

Rectangle<int> MiniChannelEditor::P (int x1, int y1, int x2, int y2) const
{
    return { stage.getX() + x1 / 2, stage.getY() + y1 / 2, (x2 - x1) / 2, (y2 - y1) / 2 };
}

int MiniChannelEditor::transport() const { return (int) proc.apvts.getRawParameterValue ("transport")->load(); }

void MiniChannelEditor::setTransport (int t)
{
    if (auto* prm = proc.apvts.getParameter ("transport")) prm->setValueNotifyingHost (prm->convertTo0to1 ((float) t));
}

void MiniChannelEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH);
}

void MiniChannelEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void MiniChannelEditor::mouseDown (const MouseEvent& e)
{
    const auto pt = e.getPosition();
    // transport keys: REC and PLAY both run the tape (recording), STOP / REW / FF stop it
    const int map[] { MiniChannelProcessor::tPlay, MiniChannelProcessor::tPlay, MiniChannelProcessor::tRew,
                      MiniChannelProcessor::tFf, MiniChannelProcessor::tStop };
    for (int i = 0; i < 5; ++i)
    {
        auto k = keyRect (i);
        if (P (k.getX(), k.getY(), k.getRight(), k.getBottom()).contains (pt)) { setTransport (map[i]); repaint (stage); return; }
    }
    if (P (1280, 605, 1320, 645).contains (pt)) { counter = 0.0; repaint (P (1080, 590, 1260, 660)); }
}

void MiniChannelEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));

    const double now = Time::getMillisecondCounterHiRes();
    const double dt = jlimit (0.0, 0.2, (now - lastTick) * 0.001);
    lastTick = now;

    // VU needle: a damped movement towards the reading (the processor already averages like a VU)
    const float db = Decibels::gainToDecibels (proc.vu.load(), -60.0f);
    const float target = vuPosition (db);
    vuVel = 0.55f * vuVel + 0.22f * (target - vuPos);
    vuPos = jlimit (-0.06f, 1.08f, vuPos + vuVel);
    repaint (P (60, 100, 440, 380));

    // reels: both turn clockwise when playing; the supply pack is fuller, so it turns slower
    const int t = transport();
    double sp = proc.speed.load();
    if (t == MiniChannelProcessor::tRew) sp = -9.0;
    if (t == MiniChannelProcessor::tFf) sp = 9.0;
    const double radius[2] { 22.5, 15.5 };   // mm, tape packs as rendered
    for (int r = 0; r < 2; ++r)
    {
        const double degPerSec = 47.6 / (2.0 * MathConstants<double>::pi * radius[r]) * 360.0;   // 47.6 mm/s
        reelAngle[r] = std::fmod (reelAngle[r] + sp * degPerSec * dt + 3600.0, 360.0);
    }
    counter += sp * dt * 47.6 / (2.0 * MathConstants<double>::pi * radius[1]);
    if (counter < 0.0) counter += 10000.0;
    if (counter >= 10000.0) counter -= 10000.0;
    if (std::abs (sp) > 1.0e-3)
    {
        for (auto& h : hubCrop) repaint (P (h.getX(), h.getY(), h.getRight(), h.getBottom()));
        repaint (P (1080, 590, 1260, 660));
    }
    repaint (P (1360, 590, 1660, 660));
    repaint (P (60, 430, 170, 510));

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
    static int lastT = -1;
    if (t != lastT) { lastT = t; repaint (stage); }
    if (const auto name = proc.getTrackName(); name != shownName) { shownName = name; repaint (P (1200, 240, 1540, 300)); }
}

void MiniChannelEditor::paintDeck (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const int t = transport();
    if (panelImg.isValid()) g.drawImage (panelImg, stage.toFloat());
    else
    {
        g.setColour (Colour (0xff0d0d0f)); g.fillRect (stage.reduced (6));
        g.setColour (silk.withAlpha (0.5f)); g.drawRect (stage.reduced (18), 1);
        g.setColour (Colour (0xffe9e2c8)); g.fillRect (P (84, 124, 416, 356));
        g.setColour (Colour (0xff1b1b1e)); g.fillRect (P (1080, 170, 1660, 560));
        g.setColour (silk); g.setFont (F.interBold (22.0f));
        g.drawText ("MINICH4NNEL", P (1080, 50, 1660, 120), Justification::centredLeft);
        for (int i = 0; i < 5; ++i) { auto k = keyRect (i); g.setColour (Colour (0xff9a9ca0)); g.fillRect (P (k.getX(), k.getY(), k.getRight(), k.getBottom()).reduced (3)); }
    }

    // ---- reel hubs (seen through the cassette window)
    for (int r = 0; r < 2; ++r)
        if (hubImg[r].isValid())
        {
            const int fh = hubImg[r].getHeight() / kHubFrames;
            const int f = jlimit (0, kHubFrames - 1, (int) (std::fmod (reelAngle[r], 60.0) / 4.0));
            const auto h = hubCrop[r];
            g.drawImage (hubImg[r].getClippedImage ({ 0, f * fh, hubImg[r].getWidth(), fh }), P (h.getX(), h.getY(), h.getRight(), h.getBottom()).toFloat());
        }

    // ---- transport keys down, REC LED
    if (keysDown.isValid())
    {
        auto cut = [&] (int i)
        {
            const auto k = keyRect (i).expanded (4);
            const auto src = k.translated (-keysCrop.getX(), -keysCrop.getY());
            const auto dst = P (k.getX(), k.getY(), k.getRight(), k.getBottom());
            g.drawImage (keysDown, dst.getX(), dst.getY(), dst.getWidth(), dst.getHeight(), src.getX(), src.getY(), src.getWidth(), src.getHeight());
            // seen from straight on a key that is down only sits lower: shade it a little so it reads as latched
            auto cap = P (k.getX() + 8, k.getY() + 8, k.getRight() - 8, k.getBottom() - 8).toFloat();
            g.setColour (Colours::black.withAlpha (0.16f)); g.fillRoundedRectangle (cap, 3.0f);
            g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.35f), cap.getX(), cap.getY(), Colours::transparentBlack, cap.getX(), cap.getY() + 8.0f, false));
            g.fillRect (cap.withHeight (8.0f));
        };
        if (t == MiniChannelProcessor::tPlay) { cut (0); cut (1); }
        if (t == MiniChannelProcessor::tRew) cut (2);
        if (t == MiniChannelProcessor::tFf) cut (3);
    }
    if (t == MiniChannelProcessor::tPlay)
    {
        if (ledOn.isValid()) g.drawImage (ledOn, P (ledCrop.getX(), ledCrop.getY(), ledCrop.getRight(), ledCrop.getBottom()).toFloat());
        auto c = P (100, 450, 140, 490).toFloat().getCentre();
        g.setColour (Colour (0xffff3018).withAlpha (0.18f)); g.fillEllipse (Rectangle<float> (26.0f, 26.0f).withCentre (c));
    }

    // ---- VU needle (pivot under the meter's bottom lip)
    {
        Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (P (84, 124, 416, 340));
        const auto pv = P (250, 420, 252, 422).toFloat().getTopLeft();
        const float a = degreesToRadians (90.0f + 48.0f - 96.0f * vuPos);
        const Point<float> p0 (pv.x + std::cos (a) * 38.0f, pv.y - std::sin (a) * 38.0f), p1 (pv.x + std::cos (a) * 111.0f, pv.y - std::sin (a) * 111.0f);
        g.setColour (Colours::black.withAlpha (0.18f)); g.drawLine (Line<float> (p0.translated (2.5f, 3.0f), p1.translated (2.5f, 3.0f)), 1.6f);
        g.setColour (Colour (0xff121214)); g.drawLine (Line<float> (p0, p1), 1.5f);
    }

    // ---- cassette label: the track's name in pen (nothing when the host does not tell it)
    if (const auto name = proc.getTrackName(); name.isNotEmpty())
    {
        auto r = P (1226, 256, 1510, 290).toFloat();
        Graphics::ScopedSaveState ss (g);
        g.addTransform (AffineTransform::shear (-0.22f, 0.0f).translated (0.22f * r.getCentreY(), 0.0f));
        g.setColour (Colour (0xff22337a).withAlpha (0.92f));
        g.setFont (F.interMed (15.0f));
        g.drawFittedText (name, r.toNearestInt(), Justification::centredLeft, 1, 0.7f);
    }

    // ---- counter and speed readout
    {
        const int c = (int) counter % 10000;
        const String digits = String (c).paddedLeft ('0', 4);
        g.setColour (ink);
        g.setFont (F.interBold (17.0f));
        for (int i = 0; i < 4; ++i)
            g.drawText (digits.substring (i, i + 1), P (1094 + i * 40, 602, 1126 + i * 40, 648), Justification::centred);
    }
    {
        String s;
        if (t == MiniChannelProcessor::tPlay)
            s = String (4.76 * (1.0 + proc.apvts.getRawParameterValue ("pitch")->load() / 100.0), 1) + " cm/s";
        else if (t == MiniChannelProcessor::tRew) s = "<< REW";
        else if (t == MiniChannelProcessor::tFf) s = "FF >>";
        else s = "STOP";
        auto r = P (1360, 590, 1660, 660).toFloat();
        g.setColour (lcd.withAlpha (0.18f)); g.setFont (F.interBold (16.0f));
        g.drawText (s, r.translated (0, 0.5f).expanded (1.0f), Justification::centred);
        g.setColour (lcd);
        g.drawText (s, r, Justification::centred);
    }
}

void MiniChannelEditor::paint (Graphics& g)
{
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
    g.setColour (Colour (0xff0b0b0c)); g.fillRect (getLocalBounds().withTop (topBar.getBottom()).withHeight (kStageH));
    paintDeck (g);
}

void MiniChannelEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (kTop);
    stage = Rectangle<int> (0, kTop, kStageW, kStageH);

    // ---- top bar (same as the rest of the family)
    auto t = topBar.reduced (20, 8);
    logoSlot = t.removeFromLeft (128);
    t.removeFromLeft (20);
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
    t.removeFromRight (12);
    hqToggle.setBounds (t.removeFromRight (70).withSizeKeepingCentre (70, 24));
    t.removeFromRight (14);
    {
        auto tcol = t.withSizeKeepingCentre (jmin (300, t.getWidth()), 60);
        auto pa = tcol.removeFromTop (32);
        tuner.mini.setBounds (tcol.removeFromBottom (22));
        tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (kStageH));
        prevBtn.setBounds (pa.removeFromLeft (32));
        nextBtn.setBounds (pa.removeFromRight (32));
        presetBox.setBounds (pa.reduced (4, 0));
    }

    // ---- the faceplate controls, on the render's own px
    const auto knobs = std::array<McKnob*, 9> { &trim, &pan, &high, &low, &pitch, &wow, &flutter, &hiss, &age };
    for (int i = 0; i < 9; ++i)
    {
        const auto& k = knobSpots[i];
        const int h = knobHalf (k.r);
        knobs[(size_t) i]->setBounds (P (k.px - h, k.py - h, k.px + h, k.py + h));
    }
    fader.setBounds (P (900, 40, 1000, 712));
    // switches: lever slots of 34 px per position, 14 px above and 16 below (blender sw3)
    inSel.setBounds (P (286, 560 - 35 - 14, 334, 560 + 35 + 16));
    dbx.setBounds (P (1766, 240 - 35 - 14, 1814, 240 + 35 + 16));
    monitor.setBounds (P (1966, 240 - 52 - 14, 2014, 240 + 52 + 16));

    advButton.setBounds (kStageW + 8, kTop + 14, 40, kStageH - 28);
    drawer = getLocalBounds().withTop (kClosedH);
    advPanel.setBounds (drawer);
}
