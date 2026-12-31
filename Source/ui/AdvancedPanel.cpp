#include "AdvancedPanel.h"

using namespace juce;
using namespace decade;

// ---------------------------------------------------------------------------------------------- AdvancedTab
AdvancedTab::AdvancedTab()
{
    setButtonText ("ADVANCED");
    setTooltip ("Advanced: spectrum analyser, six-band EQ with the output filters, limiter / clipper");
    setLookAndFeel (&lnf);
}
AdvancedTab::~AdvancedTab() { setLookAndFeel (nullptr); }

void AdvancedTab::Lnf::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    g.setColour (on ? ui::accent : ui::card); g.fillRoundedRectangle (r, 8.0f);
    g.setColour (on ? ui::accent.brighter (0.2f) : ui::cardEdge); g.drawRoundedRectangle (r, 8.0f, 1.0f);
    if (over || down) { g.setColour (Colours::white.withAlpha (down ? 0.12f : 0.06f)); g.fillRoundedRectangle (r, 8.0f); }
}
void AdvancedTab::Lnf::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    // the word runs bottom to top
    auto r = b.getLocalBounds().toFloat();
    if (r.getWidth() > r.getHeight())   // laid flat (B4SS 400): plain horizontal text
    {
        g.setColour (b.getToggleState() ? Colour (0xff0d0e10) : ui::text);
        drawTracked (g, b.getButtonText(), r, ui::Fonts::get().interBold (12.0f), 0.3f, Justification::centred);
        return;
    }
    Graphics::ScopedSaveState ss (g);
    g.addTransform (AffineTransform::rotation (-MathConstants<float>::halfPi, r.getCentreX(), r.getCentreY()));
    auto t = Rectangle<float> (r.getHeight(), r.getWidth()).withCentre (r.getCentre());
    g.setColour (b.getToggleState() ? Colour (0xff0d0e10) : ui::text);
    drawTracked (g, b.getButtonText(), t, ui::Fonts::get().interBold (12.0f), 0.3f, Justification::centred);
}

// ---------------------------------------------------------------------------------------------- AdvancedPanel
AdvancedPanel::AdvancedPanel (AudioProcessorValueTreeState& s, Advanced& a, std::atomic<float>& gr)
    : apvts (s), grSource (gr), analyzer (s, a), eqAtt (s, "eqon", eqToggle),
      lowCut (s, "lowcut", "LOW CUT"), highCut (s, "highcut", "HIGH CUT"),
      lowSlope (s, "lowslope", { "6", "12", "18", "24" }), highSlope (s, "highslope", { "6", "12", "18", "24" }),
      limAtt (s, "limiton", limToggle), limAutoAtt (s, "limauto", limAuto), limSoftAtt (s, "limsoft", limSoft),
      limGain (s, "limgain", "GAIN"), limCeil (s, "limceil", "CEILING"), limRel (s, "limrel", "RELEASE"),
      limSoftness (s, "limsoftness", "SOFTNESS"), limMode (s, "limmode", { "LIMITER", "CLIPPER" }), advRef (a)
{
    for (int b = 0; b < DynamicEq::kBands; ++b)
    {
        auto* on = bandOn.add (new ToggleButton (String (b + 1)));
        on->getProperties().set ("bandNumber", b);
        on->setLookAndFeel (&bandLnf);
        on->setTooltip ("Band " + String (b + 1) + " on / off");
        bandOnAtt.add (new AudioProcessorValueTreeState::ButtonAttachment (s, Advanced::bandId (b, "on"), *on));
        on->onClick = [this, b] { if (! eqToggle.getToggleState()) AdvancedAnalyzer::wake (apvts, b); selectBand (b); };      // with the EQ off, the number brings it in
        addAndMakeVisible (on);
        addAndMakeVisible (bandType.add (new Segmented (s, Advanced::bandId (b, "type"), { "LS", "PK", "HS" })));
        const char* ids[] { "freq", "gain", "q" };
        const char* names[] { "FREQ", "GAIN", "Q" };
        for (int k = 0; k < 3; ++k)
        {
            auto* knob = bandKnobs.add (new MiniKnob (s, Advanced::bandId (b, ids[k]), names[k]));
            knob->slider.onDragStart = [this, b] { AdvancedAnalyzer::wake (apvts, b); selectBand (b); };
            addAndMakeVisible (knob);
        }
    }
    limToggle.setButtonText ("ON");
    limAuto.setButtonText ("AUTO REL");
    limAuto.setTooltip ("Auto release: fast on short peaks, slower when the limiter is working all the time");
    limSoft.setButtonText ("SOFT CLIP");
    limSoft.setTooltip ("Rounds the peaks off ahead of the limiter (a little saturation, less pumping)");
    limGain.slider.setTooltip ("Gain into the limiter: push it for loudness");
    analyzer.onSelect = [this] (int b) { selectBand (b); };
    eqToggle.setButtonText ("EQ");
    eqToggle.setTooltip ("Six-band EQ at the very end, before the limiter. Click a point to turn it on, drag it: frequency / gain. Wheel or shift-drag: Q. Double-click: 0 dB");
    soloToggle.setButtonText ("SOLO");
    soloToggle.setTooltip ("Hear only the frequencies of the selected band, to find what to cut or raise. It ends when you close ADVANCED, and is not saved");
    soloToggle.onClick = [this] { selectBand (analyzer.selected); };
    for (Component* c : std::initializer_list<Component*> { &analyzer, &eqToggle, &soloToggle, &lowCut, &highCut, &lowSlope, &highSlope,
                                                            &limToggle, &limAuto, &limSoft, &limGain, &limCeil, &limRel, &limSoftness, &limMode })
        addAndMakeVisible (c);
    updateLimiterMode();
    selectBand (0);
    startTimerHz (30);
}

