#include "B115Editor.h"
#include "B115Img.h"

using namespace juce;

namespace
{
    constexpr int kBaseH = 592, kDrawerH = 438;   // same drawer as DIC4DE
    const Colour ink      (0xff111214);
    const Colour inkSoft  (0xff3b3d41);

    // light satin aluminium with a fine horizontal grain (the 70s combo control panel)
    Image makeBrushed (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        ColourGradient base (Colour (0xffe9ebed), 0, 0, Colour (0xffbfc3c8), 0, (float) h, false);
        base.addColour (0.5, Colour (0xffd9dcdf));
        g.setGradientFill (base);
        g.fillAll();
        Random rnd (11);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; )
            {
                const int len = 30 + rnd.nextInt (220);
                g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.014f + 0.032f * rnd.nextFloat()));
                g.drawHorizontalLine (y, (float) x, (float) jmin (w, x + len));
                x += len;
            }
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.0f), 0, 0, Colours::white.withAlpha (0.16f), (float) w * 0.3f, 0, false));
        g.fillRect (0, 0, w / 3, h);
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.16f), (float) w * 0.3f, 0, Colours::white.withAlpha (0.0f), (float) w * 0.75f, 0, false));
        g.fillRect (w / 3, 0, w / 2, h);
        return img;
    }

    // black grille cloth with fine vertical ribs
    Image makeGrille (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.fillAll (Colour (0xff121314));
        Random rnd (3);
        for (int x = 0; x < w; x += 3)
        {
            g.setColour (Colour (0xff27282b).withAlpha (0.7f + 0.3f * rnd.nextFloat()));
            g.fillRect (x, 0, 2, h);
        }
        for (int i = 0; i < w * h / 40; ++i)
        {
            g.setColour (Colours::white.withAlpha (0.02f * rnd.nextFloat()));
            g.fillRect (rnd.nextInt (w), rnd.nextInt (h), 1, 1);
        }
        g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.55f), 0, 0, Colours::transparentBlack, 0, (float) h * 0.6f, false));
        g.fillRect (0, 0, w, h);
        return img;
    }

    void drawJack (Graphics& g, Rectangle<float> j)
    {
        const auto c = j.getCentre();
        const float R = j.getWidth() * 0.5f;
        g.setColour (Colours::black.withAlpha (0.3f)); g.fillEllipse (j.expanded (R * 0.2f).translated (1.5f, 2.5f));
        // knurled chrome nut
        Path nut;
        for (int i = 0; i < 36; ++i)
        {
            const float a = (float) i * MathConstants<float>::twoPi / 36.0f;
            const float rr = (i % 2 == 0 ? 1.0f : 0.94f) * R * 1.1f;
            const Point<float> pt (c.x + rr * std::cos (a), c.y + rr * std::sin (a));
            if (i == 0) nut.startNewSubPath (pt); else nut.lineTo (pt);
        }
        nut.closeSubPath();
        ColourGradient cg (Colour (0xfff7f8f9), c.x - R, c.y - R, Colour (0xff666b71), c.x + R, c.y + R, false);
        cg.addColour (0.5, Colour (0xffb6bbc0));
        g.setGradientFill (cg); g.fillPath (nut);
        g.setColour (Colour (0xff50545a)); g.strokePath (nut, PathStrokeType (0.8f));
        g.setGradientFill (ColourGradient (Colour (0xff80858b), c.x - R, c.y - R, Colour (0xffeef0f2), c.x + R, c.y + R, false));
        g.fillEllipse (Rectangle<float> (R * 1.2f, R * 1.2f).withCentre (c));
        g.setColour (Colour (0xff050505)); g.fillEllipse (Rectangle<float> (R * 0.82f, R * 0.82f).withCentre (c));
    }

    Image loadRes (const char* name)
    {
        int size = 0;
        if (auto* data = B115Img::getNamedResource (name, size))
            return ImageFileFormat::loadFrom (data, (size_t) size);
        return Image();
    }

    // the parts were rendered on their own: fade their borders into the panel. inner / outer = radii (2x px) for a round
    // fade around each frame's centre, or a square fade of `outer` px from the edges when inner < 0
    Image feather (Image im, int fh, float inner, float outer)
    {
        if (im.isNull()) return im;
        Image out (Image::ARGB, im.getWidth(), im.getHeight(), true);
        Image::BitmapData src (im, Image::BitmapData::readOnly), dst (out, Image::BitmapData::writeOnly);
        const int w = im.getWidth();
        for (int y = 0; y < im.getHeight(); ++y)
        {
            const int fy = y % fh;
            for (int x = 0; x < w; ++x)
            {
                float a;
                if (inner >= 0.0f)
                {
                    const float d = std::hypot ((float) x + 0.5f - (float) w * 0.5f, (float) fy + 0.5f - (float) fh * 0.5f);
                    a = jlimit (0.0f, 1.0f, (outer - d) / (outer - inner));
                }
                else
                {
                    const int d = jmin (jmin (fy, fh - 1 - fy), jmin (x, w - 1 - x));
                    a = jlimit (0.0f, 1.0f, (float) d / outer);
                }
                dst.setPixelColour (x, y, src.getPixelColour (x, y).withMultipliedAlpha (a * a * (3.0f - 2.0f * a)));
            }
        }
        return out;
    }

    void outlineBox (Graphics& g, Rectangle<float> r, float corner = 14.0f)
    {
        g.setColour (ink);
        g.drawRoundedRectangle (r, corner, 2.6f);
    }
}

