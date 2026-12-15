#include "MahaffayEditor.h"
#if __has_include("MahaffayImg.h")
 #include "MahaffayImg.h"
 #define MH_HAS_IMG 1
#else
 #define MH_HAS_IMG 0
#endif

using namespace juce;

namespace
{
    const Colour ink       (0xff17120c);   // black silkscreen on the gold plate
    const Colour gold      (0xffc9a24a);
    const Colour goldDark  (0xff8a6a26);
    const Colour pine      (0xffc89a5e);

    Image makeWood (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.setGradientFill (ColourGradient (pine.brighter (0.08f), 0, 0, pine.darker (0.25f), 0, (float) h, false));
        g.fillAll();
        Random rng (11);
        // long grain lines with a slow wobble, a few knots
        for (int i = 0; i < h / 3; ++i)
        {
            const float y0 = rng.nextFloat() * (float) h, amp = 1.0f + rng.nextFloat() * 4.0f, ph = rng.nextFloat() * 6.28f;
            Path p; p.startNewSubPath (0.0f, y0);
            for (int x = 8; x <= w; x += 8) p.lineTo ((float) x, y0 + amp * std::sin ((float) x * 0.004f + ph) + 1.5f * std::sin ((float) x * 0.021f + ph * 2.0f));
            g.setColour (Colour (0xff6b4520).withAlpha (0.05f + 0.10f * rng.nextFloat()));
            g.strokePath (p, PathStrokeType (0.6f + rng.nextFloat() * 1.4f));
        }
        for (int k = 0; k < 3; ++k)
        {
            const float cx = rng.nextFloat() * (float) w, cy = rng.nextFloat() * (float) h;
            for (int r = 0; r < 6; ++r)
            {
                g.setColour (Colour (0xff5a3616).withAlpha (0.10f + 0.04f * (float) r));
                g.drawEllipse (Rectangle<float> (22.0f - 3.0f * (float) r, 9.0f - 1.2f * (float) r).withCentre ({ cx, cy }), 1.0f);
            }
        }
        // satin varnish sheen
        g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), 0, 0, Colours::transparentWhite, 0, (float) h * 0.6f, false));
        g.fillAll();
        return img;
    }

    // large British check: wide dark and light bands in both directions, woven texture on top
    Image makeCloth (int w, int h)
    {
        Image img (Image::RGB, jmax (1, w), jmax (1, h), false);
        Graphics g (img);
        g.fillAll (Colour (0xff2a2620));
        const float cell = 26.0f;
        for (float y = 0; y < (float) h; y += cell)
            for (float x = 0; x < (float) w; x += cell)
            {
                const int i = (int) (x / cell), j = (int) (y / cell);
                const bool lx = (i % 2) == 0, ly = (j % 2) == 0;
                const Colour c = lx && ly ? Colour (0xffcdbf98) : (lx || ly) ? Colour (0xff7d7258) : Colour (0xff2c2820);
                g.setColour (c); g.fillRect (x, y, cell, cell);
            }
        for (int y = 0; y < h; y += 2) { g.setColour (Colours::black.withAlpha (0.16f)); g.drawHorizontalLine (y, 0.0f, (float) w); }
        for (int x = 0; x < w; x += 2) { g.setColour (Colours::black.withAlpha (0.10f)); g.drawVerticalLine (x, 0.0f, (float) h); }
        return img;
    }

    void dropText (Graphics& g, const String& s, Rectangle<float> r, Font f, float track, Justification j, Colour c)
    {
        g.setColour (Colours::white.withAlpha (0.25f)); drawTracked (g, s, r.translated (0, 1.0f), f, track, j);
        g.setColour (c); drawTracked (g, s, r, f, track, j);
    }
}

