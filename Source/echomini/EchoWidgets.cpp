#include "EchoWidgets.h"

using namespace juce;

const juce::StringArray& echotime::divisionNames()
{
    static const juce::StringArray n { "1/32", "1/16", "1/8T", "1/8", "1/8D", "1/4T", "1/4", "1/4D", "1/2" };
    return n;
}
double echotime::divisionBeats (int i)
{
    static const double b[echotime::kDivs] { 0.125, 0.25, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0 };
    return b[juce::jlimit (0, echotime::kDivs - 1, i)];
}
double echotime::syncedMs (int division, double bpm)
{
    double ms = divisionBeats (division) * 60000.0 / juce::jlimit (20.0, 400.0, bpm);
    while (ms > 2000.0) ms *= 0.5;       // longer than the tape allows: an octave of the rhythm below
    while (ms < 25.0) ms *= 2.0;
    return ms;
}

// rendered pieces are opaque cells: fade their edge so the panel's own light carries on underneath
Image fadeCells (const Image& src, int cellH, bool round)
{
    if (! src.isValid()) return {};
    Image im (Image::ARGB, src.getWidth(), src.getHeight(), true);
    { Graphics g (im); g.drawImageAt (src, 0, 0); }
    const int w = im.getWidth(); const float cx = (float) w * 0.5f, cy = (float) cellH * 0.5f, fade = 8.0f;
    Image::BitmapData bd (im, Image::BitmapData::readWrite);
    for (int y = 0; y < im.getHeight(); ++y)
        for (int x = 0; x < w; ++x)
        {
            const float dx = std::abs ((float) x + 0.5f - cx), dy = std::abs ((float) (y % cellH) + 0.5f - cy);
            const float in = round ? cx - std::sqrt (dx * dx + dy * dy) : jmin (cx - dx, cy - dy);
            const float t = jlimit (0.0f, 1.0f, in / fade);
            if (t < 1.0f) bd.setPixelColour (x, y, bd.getPixelColour (x, y).withMultipliedAlpha (t * t * (3.0f - 2.0f * t)));
        }
    return im;
}

// ---------------------------------------------------------------------------------------------- EmKnob
EmKnob::EmKnob (AudioProcessorValueTreeState& s, const String& id) : att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setLookAndFeel (&lnf);
    slider.setDoubleClickReturnValue (true, (double) s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}
EmKnob::~EmKnob() { slider.setLookAndFeel (nullptr); }
void EmKnob::resized() { slider.setBounds (getLocalBounds()); }
void EmKnob::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    const float v = (float) slider.valueToProportionOfLength (slider.getValue());
    if (film.isValid())
    {
        const int cell = film.getWidth(), n = film.getHeight() / cell;
        g.drawImage (film.getClippedImage ({ 0, jlimit (0, n - 1, roundToInt (v * (float) (n - 1))) * cell, cell, cell }), r);
    }
    else
    {
        g.setColour (Colours::black); g.fillEllipse (r.reduced (4.0f));
        const float a = MathConstants<float>::pi * (1.25f + 1.5f * v);
        g.setColour (Colours::white); g.drawLine (Line<float> (r.getCentre(), r.getCentre().getPointOnCircumference (28.0f, a)), 3.0f);
    }
    if (slider.isMouseOverOrDragging())
    {
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillRoundedRectangle (r.withSizeKeepingCentre (30.0f, 16.0f), 3.0f);
        g.setColour (Colours::white); g.setFont (ui::Fonts::get().interBold (11.0f));
        g.drawText (String (slider.getValue(), 1), r, Justification::centred);
    }
}

// ---------------------------------------------------------------------------------------------- EmKey
EmKey::EmKey (AudioProcessorValueTreeState& s, const String& id)
    : att (*s.getParameter (id), [this] (float v) { on = v > 0.5f; repaint(); }, nullptr)
{
    att.sendInitialUpdate();
}
void EmKey::mouseDown (const MouseEvent&) { att.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }
void EmKey::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat();
    if (film.isValid())
    {
        const int h = film.getHeight() / 2;
        g.drawImage (film.getClippedImage ({ 0, on ? 0 : h, film.getWidth(), h }), r);
        if (! on) { g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (r.withSizeKeepingCentre (36.0f, 42.0f), 3.0f); }   // sunk into its hole
    }
    else { g.setColour (on ? Colours::red : Colours::darkred); g.fillRect (r.reduced (8.0f)); }
}

