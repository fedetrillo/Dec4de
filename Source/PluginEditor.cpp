#include "PluginEditor.h"
#include "BinaryData.h"

using namespace juce;

// ============================================================ fonts
ui::Fonts& ui::Fonts::get() { static Fonts f; return f; }
ui::Fonts::Fonts()
{
    tAnton     = Typeface::createSystemTypefaceFor (BinaryData::AntonRegular_ttf, BinaryData::AntonRegular_ttfSize);
    tNarrow    = Typeface::createSystemTypefaceFor (BinaryData::ArchivoNarrowSemiBold_ttf, BinaryData::ArchivoNarrowSemiBold_ttfSize);
    tInterBold = Typeface::createSystemTypefaceFor (BinaryData::InterBold_ttf, BinaryData::InterBold_ttfSize);
    tInterMed  = Typeface::createSystemTypefaceFor (BinaryData::InterMedium_ttf, BinaryData::InterMedium_ttfSize);
}
Font ui::Fonts::anton (float h) const     { return Font (FontOptions (tAnton).withHeight (h)); }
Font ui::Fonts::narrow (float h) const    { return Font (FontOptions (tNarrow).withHeight (h)); }
Font ui::Fonts::interBold (float h) const { return Font (FontOptions (tInterBold).withHeight (h)); }
Font ui::Fonts::interMed (float h) const  { return Font (FontOptions (tInterMed).withHeight (h)); }

static void drawTracked (Graphics& g, const String& s, Rectangle<float> r, Font f, float tracking, Justification j)
{
    g.setFont (f.withExtraKerningFactor (tracking));
    g.drawText (s, r, j, false);
}

// ============================================================ look and feel
DecadeLookAndFeel::DecadeLookAndFeel()
{
    setColour (PopupMenu::backgroundColourId, Colour (0xff1d1e21));
    setColour (PopupMenu::textColourId, ui::text);
    setColour (PopupMenu::highlightedBackgroundColourId, ui::accent.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (ComboBox::textColourId, ui::text);
}

Font DecadeLookAndFeel::getComboBoxFont (ComboBox&) { return ui::Fonts::get().interBold (13.0f); }
Font DecadeLookAndFeel::getPopupMenuFont() { return ui::Fonts::get().interMed (14.0f); }
Font DecadeLookAndFeel::getTextButtonFont (TextButton&, int) { return ui::Fonts::get().interBold (10.5f); }

void DecadeLookAndFeel::positionComboBoxText (ComboBox& box, Label& label)
{
    label.setBounds (12, 1, box.getWidth() - 34, box.getHeight() - 2);
    label.setFont (getComboBoxFont (box));
    label.setJustificationType (Justification::centredLeft);
}

void DecadeLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (Colour (0xff1d1e21)); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (Colour (0xff2c2d31)); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    Path tri; const float cx = (float) w - 17.0f, cy = h * 0.5f;
    tri.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
    g.setColour (ui::textFaint); g.fillPath (tri);
}

void DecadeLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    if (b.getProperties()["flat"])
    {
        if (highlighted) { g.setColour (Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 6.0f); }
        return;
    }
    g.setColour (Colour (0xff202124)); g.fillRoundedRectangle (r, 5.0f);
    const bool active = b.getProperties()["active"];
    g.setColour (active ? ui::accent : (highlighted ? ui::accent.withAlpha (0.6f) : Colour (0xff34363a)));
    g.drawRoundedRectangle (r, 5.0f, active ? 1.5f : 1.0f);
}

void DecadeLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool highlighted, bool)
{
    const bool flat = b.getProperties()["flat"];
    g.setColour (flat ? (highlighted ? ui::text : ui::textDim) : Colour (0xffd6d7d9));
    auto f = flat ? ui::Fonts::get().interBold (16.0f) : getTextButtonFont (b, b.getHeight());
    drawTracked (g, b.getButtonText(), b.getLocalBounds().toFloat(), f, flat ? 0.0f : 0.08f, Justification::centred);
}