// ---------------------------------------------------------------------------------------------- MhKnob
void MhKnob::Lnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    if (film) return;
    const auto area = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const auto c = area.getCentre();
    const float R = jmin (area.getWidth(), area.getHeight()) * 0.5f;
    const float ang = a0 + pos * (a1 - a0);
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillEllipse (Rectangle<float> (R * 2.0f, R * 2.0f).withCentre (c).translated (3.0f, 6.0f));

    // fluted black skirt
    Path skirt;
    const int flutes = 24;
    for (int i = 0; i <= flutes * 8; ++i)
    {
        const float a = (float) i * MathConstants<float>::twoPi / (float) (flutes * 8) + ang;
        const float rr = R * (0.955f + 0.045f * std::cos ((float) i * MathConstants<float>::twoPi / 8.0f));
        const Point<float> pt (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
        if (i == 0) skirt.startNewSubPath (pt); else skirt.lineTo (pt);
    }
    skirt.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xff444547), c.x - R, c.y - R, Colour (0xff060607), c.x + R * 0.7f, c.y + R, false));
    g.fillPath (skirt);
    g.setColour (Colours::black); g.strokePath (skirt, PathStrokeType (0.8f));

    // brushed gold cap
    const float rc = R * 0.62f;
    auto cap = Rectangle<float> (rc * 2.0f, rc * 2.0f).withCentre (c);
    ColourGradient cg (Colour (0xfff3dc96), c.x - rc, c.y - rc, Colour (0xff7a5a1c), c.x + rc, c.y + rc, false);
    cg.addColour (0.45, Colour (0xffd2ad58));
    g.setGradientFill (cg); g.fillEllipse (cap);
    for (float rr = rc * 0.1f; rr < rc * 0.98f; rr += 1.8f)
    {
        g.setColour (Colours::white.withAlpha (0.05f + 0.04f * std::sin (rr * 1.3f)));
        g.drawEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c), 0.6f);
    }
    g.setColour (Colour (0xff4a3510)); g.drawEllipse (cap, 0.9f);
    // pointer: black line across the cap and the skirt
    g.setColour (Colour (0xff0d0b08));
    g.drawLine (Line<float> (c.getPointOnCircumference (rc * 0.15f, ang), c.getPointOnCircumference (R * 0.93f, ang)), big ? 3.2f : 2.6f);
}

MhKnob::MhKnob (AudioProcessorValueTreeState& s, const String& id, const String& l, bool b)
    : label (l), big (b), att (s, id, slider)
{
    lnf.big = b;
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
MhKnob::~MhKnob() { slider.setLookAndFeel (nullptr); }

void MhKnob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (24);
    r.removeFromBottom (18);
    const int d = jmin (r.getWidth() - 24, r.getHeight() - 6);
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void MhKnob::setFilmStrip (Image strip, int frames)
{
    film = std::move (strip); filmFrames = frames; lnf.film = film.isValid(); repaint();
}

void MhKnob::paint (Graphics& g)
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
        g.setColour (ink.withAlpha (0.7f));
        g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 16.0f), Justification::centred);
        return;
    }
    dropText (g, label, b.withHeight (22.0f), F.narrow (big ? 16.0f : 13.0f), 0.24f, Justification::centred, ink);
    g.setColour (ink.withAlpha (0.7f));
    g.drawText (String (slider.getValue(), 1), b.withTop (b.getBottom() - 16.0f), Justification::centred);
    auto sb = slider.getBounds().toFloat();
    const auto c = sb.getCentre();
    const float rr = sb.getWidth() * 0.5f + 5.0f;
    g.setFont (F.narrow (10.0f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = MathConstants<float>::pi * (1.25f + 1.5f * (float) i / 10.0f);
        g.setColour (ink.withAlpha (0.85f));
        g.fillEllipse (Rectangle<float> (2.6f, 2.6f).withCentre (c.getPointOnCircumference (rr, a)));
        if (big && i % 2 == 0)
            g.drawText (String (i), Rectangle<float> (16.0f, 12.0f).withCentre (c.getPointOnCircumference (rr + 10.0f, a)), Justification::centred);
    }
}

// ---------------------------------------------------------------------------------------------- MhSelector
MhSelector::MhSelector (AudioProcessorValueTreeState& s, const String& id, StringArray l, const String& t)
    : labels (std::move (l)), title (t),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}

Point<float> MhSelector::centre() const { auto b = getLocalBounds().toFloat(); return { b.getCentreX(), b.getY() + 22.0f + (b.getHeight() - 22.0f) * 0.58f }; }

