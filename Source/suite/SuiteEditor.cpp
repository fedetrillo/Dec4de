#include "SuiteEditor.h"

using namespace juce;

namespace { constexpr int kW = 1320, kTabH = 38, kStageH = 300, kClosedH = 86 + kTabH + kStageH + 164, kOpenH = kClosedH + 438; }

// ---------------------------------------------------------------------------------------------- AmpTabs
void AmpTabs::paint (Graphics& g)
{
    const int w = tabWidth();
    for (int i = 0; i < (int) config.amps.size(); ++i)
    {
        auto r = Rectangle<int> (i * w, 0, w, getHeight()).toFloat();
        const bool on = i == selected;
        if (on || i == over) { g.setColour (on ? Colour (0xff2a2b2f) : Colour (0xff1e1f22)); g.fillRoundedRectangle (r.reduced (2.0f, 0.0f).withTrimmedTop (4.0f).withBottom (r.getBottom() + 6.0f), 6.0f); }
        if (on) { g.setColour (ui::accent); g.fillRect (r.reduced (2.0f, 0.0f).removeFromBottom (2.5f)); }
        g.setColour (on ? Colours::white : i == over ? Colour (0xffc9cbce) : Colour (0xff8d9095));
        g.setFont (ui::Fonts::get().anton (17.0f).withExtraKerningFactor (0.04f));
        g.drawText (config.amps[(size_t) i].name, r.withTrimmedTop (3.0f), Justification::centred);
    }
}

// ---------------------------------------------------------------------------------------------- CabBox
CabBox::CabBox (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v)
      {
          current = roundToInt (v);
          if (current >= decade::SpeakerBank::kCount) current = 0;
          box.setSelectedId (current + 1, dontSendNotification);
      }, nullptr)
{
    using Bank = decade::SpeakerBank;
    auto add = [this] (int sp) { box.addItem (Bank::name (sp), sp + 1); order.push_back (sp); };
    add (Bank::own);
    add (Bank::ir);
    for (auto& gr : Bank::groups()) { box.addSectionHeading (gr.title); for (int sp : gr.ids) add (sp); }
    box.setTooltip ("Speaker or cabinet. The amp's own one follows the amp you pick; any other stays put when you change amps");
    box.onChange = [this] { if (const int i = box.getSelectedId() - 1; i >= 0 && i != current) att.setValueAsCompleteGesture ((float) i); };
    prev.getProperties().set ("flat", true); next.getProperties().set ("flat", true);
    prev.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    for (Component* c : std::initializer_list<Component*> { &prev, &box, &next }) addAndMakeVisible (c);
    att.sendInitialUpdate();
}
void CabBox::step (int d)
{
    const int n = (int) order.size(), i = (int) (std::find (order.begin(), order.end(), current) - order.begin());
    att.setValueAsCompleteGesture ((float) order[(size_t) ((i + d + n) % n)]);
}
void CabBox::setOwnSpeaker (int id)
{
    if (id == ownId) return;
    ownId = id;
    box.changeItemText (1, String (decade::SpeakerBank::name (0)) + ":  " + decade::SpeakerBank::name (id));
    box.setSelectedId (0, dontSendNotification);        // so that the closed box shows the new text too
    box.setSelectedId (current + 1, dontSendNotification);
}
void CabBox::resized()
{
    auto r = getLocalBounds();
    prev.setBounds (r.removeFromLeft (32)); next.setBounds (r.removeFromRight (32));
    box.setBounds (r.reduced (4, 0));
}

// ---------------------------------------------------------------------------------------------- editor
SuiteEditor::SuiteEditor (SuiteProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      tabs (p.config),
      boostKnob (p.apvts, "boost", "BOOST"), lid (p.apvts, "lid", "LID"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabmodel"),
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
                proc.set ("cabmodel", (float) decade::SpeakerBank::ir);
                repaint();
            });
    };
    lid.slider.setTooltip ("Lid: something in front of the speaker. 0 = closed (muffled, boxy), 10 = open. Works on every cab, IR included");
    boostKnob.slider.setTooltip ("Boost: a one-transistor silicon booster pedal in front of the amp, 0 = bypassed, up to +24 dB");

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &tabs, &lid, &boostKnob, &roomMix, &roomSize, &roomToggle,
             &cabToggle, &cabType, &irButton })
        addAndMakeVisible (c);
    advButton.onClick = [this] { setAdvanced (! advOpen); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);
    advPanel.setWaveView (true);
    tabs.onSelect = [this] (int i) { proc.selectAmp (i); showAmp(); };

    prevBtn.getProperties().set ("flat", true);
    nextBtn.getProperties().set ("flat", true);
    presetBox.onChange = [this] { if (const int i = presetBox.getSelectedItemIndex(); i >= 0) proc.loadPreset (shown, i); };
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit about -10 dBFS");
    autoBtn.onClick = [this] { proc.startAutoInput(); };

    addAndMakeVisible (sizeBtn);
    sizeBtn.getScale = [this] { return (float) proc.apvts.state.getProperty ("uiScale", 1.0f); };
    sizeBtn.setScale = [this] (float sc) { proc.apvts.state.setProperty ("uiScale", sc, nullptr); setScaleFactor (sc); };
    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    showAmp();
    if (const float sc = (float) proc.apvts.state.getProperty ("uiScale", 1.0f); std::abs (sc - 1.0f) > 0.01f)
        setScaleFactor (sc);
    tuner.attach (*this);
    startTimerHz (30);
}

SuiteEditor::~SuiteEditor() { setLookAndFeel (nullptr); }

