#include "SuiteEditor.h"

using namespace juce;

namespace { static constexpr int kW = 1320, kRowH = 56, kStageH = 300, kStripH = 164, kDrawerH = 438; }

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
void CabBox::setArrows (bool on) { if (prev.isVisible() != on) { prev.setVisible (on); next.setVisible (on); resized(); } }
void CabBox::resized()
{
    auto r = getLocalBounds();
    if (! prev.isVisible()) { box.setBounds (r); return; }
    prev.setBounds (r.removeFromLeft (32)); next.setBounds (r.removeFromRight (32));
    box.setBounds (r.reduced (4, 0));
}

// ---------------------------------------------------------------------------------------------- the guide behind GUIDE
// in the order of the badges of paintOverChildren. Every text fits in two lines
static std::vector<GuidePanel::Entry> guideEntries()
{
    return {
        { "INPUT", "How hard you hit the amp. AUTO listens to your loudest playing for 4 seconds and sets it." },
        { "GATE", "Shuts the noise between notes. THRESHOLD is how loud you must play to open it." },
        { "PRESETS AND TUNER", "The presets of this amp, each amp has its own. Under them, the tuner: click it to see it large." },
        { "HQ", "Cleaner distortion for about twice the CPU. Exports always use it." },
        { "CUTS, LIMIT, OUTPUT", "The CUTS trim lows and highs, LIMIT stops the peaks, OUTPUT is the final volume." },
        { "AMP", "The arrows go to the next amp. Click the name to see them all, with filters and favourites." },
        { "INSPIRED BY", "The real gear behind this amp. Brands belong to their owners, who have no part in this plugin." },
        { "A/B AND MATCH LEVEL", "Two whole settings to compare. MATCH LEVEL keeps the volume alike when you change amps." },
        { "BOOST", "A booster pedal in front of the amp, up to 24 dB. At 0 it is out." },
        { "AMP LEVEL", "The volume of this amp, without changing its drive. Cards beside it are extras of some amps." },
        { "CAB", "The speaker: the amp's own, any other, or your IR. SPK DRIVE works it harder, LID covers it." },
        { "ROOM AND ADVANCED", "ROOM is the air around the speaker. ADVANCED opens the equaliser and the limiter in detail." },
    };
}

// ---------------------------------------------------------------------------------------------- editor
SuiteView::SuiteView (SuiteProcessor& p)
    : proc (p),
      inKnob (p.apvts, "input", "INPUT"), thrKnob (p.apvts, "gatethr", "THRESHOLD"), outKnob (p.apvts, "output", "OUTPUT"),
      lowCut (p.apvts, "lowcut", "LOW CUT"), highCut (p.apvts, "highcut", "HIGH CUT"),
      hqAtt (p.apvts, "hq", hqToggle), gateAtt (p.apvts, "gateon", gateToggle), limitAtt (p.apvts, "limiton", limitToggle),
      title (String (p.config.name).fromFirstOccurrenceOf ("ZURR4 ", false, false)), gallery (p.config), guide (guideEntries(), 4, 12),
      boostKnob (p.apvts, "boost", "BOOST"), drive (p.apvts, "spkdrive", "SPK DRIVE"), lid (p.apvts, "lid", "LID"),
      roomMix (p.apvts, "roommix", "MIX"), roomSize (p.apvts, "roomsize", "SIZE"),
      roomAtt (p.apvts, "roomon", roomToggle), cabAtt (p.apvts, "cabon", cabToggle),
      cabType (p.apvts, "cabmodel"),
      advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    gateToggle.setButtonText ("GATE");
    limitToggle.setButtonText ("LIMIT");
    hqToggle.setButtonText ("HQ");
    hqToggle.setTooltip ("High quality while playing. The circuit runs 4x oversampled instead of 2x, for about twice the CPU. High gain amps always do. Exports always render in HQ.");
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
    drive.slider.setTooltip ("Speaker drive: the cone and the coil working hard. The louder you play the more the lows bend and compress. Works on every cab, IR included. 0 = off");
    lid.slider.setTooltip ("Lid: something in front of the speaker. 0 = closed (muffled, boxy), 10 = open. Works on every cab, IR included");
    boostKnob.slider.setTooltip ("Boost: a one-transistor silicon booster pedal in front of the amp, 0 = bypassed, up to +24 dB");

    for (Component* c : std::initializer_list<Component*> {
             &inKnob, &thrKnob, &outKnob, &lowCut, &highCut, &hqToggle, &gateToggle, &limitToggle, &autoBtn, &presetBox, &prevBtn, &nextBtn,
             &ampBar, &original, &guideBtn, &title, &compare, &drive, &lid, &boostKnob, &roomMix, &roomSize, &roomToggle,
             &cabToggle, &cabType, &irButton })
        addAndMakeVisible (c);
    advButton.onClick = [this] { setAdvanced (! advOpen); };
    addAndMakeVisible (advButton);
    addChildComponent (advPanel);
    advPanel.setWaveView (true);
    ampBar.onStep = [this] (int d) { const int n = (int) proc.config.amps.size(); proc.chooseAmp ((shown + d + n) % n); showAmp(); };
    ampBar.onOpen = [this] { setGallery (! gallery.isVisible()); };
    gallery.onPick = [this] (int i) { proc.chooseAmp (i); showAmp(); setGallery (false); };
    gallery.onClose = [this] { setGallery (false); };
    addChildComponent (gallery);
    guideBtn.onClick = [this] { setGuide (! guide.isVisible()); };
    guide.onClose = [this] { setGuide (false); };
    addChildComponent (guide);

    prevBtn.getProperties().set ("flat", true);
    nextBtn.getProperties().set ("flat", true);
    presetBox.onChange = [this] { if (const int i = presetBox.getSelectedItemIndex(); i >= 0) proc.loadPreset (shown, i); };
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    autoBtn.setTooltip ("Play your loudest part for 4 seconds: sets INPUT so peaks hit about -10 dBFS");
    autoBtn.onClick = [this] { proc.startAutoInput(); };

    addAndMakeVisible (sizeBtn);
    advOpen = (bool) proc.apvts.state.getProperty ("advOpen", false);
    setAdvanced (advOpen);
    showAmp();
    tuner.attach (*this);
    if (guide::firstTime (proc.config.name)) { guide.setWelcome (guideBtn.getBounds().getCentreX() - guide.getX()); setGuide (true); }
    startTimerHz (30);
}