void MhSelector::mouseDown (const MouseEvent& e)
{
    // click a legend to go there; click the knob to step round
    const auto c = centre();
    int target = (selected + 1) % 3;
    if (e.position.getDistanceFrom (c) > 26.0f)
    {
        const float a = std::atan2 (e.position.x - c.x, c.y - e.position.y);
        target = a < -0.35f ? 0 : a > 0.35f ? 2 : 1;
    }
    att.setValueAsCompleteGesture ((float) target);
}

void MhSelector::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    const auto c = centre();
    const float R = 22.0f;
    const float angs[3] { -0.9f, 0.0f, 0.9f };
    if (! printed)
    {
        dropText (g, title, b.withHeight (22.0f), F.narrow (13.0f), 0.24f, Justification::centred, ink);
        g.setFont (F.narrow (11.5f));
        for (int i = 0; i < 3; ++i)
        {
            const auto p = c.getPointOnCircumference (R + 22.0f, angs[i]);
            g.setColour (ink.withAlpha (i == selected ? 1.0f : 0.55f));
            g.drawText (labels[i], Rectangle<float> (50.0f, 14.0f).withCentre (p), Justification::centred);
            g.fillEllipse (Rectangle<float> (3.0f, 3.0f).withCentre (c.getPointOnCircumference (R + 8.0f, angs[i])));
        }
    }
    // chicken-head pointer knob
    const float a = angs[jlimit (0, 2, selected)];
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (Rectangle<float> (R * 1.5f, R * 1.5f).withCentre (c).translated (2.0f, 5.0f));
    Path head;
    head.addEllipse (Rectangle<float> (R * 1.25f, R * 1.25f).withCentre ({ 0, 0 }));
    Path beak; beak.startNewSubPath (-R * 0.36f, 0); beak.lineTo (0, -R * 1.05f); beak.lineTo (R * 0.36f, 0); beak.closeSubPath();
    head.addPath (beak);
    Path tail; tail.addRoundedRectangle (-R * 0.28f, 0.0f, R * 0.56f, R * 0.85f, R * 0.25f);
    head.addPath (tail);
    head.applyTransform (AffineTransform::rotation (a).translated (c));
    g.setGradientFill (ColourGradient (Colour (0xff3d3e41), c.x - R, c.y - R, Colour (0xff050506), c.x + R, c.y + R, false));
    g.fillPath (head);
    g.setColour (Colours::black); g.strokePath (head, PathStrokeType (1.0f));
    g.setColour (Colour (0xfff0ece0));
    g.drawLine (Line<float> (c.getPointOnCircumference (R * 0.25f, a), c.getPointOnCircumference (R * 0.92f, a)), 2.2f);
}

// ---------------------------------------------------------------------------------------------- MhFoot
MhFoot::MhFoot (AudioProcessorValueTreeState& s, const String& id, const String& t)
    : title (t), att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void MhFoot::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void MhFoot::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    if (! printed) dropText (g, title, b.removeFromTop (22.0f), F.narrow (13.0f), 0.24f, Justification::centred, ink);
    else b.removeFromTop (22.0f);
    // LED
    auto led = Rectangle<float> (10.0f, 10.0f).withCentre ({ b.getCentreX(), b.getY() + 10.0f });
    const Colour red (0xffff3b26);
    if (on) { g.setColour (red.withAlpha (0.35f)); g.fillEllipse (led.expanded (5.0f)); }
    g.setGradientFill (ColourGradient (on ? red.brighter (0.5f) : Colour (0xff5a1a12), led.getX() + 2, led.getY() + 2, on ? red.darker (0.4f) : Colour (0xff250805), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colours::black.withAlpha (0.8f)); g.drawEllipse (led, 1.0f);
    // chrome stomp: hex nut, then the plunger
    const auto c = Point<float> (b.getCentreX(), b.getY() + 46.0f);
    Path hex; for (int i = 0; i < 6; ++i) { const auto p = c.getPointOnCircumference (21.0f, MathConstants<float>::pi / 6.0f + (float) i * MathConstants<float>::pi / 3.0f); if (i == 0) hex.startNewSubPath (p); else hex.lineTo (p); }
    hex.closeSubPath();
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillPath (hex, AffineTransform::translation (2.0f, 4.0f));
    g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), c.x - 20, c.y - 20, Colour (0xff6a6e73), c.x + 20, c.y + 20, false));
    g.fillPath (hex);
    g.setColour (Colour (0xff3a3d41)); g.strokePath (hex, PathStrokeType (0.8f));
    const float pr = on ? 12.0f : 13.0f;
    auto pl = Rectangle<float> (pr * 2.0f, pr * 2.0f).withCentre (c.translated (0, on ? 1.0f : 0.0f));
    g.setGradientFill (ColourGradient (Colour (0xffffffff), pl.getX(), pl.getY(), Colour (0xff8d9196), pl.getRight(), pl.getBottom(), false));
    g.fillEllipse (pl);
    g.setColour (Colour (0xff4a4d52)); g.drawEllipse (pl, 1.0f);
}