// swaps in the front, level, card and presets of the amp that plays
void SuiteEditor::showAmp()
{
    const int a = proc.ampIndex();
    if (a == shown) return;
    shown = a;
    const auto& def = proc.config.amps[(size_t) a];
    tabs.setSelected (a);
    face = def.makeFace (proc.apvts, def.prefix, proc.supplyOf (a));
    addAndMakeVisible (*face);
    level = std::make_unique<MiniKnob> (proc.apvts, String (def.prefix) + "level", "LEVEL");
    level->slider.setTooltip ("Level of this amp, after its circuit. Each amp keeps its own, so you can match them and compare");
    addAndMakeVisible (*level);
    extra.reset();
    if (def.extra.param != nullptr)
    {
        extra = std::make_unique<Segmented> (proc.apvts, String (def.prefix) + def.extra.param, def.extra.labels);
        addAndMakeVisible (*extra);
    }
    presetBox.clear (dontSendNotification);
    { int i = 0; for (auto& pr : def.presets()) presetBox.addItem (pr.name, ++i); }
    presetBox.setSelectedItemIndex (proc.presetIndex(), dontSendNotification);
    cabType.setOwnSpeaker (def.ownSpeaker);
    if (tuner.isOpen()) tuner.big.toFront (false);
    resized();
    repaint();
}

void SuiteEditor::stepPreset (int d)
{
    const int n = (int) proc.config.amps[(size_t) shown].presets().size();
    proc.loadPreset (shown, (proc.presetIndex() + d + n) % n);
    presetBox.setSelectedItemIndex (proc.presetIndex(), dontSendNotification);
}

void SuiteEditor::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    setSize (kW, open ? kOpenH : kClosedH);
}

void SuiteEditor::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    showAmp();
    face->tick();

    float autoDb;
    if (proc.takeAutoResult (autoDb))
        if (auto* prm = proc.apvts.getParameter ("input"))
            prm->setValueNotifyingHost (prm->convertTo0to1 (autoDb));
    const bool listening = proc.isAutoInputRunning();
    const String autoText = listening ? "LISTEN" : "AUTO";
    if (autoBtn.getButtonText() != autoText) autoBtn.setButtonText (autoText);
    autoBtn.getProperties().set ("active", listening);
    if (presetBox.getSelectedItemIndex() != proc.presetIndex())
        presetBox.setSelectedItemIndex (proc.presetIndex(), dontSendNotification);

    thrKnob.setAlpha (gateToggle.getToggleState() ? 1.0f : 0.45f);
    for (auto* c : { (Component*) &roomMix, (Component*) &roomSize }) c->setAlpha (roomToggle.getToggleState() ? 1.0f : 0.45f);
    const bool cabOn = cabToggle.getToggleState();
    for (auto* c : { (Component*) &cabType, (Component*) &irButton, (Component*) &lid }) c->setAlpha (cabOn ? 1.0f : 0.45f);
    boostKnob.setAlpha (proc.apvts.getRawParameterValue ("boost")->load() > 0.05f ? 1.0f : 0.6f);
}

void SuiteEditor::paint (Graphics& g)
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

    g.setColour (Colour (0xff131416)); g.fillRect (tabBar);
    g.setFont (F.anton (15.0f).withExtraKerningFactor (0.08f)); g.setColour (Colour (0xff6d7075));
    g.drawText (proc.config.name, tabBar.withTrimmedRight (22).withTrimmedTop (2), Justification::centredRight);
    g.setGradientFill (ColourGradient (Colour (0xff1d1e21), 0, (float) stage.getY(), Colour (0xff0d0e0f), 0, (float) stage.getBottom(), false)); g.fillRect (stage);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cBoost, "BOOST", true, false);
    if (extra != nullptr) paintCard (g, cExtra, proc.config.amps[(size_t) shown].extra.title, true, false);
    paintCard (g, cLevel, "AMP", true, false);
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (12.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void SuiteEditor::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    tabBar = r.removeFromTop (kTabH);
    stage = r.removeFromTop (kStageH);
    tabs.setBounds (tabBar.withTrimmedLeft (18).withTrimmedRight (200));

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
        tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (kTabH + kStageH));
        prevBtn.setBounds (pa.removeFromLeft (32));
        nextBtn.setBounds (pa.removeFromRight (32));
        presetBox.setBounds (pa.reduced (4, 0));
    }

    // every front is 1320 wide; the shorter ones sit in the middle
    if (face != nullptr) face->setBounds (stage.withSizeKeepingCentre (kW, face->height()));

    // ---- strip: BOOST | the amp's own card | AMP LEVEL | CAB | ROOM | ADVANCED tab (signal order), the drawer under it
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), kClosedH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    advPanel.setBounds (getLocalBounds().withTop (kClosedH));
    constexpr int kH = 100;
    auto oneKnob = [] (Rectangle<int> card, Component& k) { k.setBounds (card.reduced (10, 8).withTrimmedTop (26).withSizeKeepingCentre (80, kH)); };
    cBoost = s.removeFromLeft (110); s.removeFromLeft (10);
    oneKnob (cBoost, boostKnob);
    if (extra != nullptr)
    {
        cExtra = s.removeFromLeft (proc.config.amps[(size_t) shown].extra.width); s.removeFromLeft (10);
        extra->setBounds (cExtra.reduced (12, 0).withHeight (30).withY (cExtra.getY() + 58));
    }
    cLevel = s.removeFromLeft (110); s.removeFromLeft (10);
    if (level != nullptr) oneKnob (cLevel, *level);
    cRoom = s.removeFromRight (180); s.removeFromRight (10);
    cCab = s;
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 64, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    lid.setBounds (cb.removeFromRight (74).withSizeKeepingCentre (70, kH));
    cb.removeFromRight (10);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30).withWidth (jmin (cb.getWidth(), 420)));
    cb.removeFromTop (14);
    auto irRow = cb.removeFromTop (26);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (8);
}
