#include "VrEditor.h"

using namespace juce;

namespace
{
    using namespace vrui;
    const Rectangle<int> inMeter (358, 30, 7, 60), outMeter (1376, 30, 7, 60);
}

VrView::VrView (VrProcessor& p)
    : proc (p), body (p.apvts, {}, p.engine, false),
      inKnob (p.apvts, "input", "INPUT", false, 48), outKnob (p.apvts, "output", "OUTPUT", false, 48),
      limitToggle (p.apvts, "limiton"), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    for (auto* c : std::initializer_list<Component*> { &body, &inKnob, &outKnob, &limitToggle }) addAndMakeVisible (c);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedId() - 1;
        if (idx >= 0 && idx != proc.getCurrentProgram()) proc.setCurrentProgram (idx);
    };
    addAndMakeVisible (presetBox);
    prevBtn.onClick = [this] { const int n = proc.getNumPrograms(); proc.setCurrentProgram ((proc.getCurrentProgram() + n - 1) % n); refreshPresetBox(); };
    nextBtn.onClick = [this] { proc.setCurrentProgram ((proc.getCurrentProgram() + 1) % proc.getNumPrograms()); refreshPresetBox(); };
    addAndMakeVisible (prevBtn);
    addAndMakeVisible (nextBtn);
    refreshPresetBox();

    advButton.onClick = [this] { setAdvanced (! advOpen); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);
    addAndMakeVisible (sizeBtn);
    sizeBtn.getScale = [this] { return currentScale ? currentScale() : 1.0f; };
    sizeBtn.setScale = [this] (float sc) { if (onScaleRequest) onScaleRequest (sc); };

    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    timerCallback();
    startTimerHz (30);
}

VrView::~VrView()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void VrView::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kH + kDrawer : kH);
    if (onLayoutChange) onLayoutChange();
}

void VrView::refreshPresetBox() { presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification); }

void VrView::timerCallback()
{
    // peaks since the last frame (the audio thread keeps the max until we take it)
    const float ni = proc.inLevel.exchange (0.0f), no = proc.outLevel.exchange (0.0f);
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) refreshPresetBox();
    body.tick (no);
    inLv = ni > inLv ? ni : inLv * 0.86f;
    outLv = no > outLv ? no : outLv * 0.86f;
    repaint (inMeter.expanded (3)); repaint (outMeter.expanded (3));
}

// ------------------------------------------------------------------- painting
void VrView::paint (Graphics& g)
{
    g.fillAll (Colour (0xff141518));
    paintTopBar (g);
}

void VrView::paintTopBar (Graphics& g)
{
    g.setColour (col::bar);
    g.fillRect (0, 0, kW, 104);
    g.setColour (col::barLine);
    g.fillRect (0, 103, kW, 1);
    drawWordmark (g, Fonts::get().anton (80.0f), "ZURR4", { 42.0f, 26.0f, 212.0f, 56.0f }, 0.0f);
    g.setColour (Colour (0xff2c2f35));
    for (int x : { 262, 1080, 1268 }) g.fillRoundedRectangle ((float) x, 26.0f, 4.0f, 54.0f, 2.0f);
    g.setColour (col::label);
    text (g, "LIMIT", { 1108.0f, 40.0f, 60.0f, 24.0f }, Fonts::get().label (12.5f), 0.22f, Justification::centredLeft);
    // input / output level bars beside the knobs (-60 .. 0 dBFS, red at clip)
    for (auto [r, lv] : { std::pair<Rectangle<int>, float> { inMeter, inLv }, { outMeter, outLv } })
    {
        g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (r.toFloat().expanded (1.5f), 3.0f);
        g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (r.toFloat(), 2.0f);
        const float db = Decibels::gainToDecibels (lv, -60.0f);
        const float f = jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
        auto lit = r.toFloat().withTop ((float) r.getBottom() - f * (float) r.getHeight());
        g.setGradientFill (ColourGradient (col::blue, 0.0f, (float) r.getBottom(), col::amber, 0.0f, (float) r.getY() + 6.0f, false));
        g.fillRoundedRectangle (lit, 2.0f);
        if (lv > 0.99f) { g.setColour (Colour (0xffe0463c)); g.fillRoundedRectangle (r.toFloat().withHeight (5.0f), 2.0f); }
        g.setColour (Colour (0x40ffffff));
        for (float mk : { -6.0f, -18.0f, -36.0f })
            g.fillRect ((float) r.getX(), (float) r.getBottom() - (mk + 60.0f) / 60.0f * (float) r.getHeight(), (float) r.getWidth(), 1.0f);
    }
}

void VrView::resized()
{
    inKnob.setBounds (Rectangle<int> (100, 100).withCentre ({ 322, 66 }).withY (12));
    outKnob.setBounds (Rectangle<int> (100, 100).withCentre ({ 1340, 66 }).withY (12));
    prevBtn.setBounds (378, 32, 28, 42);
    presetBox.setBounds (410, 30, 440, 46);
    nextBtn.setBounds (854, 32, 28, 42);
    advButton.setBounds (908, 32, 140, 41);
    limitToggle.setBounds (1176, 39, 58, 28);
    sizeBtn.setBounds (1408, 44, 18, 18);
    body.setTopLeftPosition (0, 0);
    advPanel.setBounds (0, kH, kW, kDrawer);
}

// =================================================================== window (scaled view)
VrEditor::VrEditor (VrProcessor& p) : AudioProcessorEditor (&p), proc (p), view (p)
{
    addAndMakeVisible (view);
    view.currentScale = [this] { return scale(); };
    view.onScaleRequest = [this] (float s) { applyScale (s); };
    view.onLayoutChange = [this]
    {
        if (getWidth() <= 0) return;
        updateLimits();
        float sc = scale();
        // opening the drawer: shrink if the taller window would run off the screen
        if (auto* d = Desktop::getInstance().getDisplays().getDisplayForRect (getScreenBounds()))
            sc = jmin (sc, ((float) d->userArea.getHeight() - 60.0f) / (float) view.getHeight());
        applyScale (sc);
    };

    // first time: as big as fits the screen (a 1440 x 900 laptop gets ~80 %), then what the user left
    float s = (float) proc.apvts.state.getProperty ("uiScale", -1.0f);
    if (s <= 0.0f)
    {
        s = 1.0f;
        if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
            s = jmin (1.0f, ((float) d->userArea.getHeight() - 90.0f) / (float) VrView::kH,
                            ((float) d->userArea.getWidth() - 40.0f) / (float) VrView::kW);
    }
    setResizable (true, true);
    updateLimits();
    applyScale (jlimit (0.4f, 1.6f, s));
}

void VrEditor::updateLimits()
{
    const int h = view.getHeight() > 0 ? view.getHeight() : VrView::kH;
    setResizeLimits ((int) (VrView::kW * 0.4f), (int) (h * 0.4f), (int) (VrView::kW * 1.6f), (int) (h * 1.6f));
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) VrView::kW / (double) h);
}

void VrEditor::applyScale (float s)
{
    s = jlimit (0.4f, 1.6f, s);
    const int h = view.getHeight() > 0 ? view.getHeight() : VrView::kH;
    setSize (roundToInt (VrView::kW * s), roundToInt ((float) h * s));
    resized();
}

void VrEditor::resized()
{
    const float s = scale();
    view.setTransform (AffineTransform::scale (s));
    view.setTopLeftPosition (0, 0);
    if (s > 0.0f) proc.apvts.state.setProperty ("uiScale", s, nullptr);
}