// ---------------------------------------------------------------------------------------------- MhRocker
MhRocker::MhRocker (AudioProcessorValueTreeState& s, const String& id, StringArray l, const String& t)
    : labels (std::move (l)), title (t),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void MhRocker::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture ((float) (selected == 0 ? 1 : 0)); }
void MhRocker::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto b = getLocalBounds().toFloat();
    if (! printed) dropText (g, title, b.removeFromTop (22.0f), F.narrow (13.0f), 0.24f, Justification::centred, ink);
    else b.removeFromTop (22.0f);
    auto r = Rectangle<float> (28.0f, 40.0f).withCentre ({ b.getX() + 24.0f, b.getCentreY() });
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (r.expanded (4.0f).translated (0, 2.0f), 4.0f);
    g.setColour (Colour (0xff0b0b0c)); g.fillRoundedRectangle (r.expanded (3.5f), 4.0f);
    const bool first = selected == 0;
    auto top = r.withHeight (r.getHeight() * 0.5f), bot = r.withTrimmedTop (r.getHeight() * 0.5f);
    const Colour ivory (0xfff0ece0), shade (0xffb9b3a3);
    g.setGradientFill (ColourGradient (first ? ivory : shade, 0, top.getY(), first ? ivory.darker (0.08f) : shade.darker (0.15f), 0, top.getBottom(), false));
    g.fillRoundedRectangle (top, 2.0f);
    g.setGradientFill (ColourGradient (first ? shade.darker (0.15f) : ivory.darker (0.05f), 0, bot.getY(), first ? shade : ivory, 0, bot.getBottom(), false));
    g.fillRoundedRectangle (bot, 2.0f);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawHorizontalLine ((int) top.getBottom(), r.getX() + 1.0f, r.getRight() - 1.0f);
    if (printed) return;
    g.setFont (F.narrow (12.0f));
    auto legend = Rectangle<float> (r.getRight() + 9.0f, 0.0f, b.getRight() - r.getRight() - 9.0f, 16.0f);
    g.setColour (first ? ink : ink.withAlpha (0.5f));
    g.drawText (labels[0], legend.withCentre ({ legend.getCentreX(), top.getCentreY() }), Justification::centredLeft);
    g.setColour (! first ? ink : ink.withAlpha (0.5f));
    g.drawText (labels[1], legend.withCentre ({ legend.getCentreX(), bot.getCentreY() }), Justification::centredLeft);
}

// ---------------------------------------------------------------------------------------------- editor
namespace { constexpr int kW = 1320, kClosedH = 694, kOpenH = 694 + 438; }