void AdvancedPanel::endSolo() { soloToggle.setToggleState (false, dontSendNotification); advRef.soloBand.store (-1); }

AdvancedPanel::~AdvancedPanel() { endSolo(); for (auto* b : bandOn) b->setLookAndFeel (nullptr); }

void AdvancedPanel::BandLnf::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    // the band number in its colour: filled when the band is on, an outline when it is off
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const Colour c = AdvancedAnalyzer::bandColour ((int) b.getProperties()["bandNumber"]);
    const bool on = b.getToggleState();
    if (on) { g.setColour (c); g.fillEllipse (r); }
    else { g.setColour (c.withAlpha (0.12f)); g.fillEllipse (r); g.setColour (c.withAlpha (0.7f)); g.drawEllipse (r.reduced (1.0f), 1.5f); }
    if (over) { g.setColour (Colours::white.withAlpha (0.12f)); g.fillEllipse (r); }
    g.setColour (on ? Colour (0xff101113) : c.withAlpha (0.8f));
    g.setFont (ui::Fonts::get().interBold (13.0f));
    g.drawText (b.getButtonText(), r, Justification::centred);
}

void AdvancedPanel::updateLimiterMode()
{
    const bool clipper = apvts.getRawParameterValue ("limmode")->load() > 0.5f;
    limRel.setVisible (! clipper);
    limSoftness.setVisible (clipper);
    limAuto.setEnabled (! clipper); limSoft.setEnabled (! clipper);
    limAuto.setAlpha (clipper ? 0.35f : 1.0f); limSoft.setAlpha (clipper ? 0.35f : 1.0f);
}

void AdvancedPanel::selectBand (int b)
{
    analyzer.selected = b;
    advRef.soloBand.store (soloToggle.getToggleState() ? b : -1);
    analyzer.repaint();
    repaint (cBand);
}

void AdvancedPanel::timerCallback()
{
    if (! isShowing()) { if (soloToggle.getToggleState()) endSolo(); return; }
    grLv = jmax (grSource.load(), grLv * 0.85f);
    repaint (waveView ? cWave : grBig.withHeight (30).expanded (2));
    updateLimiterMode();
    for (int i = 0; i < bandOn.size(); ++i)
    {
        const float a = bandOn[i]->getToggleState() ? 1.0f : 0.4f;
        bandType[i]->setAlpha (a);
        for (int k = 0; k < 3; ++k) bandKnobs[i * 3 + k]->setAlpha (a);
    }
}