// ============================================================ B115Knob
B115Knob::B115Knob (AudioProcessorValueTreeState& s, const String& id, const String& l, bool eqScale)
    : label (l), eq (eqScale), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.addMouseListener (this, false);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
B115Knob::~B115Knob() { slider.setLookAndFeel (nullptr); }

void B115Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (eq ? 30 : 10);
    slider.setBounds (r.removeFromTop (knobDiameter + 24).withSizeKeepingCentre (knobDiameter + 24, knobDiameter + 24));
}

void B115Knob::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    const auto k = slider.getBounds().toFloat();
    if (Lnf::strip().isValid())
    {
        // scale, frequency and name are printed on the rendered panel: only the value while it is touched
        if (hover || slider.isMouseButtonDown())
        {
            auto lab = getLocalBounds().toFloat().withTop (k.getBottom() - 2.0f);
            g.setColour (inkSoft);
            g.setFont (F.interMed (11.5f));
            g.drawText (String (slider.getValue(), 1), lab.withTrimmedTop (26.0f).withHeight (14.0f), Justification::centredTop, false);
        }
        return;
    }
    const auto c = k.getCentre();
    const float a0 = MathConstants<float>::pi * 1.25f, a1 = MathConstants<float>::pi * 2.75f;
    const float rTick = knobDiameter * 0.5f + 5.0f;

    if (eq)
    {
        // printed boost / cut scale, as round the MIDRANGE knob of the original
        g.setColour (ink);
        for (int i = 0; i <= 10; ++i)
        {
            const float a = a0 + (a1 - a0) * (float) i / 10.0f;
            const float len = (i == 0 || i == 5 || i == 10) ? 7.0f : 4.0f;
            g.drawLine (Line<float> (c.getPointOnCircumference (rTick, a), c.getPointOnCircumference (rTick + len, a)), i == 5 ? 2.0f : 1.3f);
        }
        g.setFont (F.interBold (12.0f));
        auto put = [&] (const String& s, float a, float dr)
        {
            auto p = c.getPointOnCircumference (rTick + dr, a);
            g.drawText (s, Rectangle<float> (30, 14).withCentre (p), Justification::centred, false);
        };
        put ("0", (a0 + a1) * 0.5f, 15.0f);
        put (String::fromUTF8 ("\xe2\x88\x92"), a0, 17.0f);
        put ("+", a1, 17.0f);
        if (freq.isNotEmpty())
        {
            g.setFont (F.interBold (11.5f).withExtraKerningFactor (0.06f));
            g.drawText (freq, Rectangle<float> ((float) getWidth(), 14.0f).withY (-2.0f), Justification::centred, false);
        }
    }
    else
    {
        // the little white index dot printed at zero
        g.setColour (ink);
        g.fillEllipse (Rectangle<float> (4.5f, 4.5f).withCentre (c.getPointOnCircumference (rTick + 2.0f, a0)));
    }

    auto lab = getLocalBounds().toFloat().withTop (k.getBottom() - 2.0f);
    g.setColour (ink);
    g.setFont (F.anton (21.0f).withHorizontalScale (0.92f).withExtraKerningFactor (0.03f));
    g.drawText (label, lab.withHeight (26.0f), Justification::centredTop, false);
    if (hover || slider.isMouseButtonDown())
    {
        g.setColour (inkSoft);
        g.setFont (F.interMed (11.5f));
        g.drawText (String (slider.getValue(), 1), lab.withTrimmedTop (26.0f).withHeight (14.0f), Justification::centredTop, false);
    }
}