MahaffayEditor::MahaffayEditor (MahaffayProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      gain (p.apvts, "gain", "GAIN", true), volume (p.apvts, "volume", "VOLUME", true), tone (p.apvts, "tone", "TONE", false), lid (p.apvts, "lid", "LID"),
      gainSw (p.apvts, "gainmode", { "BRITE", "FULL", "HI" }, "GAIN SWITCH"),
      foot (p.apvts, "foot", "FOOT"),
      outSel (p.apvts, "outsel", { "SPEAKER", "LINE" }, "OUTPUT"),
      boostKnob (p.apvts, "boost", "BOOST"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle),
      cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabmodel", { "ORIG 6.5\"", "2\"", "5\" PIG", "6\"", "8\"", "10\"", "12\"", "IR" }),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality while playing. At 44.1 / 48 kHz the circuit always runs 2x oversampled, so HQ only changes anything at 88.2 kHz and up. Exports always render in HQ.");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");
    cabToggle.setTooltip ("Speaker simulation after the amp. Off = the raw output (speaker secondary or LINE OUT) straight to the DAW");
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) MahaffayProcessor::cabIR));
                repaint();
            });
    };
    gain.slider.setTooltip ("Gain: the 100k pot between the two ECC83 stages and the ECC82");
    volume.slider.setTooltip ("Volume: how hard the ECC82 power stage is driven. Past half way the quarter-watt output stage and its transformer saturate and the supply sags");
    tone.slider.setTooltip ("Tone: LINE OUT only (10k + cap to ground on the line output). Higher = brighter");
    lid.slider.setTooltip ("Lid: something in front of the speaker. 0 = closed (muffled, boxy), 10 = open. Works on every cab, IR included");
    gainSw.setTooltip ("Gain switch: BRITE puts 22k from the GAIN wiper to ground, HI puts 8k2, FULL leaves it alone. FOOT must be on for it to act");
    foot.setTooltip ("Footswitch: connects the gain switch (on) or takes it out (off), like the amp's normally-open footswitch");
    outSel.setTooltip ("SPEAKER: the 8 ohm secondary of the output transformer. LINE: the hi-level line out from the power valve's plate, with TONE");
    boostKnob.slider.setTooltip ("Boost: a one-transistor silicon booster pedal in front of the amp, 0 = bypassed, up to +24 dB");
#if MH_HAS_IMG
    {
        int n = 0;
        if (auto* d = MahaffayImg::getNamedResource ("panel_jpg", n)) panelImg = ImageCache::getFromMemory (d, n);
    }
#endif

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &gain, &volume, &tone, &lid, &gainSw, &foot, &outSel, &boostKnob, &roomMix, &roomSize, &roomToggle,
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

MahaffayEditor::~MahaffayEditor() { setLookAndFeel (nullptr); }

void MahaffayEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH);
}

void MahaffayEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void MahaffayEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    driveLv = jmax (proc.drive.load(), driveLv * 0.8f);
    vA = proc.supply.load();
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    repaint (ledRect.expanded (60, 14));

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
    const bool cabOn = cabToggle.getToggleState();
    for (auto* c : { (Component*) &cabType, (Component*) &irButton, (Component*) &lid }) c->setAlpha (cabOn ? 1.0f : 0.45f);
    const bool line = proc.apvts.getRawParameterValue ("outsel")->load() > 0.5f;
    tone.setAlpha (line ? 1.0f : 0.55f);
    gainSw.setAlpha (proc.apvts.getRawParameterValue ("foot")->load() > 0.5f ? 1.0f : 0.55f);
    boostKnob.setAlpha (proc.apvts.getRawParameterValue ("boost")->load() > 0.05f ? 1.0f : 0.6f);
}