SuiteView::~SuiteView() { setLookAndFeel (nullptr); }

// swaps in the front, level, cards and presets of the amp that plays
void SuiteView::showAmp()
{
    const int a = proc.ampIndex();
    if (a == shown) return;
    shown = a;
    const auto& def = proc.config.amps[(size_t) a];
    ampBar.show (String::fromUTF8 (def.name), gallery.isVisible());
    original.show (def.original);
    face = def.makeFace (proc.apvts, def.prefix, proc.supplyOf (a));
    {
        auto& voice = proc.voiceOf (a);
        face->drive = &voice.drive; face->lfo = &voice.lfo; face->gainReduction = &voice.gainReduction;
        face->loadPreset = [this] (int i) { proc.loadPreset (shown, i); };
        face->presetIndex = [this] { return proc.presetIndex(); };
        face->presetName = [this] (int i) { const auto& l = proc.config.amps[(size_t) shown].presets(); return isPositiveAndBelow (i, (int) l.size()) ? String (l[(size_t) i].name) : String(); };
    }
    addAndMakeVisible (*face);
    level = std::make_unique<MiniKnob> (proc.apvts, String (def.prefix) + "level", "VOLUME");
    level->slider.setTooltip ("Volume of this amp in the suite, after its circuit: it does not change the drive. Each amp remembers its own, so you can match them");
    addAndMakeVisible (*level);
    cards = def.makeCards != nullptr ? def.makeCards (proc.apvts, def.prefix) : nullptr;
    if (cards != nullptr) { cards->supply = &proc.supplyOf (a); cards->gainReduction = &proc.voiceOf (a).gainReduction; addAndMakeVisible (*cards); }
    presetBox.clear (dontSendNotification);
    { int i = 0; for (auto& pr : def.presets()) presetBox.addItem (pr.name, ++i); }
    presetBox.setSelectedItemIndex (proc.presetIndex(), dontSendNotification);
    cabType.setOwnSpeaker (proc.ownSpeaker (a));
    if (gallery.isVisible()) gallery.open (a);
    if (guide.isVisible()) guide.toFront (false);
    if (tuner.isOpen()) tuner.big.toFront (false);
    fitHeight();
    repaint();
}