// pill on/off switch
void DecadeLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto pill = Rectangle<float> (r.getRight() - 34.0f, r.getCentreY() - 9.0f, 34.0f, 18.0f);
    const bool on = b.getToggleState();
    auto textArea = r.withRight (pill.getX() - 8.0f);
    g.setColour (ui::text);
    drawTracked (g, b.getButtonText(), textArea, ui::Fonts::get().interBold (11.0f), 0.16f, Justification::centredLeft);
    g.setColour (on ? ui::accent : Colour (0xff3a3c40));
    g.fillRoundedRectangle (pill, 9.0f);
    if (highlighted) { g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (pill, 9.0f, 1.0f); }
    auto knob = Rectangle<float> (on ? pill.getRight() - 16.0f : pill.getX() + 2.0f, pill.getY() + 2.0f, 14.0f, 14.0f);
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (knob.translated (0, 1));
    g.setColour (Colours::white); g.fillEllipse (knob);
}

void DecadeLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                          float startAngle, float endAngle, Slider& s)
{
    auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size = jmin (bounds.getWidth(), bounds.getHeight());
    const auto c = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    if (s.getProperties()["face"])
    {
        // ---- faceplate knob: ribbed black skirt, big flat coloured cap, painted pointer
        const Colour cap = Colour::fromString (s.getProperties()["cap"].toString());
        const float K = size - 20.0f;            // skirt diameter (margin keeps the shadow inside)
        auto skirt = Rectangle<float> (K, K).withCentre (c);
        g.setColour (Colours::black.withAlpha (0.7f));
        g.fillEllipse (skirt.translated (2.0f, 4.0f).expanded (1.5f));
        g.setColour (Colour (0xff0b0b0b)); g.fillEllipse (skirt);
        // ribs
        g.setColour (Colour (0xff2a2a2b));
        for (int i = 0; i < 60; ++i)
        {
            const float a = angle + MathConstants<float>::twoPi * (float) i / 60.0f;
            Line<float> l (c.getPointOnCircumference (K * 0.5f - 0.5f, a), c.getPointOnCircumference (K * 0.5f - 7.5f, a));
            g.drawLine (l, 1.6f);
        }
        g.setColour (Colours::black); g.drawEllipse (skirt, 1.0f);
        // cap
        auto capR = skirt.reduced (8.0f);
        ColourGradient grad (cap.brighter (0.35f), capR.getX() + capR.getWidth() * 0.42f, capR.getY() + capR.getHeight() * 0.35f,
                             cap.darker (0.35f), capR.getRight(), capR.getBottom(), true);
        g.setGradientFill (grad); g.fillEllipse (capR);
        g.setColour (Colours::white.withAlpha (0.45f)); g.drawEllipse (capR.reduced (1.0f), 1.0f);
        g.setColour (Colour (0xff050505)); g.drawEllipse (capR, 1.5f);
        // pointer (painted line from edge towards the centre)
        Path p; p.addRoundedRectangle (-2.0f, -capR.getHeight() * 0.5f + 1.0f, 4.0f, capR.getHeight() * 0.36f, 1.0f);
        g.setColour (Colour (0xff0a0a0a));
        g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
        return;
    }

    // ---- control-strip knob: value arc + small ribbed knob
    const float r = size * 0.5f - 2.0f;
    Path track; track.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, endAngle, true);
    g.setColour (Colour (0xff2c2e32)); g.strokePath (track, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    if (pos > 0.005f)
    {
        Path val; val.addCentredArc (c.x, c.y, r, r, 0.0f, startAngle, angle, true);
        g.setColour (ui::accent); g.strokePath (val, PathStrokeType (2.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    auto body = Rectangle<float> (size, size).withCentre (c).reduced (7.0f);
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillEllipse (body.translated (0, 2.0f));
    g.setColour (Colour (0xff0a0a0b)); g.fillEllipse (body);
    g.setColour (Colour (0xff222326));
    for (int i = 0; i < 36; ++i)
    {
        const float a = angle + MathConstants<float>::twoPi * (float) i / 36.0f;
        g.drawLine (Line<float> (c.getPointOnCircumference (body.getWidth() * 0.5f - 0.5f, a), c.getPointOnCircumference (body.getWidth() * 0.5f - 4.5f, a)), 1.4f);
    }
    auto top = body.reduced (5.0f);
    g.setGradientFill (ColourGradient (Colour (0xff55575b), top.getX() + top.getWidth() * 0.38f, top.getY() + top.getHeight() * 0.28f,
                                       Colour (0xff1d1e20), top.getRight(), top.getBottom(), true));
    g.fillEllipse (top);
    Path p; p.addRoundedRectangle (-1.0f, -body.getHeight() * 0.5f + 3.0f, 2.0f, 10.0f, 1.0f);
    g.setColour (Colour (0xfff2f2f2)); g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
}

// ============================================================ MiniKnob
MiniKnob::MiniKnob (AudioProcessorValueTreeState& s, const String& id, const String& l)
    : label (l), param (s.getParameter (id)), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (180);
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
void MiniKnob::resized() { slider.setBounds (getLocalBounds().withTrimmedTop (16).withHeight (44).withSizeKeepingCentre (44, 44)); }
void MiniKnob::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (ui::textDim);
    drawTracked (g, label, r.removeFromTop (13.0f), ui::Fonts::get().interBold (10.0f), 0.14f, Justification::centred);
    g.setColour (Colour (0xffd6d7d9));
    g.setFont (ui::Fonts::get().interMed (11.0f));
    g.drawText (param != nullptr ? param->getCurrentValueAsText() : String(), r.removeFromBottom (14.0f), Justification::centred, false);
}

// ============================================================ FaceKnob
FaceKnob::FaceKnob (AudioProcessorValueTreeState& s, const String& id, const String& l, Colour cap)
    : label (l), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (220);
    slider.getProperties().set ("face", true);
    slider.getProperties().set ("cap", cap.toString());
    addAndMakeVisible (slider);
}
void FaceKnob::resized()
{
    auto r = getLocalBounds();
    const int S = r.getWidth();
    slider.setBounds (Rectangle<int> (86, 86).withCentre ({ S / 2, S / 2 }));
}
void FaceKnob::paint (Graphics& g)
{
    const float S = (float) getWidth();
    const Point<float> c (S * 0.5f, S * 0.5f);
    g.setColour (Colour (0xffececec));
    g.setFont (ui::Fonts::get().narrow (14.0f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = MathConstants<float>::pi * 1.25f + (float) i / 10.0f * MathConstants<float>::pi * 1.5f;
        auto p = c.getPointOnCircumference (51.0f, a);
        g.drawText (String (i), Rectangle<float> (24, 16).withCentre (p), Justification::centred, false);
    }
    g.setColour (ui::text);
    drawTracked (g, label, Rectangle<float> (0, S - 12.0f, S, 22.0f), ui::Fonts::get().narrow (18.0f), 0.04f, Justification::centred);
}

// ============================================================ Segmented
Segmented::Segmented (AudioProcessorValueTreeState& s, const String& id, StringArray l)
    : labels (std::move (l)),
      att (*s.getParameter (id), [this] (float v) { selected = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void Segmented::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (0xff34363a)); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    const float w = r.getWidth() / (float) labels.size();
    for (int i = 0; i < labels.size(); ++i)
    {
        auto cell = Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight());
        if (i == selected)
        {
            g.setColour (ui::accent);
            g.fillRoundedRectangle (cell.reduced (1.5f), 4.5f);
        }
        else if (i > 0 && i != selected + 1)
        {
            g.setColour (Colour (0xff2a2c30));
            g.drawVerticalLine ((int) cell.getX(), cell.getY() + 4.0f, cell.getBottom() - 4.0f);
        }
        g.setColour (i == selected ? Colour (0xff0b1a26) : ui::textDim);
        drawTracked (g, labels[i], cell, ui::Fonts::get().interBold (10.5f), 0.08f, Justification::centred);
    }
}
void Segmented::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, labels.size() - 1, (int) ((float) e.x / (float) getWidth() * (float) labels.size()));
    att.setValueAsCompleteGesture ((float) i);
}