void MahaffayEditor::paintAmp (Graphics& g)
{
    auto& F = ui::Fonts::get();
    if (panelImg.isValid())
    {
        g.setOpacity (1.0f);
        g.drawImage (panelImg, stage.toFloat());
        paintBrand (g, brandRect.toFloat(), "M4H4FF4Y", 40.0f);
        paintPilot (g);
        return;
    }
    auto bx = box.toFloat();
    // the pine box: shadow, wood, finger joints at the corners, a dark gap round the baffle
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (bx.translated (0, 10).expanded (3), 8.0f);
    {
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (bx, 6.0f);
        g.reduceClipRegion (clip);
        g.drawImageAt (wood, box.getX(), box.getY());
    }
    for (int side = 0; side < 2; ++side)
    {
        const float x = side == 0 ? bx.getX() : bx.getRight() - 22.0f;
        for (float y = bx.getY(); y < bx.getBottom(); y += 28.0f)
        {
            g.setColour (Colour (0xff6b4520).withAlpha (0.45f));
            g.drawHorizontalLine ((int) y, x, x + 22.0f);
            if (((int) ((y - bx.getY()) / 28.0f)) % 2 == 0)
            {
                g.setColour (Colours::black.withAlpha (0.06f)); g.fillRect (x, y, 22.0f, 28.0f);   // end grain
            }
        }
        g.setColour (Colour (0xff6b4520).withAlpha (0.5f));
        g.drawVerticalLine ((int) (side == 0 ? x + 22.0f : x), bx.getY(), bx.getBottom());
    }
    g.setColour (Colour (0xff3b2610).withAlpha (0.7f)); g.drawRoundedRectangle (bx, 6.0f, 1.5f);

    // gold control plate
    auto pf = plate.toFloat();
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (pf.translated (0, 3).expanded (2));
    ColourGradient pg (Colour (0xffe5c777), pf.getX(), pf.getY(), goldDark, pf.getX(), pf.getBottom(), false);
    pg.addColour (0.35, gold.brighter (0.1f));
    pg.addColour (0.7, gold.darker (0.1f));
    g.setGradientFill (pg); g.fillRect (pf);
    for (float y = pf.getY() + 1.0f; y < pf.getBottom(); y += 1.5f)   // brushed lines
    {
        g.setColour ((((int) y) % 3 == 0 ? Colours::white : Colours::black).withAlpha (0.035f));
        g.drawHorizontalLine ((int) y, pf.getX(), pf.getRight());
    }
    g.setColour (ink.withAlpha (0.65f)); g.drawRect (pf.reduced (7.0f), 1.0f);
    for (auto corner : { pf.getTopLeft() + Point<float> (14, 14), pf.getTopRight() + Point<float> (-14, 14),
                         pf.getBottomLeft() + Point<float> (14, -14), pf.getBottomRight() + Point<float> (-14, -14) })
    {
        auto sc = Rectangle<float> (8.0f, 8.0f).withCentre (corner);
        g.setGradientFill (ColourGradient (Colour (0xfff2e2b0), sc.getX(), sc.getY(), Colour (0xff6e5520), sc.getRight(), sc.getBottom(), false));
        g.fillEllipse (sc);
        g.setColour (Colours::black.withAlpha (0.55f)); g.drawLine (sc.getX() + 1.5f, sc.getY() + 1.5f, sc.getRight() - 1.5f, sc.getBottom() - 1.5f, 1.1f);
    }
    // input jack
    {
        auto j = jackRect.toFloat();
        dropText (g, "INPUT", j.withHeight (22.0f), F.narrow (13.0f), 0.24f, Justification::centred, ink);
        const auto c = Point<float> (j.getCentreX(), j.getY() + 58.0f);
        g.setColour (Colours::black.withAlpha (0.4f)); g.fillEllipse (Rectangle<float> (40, 40).withCentre (c).translated (1, 3));
        g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), c.x - 18, c.y - 18, Colour (0xff6a6e73), c.x + 18, c.y + 18, false));
        g.fillEllipse (Rectangle<float> (36, 36).withCentre (c));
        g.setColour (Colour (0xff111111)); g.fillEllipse (Rectangle<float> (16, 16).withCentre (c));
    }

    // the grille: large check cloth, piping round it, the logo on it
    auto gr = grille.toFloat();
    g.setColour (Colour (0xff1a120a)); g.fillRect (gr.expanded (5.0f));
    g.drawImageAt (cloth, grille.getX(), grille.getY());
    g.setGradientFill (ColourGradient (Colours::transparentBlack, gr.getCentreX(), gr.getCentreY(), Colours::black.withAlpha (0.35f), gr.getX(), gr.getY(), true));
    g.fillRect (gr);
    g.setColour (Colour (0xffe9dcc0).withAlpha (0.8f)); g.drawRect (gr.expanded (2.0f), 1.5f);
    {
        auto lb = brandRect.toFloat().expanded (16.0f, 8.0f);
        g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (lb.translated (2, 4), 5.0f);
        g.setColour (Colour (0xff121212)); g.fillRoundedRectangle (lb, 5.0f);
        g.setColour (gold.withAlpha (0.7f)); g.drawRoundedRectangle (lb.reduced (3.0f), 3.0f, 1.2f);
    }
    paintBrand (g, brandRect.toFloat(), "M4H4FF4Y", 40.0f);
    g.setColour (gold.brighter (0.2f));
    drawTracked (g, "QUARTER WATT  .  ECC83 / ECC82", brandRect.toFloat().translated (0, 34.0f).withHeight (14.0f), F.narrow (11.0f), 0.3f, Justification::centred);

    paintPilot (g);
}

