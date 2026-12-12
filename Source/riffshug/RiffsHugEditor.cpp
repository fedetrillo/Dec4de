#include "RiffsHugEditor.h"
#include "RiffsHugImg.h"

using namespace juce;

namespace
{
    constexpr int kW = 560, kBar = 86, kStage = 700, kH = kBar + kStage + kBar;
    // positions on the rendered pedal (editor px; the render is the whole stage at 2x)
    const Point<float> kKnob[3] { { 184.0f, 206.0f }, { 376.0f, 206.0f }, { 280.0f, 308.4f } };   // VOL, SUSTAIN, TONE
    constexpr float kKnobCell = 121.6f, kKnobHit = 96.0f;
    const Rectangle<float> kToggleImg (260.0f, 388.0f, 48.0f, 34.0f);    // toggle_off.jpg covers this
    const Rectangle<int> kToggleHit (234, 390, 100, 30);                 // OFF . switch . ON
    const Rectangle<float> kLedImg (340.0f, 548.0f, 34.0f, 34.0f);       // led_on.jpg covers this
    const Point<float> kLed { 356.8f, 564.4f };
    const Point<float> kFoot { 280.0f, 564.4f };

    // film strip frames are square renders of the knob on the panel: keep the knob and its shadow,
    // fade to transparent before the cell edge so the panel image underneath shows (no visible squares)
    Image roundFade (const Image& strip)
    {
        if (strip.isNull()) return strip;
        const int s = strip.getWidth(), frames = strip.getHeight() / s;
        Image out (Image::ARGB, s, strip.getHeight(), true);
        const float c = 0.5f * (float) s, r0 = 0.405f * (float) s, r1 = 0.48f * (float) s;   // knob 47 px + shadow, fade to 58 px (1x)
        Image::BitmapData src (strip, Image::BitmapData::readOnly), dst (out, Image::BitmapData::writeOnly);
        for (int f = 0; f < frames; ++f)
            for (int y = 0; y < s; ++y)
                for (int x = 0; x < s; ++x)
                {
                    const float d = std::hypot ((float) x + 0.5f - c, (float) y + 0.5f - c);
                    const float a = jlimit (0.0f, 1.0f, (r1 - d) / (r1 - r0));
                    if (a <= 0.0f) continue;
                    dst.setPixelColour (x, f * s + y, src.getPixelColour (x, f * s + y).withAlpha (a));
                }
        return out;
    }
}

RiffsHugEditor::RiffsHugEditor (RiffsHugProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      gateAtt (p.apvts, "gateon", gateToggle),
      volAtt (p.apvts, "vol", vol), susAtt (p.apvts, "sustain", sustain), toneAtt (p.apvts, "tone", tone),
      toneSwAtt (p.apvts, "toneon", toneSwitch), footAtt (p.apvts, "on", footswitch)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    vol.setTooltip ("VOL: the pedal's output pot (B100K)");
    sustain.setTooltip ("SUSTAIN: how hard the 741 stage is driven into its diodes (B10K)");
    tone.setTooltip ("TONE: dark (low-pass leg) to bright (high-pass leg), with the muff's mid scoop in between");
    toneSwitch.setTooltip ("Tone switch: ON = tone stack in, OFF = tone stack bypassed (flat mids, louder)");
    footswitch.setTooltip ("Footswitch: effect on / true bypass");

    for (auto [sl, id] : { std::pair<Slider*, const char*> { &vol, "vol" }, { &sustain, "sustain" }, { &tone, "tone" } })
    {
        sl->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        sl->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        sl->setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        sl->setMouseDragSensitivity (220);
        auto* prm = p.apvts.getParameter (id);
        sl->setDoubleClickReturnValue (true, (double) prm->convertFrom0to1 (prm->getDefaultValue()));
        addAndMakeVisible (sl);
    }
    {
        auto get = [] (const char* res)
        {
            int size = 0;
            if (auto* data = RiffsHugImg::getNamedResource (res, size))
                return ImageFileFormat::loadFrom (data, (size_t) size);
            return Image();
        };
        panelImg = get ("panel_jpg");
        toggleOffImg = get ("toggle_off_jpg");
        ledOnImg = get ("led_on_jpg");
        const char* strips[3] { "knob_vol_jpg", "knob_sustain_jpg", "knob_tone_jpg" };
        for (int i = 0; i < 3; ++i) knobImg[i] = roundFade (get (strips[i]));
    }
    toneSwitch.onStateChange = [this] { repaint (kToggleImg.getSmallestIntegerContainer().expanded (2)); };
    footswitch.onStateChange = [this] { repaint (kLedImg.getSmallestIntegerContainer().expanded (24)); };
    addAndMakeVisible (toneSwitch);
    addAndMakeVisible (footswitch);

    for (Component* c : std::initializer_list<Component*> { &inKnob, &thrKnob, &outKnob, &gateToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn, &miniTuner })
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

    // tuner
    aRef = (double) proc.apvts.state.getProperty ("tunerRef", 440.0);
    bigTuner.aRef = aRef;
    bigTuner.mute = (bool) proc.apvts.state.getProperty ("tunerMute", false);
    miniTuner.setTooltip ("Tuner: click for the big view");
    miniTuner.onClick = [this] { setTunerOpen (true); };
    bigTuner.onClose = [this] { setTunerOpen (false); };
    bigTuner.onMute = [this] (bool m) { proc.apvts.state.setProperty ("tunerMute", m, nullptr); proc.tunerMuting.store (m); };
    bigTuner.onRef = [this] (double a) { aRef = a; proc.apvts.state.setProperty ("tunerRef", a, nullptr); };
    addChildComponent (bigTuner);

    addAndMakeVisible (sizeBtn);
    sizeBtn.getScale = [this] { return (float) proc.apvts.state.getProperty ("uiScale", 1.0f); };
    sizeBtn.setScale = [this] (float sc) { proc.apvts.state.setProperty ("uiScale", sc, nullptr); setScaleFactor (sc); };
    setSize (kW, kH);
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    startTimerHz (30);
}