// ============================================================ ModeButtons
ModeButtons::ModeButtons (AudioProcessorValueTreeState& s)
    : att (*s.getParameter ("mode"), [this] (float v) { mode = roundToInt (v); repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
Rectangle<int> ModeButtons::buttonRect (int i) const
{
    return Rectangle<int> (26, 26).withCentre ({ getWidth() / 2, 18 + i * 58 });
}
void ModeButtons::paint (Graphics& g)
{
    const char* names[] = { "SATURATION", "FUZZ" };
    for (int i = 0; i < 2; ++i)
    {
        const bool on = (mode == i + 1);
        auto r = buttonRect (i).toFloat();
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (r.translated (0, on ? 1.0f : 3.0f), 3.0f);
        g.setGradientFill (ColourGradient (on ? Colours::white : Colour (0xffb5b8bc), r.getX(), r.getY(),
                                           on ? Colour (0xffd6d8db) : Colour (0xff8a8e93), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r.translated (0, on ? 1.0f : 0.0f), 3.0f);
        g.setColour (Colours::black); g.drawRoundedRectangle (r.translated (0, on ? 1.0f : 0.0f), 3.0f, 1.0f);
        if (on) { g.setColour (Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (r.expanded (3.0f), 5.0f, 2.0f); }
        g.setColour (ui::text);
        drawTracked (g, names[i], Rectangle<float> (0, r.getBottom() + 5.0f, (float) getWidth(), 14.0f),
                     ui::Fonts::get().narrow (12.5f), 0.03f, Justification::centred);
    }
}
void ModeButtons::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < 2; ++i)
        if (buttonRect (i).expanded (6).contains (e.getPosition()))
            att.setValueAsCompleteGesture ((float) (mode == i + 1 ? 0 : i + 1));
}

// ============================================================ editor
static Image makeTolex (int w, int h)
{
    Image img (Image::RGB, w, h, false);
    Graphics g (img);
    g.fillAll (Colour (0xff121212));
    Random rnd (7);
    for (int y = 0; y < h; y += 3)
        for (int x = (y / 3) % 2 ? 1 : 0; x < w; x += 3)
        {
            const float v = rnd.nextFloat();
            g.setColour (v > 0.5f ? Colour (0xff262626).withAlpha (0.5f + 0.5f * v) : Colour (0xff070707));
            g.fillRect (x, y, 2, 2);
        }
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.05f), 0, 0, Colours::black.withAlpha (0.3f), 0, (float) h, false));
    g.fillAll();
    return img;
}