// ---------------------------------------------------------------------------------------------- EmTape
EmTape::EmTape (AudioProcessorValueTreeState& s, const std::atomic<double>& hostBpm, const String& timeId)
    : apvts (s), bpm (hostBpm), timeValue (*s.getRawParameterValue (timeId)), time (*s.getParameter (timeId), [this] (float) { repaint(); }, nullptr),
      div (*s.getParameter ("div"), [this] (float) { repaint(); }, nullptr)
{
    shown = wanted();
}
bool EmTape::synced() const { return apvts.getRawParameterValue ("sync")->load() > 0.5f; }
float EmTape::wanted() const
{
    const bool longTape = apvts.getRawParameterValue ("long")->load() > 0.5f;
    float ms = timeValue.load();
    if (synced())
        ms = (float) echotime::syncedMs ((int) apvts.getRawParameterValue ("div")->load(), bpm.load()) / (longTape ? echotime::kLong : 1.0f);
    return jlimit (0.0f, 1.0f, (ms - echotime::kMinMs) / (echotime::kMaxMs - echotime::kMinMs));
}
void EmTape::refresh()
{
    const float w = wanted();
    if (std::abs (w - shown) < 5.0e-4f) return;
    shown = dragging && ! synced() ? w : shown + 0.45f * (w - shown);     // the hand moves it, not a jump
    repaint();
}
void EmTape::moveTo (float x)
{
    x = jlimit (0.0f, 1.0f, x);
    if (synced())
    {   // nearest division under the mouse
        const float k = apvts.getRawParameterValue ("long")->load() > 0.5f ? echotime::kLong : 1.0f;
        const float ms = k * (echotime::kMinMs + x * (echotime::kMaxMs - echotime::kMinMs));
        int best = 0; double err = 1.0e9;
        for (int i = 0; i < echotime::kDivs; ++i)
        {
            const double e = std::abs (std::log (echotime::syncedMs (i, bpm.load()) / ms));
            if (e < err) { err = e; best = i; }
        }
        div.setValueAsPartOfGesture ((float) best);
    }
    else time.setValueAsPartOfGesture (echotime::kMinMs + x * (echotime::kMaxMs - echotime::kMinMs));
}
bool EmTape::hitTest (int x, int y) { return std::abs ((float) x - ((float) kMargin + shown * (float) kTravel)) < 22.0f || std::abs (y - (getHeight() / 2 - 8)) < 14; }
void EmTape::mouseDown (const MouseEvent& e)
{
    const float x = (e.position.x - (float) kMargin) / (float) kTravel;
    grab = std::abs (x - shown) * (float) kTravel < 22.0f ? shown - x : 0.0f;
    dragging = true;
    if (synced()) div.beginGesture(); else time.beginGesture();
    if (grab == 0.0f) moveTo (x);
}
void EmTape::mouseDrag (const MouseEvent& e) { moveTo ((e.position.x - (float) kMargin) / (float) kTravel + grab); }
void EmTape::mouseUp (const MouseEvent&) { dragging = false; if (synced()) div.endGesture(); else time.endGesture(); }
void EmTape::mouseDoubleClick (const MouseEvent&) { if (! synced()) time.setValueAsCompleteGesture (210.0f); }
void EmTape::mouseWheelMove (const MouseEvent&, const MouseWheelDetails& w)
{
    if (synced() || std::abs (w.deltaY) < 1.0e-4f) return;
    time.setValueAsCompleteGesture (jlimit (echotime::kMinMs, echotime::kMaxMs, timeValue.load() + w.deltaY * 40.0f));
}
void EmTape::paint (Graphics& g)
{
    const auto r = Rectangle<float> (68.0f, 120.0f).withCentre ({ (float) kMargin + shown * (float) kTravel, (float) getHeight() * 0.5f });
    if (handle.isValid()) g.drawImage (handle, r);
    else { g.setColour (Colours::silver); g.fillRect (r.reduced (20.0f, 16.0f)); }
}