const Image& B115Knob::Lnf::strip()
{
    static const Image img = feather (loadRes ("knob_strip_jpg"), 240, 92.0f, 99.0f);
    return img;
}

void B115Knob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (12.0f);
    const auto c = area.getCentre();
    if (const auto& st = strip(); st.isValid())
    {
        constexpr int kFrames = 96, kF = 240;
        const int i = jlimit (0, kFrames - 1, roundToInt (pos * (float) (kFrames - 1)));
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (st.getClippedImage ({ 0, i * kF, kF, kF }), Rectangle<float> (120.0f, 120.0f).withCentre (c));
        return;
    }
    const float R = area.getWidth() * 0.5f;
    const float ang = a0 + pos * (a1 - a0);

    // shadow on the panel
    g.setColour (Colours::black.withAlpha (0.28f)); g.fillEllipse (area.translated (3.0f, 6.0f));
    g.setColour (Colours::black.withAlpha (0.22f)); g.fillEllipse (area.expanded (1.0f).translated (1.5f, 3.0f));

    // knurled skirt
    Path skirt;
    const int teeth = 60;
    for (int i = 0; i < teeth * 2; ++i)
    {
        const float a = (float) i * MathConstants<float>::pi / (float) teeth + ang;
        const float rr = R * (i % 2 == 0 ? 1.0f : 0.955f);
        const Point<float> pt (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
        if (i == 0) skirt.startNewSubPath (pt); else skirt.lineTo (pt);
    }
    skirt.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xff4a4b4e), c.x - R, c.y - R, Colour (0xff050506), c.x + R * 0.7f, c.y + R, false));
    g.fillPath (skirt);
    g.setColour (Colours::black); g.strokePath (skirt, PathStrokeType (0.8f));

    // chrome ring
    const float rRing = R * 0.80f;
    auto ring = Rectangle<float> (rRing * 2.0f, rRing * 2.0f).withCentre (c);
    ColourGradient rg (Colour (0xfffdfdfd), c.x - rRing, c.y - rRing, Colour (0xff5e6369), c.x + rRing, c.y + rRing, false);
    rg.addColour (0.3, Colour (0xffcfd3d7));
    rg.addColour (0.55, Colour (0xff8b9096));
    rg.addColour (0.8, Colour (0xffe9ecee));
    g.setGradientFill (rg); g.fillEllipse (ring);
    g.setColour (Colour (0xff3d4045)); g.drawEllipse (ring, 0.8f);

    // black cap with machined concentric rings
    const float rCap = rRing * 0.86f;
    auto cap = Rectangle<float> (rCap * 2.0f, rCap * 2.0f).withCentre (c);
    g.setGradientFill (ColourGradient (Colour (0xff2b2c2f), c.x - rCap, c.y - rCap, Colour (0xff0a0a0b), c.x + rCap, c.y + rCap, false));
    g.fillEllipse (cap);
    for (float rr = rCap * 0.12f; rr < rCap * 0.97f; rr += 2.2f)
    {
        g.setColour (Colours::white.withAlpha (0.045f + 0.03f * std::sin (rr * 0.9f)));
        g.drawEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), 0.7f);
    }
    // light sweeping across the rings
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.20f), c.x - rCap * 0.5f, c.y - rCap * 0.6f,
                                       Colours::transparentWhite, c.x + rCap * 0.1f, c.y + rCap * 0.1f, true));
    g.fillEllipse (cap);

    // white index dot near the edge of the cap
    const auto d = c.getPointOnCircumference (rCap * 0.72f, ang);
    g.setColour (Colour (0xfff2f0ea));
    g.fillEllipse (Rectangle<float> (R * 0.16f, R * 0.16f).withCentre (d));
}