DecadeOctEditor::DecadeOctEditor (DecadeOctProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      pre (p.apvts, "pre", "PRE", Colour (0xffece5d3)), post (p.apvts, "post", "POST", Colour (0xff62acea)),
      low (p.apvts, "low", "LOW", Colour (0xffbcbfc3)), mid (p.apvts, "mid", "MID", Colour (0xffbcbfc3)),
      high (p.apvts, "high", "HIGH", Colour (0xffbcbfc3)), modeButtons (p.apvts),
      octAtt (p.apvts, "octon", octToggle), roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle),
      octPos (p.apvts, "octpos", { "PRE", "POST" }), cabType (p.apvts, "cabtype", { "8\"", "10\"", "12\"", "15\"", "IR" }),
      down2 (p.apvts, "down2", "-2"), down1 (p.apvts, "down1", "-1"), up (p.apvts, "up", "+1"), dry (p.apvts, "dry", "DRY"),
      fzDrive (p.apvts, "fuzzdrive", "DRIVE"), fzGate (p.apvts, "fuzzgate", "GATE"), fzStab (p.apvts, "fuzzstab", "STAB"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE")
{
    setLookAndFeel (&lnf);

    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    octToggle.setButtonText ("OCTAVE");
    roomToggle.setButtonText ("ROOM");
    cabToggle.setButtonText ("CAB");

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &pre, &post, &low, &mid, &high, &modeButtons,
             &octToggle, &roomToggle, &cabToggle, &octPos, &cabType,
             &down2, &down1, &up, &dry, &fzDrive, &fzGate, &fzStab, &roomMix, &roomSize, &irButton })
        addAndMakeVisible (c);

    // presets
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

    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit -6 dBFS");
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
                    prm->setValueNotifyingHost (prm->convertTo0to1 ((float) DecadeOctProcessor::cabIR));
                repaint();
            });
    };

    setSize (1180, 414);
    startTimerHz (30);
}

DecadeOctEditor::~DecadeOctEditor() { setLookAndFeel (nullptr); }

void DecadeOctEditor::refreshPresetBox()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
}

void DecadeOctEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (grRect.expanded (2));
    float autoDb;
    if (proc.takeAutoResult (autoDb))
        if (auto* prm = proc.apvts.getParameter ("input"))
            prm->setValueNotifyingHost (prm->convertTo0to1 (autoDb));
    const bool listening = proc.isAutoInputRunning();
    const String autoText = listening ? "LISTEN" : "AUTO";
    if (autoBtn.getButtonText() != autoText) autoBtn.setButtonText (autoText);
    autoBtn.getProperties().set ("active", listening);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    if (presetBox.getSelectedItemIndex() != proc.getCurrentProgram())
        presetBox.setSelectedItemIndex (proc.getCurrentProgram(), dontSendNotification);
    // cards dim when off
    const bool fuzzOn = modeButtons.mode == DecadeOctProcessor::modeFuzz;
    const float a = fuzzOn ? 1.0f : 0.4f;
    if (fzDrive.getAlpha() != a) { for (auto* k : { &fzDrive, &fzGate, &fzStab }) k->setAlpha (a); repaint (cFuzz); }
    auto dim = [] (bool on, std::initializer_list<Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.0f : 0.45f); };
    dim (octToggle.getToggleState(), { &octPos, &down2, &down1, &up, &dry });
    dim (roomToggle.getToggleState(), { &roomMix, &roomSize });
    dim (cabToggle.getToggleState(), { &cabType, &irButton });
    dim (gateToggle.getToggleState(), { &thrKnob });
    static int lastMode = -1;
    if (lastMode != modeButtons.mode) { lastMode = modeButtons.mode; repaint (cFuzz); }
}

void DecadeOctEditor::paintMeter (Graphics& g, Rectangle<int> r, float level)
{
    g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (r.toFloat(), 2.0f);
    const float db = Decibels::gainToDecibels (level, -60.0f);
    const float f = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    auto lit = r.toFloat().withTop ((float) r.getBottom() - f * (float) r.getHeight());
    g.setColour (level > 0.99f ? ui::led : Colours::white);
    g.fillRoundedRectangle (lit, 2.0f);
}

void DecadeOctEditor::paintCard (Graphics& g, Rectangle<int> r, const String& title, bool active, bool accentEdge)
{
    auto rf = r.toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff1b1c1f), 0, rf.getY(), Colour (0xff151618), 0, rf.getBottom(), false));
    g.fillRoundedRectangle (rf, 10.0f);
    g.setColour (accentEdge ? ui::accent : ui::cardEdge);
    g.drawRoundedRectangle (rf.reduced (0.5f), 10.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.04f));
    g.drawHorizontalLine (r.getY() + 1, rf.getX() + 10.0f, rf.getRight() - 10.0f);
    if (title.isNotEmpty())
    {
        g.setColour (ui::text.withAlpha (active ? 1.0f : 0.45f));
        drawTracked (g, title, rf.reduced (14.0f, 10.0f).removeFromTop (16.0f), ui::Fonts::get().interBold (11.0f), 0.16f, Justification::centredLeft);
    }
}