void MahaffayEditor::paintPilot (Graphics& g)
{
    auto& F = ui::Fonts::get();
    auto led = ledRect.toFloat();
    // the red jewel glows with the supply and flares when the output stage clips
    const float lv = jlimit (0.0f, 1.0f, 0.55f + 0.45f * jlimit (0.0f, 1.0f, (vA - 110.0f) / 25.0f) + 0.3f * jlimit (0.0f, 1.0f, (driveLv - 0.6f) * 3.0f));
    const Colour c (0xffff3320);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (led.expanded (7.0f).translated (1, 3));
    g.setGradientFill (ColourGradient (Colour (0xfff4f5f6), led.getX() - 6, led.getY() - 6, Colour (0xff5d6166), led.getRight() + 6, led.getBottom() + 6, false));
    g.fillEllipse (led.expanded (6.0f));
    g.setColour (c.withAlpha (0.35f * lv)); g.fillEllipse (led.expanded (10.0f * lv));
    g.setGradientFill (ColourGradient (c.brighter (0.6f).withMultipliedBrightness (lv), led.getX() + 3, led.getY() + 3, c.darker (1.4f), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    for (int i = 0; i < 6; ++i)   // jewel facets
    {
        g.setColour (Colours::white.withAlpha (0.12f));
        g.drawLine (Line<float> (led.getCentre(), led.getCentre().getPointOnCircumference (led.getWidth() * 0.5f, (float) i * MathConstants<float>::pi / 3.0f)), 0.8f);
    }
    if (panelImg.isNull())
    {
        g.setFont (F.narrow (11.5f));
        g.setColour (ink);
        g.drawText (String (vA, 0) + " V", led.withSizeKeepingCentre (80.0f, 14.0f).translated (0, led.getHeight() * 0.5f + 20.0f), Justification::centred);
    }
}

void MahaffayEditor::paint (Graphics& g)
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

void MahaffayEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (444);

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

    // ---- the amp: pine box, gold plate on top, check grille below with the logo
    box = stage.reduced (40, 18);
    auto inner = box.reduced (30, 22);
    plate = inner.removeFromTop (178);
    inner.removeFromTop (14);
    grille = inner;
    brandRect = Rectangle<int> (grille.getX() + 40, grille.getY() + 26, 330, 44);
    if (wood.getWidth() != box.getWidth() || wood.getHeight() != box.getHeight()) wood = makeWood (box.getWidth(), box.getHeight());
    if (cloth.getWidth() != grille.getWidth() || cloth.getHeight() != grille.getHeight()) cloth = makeCloth (grille.getWidth(), grille.getHeight());

    // plate row: INPUT | GAIN | VOLUME | GAIN SWITCH | FOOT | TONE | OUTPUT | pilot
    auto row = plate.reduced (26, 16);
    jackRect = row.removeFromLeft (90);
    row.removeFromLeft (8);
    gain.setBounds (row.removeFromLeft (170));
    volume.setBounds (row.removeFromLeft (170));
    row.removeFromLeft (10);
    gainSw.setBounds (row.removeFromLeft (150).withTrimmedBottom (6));
    foot.setBounds (row.removeFromLeft (100).withSizeKeepingCentre (100, 110).translated (0, -8));
    row.removeFromLeft (10);
    tone.setBounds (row.removeFromLeft (120).withSizeKeepingCentre (120, 128).translated (0, -4));
    outSel.setBounds (row.removeFromLeft (120).withSizeKeepingCentre (120, 100).translated (0, -8));
    ledRect = Rectangle<int> (26, 26).withCentre ({ row.getCentreX(), row.getCentreY() - 14 });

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