// ============================================================ editor
namespace
{
    const char* kKnobLabels[B115Processor::kNumKnobs] { "GAIN", "BASS", "LOW MID", "HIGH MID", "TREBLE", "VOLUME" };
    const char* kFreqs[B115Processor::kNumKnobs] { "", "60 HZ", "400 HZ", "1.5 KHZ", "10 KHZ", "" };
    const char* kKnobTips[B115Processor::kNumKnobs] {
        "Gain: 1M log pot between the input valve and the driver valve",
        "Bass: four-band active EQ, about +4 / -13 dB around 60 Hz",
        "Low Mid: about +4 / -11 dB around 400 Hz",
        "High Mid: about +5 / -11 dB around 1.5 kHz",
        "Treble: about +6 / -17 dB shelf from 3 kHz up",
        "Volume: 500k log pot into the output valve (turn it up to make that valve growl)" };
}

B115Editor::B115Editor (B115Processor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      cThr (p.apvts, "compthr", "THRESHOLD"), cRatio (p.apvts, "compratio", "RATIO"), cAtt (p.apvts, "compatt", "ATTACK"),
      cRel (p.apvts, "comprel", "RELEASE"), cKnee (p.apvts, "compknee", "KNEE"), cHpf (p.apvts, "comphpf", "SC HPF"),
      cMakeup (p.apvts, "compmakeup", "MAKEUP"), cMix (p.apvts, "compmix", "MIX"),
      compAtt (p.apvts, "compon", compToggle), autoRelAtt (p.apvts, "compautorel", autoRelToggle), autoMkAtt (p.apvts, "compautomk", autoMkToggle),
      cabAtt (p.apvts, "cabon", cabToggle),
      compDetect (p.apvts, "compdetect", { "PEAK", "RMS" }),
      cabType (p.apvts, "cabtype", { "1x15", "4x10", "8x10", "IR" }),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    panelImg = loadRes ("panel_jpg");
    rockLoOn = feather (loadRes ("rocker_lo_on_jpg"), 84, -1.0f, 10.0f);
    rockHiOn = feather (loadRes ("rocker_hi_on_jpg"), 84, -1.0f, 10.0f);
    jewelOff = feather (loadRes ("jewel_off_jpg"), 112, 40.0f, 54.0f);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality (oversampled circuit) while playing. Exports always render in HQ. Off = about half the CPU.");
    compToggle.setButtonText ("COMP");
    compToggle.setTooltip ("Compressor at the very start of the chain, before the input valve");
    autoRelToggle.setButtonText ("AUTO REL");
    autoRelToggle.setTooltip ("Program-dependent release: fast after short peaks, slower after long loud passages");
    autoMkToggle.setButtonText ("AUTO GAIN");
    autoMkToggle.setTooltip ("Adds makeup gain from the threshold and ratio, on top of MAKEUP");
    // detector: PEAK catches every pluck, RMS follows the average level (smoother)
    cHpf.slider.setTooltip ("Side-chain high-pass: the compressor stops reacting to the lowest notes");
    cabToggle.setButtonText ("CAB");
    cabToggle.setTooltip ("On: a bass cab voicing (1x15 like the combo, 4x10, 8x10) or your IR. Off: the dry line out.");

    for (int i = 0; i < B115Processor::kNumKnobs; ++i)
    {
        const bool eq = i >= 1 && i <= 4;
        knobs[i] = std::make_unique<B115Knob> (p.apvts, B115Processor::kKnobIds[i], kKnobLabels[i], eq);
        knobs[i]->freq = kFreqs[i];
        knobs[i]->slider.setTooltip (kKnobTips[i]);
        addAndMakeVisible (*knobs[i]);
    }

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &cThr, &cRatio, &cAtt, &cRel, &cKnee, &cHpf, &cMakeup, &cMix, &compToggle, &autoRelToggle, &autoMkToggle, &compDetect,
             &cabToggle, &cabType, &irButton })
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
    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit about -6 dBFS");
    autoBtn.onClick = [this] { proc.startAutoInput(); };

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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) B115Processor::cabIR));
                repaint();
            });
    };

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

B115Editor::~B115Editor() { setLookAndFeel (nullptr); }

void B115Editor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (1320, open ? kBaseH + kDrawerH : kBaseH);
}

void B115Editor::setParam (const char* id, float v)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (v));
        prm->endChangeGesture();
    }
    repaint();
}