void DecadeOctEditor::paintPanel (Graphics& g)
{
    auto pf = panel.toFloat();
    // panel body + silver frame
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (pf.translated (0, 8).expanded (4), 10.0f);
    g.setColour (Colour (0xff080808)); g.fillRoundedRectangle (pf.expanded (4.0f), 9.0f);
    g.setColour (ui::silver); g.fillRoundedRectangle (pf.expanded (1.5f), 7.5f);
    g.setGradientFill (ColourGradient (Colour (0xff2c2d30), pf.getCentreX(), pf.getY(), Colour (0xff1d1e20), pf.getCentreX(), pf.getBottom(), false));
    g.fillRoundedRectangle (pf, 6.0f);

    // section dividers
    g.setColour (Colour (0xffbfc2c6));
    for (auto x : { secGain.getX(), secEq.getX(), secBrand.getX() })
        g.drawVerticalLine (x, pf.getY() + 4.0f, pf.getBottom() - 4.0f);

    auto& F = ui::Fonts::get();
    g.setColour (ui::text);
    // INPUT
    drawTracked (g, "INPUT", secInput.toFloat().withHeight (30.0f).translated (0, 12.0f), F.narrow (19.0f), 0.04f, Justification::centred);
    auto jack = jackRect.toFloat();
    g.setColour (Colours::black.withAlpha (0.7f)); g.fillEllipse (jack.translated (0, 3));
    g.setGradientFill (ColourGradient (Colour (0xffeceef0), jack.getX(), jack.getY(), Colour (0xff6d7075), jack.getRight(), jack.getBottom(), false));
    g.fillEllipse (jack);
    g.setColour (Colour (0xff8b8f94)); g.drawEllipse (jack.reduced (6.0f), 2.0f);
    g.setColour (Colour (0xff030303)); g.fillEllipse (jack.reduced (13.0f));

    // brackets
    auto bracket = [&] (Rectangle<int> sec, const String& t, int width)
    {
        auto r = Rectangle<float> ((float) width, 22.0f).withCentre ({ (float) sec.getCentreX(), (float) panel.getY() + 22.0f });
        auto f = F.narrow (16.5f).withExtraKerningFactor (0.04f);
        const float tw = GlyphArrangement::getStringWidth (f, t) + 16.0f;
        const float y = r.getCentreY() + 1.0f;
        g.setColour (Colour (0xffe6e6e6));
        Path p;
        p.startNewSubPath (r.getX(), y + 7.0f); p.lineTo (r.getX(), y); p.lineTo (r.getCentreX() - tw * 0.5f, y);
        p.startNewSubPath (r.getCentreX() + tw * 0.5f, y); p.lineTo (r.getRight(), y); p.lineTo (r.getRight(), y + 7.0f);
        g.strokePath (p, PathStrokeType (1.5f));
        g.setFont (f);
        g.drawText (t, r.withSizeKeepingCentre (tw, 22.0f).translated (0, -1), Justification::centred, false);
    };
    bracket (secGain, "GAIN", secGain.getWidth() - 40);
    bracket (secEq, "EQUALIZATION", secEq.getWidth() - 40);

    // brand + power
    auto br = secBrand.toFloat();
    auto word = br.withSizeKeepingCentre (br.getWidth(), 56.0f).translated (0, -14.0f);
    auto f = F.anton (44.0f).withExtraKerningFactor (0.02f);
    g.setFont (f);
    const String brand ("DIC4DE");
    // offset outline shadow, like the old screen-printed logos
    g.setColour (Colour (0xff0a0a0a)); g.drawText (brand, word.translated (4.5f, 4.5f), Justification::centred, false);
    g.setColour (Colour (0xffd9d9d9)); g.drawText (brand, word.translated (3.5f, 3.5f), Justification::centred, false);
    g.setColour (Colour (0xff0a0a0a)); g.drawText (brand, word.translated (2.0f, 2.0f), Justification::centred, false);
    {
        GlyphArrangement ga; ga.addLineOfText (f, brand, 0, 0);
        auto bb = ga.getBoundingBox (0, -1, true);
        Path outline; ga.createPath (outline);
        outline.applyTransform (AffineTransform::translation (word.getCentreX() - bb.getCentreX(), word.getCentreY() - bb.getCentreY()));
        g.setColour (Colour (0xfff4f4f4)); g.fillPath (outline);
        g.setColour (Colour (0xff0a0a0a)); g.strokePath (outline, PathStrokeType (1.4f));
    }
    auto led = ledRect.toFloat();
    g.setColour (Colour (0xff2fcf62).withAlpha (0.35f)); g.fillEllipse (led.expanded (4.0f));
    g.setGradientFill (ColourGradient (Colour (0xffd8ffe4), led.getX() + 3, led.getY() + 3, Colour (0xff2fcf62), led.getRight(), led.getBottom(), true));
    g.fillEllipse (led);
    g.setColour (Colour (0xff0a0a0a)); g.drawEllipse (led, 1.5f);
    g.setColour (ui::text);
    drawTracked (g, "POWER", Rectangle<float> (led.getRight() + 8.0f, led.getY() - 4.0f, 70.0f, 18.0f), F.narrow (14.0f), 0.04f, Justification::centredLeft);
}

void DecadeOctEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    auto& F = ui::Fonts::get();

    // top bar
    g.setGradientFill (ColourGradient (Colour (0xff18191b), 0, 0, Colour (0xff141517), 0, (float) topBar.getBottom(), false));
    g.fillRect (topBar);
    g.setColour (Colour (0xff222326)); g.drawHorizontalLine (topBar.getBottom() - 1, 0, (float) getWidth());
    paintMeter (g, inMeter, inLv);
    paintMeter (g, outMeter, outLv);
    {
        // limiter gain-reduction bar (fills left as it limits, up to 6 dB)
        g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (grRect.toFloat(), 1.5f);
        const float grDb = -Decibels::gainToDecibels (1.0f - jlimit (0.0f, 0.99f, grLv));
        const float f = jlimit (0.0f, 1.0f, grDb / 6.0f);
        g.setColour (ui::accent);
        g.fillRoundedRectangle (grRect.toFloat().withWidth (f * (float) grRect.getWidth()), 1.5f);
    }
    g.setColour (ui::hair);
    g.drawVerticalLine (gateToggle.getX() - 20, (float) topBar.getY() + 20, (float) topBar.getBottom() - 20);

    // stage
    g.drawImageAt (tolex, stage.getX(), stage.getY());
    paintPanel (g);

    // strip
    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    const bool fuzzOn = modeButtons.mode == DecadeOctProcessor::modeFuzz;
    paintCard (g, cOct, {}, true, false);
    paintCard (g, cFuzz, "FUZZ", fuzzOn, fuzzOn);
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    g.setColour (ui::textFaint);
    g.setFont (F.interMed (10.0f));
    g.drawText (fuzzOn ? "on - from panel" : "off - press FUZZ", cFuzz.reduced (14, 10).withTrimmedTop (20).withHeight (14).withWidth (100), Justification::centredLeft, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (11.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void DecadeOctEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    stage = r.removeFromTop (206);
    if (tolex.getWidth() != stage.getWidth() || tolex.getHeight() != stage.getHeight())
        tolex = makeTolex (stage.getWidth(), stage.getHeight());

    // ---- top bar: [logo slot] | meter INPUT | GATE pill THRESHOLD |   < preset >   | OUTPUT meter
    auto t = topBar.reduced (20, 8);
    logoSlot = t.removeFromLeft (150);
    t.removeFromLeft (24);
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
    t.removeFromRight (20);
    presetArea = t.withSizeKeepingCentre (360, 36);
    auto pa = presetArea;
    prevBtn.setBounds (pa.removeFromLeft (32));
    nextBtn.setBounds (pa.removeFromRight (32));
    presetBox.setBounds (pa.reduced (4, 0));

    // ---- faceplate
    panel = stage.reduced (18, 14);
    auto pnl = panel;
    secInput = pnl.removeFromLeft (110);
    secGain = pnl.removeFromLeft (124 + 84 + 124 + 28);
    secEq = pnl.removeFromLeft (124 * 3 + 28);
    secBrand = pnl;
    jackRect = Rectangle<int> (52, 52).withCentre ({ secInput.getCentreX(), panel.getY() + 104 });
    auto knobRow = [&] (Rectangle<int> sec) { return sec.withTrimmedTop (38).withHeight (140).reduced (14, 0); };
    auto gr = knobRow (secGain);
    pre.setBounds (gr.removeFromLeft (124).withHeight (136));
    post.setBounds (gr.removeFromRight (124).withHeight (136));
    modeButtons.setBounds (gr.withTrimmedTop (22).withHeight (110));
    auto er = knobRow (secEq);
    for (auto* k : { &low, &mid, &high }) k->setBounds (er.removeFromLeft (124).withHeight (136));
    ledRect = Rectangle<int> (10, 10).withCentre ({ secBrand.getCentreX() - 26, panel.getY() + panel.getHeight() / 2 + 40 });

    // ---- control strip
    auto s = getLocalBounds().withTop (stage.getBottom()).reduced (14, 10);
    cOct = s.removeFromLeft (380); s.removeFromLeft (10);
    cFuzz = s.removeFromLeft (286); s.removeFromLeft (10);
    cRoom = s.removeFromLeft (232); s.removeFromLeft (10);
    cCab = s;

    auto mini = [] (MiniKnob& k, Rectangle<int>& row) { k.setBounds (row.removeFromLeft (62).withSizeKeepingCentre (58, 76)); };

    auto o = cOct.reduced (14, 8);
    auto oc = o.removeFromLeft (104);
    octToggle.setBounds (oc.withSizeKeepingCentre (104, 24).translated (0, -18));
    octPos.setBounds (oc.withSizeKeepingCentre (104, 26).translated (0, 16));
    o.removeFromLeft (8);
    for (auto* k : { &down2, &down1, &up, &dry }) mini (*k, o);

    auto f = cFuzz.reduced (14, 8);
    f.removeFromLeft (96);
    for (auto* k : { &fzDrive, &fzGate, &fzStab }) mini (*k, f);

    auto rm = cRoom.reduced (14, 8);
    roomToggle.setBounds (rm.removeFromLeft (84).withSizeKeepingCentre (84, 24));
    rm.removeFromLeft (10);
    for (auto* k : { &roomMix, &roomSize }) mini (*k, rm);

    auto cb = cCab.reduced (14, 10);
    cabToggle.setBounds (cb.removeFromTop (24).withWidth (84));
    cb.removeFromTop (8);
    cabType.setBounds (cb.removeFromTop (26));
    cb.removeFromTop (8);
    auto irRow = cb.removeFromTop (24);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (8);
}