void AdvancedPanel::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    g.setColour (Colour (0xff0f1012)); g.fillAll();
    g.setColour (Colour (0xff1f2023)); g.drawHorizontalLine (0, 0, (float) getWidth());
    for (auto c : { cGraph, cBand, cLim }) paintCard (g, c, {}, true, false);
    // band columns: colour strip on top, the selected one lit
    for (int k = 0; k < 8; ++k)
    {
        auto col = cols[(size_t) k].toFloat();
        const bool band = k >= 1 && k <= 6;
        const Colour c = band ? AdvancedAnalyzer::bandColour (k - 1) : Colour (0xffd9dcdf);
        if (band && analyzer.selected == k - 1) { g.setColour (c.withAlpha (0.08f)); g.fillRoundedRectangle (col, 6.0f); }
        g.setColour (c.withAlpha (0.9f)); g.fillRoundedRectangle (col.withHeight (4.0f).reduced (6.0f, 0.0f), 2.0f);
        if (! band)
        {
            g.setFont (F.interMed (10.5f)); g.setColour (ui::textFaint);
            g.drawText ("dB/oct", col.withTop (col.getBottom() - 16.0f), Justification::centred);
        }
        if (k > 0) { g.setColour (Colours::white.withAlpha (0.05f)); g.drawVerticalLine ((int) col.getX() - 1, col.getY() + 10.0f, col.getBottom() - 6.0f); }
    }
    if (waveView) { paintWave (g); return; }
    // limiter gain reduction
    g.setColour (Colour (0xff26272a)); g.fillRoundedRectangle (grBig.toFloat(), 3.0f);
    const float grDb = -Decibels::gainToDecibels (1.0f - jlimit (0.0f, 0.99f, grLv));
    g.setColour (Colour (0xffff9d3d));
    g.fillRoundedRectangle (grBig.toFloat().withWidth (jlimit (0.0f, 1.0f, grDb / 12.0f) * (float) grBig.getWidth()), 3.0f);
    g.setColour (ui::textDim); g.setFont (F.interMed (11.0f));
    g.drawText (String (apvts.getRawParameterValue ("limmode")->load() > 0.5f ? "CLIP " : "GR ") + String (grDb, 1) + " dB",
                grBig.translated (0, 14).withHeight (14), Justification::centredLeft);
}

void AdvancedPanel::setWaveView (bool on)
{
    waveView = on;
    advRef.waveOn.store (on);
    resized(); repaint();
}