void B115Editor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2)); repaint (grRect.expanded (2));
    float autoDb;
    if (proc.takeAutoResult (autoDb)) setParam ("input", autoDb);
    const bool listening = proc.isAutoInputRunning();
    if (autoBtn.getButtonText() != (listening ? "LISTEN" : "AUTO")) autoBtn.setButtonText (listening ? "LISTEN" : "AUTO");
    autoBtn.getProperties().set ("active", listening);
    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram()) presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    auto dim = [] (bool on, std::initializer_list<Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.45f); };
    dim (gateToggle.getToggleState(), { &thrKnob });
    dim (compToggle.getToggleState(), { &cThr, &cRatio, &cAtt, &cRel, &cKnee, &cHpf, &cMakeup, &cMix, &autoRelToggle, &autoMkToggle, &compDetect });
    compLv = jmax (proc.compGR.load(), compLv * 0.85f);
    repaint (compGrRect.expanded (2));
    dim (cabToggle.getToggleState(), { &cabType, &irButton });
    const bool byp = isOn ("bypass");
    if (panelImg.isNull()) for (auto& k : knobs) k->setAlpha (byp ? 0.6f : 1.0f);
    static bool lastLo = false, lastHi = false, lastByp = false;
    if (isOn ("ultralo") != lastLo || isOn ("ultrahi") != lastHi || byp != lastByp)
    {
        lastLo = isOn ("ultralo"); lastHi = isOn ("ultrahi"); lastByp = byp;
        repaint (stage);
    }
}

void B115Editor::mouseDown (const MouseEvent& e)
{
    if (rockerLo.expanded (6.0f).contains (e.position))      setParam ("ultralo", isOn ("ultralo") ? 0.0f : 1.0f);
    else if (rockerHi.expanded (6.0f).contains (e.position)) setParam ("ultrahi", isOn ("ultrahi") ? 0.0f : 1.0f);
    else if (jewel.expanded (12.0f).contains (e.position))   setParam ("bypass", isOn ("bypass") ? 0.0f : 1.0f);
}

void B115Editor::paintRocker (Graphics& g, Rectangle<float> r, bool on, const String& label)
{
    auto& F = ui::Fonts::get();
    // label silkscreened above the switch
    g.setColour (ink);
    drawTracked (g, label, r.withY (r.getY() - 22.0f).withHeight (14.0f).expanded (30.0f, 0.0f), F.interBold (10.5f), 0.12f, Justification::centred);
    // bezel
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (r.expanded (3.0f).translated (0, 1.5f), 3.0f);
    g.setColour (Colour (0xff0b0b0c)); g.fillRoundedRectangle (r.expanded (2.5f), 3.0f);
    // the ivory paddle: the pressed half sits lower and darker
    auto top = r.withHeight (r.getHeight() * 0.5f), bot = r.withTrimmedTop (r.getHeight() * 0.5f);
    const Colour ivory (0xfff0ece0), shade (0xffb9b3a3);
    g.setGradientFill (ColourGradient (on ? ivory : shade, 0, top.getY(), on ? ivory.darker (0.08f) : shade.darker (0.15f), 0, top.getBottom(), false));
    g.fillRoundedRectangle (top, 2.0f);
    g.setGradientFill (ColourGradient (on ? shade.darker (0.15f) : ivory.darker (0.05f), 0, bot.getY(), on ? shade : ivory, 0, bot.getBottom(), false));
    g.fillRoundedRectangle (bot, 2.0f);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawHorizontalLine ((int) top.getBottom(), r.getX() + 1.0f, r.getRight() - 1.0f);
    g.setColour (Colours::white.withAlpha (0.7f));
    g.drawHorizontalLine ((int) (on ? top.getY() + 1.0f : bot.getBottom() - 2.0f), r.getX() + 2.0f, r.getRight() - 2.0f);
    // ON / OFF marks either side
    g.setColour (ink);
    g.setFont (F.interBold (9.5f));
    g.drawText ("ON", Rectangle<float> (24, 12).withCentre ({ r.getRight() + 18.0f, top.getCentreY() }), Justification::centred, false);
    g.drawText ("OFF", Rectangle<float> (24, 12).withCentre ({ r.getRight() + 18.0f, bot.getCentreY() }), Justification::centred, false);
}