RiffsHugEditor::~RiffsHugEditor() { proc.tunerMuting.store (false); setLookAndFeel (nullptr); }

void RiffsHugEditor::setTunerOpen (bool open)
{
    bigTuner.setVisible (open);
    if (open) bigTuner.toFront (false);
    proc.tunerMuting.store (open && bigTuner.mute);
}

void RiffsHugEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void RiffsHugEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    {
        Slider* ks[3] { &vol, &sustain, &tone };
        for (int i = 0; i < 3; ++i)
            if (const float v = (float) ks[i]->getValue(); v != lastKnob[i]) { lastKnob[i] = v; repaint (knobF[i].getSmallestIntegerContainer()); }
    }
    // tuner: 15 estimates a second
    if ((++tunerTick & 1) == 0)
    {
        const double hz = estimator.estimate (proc.tunerRing, RiffsHugProcessor::kTunerLen, proc.tunerWrite.load (std::memory_order_acquire), proc.tunerRate());
        const auto rd = tuner::toReading (hz, aRef);
        miniTuner.setReading (rd);
        if (bigTuner.isVisible()) bigTuner.setReading (rd);
    }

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
}

void RiffsHugEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    for (auto bar : { topBar, bottomBar })
    {
        g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, (float) bar.getY(), Colour (0xff141517), 0, (float) bar.getBottom(), false));
        g.fillRect (bar);
    }
    g.setColour (Colour (0xff222326));
    g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth());
    g.drawHorizontalLine (bottomBar.getY(), 0, (float) getWidth());
    paintMeter (g, inMeter, inLv);
    paintMeter (g, outMeter, outLv);
    g.setColour (ui::hair);
    g.drawVerticalLine (sizeBtn.getX() - 9, (float) bottomBar.getY() + 20, (float) bottomBar.getBottom() - 20);

    // the pedal
    g.setImageResamplingQuality (Graphics::highResamplingQuality);
    if (panelImg.isValid()) g.drawImage (panelImg, stage.toFloat());
    auto fromImg = [&] (const Image& img, Rectangle<float> r) { if (img.isValid()) g.drawImage (img, r); };
    if (! toneSwitch.getToggleState()) fromImg (toggleOffImg, kToggleImg);
    Slider* ks[3] { &vol, &sustain, &tone };
    for (int i = 0; i < 3; ++i)
    {
        if (knobImg[i].isNull()) continue;
        const int fs = knobImg[i].getWidth(), frames = knobImg[i].getHeight() / fs;
        const int f = jlimit (0, frames - 1, roundToInt ((float) ks[i]->valueToProportionOfLength (ks[i]->getValue()) * (float) (frames - 1)));
        g.drawImage (knobImg[i], knobF[i].getX(), knobF[i].getY(), knobF[i].getWidth(), knobF[i].getHeight(), 0, f * fs, fs, fs);
    }
    if (footswitch.getToggleState())
    {
        fromImg (ledOnImg, kLedImg);
        const Colour c (0xffff5a1e);
        g.setGradientFill (ColourGradient (c.withAlpha (0.45f), kLed.x, kLed.y, c.withAlpha (0.0f), kLed.x + 22.0f, kLed.y, true));
        g.fillEllipse (Rectangle<float> (44.0f, 44.0f).withCentre (kLed));
    }
}

void RiffsHugEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (kBar);
    stage = r.removeFromTop (kStage);
    bottomBar = r;

    // ---- top: GATE + THRESHOLD | presets
    auto t = topBar.reduced (16, 8);
    gateToggle.setBounds (t.removeFromLeft (84).withSizeKeepingCentre (84, 24));
    t.removeFromLeft (6);
    thrKnob.setBounds (t.removeFromLeft (70).withSizeKeepingCentre (70, 76));
    t.removeFromLeft (16);
    auto pa = t.withSizeKeepingCentre (t.getWidth(), 36);
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // ---- bottom: meter + INPUT + AUTO | tuner | OUTPUT + meter | size
    auto b = bottomBar.reduced (14, 8);
    inMeter = b.removeFromLeft (4).withSizeKeepingCentre (4, 56);
    b.removeFromLeft (8);
    inKnob.setBounds (b.removeFromLeft (64).withSizeKeepingCentre (64, 76));
    b.removeFromLeft (4);
    autoBtn.setBounds (b.removeFromLeft (52).withSizeKeepingCentre (52, 22));
    sizeBtn.setBounds (b.removeFromRight (20).withSizeKeepingCentre (18, 18));
    b.removeFromRight (18);
    outMeter = b.removeFromRight (4).withSizeKeepingCentre (4, 56);
    b.removeFromRight (8);
    outKnob.setBounds (b.removeFromRight (64).withSizeKeepingCentre (64, 76));
    miniTuner.setBounds (b.withSizeKeepingCentre (jmin (200, b.getWidth() - 24), 48));

    // ---- the pedal
    Slider* ks[3] { &vol, &sustain, &tone };
    for (int i = 0; i < 3; ++i)
    {
        knobF[i] = Rectangle<float> (kKnobCell, kKnobCell).withCentre (kKnob[i]);
        ks[i]->setBounds (Rectangle<float> (kKnobHit, kKnobHit).withCentre (kKnob[i]).getSmallestIntegerContainer());
    }
    toneSwitch.setBounds (kToggleHit);
    footswitch.setBounds (Rectangle<float> (76.0f, 76.0f).withCentre (kFoot).getSmallestIntegerContainer());
    bigTuner.setBounds (stage);
}