void AdvancedPanel::paintWave (Graphics& g) const
{
    auto& F = ui::Fonts::get();
    const auto acc = ui::accentFor (this);
    auto r = cWave.toFloat();
    g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (r, 6.0f);
    auto plot = r.reduced (6.0f, 18.0f).withTrimmedTop (4.0f);
    const float cy = plot.getCentreY(), half = plot.getHeight() * 0.5f;
    static constexpr float kFloor = -36.0f;
    auto yFor = [&] (float lin, float sign)
    {
        const float db = Decibels::gainToDecibels (lin, kFloor - 1.0f);
        const float k = jlimit (0.0f, 1.0f, (db - kFloor) / -kFloor);
        return cy - sign * half * k;
    };
    // dB grid (mirrored): 0, -6, -12, -24
    for (float db : { 0.0f, -6.0f, -12.0f, -24.0f })
    {
        const float lin = Decibels::decibelsToGain (db);
        for (float sgn : { 1.0f, -1.0f })
        {
            g.setColour (Colours::white.withAlpha (db == 0.0f ? 0.12f : 0.05f));
            g.drawHorizontalLine ((int) yFor (lin, sgn), plot.getX(), plot.getRight());
        }
    }
    g.setColour (Colours::white.withAlpha (0.06f)); g.drawHorizontalLine ((int) cy, plot.getX(), plot.getRight());

    const auto& w = advRef.wave;
    const int n = decade::Advanced::kWaveCols, head = w.write.load (std::memory_order_acquire);
    const float dx = plot.getWidth() / (float) n;
    Path pre, post, gr;
    auto band = [&] (Path& p, const std::array<float, decade::Advanced::kWaveCols>& a)
    {
        for (int i = 0; i < n; ++i) { const float x = plot.getX() + dx * (float) i; const float v = a[(size_t) ((head + i) % n)];
            if (i == 0) p.startNewSubPath (x, yFor (v, 1.0f)); else p.lineTo (x, yFor (v, 1.0f)); }
        for (int i = n - 1; i >= 0; --i) { const float x = plot.getX() + dx * (float) i; p.lineTo (x, yFor (a[(size_t) ((head + i) % n)], -1.0f)); }
        p.closeSubPath();
    };
    band (pre, w.pre); band (post, w.post);
    g.setColour (Colour (0xffc4c8ce).withAlpha (0.45f)); g.fillPath (pre);       // what came in (after GAIN)
    g.setColour (Colour (0xffc4c8ce).withAlpha (0.8f)); g.strokePath (pre, PathStrokeType (0.8f));
    g.setColour (acc.withAlpha (0.85f)); g.fillPath (post);                         // what goes out
    // gain reduction hanging from the top edge (0..12 dB over the top quarter), in the family's orange
    // (a plugin with its own accent keeps everything in it)
    const auto grCol = acc == ui::accent ? Colour (0xffff9d3d) : acc.brighter (0.4f);
    const float grTop = r.getY() + 4.0f, grH = plot.getHeight() * 0.25f;
    gr.startNewSubPath (plot.getX(), grTop);
    float maxGr = 0.0f;
    for (int i = 0; i < n; ++i)
    {
        const float red = jlimit (0.0f, 0.99f, w.gr[(size_t) ((head + i) % n)]);
        const float db = -Decibels::gainToDecibels (1.0f - red);
        if (i > n - 60) maxGr = jmax (maxGr, db);
        gr.lineTo (plot.getX() + dx * (float) i, grTop + grH * jlimit (0.0f, 1.0f, db / 12.0f));
    }
    gr.lineTo (plot.getRight(), grTop); gr.closeSubPath();
    g.setColour (grCol.withAlpha (0.35f)); g.fillPath (gr);
    g.setColour (grCol); g.strokePath (gr, PathStrokeType (1.2f));
    // scale, over the wave so it stays readable
    g.setFont (F.interMed (9.5f));
    for (float db : { -12.0f, -24.0f })
    {
        auto t = Rectangle<float> (22.0f, 11.0f).withCentre ({ plot.getRight() - 13.0f, yFor (Decibels::decibelsToGain (db), 1.0f) });
        g.setColour (Colour (0xff0d0e10).withAlpha (0.6f)); g.fillRoundedRectangle (t, 2.5f);
        g.setColour (ui::text); g.drawText (String ((int) db), t, Justification::centred);
    }

    // ceiling and threshold lines
    const float ceilDb = apvts.getRawParameterValue ("limceil")->load(), gainDb = apvts.getRawParameterValue ("limgain")->load();
    const float ceil = Decibels::decibelsToGain (ceilDb);
    const float dash[] { 4.0f, 3.0f };
    for (float sgn : { 1.0f, -1.0f })
    {
        const float y = yFor (ceil, sgn);
        g.setColour (Colours::white.withAlpha (0.8f));
        g.drawDashedLine (Line<float> (plot.getX(), y, plot.getRight(), y), dash, 2, 1.0f);
    }
    g.setFont (F.interMed (10.5f));
    g.setColour (ui::textDim);
    g.drawText ("CEIL " + String (ceilDb, 1) + "  THR " + String (ceilDb - gainDb, 1),
                Rectangle<float> (r.getX() + 8.0f, r.getBottom() - 16.0f, r.getWidth() - 16.0f, 14.0f), Justification::centredLeft);
    g.setColour (grCol);
    g.drawText ("GR -" + String (maxGr, 1), Rectangle<float> (r.getRight() - 70.0f, r.getBottom() - 16.0f, 62.0f, 14.0f), Justification::centredRight);
    g.setColour (Colour (0xffc4c8ce)); g.drawText ("IN", Rectangle<float> (r.getCentreX() + 6.0f, r.getBottom() - 16.0f, 22.0f, 14.0f), Justification::centredLeft);
    g.setColour (acc); g.drawText ("OUT", Rectangle<float> (r.getCentreX() + 24.0f, r.getBottom() - 16.0f, 30.0f, 14.0f), Justification::centredLeft);
}