void SuiteView::setGuide (bool open)
{
    if (open && gallery.isVisible()) setGallery (false);
    if (! open && guide.welcoming()) { guide.setWelcome (-1); guide::seen (proc.config.name); }
    guide.setVisible (open); guideBtn.setOn (open && ! guide.welcoming());      // the first time it keeps its name, which the band tells to look for
    if (open) guide.toFront (false);
    if (tuner.isOpen()) tuner.big.toFront (false);
    repaint();
}

// the numbers of the guide, over what each one is about
void SuiteView::paintOverChildren (Graphics& g)
{
    if (! guide.isVisible() || tuner.isOpen()) return;
    auto before = [] (const Component& c, int dy = 0) { return Point<int> (c.getX() - 12, c.getBounds().getCentreY() + dy); };
    auto corner = [] (Rectangle<int> card) { return card.getTopRight().translated (-14, 14); };
    const Point<int> at[] { inKnob.getPosition().translated (-2, 6), before (gateToggle), presetBox.getPosition().translated (2, 2), before (hqToggle), lowCut.getPosition().translated (-8, 6),
                            ampBar.getPosition().translated (46, 2), { original.getRight() - original.textWidth() - 18, original.getBounds().getCentreY() }, before (compare),
                            corner (cBoost), corner (cLevel), corner (cCab), corner (cRoom) };
    for (int i = 0; i < (int) std::size (at); ++i) GuidePanel::badge (g, at[i], String (i + 1), ui::accentFor (this));
}

void SuiteView::setGallery (bool open)
{
    if (open && guide.isVisible()) setGuide (false);
    if (open) gallery.open (shown); else gallery.setVisible (false);
    ampBar.show (String::fromUTF8 (proc.config.amps[(size_t) shown].name), open);
    if (tuner.isOpen()) tuner.big.toFront (false);
}

void SuiteView::stepPreset (int d)
{
    const int n = (int) proc.config.amps[(size_t) shown].presets().size();
    proc.loadPreset (shown, (proc.presetIndex() + d + n) % n);
    presetBox.setSelectedItemIndex (proc.presetIndex(), dontSendNotification);
}

void SuiteView::setAdvanced (bool open)
{
    advOpen = open;
    proc.apvts.state.setProperty ("advOpen", open, nullptr);
    advButton.setToggleState (open, dontSendNotification);
    advPanel.setVisible (open);
    fitHeight();
}

// the taller fronts (P1GNO1SE, 4MPER) make the window taller, like the drawer does
int SuiteView::stageHeight() const { return jmax (kStageH, face != nullptr ? face->height() : 0); }
void SuiteView::fitHeight()
{
    const int h = 86 + kRowH + stageHeight() + kStripH + (advOpen ? kDrawerH : 0);
    if (h == getHeight() && getWidth() == kW) { resized(); return; }
    setSize (kW, h);
    if (onHeight) onHeight();
}

void SuiteView::timerCallback()
{
    inLv = jmax (proc.inLevel.load(), inLv * 0.85f);
    outLv = jmax (proc.outLevel.load(), outLv * 0.85f);
    grLv = jmax (proc.limitGR.load(), grLv * 0.85f);
    repaint (grRect.expanded (2)); repaint (inMeter.expanded (2)); repaint (outMeter.expanded (2));
    showAmp();
    face->tick();
    if (cards != nullptr) cards->tick();
    cabType.setOwnSpeaker (proc.ownSpeaker (shown));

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
    for (auto* c : { (Component*) &cabType, (Component*) &irButton, (Component*) &lid, (Component*) &drive }) c->setAlpha (cabOn ? 1.0f : 0.45f);
    boostKnob.setAlpha (proc.apvts.getRawParameterValue ("boost")->load() > 0.05f ? 1.0f : 0.6f);
}

void SuiteView::paint (Graphics& g)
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

    g.setColour (Colour (0xff131416)); g.fillRect (ampRow);
    g.setGradientFill (ColourGradient (Colour (0xff1d1e21), 0, (float) stage.getY(), Colour (0xff0d0e0f), 0, (float) stage.getBottom(), false)); g.fillRect (stage);

    g.setColour (Colour (0xff111214)); g.fillRect (getLocalBounds().withTop (stage.getBottom()));
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (stage.getBottom(), 0, (float) getWidth());
    paintCard (g, cBoost, "BOOST", true, false);
    paintCard (g, cLevel, "AMP LEVEL", true, false);
    paintCard (g, cRoom, {}, true, false);
    paintCard (g, cCab, {}, true, false);
    const String ir = proc.getIrName();
    g.setColour (ir.isNotEmpty() ? Colour (0xffd6d7d9) : Colour (0xff5f6267));
    g.setFont (F.interMed (12.0f));
    g.drawText (ir.isNotEmpty() ? ir : "no IR loaded", irNameRect, Justification::centredLeft, true);
}