void B115Editor::paintFront (Graphics& g)
{
    auto& F = ui::Fonts::get();

    if (panelImg.isValid())
    {
        // rendered in Blender at 2x for the 1320 px editor: the panel strip (0, 82, 1320, 290), then the switched parts
        g.setImageResamplingQuality (Graphics::highResamplingQuality);
        g.setOpacity (1.0f);
        g.drawImage (panelImg, Rectangle<float> (0.0f, 82.0f, 1320.0f, 290.0f));
        if (isOn ("ultralo")) g.drawImage (rockLoOn, Rectangle<float> (48.0f, 42.0f).withCentre (rockerLo.getCentre()));
        if (isOn ("ultrahi")) g.drawImage (rockHiOn, Rectangle<float> (48.0f, 42.0f).withCentre (rockerHi.getCentre()));
        if (isOn ("bypass")) g.drawImage (jewelOff, Rectangle<float> (56.0f, 56.0f).withCentre (jewel.getCentre()));
        g.drawImageAt (grille, grilleBand.getX(), grilleBand.getY());
        return;
    }

    // the aluminium control strip, framed by its chrome trim
    auto pf = panel.toFloat();
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRect (pf.expanded (0, 4.0f));
    g.drawImageAt (brushed, panel.getX(), panel.getY());
    g.setGradientFill (ColourGradient (Colour (0xfff6f7f8), 0, pf.getY(), Colour (0xff8a8f95), 0, pf.getY() + 6.0f, false));
    g.fillRect (pf.withHeight (5.0f));
    g.setGradientFill (ColourGradient (Colour (0xffd6d9dc), 0, pf.getBottom() - 8.0f, Colour (0xff6c7177), 0, pf.getBottom(), false));
    g.fillRect (pf.withTop (pf.getBottom() - 8.0f));
    g.setColour (Colour (0xff4b4f54)); g.drawHorizontalLine ((int) pf.getBottom() - 9, pf.getX(), pf.getRight());

    // input box with its jack
    outlineBox (g, jackBox.toFloat(), 10.0f);
    {
        auto jb = jackBox.toFloat();
        const Point<float> jc (jb.getCentreX(), jb.getCentreY() - 6.0f);
        drawJack (g, Rectangle<float> (34, 34).withCentre (jc));
        g.setColour (ink);
        g.setFont (F.interBold (11.0f));
        g.drawText ("INPUT", Rectangle<float> (80, 14).withCentre (jc.translated (0, 36.0f)), Justification::centred, false);
    }

    // the two ULTRA rockers in their own box, between the input and the channel (where they act)
    outlineBox (g, ultraBox.toFloat(), 10.0f);
    paintRocker (g, rockerLo, isOn ("ultralo"), "ULTRA LO");
    paintRocker (g, rockerHi, isOn ("ultrahi"), "ULTRA HI");

    // channel box: GAIN, the EQUALIZATION bracket, VOLUME
    outlineBox (g, mainBox.toFloat());
    {
        auto eb = eqBox.toFloat();
        g.setColour (ink);
        // the bracket over the four EQ knobs with its title set into the line
        const float yb = eb.getY();
        const String title = "EQUALIZATION";
        auto f = F.interBold (12.0f).withExtraKerningFactor (0.12f);
        const float tw = GlyphArrangement::getStringWidth (f, title) + 20.0f;
        const float cx = eb.getCentreX();
        g.drawLine (eb.getX() + 10.0f, yb, cx - tw * 0.5f, yb, 2.6f);
        g.drawLine (cx + tw * 0.5f, yb, eb.getRight() - 10.0f, yb, 2.6f);
        g.drawLine (eb.getX() + 10.0f, yb - 1.3f, eb.getX() + 10.0f, yb + 18.0f, 2.6f);
        g.drawLine (eb.getRight() - 10.0f, yb - 1.3f, eb.getRight() - 10.0f, yb + 18.0f, 2.6f);
        g.fillRect (Rectangle<float> (7.0f, 7.0f).withCentre ({ cx - tw * 0.5f + 4.0f, yb }));
        g.fillRect (Rectangle<float> (7.0f, 7.0f).withCentre ({ cx + tw * 0.5f - 4.0f, yb }));
        drawTracked (g, title, Rectangle<float> (tw, 16.0f).withCentre ({ cx, yb }), F.interBold (12.0f), 0.12f, Justification::centred);
        g.setFont (F.interMed (10.0f));
        g.drawText ("dB", Rectangle<float> (40, 12).withCentre ({ cx, eb.getBottom() - 4.0f }), Justification::centred, false);
    }

    // right: the name in outlined block letters (as CHANNEL ONE is printed) and the pilot jewel
    {
        auto nb = nameBox.toFloat();
        outlineBox (g, nb, 10.0f);
        auto inner = nb.reduced (14.0f, 12.0f);
        auto title = inner.removeFromTop (inner.getHeight() * 0.48f);
        auto f = F.anton (60.0f).withHorizontalScale (0.82f).withExtraKerningFactor (0.04f);
        GlyphArrangement ga; ga.addLineOfText (f, B115Processor::kName, 0, 0);
        Path word; ga.createPath (word);
        auto bb = word.getBounds();
        const float fit = jmin (title.getWidth() / (bb.getWidth() + 4.0f), title.getHeight() / (bb.getHeight() + 4.0f));
        word.applyTransform (AffineTransform::scale (fit).translated (title.getCentreX() - bb.getCentreX() * fit, title.getCentreY() - bb.getCentreY() * fit));
        g.setColour (Colour (0xfff4f5f6).withAlpha (0.5f)); g.fillPath (word);
        g.setColour (ink); g.strokePath (word, PathStrokeType (1.7f));
        inner.removeFromTop (4.0f);
        drawTracked (g, "ALL-TUBE BASS PREAMP", inner.removeFromTop (16.0f), F.interBold (11.0f), 0.18f, Justification::centred);

        // pilot jewel: lit = on, click = bypass (the ON / BYPASS footswitch)
        const bool lit = ! isOn ("bypass");
        auto j = jewel;
        g.setColour (ink);
        g.setFont (F.interBold (10.0f));
        g.drawText (lit ? "ON" : "BYPASS", Rectangle<float> (70, 12).withCentre ({ j.getCentreX(), j.getBottom() + 16.0f }), Justification::centred, false);
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (j.expanded (6.0f).translated (1.0f, 2.0f));
        g.setGradientFill (ColourGradient (Colour (0xfff2f3f4), j.getX() - 6, j.getY() - 6, Colour (0xff5d6268), j.getRight() + 6, j.getBottom() + 6, false));
        g.fillEllipse (j.expanded (6.0f));
        if (lit)
        {
            g.setColour (Colour (0xffff3b22).withAlpha (0.28f)); g.fillEllipse (j.expanded (12.0f));
            g.setGradientFill (ColourGradient (Colour (0xffffc2b0), j.getX() + 4, j.getY() + 4, Colour (0xffb01405), j.getRight(), j.getBottom(), true));
        }
        else
            g.setGradientFill (ColourGradient (Colour (0xff7a3028), j.getX() + 4, j.getY() + 4, Colour (0xff2e0a06), j.getRight(), j.getBottom(), true));
        g.fillEllipse (j);
        // faceted jewel
        g.setColour (Colours::black.withAlpha (0.18f));
        for (int i = 0; i < 6; ++i)
        {
            const float a = (float) i * MathConstants<float>::pi / 3.0f;
            g.drawLine (Line<float> (j.getCentre(), j.getCentre().getPointOnCircumference (j.getWidth() * 0.5f, a)), 0.8f);
        }
        g.setColour (Colours::white.withAlpha (0.65f)); g.fillEllipse (Rectangle<float> (5.0f, 3.5f).withCentre ({ j.getX() + 6.0f, j.getY() + 5.5f }));
    }

    // grille cloth below the panel
    g.drawImageAt (grille, grilleBand.getX(), grilleBand.getY());
}