void AdvancedPanel::resized()
{
    auto d = getLocalBounds().reduced (14, 10);
    cLim = d.removeFromRight (270); d.removeFromRight (10);
    cBand = d.removeFromBottom (180); d.removeFromBottom (10);
    cGraph = d;
    {
        auto gh = cGraph.reduced (16, 8);
        auto top = gh.removeFromTop (28);
        eqToggle.setBounds (top.removeFromLeft (84));
        top.removeFromLeft (22);
        soloToggle.setBounds (top.removeFromLeft (98));
        analyzer.setBounds (cGraph.withTrimmedTop (34).reduced (6, 2));
    }
    auto bb = cBand.reduced (10, 8);
    const int cutW = 116;
    cols[0] = bb.removeFromLeft (cutW);
    cols[7] = bb.removeFromRight (cutW);
    const int bw = bb.getWidth() / DynamicEq::kBands;
    for (int i = 0; i < DynamicEq::kBands; ++i) cols[(size_t) i + 1] = bb.removeFromLeft (bw);
    for (int k : { 0, 7 })
    {
        auto c = cols[(size_t) k].reduced (8, 0);
        c.removeFromTop (30);
        c.removeFromBottom (18);
        (k == 0 ? lowSlope : highSlope).setBounds (c.removeFromBottom (24));
        c.removeFromBottom (4);
        (k == 0 ? lowCut : highCut).setBounds (c.withSizeKeepingCentre (jmin (c.getWidth(), 76), c.getHeight()));
    }
    for (int i = 0; i < DynamicEq::kBands; ++i)
    {
        auto c = cols[(size_t) i + 1].reduced (8, 0);
        c.removeFromTop (12);
        auto top = c.removeFromTop (26);
        bandOn[i]->setBounds (top.removeFromLeft (30).withSizeKeepingCentre (26, 26));
        top.removeFromLeft (4);
        bandType[i]->setBounds (top);
        c.removeFromTop (10);
        layoutRow (c, { bandKnobs[i * 3], bandKnobs[i * 3 + 1], bandKnobs[i * 3 + 2] }, 62, jmin (c.getHeight(), 100));
    }
    auto l = cLim.reduced (16, 14);
    {
        auto h = l.removeFromTop (28);
        limToggle.setBounds (h.removeFromLeft (78));
        h.removeFromLeft (6);
        limMode.setBounds (h);
    }
    if (waveView)
    {
        // switches stay on top, the knobs and toggles go to the bottom, the waveform fills the middle
        auto bottom = l.removeFromBottom (100 + 10 + 28 + 6 + 28);
        limAuto.setBounds (bottom.removeFromBottom (28).withWidth (150).translated (0, 0));
        bottom.removeFromBottom (6);
        limSoft.setBounds (bottom.removeFromBottom (28).withWidth (150));
        limAuto.setBounds (limAuto.getBounds().withX (bottom.getX()));
        bottom.removeFromBottom (10);
        layoutRow (bottom.removeFromBottom (100), { &limGain, &limCeil, &limRel }, 76, 100);
        limSoftness.setBounds (limRel.getBounds());
        l.removeFromTop (10);
        grBig = {};
        l.removeFromBottom (12);
        cWave = l;
        return;
    }
    l.removeFromTop (8);
    grBig = l.removeFromTop (8);
    l.removeFromTop (30);
    layoutRow (l.removeFromTop (100), { &limGain, &limCeil, &limRel }, 76, 100);
    limSoftness.setBounds (limRel.getBounds());
    l.removeFromTop (16);
    limAuto.setBounds (l.removeFromTop (28).withWidth (150));
    l.removeFromTop (8);
    limSoft.setBounds (l.removeFromTop (28).withWidth (150));
}

// ---------------------------------------------------------------------------------------------- AdvancedAnalyzer
namespace
{
    static constexpr double kFMin = 20.0, kFMax = 20000.0, kEqRange = 20.0, kSpecTop = 0.0, kSpecBottom = -96.0;
}

Colour AdvancedAnalyzer::bandColour (int b)
{
    static const Colour c[] { Colour (0xffe8604c), Colour (0xffeea33b), Colour (0xffe9d64a), Colour (0xff5fd08a), Colour (0xff4fb3e8), Colour (0xffb183f0) };
    return c[jlimit (0, 5, b)];
}

AdvancedAnalyzer::AdvancedAnalyzer (AudioProcessorValueTreeState& s, decade::Advanced& a) : apvts (s), adv (a)
{
    work.assign ((size_t) kN * 2, 0.0f);
    startTimerHz (30);
}

void AdvancedAnalyzer::resized()
{
    plot = getLocalBounds().toFloat().reduced (40.0f, 14.0f).withTrimmedBottom (14.0f);
    specPre.assign ((size_t) jmax (1, (int) plot.getWidth()), (float) kSpecBottom);
    specPost = specPre;
    primed = false;
    updateSpectrum();
}

float AdvancedAnalyzer::xForFreq (double f) const { return plot.getX() + plot.getWidth() * (float) (std::log (f / kFMin) / std::log (kFMax / kFMin)); }
double AdvancedAnalyzer::freqForX (float x) const { return kFMin * std::pow (kFMax / kFMin, jlimit (0.0, 1.0, (double) ((x - plot.getX()) / plot.getWidth()))); }
float AdvancedAnalyzer::yForEq (double db) const { return plot.getCentreY() - (float) (db / kEqRange) * plot.getHeight() * 0.5f; }
float AdvancedAnalyzer::yForSpec (double db) const { return plot.getBottom() - plot.getHeight() * (float) ((db - kSpecBottom) / (kSpecTop - kSpecBottom)); }
RangedAudioParameter* AdvancedAnalyzer::bp (int b, const char* what) const { return apvts.getParameter (decade::Advanced::bandId (b, what)); }