void SuiteView::resized()
{
    auto r = getLocalBounds();
    topBar = r.removeFromTop (86);
    ampRow = r.removeFromTop (kRowH);
    stage = r.removeFromTop (stageHeight());
    const int closedH = stage.getBottom() + kStripH;
    ampBar.setBounds (ampRow.withSizeKeepingCentre (440, 40));
    original.setBounds (ampBar.getBounds().withX (176).withRight (ampBar.getX() - 12));
    guideBtn.setBounds (Rectangle<int> (GuideButton::kWidth, GuideButton::kHeight).withCentre ({ ampBar.getRight() + 62, ampRow.getCentreY() }));
    guide.setBounds (stage);
    compare.setBounds (ampRow.withTrimmedRight (20).removeFromRight (compare.width()).withSizeKeepingCentre (compare.width(), compare.kHeight));
    title.setBounds (Rectangle<int> (18, ampRow.getY(), 132, ampRow.getHeight()));     // right under the ZURR4 of the top bar: the two read as one
    gallery.setBounds (0, ampRow.getBottom(), getWidth(), closedH - ampRow.getBottom());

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
        tuner.big.setBounds (getLocalBounds().withTop (topBar.getBottom()).withHeight (kRowH + stage.getHeight()));
        prevBtn.setBounds (pa.removeFromLeft (32));
        nextBtn.setBounds (pa.removeFromRight (32));
        presetBox.setBounds (pa.reduced (4, 0));
    }

    // every front is 1320 wide; the shorter ones sit in the middle
    if (face != nullptr) face->setBounds (stage.withSizeKeepingCentre (kW, face->height()));

    // ---- strip: BOOST | the amp's own cards | AMP LEVEL | CAB | ROOM | ADVANCED tab (signal order), the drawer under it
    auto s = Rectangle<int> (0, stage.getBottom(), getWidth(), closedH - stage.getBottom()).reduced (14, 10);
    advButton.setBounds (s.removeFromRight (40));
    s.removeFromRight (10);
    advPanel.setBounds (getLocalBounds().withTop (closedH));
    static constexpr int kH = 100;
    auto oneKnob = [] (Rectangle<int> card, Component& k) { k.setBounds (card.reduced (10, 8).withTrimmedTop (26).withSizeKeepingCentre (80, kH)); };
    const bool tight = cards != nullptr && cards->width() > 300;    // the cab keeps room for its menu
    const int oneW = tight ? 84 : 110;
    cBoost = s.removeFromLeft (oneW); s.removeFromLeft (10);
    oneKnob (cBoost, boostKnob);
    if (cards != nullptr) { cards->setBounds (s.removeFromLeft (cards->width())); s.removeFromLeft (10); }
    cLevel = s.removeFromLeft (tight ? 116 : 124); s.removeFromLeft (10);
    if (level != nullptr) oneKnob (cLevel, *level);
    cRoom = s.removeFromRight (tight ? 146 : 180); s.removeFromRight (10);
    cCab = s;
    layoutRow (layoutCardHeader (cRoom, &roomToggle, 84, nullptr, 0), { &roomMix, &roomSize }, 64, kH);
    auto cb = layoutCardHeader (cCab, &cabToggle, 84, nullptr, 0);
    lid.setBounds (cb.removeFromRight (tight ? 66 : 74).withSizeKeepingCentre (tight ? 62 : 70, kH));
    drive.setBounds (cb.removeFromRight (tight ? 74 : 84).withSizeKeepingCentre (tight ? 70 : 78, kH));
    cabType.setArrows (! tight);
    cb.removeFromRight (10);
    cb.removeFromTop (12);
    cabType.setBounds (cb.removeFromTop (30).withWidth (jmin (cb.getWidth(), 420)));
    cb.removeFromTop (14);
    auto irRow = cb.removeFromTop (26);
    irButton.setBounds (irRow.removeFromLeft (84));
    irNameRect = irRow.withTrimmedLeft (8);
}