void B115Editor::paint (Graphics& g)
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

    paintFront (g);

    // control strip
    g.setColour (Colour (0xff111214)); g.fillRect (Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cCab, {}, true, false);
    paintCard (g, cComp, {}, true, false);
    {
        // gain-reduction meter of the compressor
        g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (compGrRect.toFloat(), 1.5f);
        if (compLv > 0.05f && compToggle.getToggleState())
        {
            g.setColour (ui::led);
            const float w = (float) compGrRect.getWidth() * jlimit (0.0f, 1.0f, compLv / 20.0f);
            g.fillRoundedRectangle (compGrRect.toFloat().withX ((float) compGrRect.getRight() - w).withWidth (w), 1.5f);
        }
        g.setColour (ui::textFaint);
        g.setFont (F.interMed (10.0f));
        g.drawText ("GR " + String (compToggle.getToggleState() ? compLv : 0.0f, 1) + " dB", compGrRect.withY (compGrRect.getY() - 16).withHeight (14),
                    Justification::centredRight, false);
    }
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void B115Editor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (332);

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

    // ---- the combo front: aluminium panel, grille
    auto s = stage;
    panel = s.removeFromTop (282);
    grilleBand = s;
    brushed = makeBrushed (panel.getWidth(), panel.getHeight());
    grille = makeGrille (grilleBand.getWidth(), grilleBand.getHeight());

    auto pp = panel.reduced (22, 18).withTrimmedBottom (8);
    jackBox = pp.removeFromLeft (96).reduced (0, 30);
    pp.removeFromLeft (14);
    ultraBox = pp.removeFromLeft (104);
    pp.removeFromLeft (14);
    nameBox = pp.removeFromRight (224).reduced (0, 16);
    pp.removeFromRight (18);
    mainBox = pp;

    auto mb = mainBox.reduced (10, 8).withTrimmedTop (22);
    const int slot = mb.getWidth() / 6;
    const int kd = jmin (92, slot - 40);
    knobs[0]->knobDiameter = kd;
    knobs[0]->setBounds (mb.removeFromLeft (slot).withTrimmedTop (14));
    knobs[5]->knobDiameter = kd;
    knobs[5]->setBounds (mb.removeFromRight (slot).withTrimmedTop (14));
    eqBox = mb.withTrimmedTop (2).withTrimmedBottom (2);
    auto eb = eqBox.withTrimmedTop (8);
    const int es = eb.getWidth() / 4;
    for (int i = 1; i <= 4; ++i)
    {
        knobs[i]->knobDiameter = kd;
        knobs[i]->setBounds (eb.removeFromLeft (es).withTrimmedTop (2));
    }

    {
        const float cx = (float) ultraBox.getCentreX() - 8.0f, h = (float) ultraBox.getHeight();
        rockerLo = Rectangle<float> (32.0f, 28.0f).withCentre ({ cx, (float) ultraBox.getY() + h * 0.32f + 6.0f });
        rockerHi = Rectangle<float> (32.0f, 28.0f).withCentre ({ cx, (float) ultraBox.getY() + h * 0.74f + 6.0f });
    }
    jewel = Rectangle<float> (22.0f, 22.0f).withCentre ({ (float) nameBox.getCentreX(), (float) nameBox.getBottom() - 46.0f });

    // ---- control strip: COMPRESSOR (first in the chain), CAB
    auto st = Rectangle<int> (0, stage.getBottom(), getWidth(), kBaseH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (st.removeFromRight (40));
    st.removeFromRight (10);
    drawer = getLocalBounds().withTop (kBaseH);
    advPanel.setBounds (drawer);
    cCab = st.removeFromRight (350); st.removeFromRight (10);
    cComp = st;
    {
        auto in = cComp.reduced (14, 10);
        auto head = in.removeFromTop (26);
        compToggle.setBounds (head.removeFromLeft (96));
        head.removeFromLeft (16);
        compDetect.setBounds (head.removeFromLeft (130));
        head.removeFromLeft (16);
        autoRelToggle.setBounds (head.removeFromLeft (118));
        head.removeFromLeft (8);
        autoMkToggle.setBounds (head.removeFromLeft (124));
        compGrRect = head.removeFromRight (150).withSizeKeepingCentre (150, 4).translated (0, 6);
        in.removeFromTop (6);
        layoutRow (in, { &cThr, &cRatio, &cAtt, &cRel, &cKnee, &cHpf, &cMakeup, &cMix }, 70, jmin (100, in.getHeight()));
    }
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    cb.removeFromTop (10);
    cabType.setBounds (cb.removeFromTop (30));
    cb.removeFromTop (14);
    auto row = cb.removeFromTop (28);
    irButton.setBounds (row.removeFromLeft (84));
    irNameRect = row.withTrimmedLeft (10);
}