Point<float> AdvancedAnalyzer::nodePos (int b) const
{
    if (b >= DynamicEq::kBands)
    {
        auto* prm = apvts.getParameter (b == DynamicEq::kBands ? "lowcut" : "highcut");
        return { xForFreq (prm->convertFrom0to1 (prm->getValue())), yForEq (0.0) };
    }
    const double f = bp (b, "freq")->convertFrom0to1 (bp (b, "freq")->getValue());
    const double g = bp (b, "gain")->convertFrom0to1 (bp (b, "gain")->getValue());
    return { xForFreq (f), yForEq (g) };
}

void AdvancedAnalyzer::updateSpectrum()
{
    if (specPre.empty()) return;
    const double fs = adv.sampleRate > 0 ? adv.sampleRate : 48000.0;
    const int w = adv.scope.write.load();
    auto run = [&] (const std::array<float, decade::Advanced::kScopeSize>& src, std::vector<float>& out)
    {
        for (int i = 0; i < kN; ++i) work[(size_t) i] = src[(size_t) ((w - kN + i) & (decade::Advanced::kScopeSize - 1))];
        std::fill (work.begin() + kN, work.end(), 0.0f);
        window.multiplyWithWindowingTable (work.data(), (size_t) kN);
        fft.performFrequencyOnlyForwardTransform (work.data(), true);
        const float norm = 4.0f / (float) kN;   // Hann: coherent gain 0.5
        for (size_t c = 0; c < out.size(); ++c)
        {
            // average the bins under this column (at least one, interpolated in the low end)
            const double f0 = freqForX (plot.getX() + (float) c), f1 = freqForX (plot.getX() + (float) c + 1.0f);
            const double b0 = f0 * kN / fs, b1 = f1 * kN / fs;
            float mag;
            if (b1 - b0 < 1.0)
            {
                const int i = jlimit (0, kN / 2 - 2, (int) b0); const float t = (float) (b0 - i);
                mag = work[(size_t) i] + t * (work[(size_t) i + 1] - work[(size_t) i]);
            }
            else
            {
                mag = 0.0f;
                for (int i = (int) b0; i <= jmin ((int) b1, kN / 2 - 1); ++i) mag = jmax (mag, work[(size_t) i]);
            }
            // +3 dB / octave tilt so a guitar reads flat-ish, like most analysers
            const float db = Decibels::gainToDecibels (mag * norm, -140.0f) + 3.0f * (float) std::log2 (jmax (20.0, (f0 + f1) * 0.5) / 1000.0);
            float& o = out[c];
            o = primed ? (db > o ? 0.5f * (o + db) : jmax (db, o - 1.6f)) : db;
        }
    };
    run (adv.scope.pre, specPre);
    run (adv.scope.post, specPost);
    primed = true;
}

void AdvancedAnalyzer::paint (Graphics& g)
{
    auto& F = ui::Fonts::get();
    g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (plot.expanded (2.0f), 6.0f);

    // grid
    g.setFont (F.interMed (11.0f));
    for (double f : { 30.0, 50.0, 100.0, 200.0, 300.0, 500.0, 1000.0, 2000.0, 3000.0, 5000.0, 10000.0, 20000.0 })
    {
        const float x = xForFreq (f);
        g.setColour (Colours::white.withAlpha (0.06f)); g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
        g.setColour (ui::textFaint);
        g.drawText (f >= 1000.0 ? String (f / 1000.0, 0) + "k" : String ((int) f), Rectangle<float> (40.0f, 14.0f).withCentre ({ x, plot.getBottom() + 10.0f }), Justification::centred);
    }
    for (int db = -18; db <= 18; db += 6)
    {
        const float y = yForEq (db);
        g.setColour (Colours::white.withAlpha (db == 0 ? 0.16f : 0.06f)); g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        g.setColour (ui::textFaint);
        g.drawText ((db > 0 ? "+" : "") + String (db), Rectangle<float> (34.0f, 14.0f).withCentre ({ plot.getX() - 20.0f, y }), Justification::centred);
    }

    Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (plot.toNearestInt());
    // spectra
    auto curve = [&] (const std::vector<float>& s, bool close)
    {
        Path p;
        for (size_t c = 0; c < s.size(); ++c)
        {
            const float x = plot.getX() + (float) c, y = jlimit (plot.getY(), plot.getBottom(), yForSpec (s[c]));
            if (c == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        if (close) { p.lineTo (plot.getRight(), plot.getBottom()); p.lineTo (plot.getX(), plot.getBottom()); p.closeSubPath(); }
        return p;
    };
    g.setColour (Colour (0xff8a8f96).withAlpha (0.22f)); g.fillPath (curve (specPre, true));
    g.setColour (Colour (0xff8a8f96).withAlpha (0.6f)); g.strokePath (curve (specPre, false), PathStrokeType (1.0f));
    g.setGradientFill (ColourGradient (ui::accentFor (this).withAlpha (0.35f), 0, plot.getY(), ui::accentFor (this).withAlpha (0.05f), 0, plot.getBottom(), false));
    g.fillPath (curve (specPost, true));
    g.setColour (ui::accentFor (this)); g.strokePath (curve (specPost, false), PathStrokeType (1.6f));

    // EQ: static curve, and the live one when bands are moving
    const bool eqOn = apvts.getRawParameterValue ("eqon")->load() > 0.5f;
    auto eqPath = [&] (bool dyn)
    {
        Path p;
        for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
        {
            const float y = yForEq (adv.eq.responseDb (freqForX (x), dyn));
            if (x == plot.getX()) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };
    const float a = eqOn ? 1.0f : 0.35f;
    // each band's own shape, filled in its colour (from the 0 dB line)
    if (eqOn)
        for (int b = 0; b < DynamicEq::kBands; ++b)
        {
            if (bp (b, "on")->getValue() < 0.5f) continue;
            Path p; const float y0 = yForEq (0.0);
            p.startNewSubPath (plot.getX(), y0);
            for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f) p.lineTo (x, yForEq (adv.eq.bandResponseDb (b, freqForX (x), true)));
            p.lineTo (plot.getRight(), y0); p.closeSubPath();
            const Colour c = bandColour (b);
            g.setColour (c.withAlpha (b == selected ? 0.42f : 0.26f)); g.fillPath (p);
            g.setColour (c.withAlpha (b == selected ? 0.95f : 0.6f)); g.strokePath (p, PathStrokeType (1.2f));
        }
    // the cut filters, shaded grey
    {
        Path p; const float y0 = yForEq (0.0);
        p.startNewSubPath (plot.getX(), y0);
        for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f) p.lineTo (x, jmin (plot.getBottom() + 4.0f, yForEq (adv.cuts.responseDb (freqForX (x)))));
        p.lineTo (plot.getRight(), y0); p.closeSubPath();
        g.setColour (Colours::white.withAlpha (0.05f)); g.fillPath (p);
    }
    // the sum: EQ (when on) + cuts
    auto total = [&] (bool dyn)
    {
        Path p;
        for (float x = plot.getX(); x <= plot.getRight(); x += 2.0f)
        {
            const double f = freqForX (x);
            const float y = jmin (plot.getBottom() + 4.0f, yForEq ((eqOn ? adv.eq.responseDb (f, dyn) : 0.0) + adv.cuts.responseDb (f)));
            if (x == plot.getX()) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        return p;
    };
    g.setColour (Colours::white.withAlpha (0.95f)); g.strokePath (total (false), PathStrokeType (2.4f));

    for (int b = 0; b < DynamicEq::kBands; ++b)
    {
        const bool on = bp (b, "on")->getValue() > 0.5f;
        const auto c = nodePos (b);
        const float r = b == selected ? 13.0f : 10.0f;
        const Colour col = bandColour (b).withAlpha (on && eqOn ? 1.0f : 0.4f);
        if (b == selected) { g.setColour (col.withAlpha (0.25f)); g.fillEllipse (Rectangle<float> (r * 2.0f + 10.0f, r * 2.0f + 10.0f).withCentre (c)); }
        g.setColour (col); g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));
        if (adv.soloBand.load() == b) { g.setColour (Colours::white); g.drawEllipse (Rectangle<float> (r * 2.0f + 6.0f, r * 2.0f + 6.0f).withCentre (c), 2.0f); }
        g.setColour (Colour (0xff101113)); g.setFont (F.interBold (12.0f));
        g.drawText (String (b + 1), Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), Justification::centred);
    }
    for (int k = 0; k < 2; ++k)
    {
        const int idx = DynamicEq::kBands + k;
        const auto c = nodePos (idx);
        auto r = Rectangle<float> (30.0f, 20.0f).withCentre ({ jlimit (plot.getX() + 15.0f, plot.getRight() - 15.0f, c.x), c.y });
        g.setColour (Colour (0xffd9dcdf).withAlpha (dragging == idx ? 1.0f : 0.85f)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (Colour (0xff101113)); g.setFont (F.interBold (11.0f));
        g.drawText (k == 0 ? "LC" : "HC", r, Justification::centred);
    }
    // legend
    g.setFont (F.interMed (11.5f));
    g.setColour (Colour (0xff8a8f96)); g.drawText ("IN", Rectangle<float> (plot.getRight() - 120.0f, plot.getY() + 6.0f, 40.0f, 14.0f), Justification::centredRight);
    g.setColour (ui::accentFor (this)); g.drawText ("OUT", Rectangle<float> (plot.getRight() - 76.0f, plot.getY() + 6.0f, 40.0f, 14.0f), Justification::centredRight);
}

void AdvancedAnalyzer::wake (AudioProcessorValueTreeState& s, int band)
{
    for (auto& id : { String ("eqon"), decade::Advanced::bandId (band, "on") })
        if (auto* p = s.getParameter (id); p->getValue() < 0.5f) { p->beginChangeGesture(); p->setValueNotifyingHost (1.0f); p->endChangeGesture(); }
}
void AdvancedAnalyzer::mouseDown (const MouseEvent& e)
{
    dragging = -1;
    float best = 22.0f;
    for (int b = 0; b < DynamicEq::kBands + 2; ++b)
    {
        auto p = nodePos (b);
        if (b >= DynamicEq::kBands) p.x = jlimit (plot.getX() + 15.0f, plot.getRight() - 15.0f, p.x);
        const float d = p.getDistanceFrom (e.position);
        if (d < best) { best = d; dragging = b; }
    }
    if (dragging >= DynamicEq::kBands)
    {
        apvts.getParameter (dragging == DynamicEq::kBands ? "lowcut" : "highcut")->beginChangeGesture();
        repaint();
    }
    else if (dragging >= 0)
    {
        wake (apvts, dragging);
        selected = dragging;
        if (onSelect) onSelect (selected);
        bp (dragging, "freq")->beginChangeGesture(); bp (dragging, "gain")->beginChangeGesture(); bp (dragging, "q")->beginChangeGesture();
        lastY = e.position.y;
        repaint();
    }
    else if (plot.contains (e.position))      // between the points: the nearest one, where it is
    {
        for (int b = 0; b < DynamicEq::kBands; ++b) if (std::abs (nodePos (b).x - e.position.x) < std::abs (nodePos (selected).x - e.position.x)) selected = b;
        wake (apvts, selected);
        if (onSelect) onSelect (selected);
        repaint();
    }
}
void AdvancedAnalyzer::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    if (dragging >= DynamicEq::kBands)
    {
        auto* c = apvts.getParameter (dragging == DynamicEq::kBands ? "lowcut" : "highcut");
        c->setValueNotifyingHost (c->convertTo0to1 ((float) freqForX (e.position.x)));
        repaint();
        return;
    }
    if (e.mods.isShiftDown())
    {
        auto* q = bp (dragging, "q");
        q->setValueNotifyingHost (jlimit (0.0f, 1.0f, q->getValue() - (float) e.getDistanceFromDragStartY() * 0.0f - (e.position.y - lastY) * 0.004f));
        lastY = e.position.y;
        repaint();
        return;
    }
    lastY = e.position.y;
    auto* f = bp (dragging, "freq"); auto* gn = bp (dragging, "gain");
    f->setValueNotifyingHost (f->convertTo0to1 ((float) freqForX (e.position.x)));
    const double db = jlimit (-18.0, 18.0, (plot.getCentreY() - e.position.y) / (plot.getHeight() * 0.5) * kEqRange);
    gn->setValueNotifyingHost (gn->convertTo0to1 ((float) db));
    repaint();
}
void AdvancedAnalyzer::mouseUp (const MouseEvent&)
{
    if (dragging >= DynamicEq::kBands) apvts.getParameter (dragging == DynamicEq::kBands ? "lowcut" : "highcut")->endChangeGesture();
    else if (dragging >= 0) { bp (dragging, "freq")->endChangeGesture(); bp (dragging, "gain")->endChangeGesture(); bp (dragging, "q")->endChangeGesture(); }
    dragging = -1;
}
void AdvancedAnalyzer::mouseDoubleClick (const MouseEvent&)
{
    auto* gn = bp (selected, "gain");
    gn->beginChangeGesture(); gn->setValueNotifyingHost (gn->convertTo0to1 (0.0f)); gn->endChangeGesture();
}
void AdvancedAnalyzer::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    auto* q = bp (selected, "q");
    q->beginChangeGesture();
    q->setValueNotifyingHost (jlimit (0.0f, 1.0f, q->getValue() + (w.deltaY > 0 ? 0.03f : -0.03f)));
    q->endChangeGesture();
}
