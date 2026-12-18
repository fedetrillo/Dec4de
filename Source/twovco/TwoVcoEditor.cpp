#include "TwoVcoEditor.h"

using namespace juce;

juce::Font sov::label (float h) { return ui::Fonts::get().narrow (h); }
juce::Font sov::title (float h) { return ui::Fonts::get().narrow (h); }

namespace
{
    // ---- Blender skin (pieces rendered by blender/2vc0/piezas.py at 2x). Loaded from a folder
    // (TWOVCO_SKIN) while the look is being approved; drawn in code when absent.
    struct Skin
    {
        Image panel, cap;
        std::vector<Image> knob;
        std::map<String, Image> keys;
        bool ok() const { return panel.isValid(); }
        static Skin& get() { static Skin s; return s; }
    private:
        Skin()
        {
            const char* dir = std::getenv ("TWOVCO_SKIN");
            if (dir == nullptr) return;
            File d (dir);
            panel = ImageFileFormat::loadFrom (d.getChildFile ("panel.png"));
            cap = ImageFileFormat::loadFrom (d.getChildFile ("cap.png"));
            for (int i = 0; ; ++i)
            {
                auto f = d.getChildFile ("knob_" + String (i).paddedLeft ('0', 2) + ".png");
                if (! f.existsAsFile()) break;
                knob.push_back (fadeRound (ImageFileFormat::loadFrom (f)));
            }
            for (auto c : { "red", "cyan", "yellow", "white", "orange" })
                for (auto st : { "on", "off" })
                    keys[String (c) + "_" + st] = fadeRect (ImageFileFormat::loadFrom (d.getChildFile ("key_" + String (c) + "_" + st + ".png")));
        }
        // the knob crop fades out to transparent past the skirt's shadow, so the panel shows through
        static Image fadeRound (Image im)
        {
            if (! im.isValid()) return im;
            Image out (Image::ARGB, im.getWidth(), im.getHeight(), true);
            const float c = im.getWidth() * 0.5f;
            for (int y = 0; y < im.getHeight(); ++y)
                for (int x = 0; x < im.getWidth(); ++x)
                {
                    const float r = std::hypot (x + 0.5f - c, y + 0.5f - c) / c;       // 1 = crop edge (1.4 knob radii)
                    const float a = jlimit (0.0f, 1.0f, (0.90f - r) / 0.14f);
                    out.setPixelAt (x, y, im.getPixelAt (x, y).withMultipliedAlpha (a));
                }
            return out;
        }
        static Image fadeRect (Image im)
        {
            if (! im.isValid()) return im;
            Image out (Image::ARGB, im.getWidth(), im.getHeight(), true);
            const float w = (float) im.getWidth(), h = (float) im.getHeight();
            for (int y = 0; y < im.getHeight(); ++y)
                for (int x = 0; x < im.getWidth(); ++x)
                {
                    const float e = jmin (jmin ((float) x, w - 1 - x), jmin ((float) y, h - 1 - y));
                    out.setPixelAt (x, y, im.getPixelAt (x, y).withMultipliedAlpha (jlimit (0.0f, 1.0f, (e - 7.0f) / 3.0f)));
                }
            return out;
        }
    };

    String keyName (Colour c)
    {
        if (c == sov::red) return "red";
        if (c == sov::cyan) return "cyan";
        if (c == sov::yellow) return "yellow";
        if (c == sov::orange) return "orange";
        return "white";
    }

    // text with some glyphs mirrored left-right (the faux-Cyrillic "Я" in the logo)
    void drawMirrored (Graphics& g, const String& text, Font f, Point<float> pos, float tracking, std::initializer_list<int> mirror)
    {
        GlyphArrangement ga;
        ga.addLineOfText (f, text, pos.x, pos.y);
        for (int i = 0; i < ga.getNumGlyphs(); ++i) ga.moveRangeOfGlyphs (i, 1, tracking * (float) i, 0.0f);
        for (int i = 0; i < ga.getNumGlyphs(); ++i)
        {
            Path p; ga.getGlyph (i).createPath (p);
            if (std::find (mirror.begin(), mirror.end(), i) != mirror.end() || (std::find (mirror.begin(), mirror.end(), -1) != mirror.end() && i == ga.getNumGlyphs() - 1))
            {
                const auto b = ga.getGlyph (i).getBounds();
                p.applyTransform (AffineTransform::scale (-1.0f, 1.0f, b.getCentreX(), 0.0f));
            }
            g.fillPath (p);
        }
    }

    void caption (Graphics& g, const String& t, Rectangle<float> r, float h = 13.0f, Colour c = sov::ink)
    {
        g.setColour (c); g.setFont (sov::label (h));
        g.drawFittedText (t.toUpperCase(), r.toNearestInt(), Justification::centred, 2, 0.8f);
    }

    void drawKeyCap (Graphics& g, Rectangle<float> k, Colour c, bool on, bool down)
    {
        auto& sk = Skin::get();
        if (sk.ok())
        {
            const auto& im = sk.keys[keyName (c) + (on ? "_on" : "_off")];
            if (im.isValid())
            {
                if (on) { g.setColour (c.withAlpha (0.22f)); g.fillRoundedRectangle (k.expanded (6.0f), 7.0f); }
                auto dst = Rectangle<float> (k.getWidth() * 0.46f / 0.30f, k.getHeight() * 0.34f / 0.20f).withCentre (k.getCentre());
                if (down) dst = dst.translated (0.0f, 1.0f);
                g.setOpacity (1.0f);
                g.drawImage (im, dst, RectanglePlacement::stretchToFit);
                return;
            }
        }
        // bezel
        g.setColour (Colour (0xff050505)); g.fillRoundedRectangle (k.expanded (2.0f), 3.0f);
        const Colour base = on ? c : c.withMultipliedBrightness (0.42f).withMultipliedSaturation (0.85f);
        if (on)
        {
            g.setColour (c.withAlpha (0.28f)); g.fillRoundedRectangle (k.expanded (5.0f), 6.0f);
        }
        auto cap = down ? k.reduced (1.0f).translated (0.0f, 1.0f) : k;
        g.setGradientFill (ColourGradient (base.brighter (0.35f), cap.getX(), cap.getY(), base.darker (0.35f), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 2.5f);
        g.setColour (Colours::white.withAlpha (on ? 0.35f : 0.12f));
        g.fillRoundedRectangle (cap.withHeight (cap.getHeight() * 0.28f).reduced (2.0f, 1.0f), 1.5f);
        g.setColour (Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (cap, 2.5f, 1.0f);
    }
}

// ================================================================ LookAndFeel
SovLnf::SovLnf()
{
    setColour (ComboBox::backgroundColourId, Colour (0xff0b0b0c));
    setColour (ComboBox::textColourId, sov::ink);
    setColour (ComboBox::outlineColourId, sov::inkDim);
    setColour (PopupMenu::backgroundColourId, Colour (0xff121213));
    setColour (PopupMenu::textColourId, sov::ink);
    setColour (PopupMenu::highlightedBackgroundColourId, sov::red.darker (0.2f));
    setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TooltipWindow::backgroundColourId, Colour (0xff0b0b0c));
    setColour (TooltipWindow::textColourId, sov::ink);
    setColour (BubbleComponent::backgroundColourId, Colour (0xff0b0b0c));
    setColour (BubbleComponent::outlineColourId, sov::inkDim);
    setColour (TextButton::textColourOffId, sov::ink);
}

void SovLnf::drawPopupMenuBackground (Graphics& g, int w, int h)
{
    g.fillAll (Colour (0xff121213));
    g.setColour (sov::inkDim); g.drawRect (0, 0, w, h);
}

void SovLnf::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox&)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.0f);
    g.setColour (Colour (0xff060607)); g.fillRect (r);
    g.setColour (sov::inkDim); g.drawRect (r, 1.0f);
    Path tri; const float cx = r.getRight() - 14.0f, cy = r.getCentreY();
    tri.addTriangle (cx - 5, cy - 3, cx + 5, cy - 3, cx, cy + 4);
    g.setColour (sov::red); g.fillPath (tri);
}

void SovLnf::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, Slider::SliderStyle, Slider& s)
{
    const bool small = (bool) s.getProperties()["small"];
    const float cx = x + w * 0.5f;
    const float top = (float) y, bot = (float) (y + h);
    // tick scale either side (11 ticks, every 5th longer)
    const int ticks = small ? 5 : 11;
    g.setColour (sov::ink.withAlpha (0.75f));
    for (int i = 0; i < ticks; ++i)
    {
        const float ty = bot - (bot - top) * (float) i / (float) (ticks - 1);
        const bool major = small ? (i == 0 || i == ticks - 1 || i == ticks / 2) : (i % 5 == 0);
        const float len = major ? (small ? 5.0f : 8.0f) : (small ? 3.0f : 5.0f);
        const float off = small ? 7.0f : 10.0f;
        g.fillRect (cx - off - len, ty - 0.6f, len, 1.2f);
        g.fillRect (cx + off, ty - 0.6f, len, 1.2f);
    }
    // the slot
    auto slot = Rectangle<float> (cx - 2.5f, top - 4.0f, 5.0f, bot - top + 8.0f);
    g.setColour (Colour (0xff000000)); g.fillRoundedRectangle (slot, 2.5f);
    g.setColour (Colour (0xff2a2a2c)); g.drawRoundedRectangle (slot, 2.5f, 1.0f);
    // the cap: black, ribbed, with the white index line (Formanta style)
    const float capW = small ? 15.0f : 24.0f, capH = small ? 10.0f : 15.0f;
    auto cap = Rectangle<float> (capW, capH).withCentre ({ cx, pos });
    if (auto& sk = Skin::get(); sk.cap.isValid())
    {
        g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (cap.translated (1.5f, 3.0f).expanded (1.0f), 3.0f);
        g.setOpacity (1.0f);
        g.drawImage (sk.cap, Rectangle<float> (capW * 0.32f / 0.24f, capH * 0.22f / 0.15f).withCentre ({ cx, pos }), RectanglePlacement::stretchToFit);
        if (s.getProperties().contains ("accent"))
        {
            g.setColour (Colour::fromString (s.getProperties()["accent"].toString()));
            g.fillRect (cap.getX() + 3.0f, pos - 1.0f, cap.getWidth() - 6.0f, 2.0f);
        }
        return;
    }
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (cap.translated (1.5f, 2.5f), 2.0f);
    g.setGradientFill (ColourGradient (Colour (0xff3c3c3f), cap.getX(), cap.getY(), Colour (0xff0d0d0e), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 2.0f);
    g.setColour (Colour (0xff4a4a4e)); g.drawRoundedRectangle (cap, 2.0f, 1.0f);
    const auto acc = s.getProperties().contains ("accent") ? Colour::fromString (s.getProperties()["accent"].toString()) : sov::white;
    g.setColour (acc); g.fillRect (cap.getX() + 2.0f, pos - 0.9f, cap.getWidth() - 4.0f, 1.8f);
}

void SovLnf::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider&)
{
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float R = jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const auto c = r.getCentre();
    const float knobR = R * 0.74f;
    bool skinned = false;
    if (auto& sk = Skin::get(); ! sk.knob.empty())
    {
        const int n = (int) sk.knob.size();
        const auto& im = sk.knob[(size_t) jlimit (0, n - 1, roundToInt (pos * (float) (n - 1)))];
        g.setOpacity (1.0f);
        g.drawImage (im, Rectangle<float> (knobR * 2.8f, knobR * 2.8f).withCentre (c), RectanglePlacement::stretchToFit);
        skinned = true;
    }
    // scale ring 0..10
    g.setColour (sov::ink.withAlpha (0.8f));
    for (int i = 0; i <= 20; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / 20.0f;
        const float r0 = knobR + 3.0f, r1 = knobR + (i % 2 == 0 ? 9.0f : 6.0f);
        g.drawLine (c.x + r0 * std::sin (a), c.y - r0 * std::cos (a), c.x + r1 * std::sin (a), c.y - r1 * std::cos (a), i % 2 == 0 ? 1.4f : 1.0f);
    }
    if (skinned) return;
    // shadow + fluted skirt
    g.setColour (Colours::black.withAlpha (0.6f)); g.fillEllipse (Rectangle<float> (knobR * 2.0f, knobR * 2.0f).withCentre (c.translated (2.0f, 4.0f)));
    Path flutes;
    const int n = 18;
    for (int i = 0; i < n * 2; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / (float) (n * 2) + pos * 0.0f;
        const float rr = (i % 2 == 0) ? knobR : knobR * 0.93f;
        const Point<float> p (c.x + rr * std::sin (a), c.y - rr * std::cos (a));
        if (i == 0) flutes.startNewSubPath (p); else flutes.lineTo (p);
    }
    flutes.closeSubPath();
    g.setGradientFill (ColourGradient (Colour (0xff3a3a3d), c.x, c.y - knobR, Colour (0xff070707), c.x, c.y + knobR, false));
    g.fillPath (flutes);
    g.setColour (Colour (0xff4b4b4f)); g.strokePath (flutes, PathStrokeType (0.8f));
    // top cap
    const float capR = knobR * 0.72f;
    g.setGradientFill (ColourGradient (Colour (0xff2d2d30), c.x - capR, c.y - capR, Colour (0xff0a0a0b), c.x + capR, c.y + capR, false));
    g.fillEllipse (Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c));
    g.setColour (Colours::white.withAlpha (0.08f)); g.drawEllipse (Rectangle<float> (capR * 2.0f, capR * 2.0f).withCentre (c), 1.0f);
    // pointer
    const float a = a0 + (a1 - a0) * pos;
    g.setColour (sov::white);
    Path ptr; ptr.addRoundedRectangle (-1.6f, -knobR + 2.0f, 3.2f, knobR * 0.55f, 1.4f);
    g.fillPath (ptr, AffineTransform::rotation (a).translated (c));
}

// ================================================================ controls
SovSlider::SovSlider (AudioProcessorValueTreeState& s, const String& id, const String& l, bool sm)
    : label (l), small (sm), att (s, id, slider)
{
    slider.setSliderStyle (Slider::LinearVertical);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setPopupDisplayEnabled (true, true, nullptr, 1200);
    slider.getProperties().set ("small", sm);
    if (auto* p = s.getParameter (id)) slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    addAndMakeVisible (slider);
}
void SovSlider::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (small ? 14 : 20);
    slider.setBounds (r.reduced (0, small ? 4 : 6));
}
void SovSlider::paint (Graphics& g)
{
    caption (g, label, getLocalBounds().removeFromBottom (small ? 14 : 22).toFloat(), small ? 11.0f : 13.0f);
}

SovKnob::SovKnob (AudioProcessorValueTreeState& s, const String& id, const String& l) : label (l), att (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryVerticalDrag);
    slider.setRotaryParameters (MathConstants<float>::pi * -0.78f, MathConstants<float>::pi * 0.78f, true);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.setPopupDisplayEnabled (true, true, nullptr, 1200);
    slider.setMouseDragSensitivity (260);
    if (auto* p = s.getParameter (id)) slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    addAndMakeVisible (slider);
}
void SovKnob::resized() { auto r = getLocalBounds(); r.removeFromBottom (20); slider.setBounds (r); }
void SovKnob::paint (Graphics& g) { caption (g, label, getLocalBounds().removeFromBottom (22).toFloat()); }

SovKey::SovKey (AudioProcessorValueTreeState& s, const String& id, const String& l, Colour c, bool mom)
    : param (s.getParameter (id)), label (l), colour (c), momentary (mom),
      att (*s.getParameter (id), [this] (float v) { value = v; repaint(); })
{
    att.sendInitialUpdate();
}
void SovKey::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto capArea = r.removeFromTop (jmin (r.getHeight() - 14.0f, 22.0f));
    const float kw = jmin (30.0f, capArea.getWidth() - 6.0f);
    drawKeyCap (g, Rectangle<float> (kw, capArea.getHeight() - 4.0f).withCentre (capArea.getCentre()), colour, value > 0.5f, pressed);
    caption (g, label, r, 11.5f);
}
void SovKey::mouseDown (const MouseEvent&)
{
    pressed = true;
    if (momentary) att.setValueAsCompleteGesture (1.0f);
    else att.setValueAsCompleteGesture (value > 0.5f ? 0.0f : 1.0f);
    repaint();
}
void SovKey::mouseUp (const MouseEvent&)
{
    pressed = false;
    if (momentary) att.setValueAsCompleteGesture (0.0f);
    repaint();
}

SovChoice::SovChoice (AudioProcessorValueTreeState& s, const String& id, StringArray caps, Colour c, const String& t)
    : param (s.getParameter (id)), captions (caps), colour (c), title (t),
      att (*s.getParameter (id), [this] (float v) { sel = roundToInt (v) - first; repaint(); if (onChange) onChange(); })
{
    if (auto* ip = dynamic_cast<AudioParameterInt*> (param)) first = ip->getRange().getStart();
    att.sendInitialUpdate();
}
Rectangle<float> SovChoice::keyRect (int i) const
{
    auto r = getLocalBounds().toFloat();
    if (title.isNotEmpty()) r.removeFromLeft (jmin (64.0f, r.getWidth() * 0.3f));
    const float w = r.getWidth() / (float) captions.size();
    auto cell = Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, jmin (r.getHeight() - 14.0f, 22.0f));
    return Rectangle<float> (jmin (30.0f, w - 6.0f), cell.getHeight() - 4.0f).withCentre (cell.getCentre());
}
void SovChoice::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    if (title.isNotEmpty())
    {
        auto tr = r.removeFromLeft (jmin (64.0f, r.getWidth() * 0.3f));
        g.setColour (sov::ink); g.setFont (sov::label (12.5f));
        g.drawFittedText (title.toUpperCase(), tr.toNearestInt().withTrimmedBottom (12), Justification::centredLeft, 2, 0.8f);
    }
    const float w = r.getWidth() / (float) captions.size();
    for (int i = 0; i < captions.size(); ++i)
    {
        drawKeyCap (g, keyRect (i), colour, i == sel, false);
        caption (g, captions[i], Rectangle<float> (r.getX() + w * (float) i, r.getBottom() - 15.0f, w, 15.0f), 11.0f,
                 i == sel ? sov::ink : sov::inkDim);
    }
}
void SovChoice::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < captions.size(); ++i)
        if (keyRect (i).expanded (4.0f, 8.0f).contains (e.position))
        { att.setValueAsCompleteGesture ((float) (i + first)); return; }
}

void SovLamp::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto lamp = Rectangle<float> (14.0f, 14.0f).withCentre ({ r.getCentreX(), r.getY() + 9.0f });
    g.setColour (Colour (0xff050505)); g.fillEllipse (lamp.expanded (2.5f));
    const Colour c = colour.withMultipliedBrightness (0.25f + 0.75f * level);
    if (level > 0.05f) { g.setColour (colour.withAlpha (0.35f * level)); g.fillEllipse (lamp.expanded (6.0f * level)); }
    g.setGradientFill (ColourGradient (c.brighter (0.6f), lamp.getCentreX() - 3, lamp.getY(), c.darker (0.4f), lamp.getCentreX(), lamp.getBottom(), true));
    g.fillEllipse (lamp);
    caption (g, label, r.withTrimmedTop (20.0f), 11.0f);
}

void SovKeyboard::drawWhiteNote (int, Graphics& g, Rectangle<float> a, bool down, bool over, Colour, Colour)
{
    auto k = a.reduced (1.0f, 0.0f);
    g.setGradientFill (ColourGradient (down ? Colour (0xffcfcabc) : Colour (0xfff2efe6), k.getX(), k.getY(),
                                       down ? Colour (0xffb9b4a6) : Colour (0xffdcd8cc), k.getX(), k.getBottom(), false));
    g.fillRoundedRectangle (k.withTrimmedTop (-4.0f), 3.0f);
    if (over && ! down) { g.setColour (Colours::black.withAlpha (0.04f)); g.fillRect (k); }
    g.setColour (Colour (0xff8f8b80)); g.drawRect (k.withWidth (1.0f).translated (k.getWidth(), 0.0f));
    if (down) { g.setColour (sov::red.withAlpha (0.8f)); g.fillRect (k.withTop (k.getBottom() - 5.0f).reduced (3.0f, 0.0f)); }
}
void SovKeyboard::drawBlackNote (int, Graphics& g, Rectangle<float> a, bool down, bool over, Colour)
{
    g.setColour (Colours::black.withAlpha (0.4f)); g.fillRect (a.translated (2.0f, 2.0f));
    g.setGradientFill (ColourGradient (down ? Colour (0xff2a2a2a) : Colour (0xff1c1c1d), a.getX(), a.getY(),
                                       Colour (0xff050505), a.getX(), a.getBottom(), false));
    g.fillRoundedRectangle (a, 2.0f);
    g.setColour (Colours::white.withAlpha (over ? 0.16f : 0.09f));
    g.fillRoundedRectangle (a.reduced (a.getWidth() * 0.2f, 2.0f).withHeight (a.getHeight() * 0.75f), 1.5f);
    if (down) { g.setColour (sov::red.withAlpha (0.8f)); g.fillRect (a.withTop (a.getBottom() - 5.0f).reduced (3.0f, 1.0f)); }
}

// ================================================================ MIDI pattern strip
PatternView::PatternView (TwoVcoProcessor& p) : proc (p)
{
    for (auto* b : { &load, &prev, &next, &folder }) addAndMakeVisible (b);
    load.setTooltip ("Cargar un archivo .mid como patron (se copia a la carpeta de patrones)");
    folder.setTooltip ("Abrir la carpeta de patrones");
    load.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Cargar patron MIDI", TwoVcoProcessor::patternFolder(), "*.mid;*.midi");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this] (const FileChooser& fc)
        {
            const auto f = fc.getResult();
            if (f.existsAsFile()) proc.loadPattern (f);
        });
    };
    prev.onClick = [this] { step (-1); };
    next.onClick = [this] { step (1); };
    folder.onClick = [] { TwoVcoProcessor::patternFolder().startAsProcess(); };
    timerCallback();
    startTimerHz (30);
}

void PatternView::step (int dir)
{
    auto files = TwoVcoProcessor::patternFolder().findChildFiles (File::findFiles, false, "*.mid;*.midi");
    if (files.isEmpty()) return;
    files.sort();
    int idx = -1;
    const auto cur = proc.patternName();
    for (int i = 0; i < files.size(); ++i) if (files[i].getFileNameWithoutExtension() == cur) idx = i;
    idx = (idx < 0) ? (dir > 0 ? 0 : files.size() - 1) : (idx + dir + files.size()) % files.size();
    proc.loadPattern (files[idx]);
}

void PatternView::timerCallback()
{
    if (proc.patternVersion.load() != version) { version = proc.patternVersion.load(); pat = proc.patternCopy(); repaint(); }
    const float p = proc.patternPos.load();
    if (std::abs (p - pos) > 0.01f) { pos = p; repaint (roll); }
}

void PatternView::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (30);
    load.setBounds (top.removeFromRight (110).reduced (2));
    folder.setBounds (top.removeFromRight (84).reduced (2));
    next.setBounds (top.removeFromRight (30).reduced (2));
    prev.setBounds (top.removeFromRight (30).reduced (2));
    nameArea = top;
    r.removeFromTop (6);
    roll = r;
}

void PatternView::paint (Graphics& g)
{
    g.setColour (sov::ink); g.setFont (sov::label (14.0f));
    g.drawText ("PATRON: " + (pat.name.isEmpty() ? String ("--") : pat.name.toUpperCase()) + "   " + String (pat.lengthBeats / 4.0, 0) + " COMP.",
                nameArea, Justification::centredLeft);
    auto rf = roll.toFloat();
    g.setColour (Colour (0xff050506)); g.fillRect (rf);
    g.setColour (sov::inkDim.withAlpha (0.6f)); g.drawRect (rf, 1.0f);
    if (pat.events.empty()) return;
    const double L = pat.lengthBeats;
    for (int b = 1; b < (int) L; ++b)
    {
        g.setColour (Colours::white.withAlpha (b % 4 == 0 ? 0.18f : 0.06f));
        g.drawVerticalLine (roundToInt (rf.getX() + rf.getWidth() * (float) (b / L)), rf.getY(), rf.getBottom());
    }
    const int lo = pat.lowest - 1, hi = pat.highest + 1;
    const float rowH = rf.getHeight() / (float) juce::jmax (6, hi - lo + 1);
    for (auto& e : pat.events)
    {
        const float x = rf.getX() + rf.getWidth() * (float) (e.start / L);
        const float w = juce::jmax (2.0f, rf.getWidth() * (float) (e.len / L));
        const float y = rf.getBottom() - rowH * (float) (e.offset - lo + 1);
        const bool playing = pos >= e.start && pos < e.start + e.len;
        g.setColour ((playing ? sov::orange.brighter (0.4f) : sov::orange).withAlpha (0.45f + 0.55f * e.vel));
        g.fillRect (Rectangle<float> (x + 0.5f, y + 1.0f, w - 1.0f, juce::jmax (2.0f, rowH - 2.0f)));
    }
    if (pos >= 0.0f)
    {
        g.setColour (sov::red);
        g.fillRect (rf.getX() + rf.getWidth() * (float) (pos / L) - 0.75f, rf.getY(), 1.5f, rf.getHeight());
    }
}

// ================================================================ panel
TwoVcoPanel::TwoVcoPanel (TwoVcoProcessor& p)
    : proc (p), s (p.apvts), keyboard (p.keyboardState), advPanel (p.apvts, p.adv, p.limitGR)
{
    setLookAndFeel (&lnf);
    auto SL = [&] (const char* id, const char* l, bool sm = false) { return &make<SovSlider> (s, id, String::fromUTF8 (l), sm); };
    auto KN = [&] (const char* id, const char* l) { return &make<SovKnob> (s, id, l); };
    auto KY = [&] (const char* id, const char* l, Colour c, bool mom = false) { return &make<SovKey> (s, id, l, c, mom); };
    auto CH = [&] (const char* id, StringArray caps, Colour c, const char* t = "") { return &make<SovChoice> (s, id, caps, c, t); };

    // LFO
    lfoAmt = SL ("lfoamount", "Amount"); lfoFreq = SL ("lfofreq", "Freq");
    lfoWave = CH ("lfowave", { "Ramp", "Rect", "Tri", "Saw" }, sov::cyan);
    lfoRange = CH ("lforange", { "Low", "Hi" }, sov::yellow, "Rango");
    lfoLamp = &make<SovLamp> (sov::cyan, "LFO");
    // VCO 1
    v1Tune = KN ("v1tune", "Frecuencia"); v1Ar = KY ("v1ar", "AR Mod", sov::red); v1Lfo = KY ("v1lfo", "LFO Mod", sov::cyan);
    // VCO 2
    v2Tune = KN ("v2tune", "Frecuencia"); v2Fine = SL ("v2fine", "Fino"); v2Pw = SL ("v2pw", "PW %");
    v2Wave = CH ("v2wave", { "Ramp", "Sqr" }, sov::yellow);
    v2Sync = KY ("v2sync", "Sync", sov::white); v2Pwm = KY ("v2pwm", "PWM", sov::cyan);
    v2Ar = KY ("v2ar", "AR Mod", sov::red); v2Lfo = KY ("v2lfo", "LFO Mod", sov::cyan);
    // MIXER
    mix1 = SL ("mix1", "VCO 1"); mix2 = SL ("mix2", "VCO 2"); mixN = SL ("mixnoise", "Ruido"); mixExt = SL ("mixext", "Ext");
    // GUITAR input and ESTADO
    inGain = SL ("ingain", "Ganancia"); inThr = SL ("inthr", "Umbral");
    track = CH ("track", { "Off", "Gate", "Nota" }, sov::yellow, "Seguir");
    quant = KY ("quant", "Cuantizar", sov::white);
    inLamp = &make<SovLamp> (sov::yellow, "Entrada");
    age = KN ("age", "Estado");
    // VCF
    cutoff = KN ("cutoff", "Freq"); q = KN ("q", "Q");
    vcfMode = CH ("vcfmode", { "LP", "BP" }, sov::yellow);
    vcfAr = KY ("vcfar", "AR Mod", sov::red); vcfLfo = KY ("vcflfo", "LFO Mod", sov::cyan);
    // AR
    attack = SL ("attack", "Ataque"); release = SL ("release", "Release"); arAmt = SL ("aramount", "Amount");
    arMode = CH ("armode", { "Gate", "Trig" }, sov::yellow);
    repeat = KY ("arrepeat", "Repeat", sov::red); oneShot = KY ("oneshot", "One Shot", sov::white, true);
    envLamp = &make<SovLamp> (sov::red, "AR");
    // VCA
    initial = SL ("initial", "Initial"); volume = SL ("volume", "Volumen");
    vcaAr = KY ("vcaar", "AR Mod", sov::red); vcaLfo = KY ("vcalfo", "LFO Mod", sov::cyan);
    // ARP / SEQ
    arpMode = CH ("arpmode", { "Off", "Up", "Down", "Up-Dn", "Rand", "Orden", "Seq", "MIDI" }, sov::red, "Modo");
    arpRate = CH ("arprate", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, sov::cyan, "Paso");
    arpOct = CH ("arpoct", { "1", "2", "3", "4" }, sov::yellow, "Octavas");
    arpLatch = KY ("arplatch", "Latch", sov::white);
    arpGate = SL ("arpgate", "Gate"); arpSwing = SL ("arpswing", "Swing"); seqLen = SL ("seqlen", "Pasos");
    for (int i = 0; i < TwoVcoProcessor::kSteps; ++i)
    {
        const String id = String (i + 1);
        steps[(size_t) i] = &make<SovSlider> (s, "seq" + id, id, true);
        stepOn[(size_t) i] = &make<SovKey> (s, "seqon" + id, "", sov::orange);
    }
    patView = &make<PatternView> (proc);
    // PLAY
    glide = SL ("glide", "Glide"); kbd = SL ("kbdtrack", "Kbd Track"); vel = SL ("velocity", "Velocidad");
    drift = SL ("drift", "Deriva"); bend = SL ("bendrange", "Bend");
    drift->setVisible (false);
    octave = CH ("octave", { "-2", "-1", "0", "+1", "+2" }, sov::yellow, "Octava");
    // FX
    drvOn = KY ("drvon", "On", sov::red); drive = SL ("drive", "Drive"); drvTone = SL ("drvtone", "Tono"); drvMix = SL ("drvmix", "Mezcla");
    modOn = KY ("modon", "On", sov::red); modType = CH ("modtype", { "Flanger", "Phaser", "Chorus" }, sov::cyan);
    modRate = SL ("modrate", "Rate"); modDepth = SL ("moddepth", "Depth"); modFb = SL ("modfb", "Feedback"); modMix = SL ("modmix", "Mezcla");
    dlyOn = KY ("dlyon", "On", sov::red); dlySync = KY ("dlysync", "Sync", sov::yellow); dlyPP = KY ("dlypp", "Ping-Pong", sov::white);
    dlyDiv = CH ("dlydiv", { "1/4", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T" }, sov::cyan);
    dlyTime = SL ("dlytime", "Tiempo"); dlyFb = SL ("dlyfb", "Feedback"); dlyTone = SL ("dlytone", "Tono"); dlyMix = SL ("dlymix", "Mezcla");
    revOn = KY ("revon", "On", sov::red); revSize = SL ("revsize", "TAMAÑO"); revDecay = SL ("revdecay", "Decay");
    revDamp = SL ("revdamp", "Damping"); revMix = SL ("revmix", "Mezcla");

    for (auto* sl : { mix1, mix2, mixN, mixExt, volume, initial }) sl->slider.getProperties().set ("accent", sov::red.toString());
    for (auto* st : steps) st->slider.getProperties().set ("accent", sov::orange.toString());


    // header
    refreshPresets();
    presetBox.onChange = [this]
    {
        const int i = presetBox.getSelectedId() - 1;
        if (i >= 0 && i != proc.getCurrentProgram()) proc.setCurrentProgram (i);
    };
    addAndMakeVisible (presetBox);
    for (auto* b : { &keysBtn, &advBtn, &arpBtn, &fxBtn })
    {
        b->setClickingTogglesState (false);
        addAndMakeVisible (b);
    }
    arpComps = { arpMode, arpRate, arpOct, arpLatch, arpGate, arpSwing, seqLen, patView, glide, kbd, vel, bend, octave, inGain, inThr, track, quant, inLamp };
    for (auto* c : steps) arpComps.push_back (c);
    for (auto* c : stepOn) arpComps.push_back (c);
    fxComps = { drvOn, drive, drvTone, drvMix, modOn, modType, modRate, modDepth, modFb, modMix,
                dlyOn, dlySync, dlyPP, dlyDiv, dlyTime, dlyFb, dlyTone, dlyMix, revOn, revSize, revDecay, revDamp, revMix };
    arpOpen = (bool) s.state.getProperty ("arpOpen", true);
    fxOpen = (bool) s.state.getProperty ("fxOpen", true);
    arpBtn.setTooltip ("Mostrar / ocultar el arpegiador, el secuenciador y la interpretacion");
    fxBtn.setTooltip ("Mostrar / ocultar los efectos");
    arpBtn.onClick = [this] { arpOpen = ! arpOpen; s.state.setProperty ("arpOpen", arpOpen, nullptr); resized(); if (onLayoutChange) onLayoutChange(); };
    fxBtn.onClick = [this] { fxOpen = ! fxOpen; s.state.setProperty ("fxOpen", fxOpen, nullptr); resized(); if (onLayoutChange) onLayoutChange(); };
    keysBtn.setTooltip ("Mostrar / ocultar el teclado");
    advBtn.setTooltip ("Advanced: analizador, EQ de seis bandas con filtros de salida, limitador / clipper");
    keysOpen = (bool) s.state.getProperty ("keysOpen", true);
    advOpen = (bool) s.state.getProperty ("advOpen", false);
    keysBtn.onClick = [this] { keysOpen = ! keysOpen; s.state.setProperty ("keysOpen", keysOpen, nullptr); resized(); if (onLayoutChange) onLayoutChange(); };
    advBtn.onClick = [this] { advOpen = ! advOpen; s.state.setProperty ("advOpen", advOpen, nullptr); resized(); if (onLayoutChange) onLayoutChange(); };

    keyboard.setAvailableRange (24, 96);
    keyboard.setLowestVisibleKey (36);
    keyboard.setOctaveForMiddleC (4);
    keyboard.setScrollButtonsVisible (true);
    keyboard.setColour (MidiKeyboardComponent::shadowColourId, Colours::black.withAlpha (0.4f));
    keyboard.setColour (MidiKeyboardComponent::keySeparatorLineColourId, Colour (0xff8f8b80));
    keyboard.setColour (MidiKeyboardComponent::upDownButtonBackgroundColourId, Colour (0xff0b0b0c));
    keyboard.setColour (MidiKeyboardComponent::upDownButtonArrowColourId, sov::ink);
    keyboard.setWantsKeyboardFocus (false);
    addChildComponent (keyboard);
    advPanel.getProperties().set ("accent", sov::red.toString());
    advPanel.setWaveView (true);
    addChildComponent (advPanel);

    setSize (kW, naturalHeight());
    timerCallback();
    startTimerHz (30);
}

TwoVcoPanel::~TwoVcoPanel() { setLookAndFeel (nullptr); }

void TwoVcoPanel::refreshPresets()
{
    presetBox.clear (dontSendNotification);
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i).toUpperCase(), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
}

void TwoVcoPanel::updateDim()
{
    const bool sync = s.getRawParameterValue ("dlysync")->load() > 0.5f;
    dlyTime->setAlpha (sync ? 0.35f : 1.0f);
    dlyDiv->setAlpha (sync ? 1.0f : 0.35f);
    const int am = (int) s.getRawParameterValue ("arpmode")->load();
    const bool seq = am == 6;
    patView->setVisible (arpOpen && am == 7);
    for (int i = 0; i < TwoVcoProcessor::kSteps; ++i) { steps[(size_t) i]->setVisible (arpOpen && am != 7); stepOn[(size_t) i]->setVisible (arpOpen && am != 7); }
    const int len = (int) s.getRawParameterValue ("seqlen")->load();
    for (int i = 0; i < TwoVcoProcessor::kSteps; ++i)
    {
        const float a = ! seq ? 0.35f : (i < len ? 1.0f : 0.45f);
        steps[(size_t) i]->setAlpha (a); stepOn[(size_t) i]->setAlpha (a);
    }
    const bool pwOn = s.getRawParameterValue ("v2wave")->load() > 0.5f;
    v2Pw->setAlpha (pwOn ? 1.0f : 0.45f); v2Pwm->setAlpha (pwOn ? 1.0f : 0.45f);
}

void TwoVcoPanel::timerCallback()
{
    envLamp->set (proc.envMeter.load());
    lfoLamp->set (0.5f + 0.5f * proc.lfoMeter.load());
    inLamp->set (juce::jlimit (0.0f, 1.0f, proc.inLevel.load() * 4.0f));
    const int st = (int) s.getRawParameterValue ("arpmode")->load() == 6 ? proc.currentStep.load() : -1;
    if (st != lastStep) { lastStep = st; repaint (seqStrip.expanded (4)); }
    if (presetBox.getSelectedId() != proc.getCurrentProgram() + 1) presetBox.setSelectedId (proc.getCurrentProgram() + 1, dontSendNotification);
    updateDim();
    keysBtn.getProperties().set ("on", keysOpen);
    advBtn.getProperties().set ("on", advOpen);
    arpBtn.getProperties().set ("on", arpOpen);
    fxBtn.getProperties().set ("on", fxOpen);
}

void TwoVcoPanel::box (Graphics& g, Rectangle<int> r, const String& t) const
{
    // a thin silkscreened frame with the title cut into the top line (as on the Formanta)
    const auto f = sov::title (15.0f).withExtraKerningFactor (0.14f);
    const float tw = (float) GlyphArrangement::getStringWidthInt (f, t.toUpperCase()) + 14.0f;
    auto rf = r.toFloat().reduced (0.5f);
    const float ty = rf.getY() + 9.0f;
    g.setColour (sov::ink.withAlpha (0.8f));
    const float tx = rf.getX() + 14.0f;
    g.drawLine (rf.getX(), ty, tx - 4.0f, ty, 1.2f);
    g.drawLine (tx + tw, ty, rf.getRight(), ty, 1.2f);
    g.drawLine (rf.getX(), ty, rf.getX(), rf.getBottom(), 1.2f);
    g.drawLine (rf.getRight(), ty, rf.getRight(), rf.getBottom(), 1.2f);
    g.drawLine (rf.getX(), rf.getBottom(), rf.getRight(), rf.getBottom(), 1.2f);
    g.setColour (sov::ink); g.setFont (f);
    g.drawText (t.toUpperCase(), Rectangle<float> (tx + 3.0f, rf.getY(), tw, 18.0f), Justification::centredLeft, false);
}

void TwoVcoPanel::paint (Graphics& g)
{
    // black enamel with a faint vertical sheen
    const int kTop = topHeight();
    if (auto& sk = Skin::get(); sk.ok())
    {
        // the rendered enamel: the window keeps its top part when rows are folded
        g.setOpacity (1.0f);
        g.drawImage (sk.panel, 0, 0, kW, kTop, 0, 0, sk.panel.getWidth(), jmin (sk.panel.getHeight(), kTop * 2));
    }
    else
    {
        g.setGradientFill (ColourGradient (Colour (0xff19191b), 0, 0, Colour (0xff0c0c0d), 0, (float) kTop, false));
        g.fillRect (0, 0, kW, kTop);
        Random rng (7);
        g.setColour (Colours::white.withAlpha (0.012f));
        for (int i = 0; i < 2600; ++i) g.fillRect ((float) rng.nextInt (kW), (float) rng.nextInt (kTop), 1.0f, 1.0f);
    }

    // logo: 2VC0 in the extended face, a red rule, the faux-Cyrillic line
    g.setColour (sov::ink);
    const auto logo = ui::Fonts::get().wide (34.0f);
    drawTracked (g, "2VC0", { 24.0f, 10.0f, 220.0f, 44.0f }, logo, 0.12f, Justification::centredLeft);
    g.setColour (sov::red); g.fillRect (196.0f, 30.0f, 140.0f, 3.0f);
    g.setColour (sov::ink.withAlpha (0.85f));
    // "SYNTHESIZEЯ" (the R mirrored)
    drawMirrored (g, "ANALOG SYNTHESIZER", sov::label (13.0f), { 196.0f, 50.0f }, 1.5f, { -1 });
    paintMakerLogo (g, { (float) kW - 150.0f, 12.0f, 130.0f, 42.0f });
    // the ends of the ESTADO dial
    g.setColour (sov::inkDim); g.setFont (sov::label (10.5f));
    g.drawText ("NUEVO", age->getX() - 34, 34, 44, 12, Justification::centredRight);
    g.drawText ("VIEJO", age->getRight() - 10, 34, 44, 12, Justification::centredLeft);

    for (auto& sec : sections) box (g, sec.r, sec.title);

    // sequencer step lamps
    if (arpOpen && ! seqStrip.isEmpty() && ! patView->isVisible())
    {
        const float w = (float) seqStrip.getWidth() / (float) TwoVcoProcessor::kSteps;
        for (int i = 0; i < TwoVcoProcessor::kSteps; ++i)
        {
            auto lamp = Rectangle<float> (7.0f, 7.0f).withCentre ({ seqStrip.getX() + w * (i + 0.5f), (float) seqStrip.getY() - 7.0f });
            g.setColour (Colour (0xff050505)); g.fillEllipse (lamp.expanded (1.5f));
            const bool on = i == lastStep;
            if (on) { g.setColour (sov::orange.withAlpha (0.4f)); g.fillEllipse (lamp.expanded (4.0f)); }
            g.setColour (on ? sov::orange.brighter (0.3f) : sov::orange.withMultipliedBrightness (0.25f)); g.fillEllipse (lamp);
        }
    }

    // keyboard bed
    if (keysOpen)
    {
        auto kb = Rectangle<int> (0, kTop, kW, kKeys);
        g.setGradientFill (ColourGradient (Colour (0xff0a0a0b), 0, (float) kb.getY(), Colour (0xff161618), 0, (float) kb.getBottom(), false));
        g.fillRect (kb);
        g.setColour (Colour (0xff2b2b2e)); g.fillRect (0, kTop, kW, 2);
    }
    // header buttons (lit when open)
    for (auto* b : { &arpBtn, &fxBtn, &keysBtn, &advBtn })
    {
        const bool on = (bool) b->getProperties()["on"];
        const Colour c = b == &keysBtn ? sov::yellow : b == &advBtn ? sov::cyan : b == &arpBtn ? sov::orange : sov::red;
        drawKeyCap (g, Rectangle<float> (40.0f, 22.0f).withCentre (b->getBounds().toFloat().withTrimmedBottom (18.0f).getCentre()), c, on, false);
        caption (g, b->getButtonText(), b->getBounds().toFloat().withTop ((float) b->getBottom() - 16.0f), 12.0f);
    }
}

void TwoVcoPanel::resized()
{
    sections.clear();
    const int M = 10, G = 6;
    auto content = [] (Rectangle<int> r) { return r.reduced (10, 0).withTrimmedTop (26).withTrimmedBottom (8); };
    auto row = [] (Rectangle<int> r, std::initializer_list<Component*> items)
    {
        const int w = r.getWidth() / (int) items.size();
        int x = r.getX();
        for (auto* c : items) { c->setBounds (x, r.getY(), w, r.getHeight()); x += w; }
    };
    auto add = [&] (Rectangle<int>& line, int w, const char* t) { auto r = line.removeFromLeft (w); line.removeFromLeft (G); sections.push_back ({ String::fromUTF8 (t), r }); return r; };

    // header
    age->setBounds (372, 0, 84, 64);
    presetBox.setBounds (480, 18, 290, 30);
    arpBtn.setBounds (800, 8, 90, 50);
    fxBtn.setBounds (895, 8, 90, 50);
    keysBtn.setBounds (990, 8, 90, 50);
    advBtn.setBounds (1085, 8, 100, 50);
    keysBtn.setAlpha (0.0f); advBtn.setAlpha (0.0f); arpBtn.setAlpha (0.0f); fxBtn.setAlpha (0.0f);   // drawn by the panel; the buttons only take clicks

    // ---- row 1: the voice
    auto r1 = Rectangle<int> (M, 72, kW - 2 * M, 262);
    {
        auto b = content (add (r1, 190, "LFO"));
        auto bottom = b.removeFromBottom (84);
        lfoWave->setBounds (bottom.removeFromTop (42));
        lfoRange->setBounds (bottom);
        auto top = b;
        lfoLamp->setBounds (top.removeFromRight (40).withHeight (40).translated (0, 6));
        row (top, { lfoAmt, lfoFreq });
    }
    {
        auto b = content (add (r1, 130, "VCO 1"));
        row (b.removeFromBottom (42), { v1Ar, v1Lfo });
        v1Tune->setBounds (b.withSizeKeepingCentre (b.getWidth(), jmin (b.getHeight(), 120)));
    }
    {
        auto b = content (add (r1, 240, "VCO 2"));
        auto bottom = b.removeFromBottom (84);
        auto l1 = bottom.removeFromTop (42);
        v2Wave->setBounds (l1.removeFromLeft (l1.getWidth() / 2));
        row (l1, { v2Sync, v2Pwm });
        row (bottom, { v2Ar, v2Lfo });
        v2Tune->setBounds (b.removeFromLeft (100).withSizeKeepingCentre (100, jmin (b.getHeight(), 116)));
        row (b, { v2Fine, v2Pw });
    }
    {
        auto b = content (add (r1, 196, "Mezclador"));
        row (b, { mix1, mix2, mixN, mixExt });
    }
    {
        auto b = content (add (r1, 210, "Filtro SV-VCF"));
        auto bottom = b.removeFromBottom (84);
        vcfMode->setBounds (bottom.removeFromTop (42).withSizeKeepingCentre (110, 42));
        row (bottom, { vcfAr, vcfLfo });
        row (b, { cutoff, q });
    }
    {
        auto b = content (add (r1, 210, "Envolvente AR"));
        auto bottom = b.removeFromBottom (84);
        auto l1 = bottom.removeFromTop (42);
        arMode->setBounds (l1.removeFromLeft (l1.getWidth() * 2 / 3));
        repeat->setBounds (l1);
        oneShot->setBounds (bottom.withSizeKeepingCentre (100, 42));
        envLamp->setBounds (b.removeFromRight (36).withHeight (40).translated (0, 6));
        row (b, { attack, release, arAmt });
    }
    {
        auto b = content (add (r1, r1.getWidth(), "VCA"));
        row (b.removeFromBottom (42), { vcaAr, vcaLfo });
        row (b, { initial, volume });
    }

    // ---- row 2: ARP / SEQ and playing
    int rowY = 342;
    for (auto* c : arpComps) c->setVisible (arpOpen);
    for (auto* c : fxComps) c->setVisible (fxOpen);
    auto r2 = Rectangle<int> (M, rowY, kW - 2 * M, 206);
    if (arpOpen) rowY += 214;
    else r2 = r2.withY (-2000);
    {
        auto b = content (add (r2, 860, "Arpegiador / Secuenciador"));
        auto left = b.removeFromLeft (336);
        arpMode->setBounds (left.removeFromTop (44));
        left.removeFromTop (8);
        arpRate->setBounds (left.removeFromTop (44));
        left.removeFromTop (8);
        auto l3 = left.removeFromTop (44);
        arpLatch->setBounds (l3.removeFromRight (60));
        arpOct->setBounds (l3);
        b.removeFromLeft (12);
        row (b.removeFromLeft (138), { arpGate, arpSwing, seqLen });
        b.removeFromLeft (10);
        b.removeFromTop (14);
        seqStrip = b;
        patView->setBounds (b.withTrimmedTop (-14));
        const int w = b.getWidth() / TwoVcoProcessor::kSteps;
        for (int i = 0; i < TwoVcoProcessor::kSteps; ++i)
        {
            auto c = Rectangle<int> (b.getX() + i * w, b.getY(), w, b.getHeight());
            stepOn[(size_t) i]->setBounds (c.removeFromBottom (24));
            steps[(size_t) i]->setBounds (c);
        }
    }
    {
        auto b = content (add (r2, 214, "Guitarra / Bajo In"));
        track->setBounds (b.removeFromBottom (44));
        b.removeFromBottom (4);
        auto col = b.removeFromRight (66);
        inLamp->setBounds (col.removeFromTop (44));
        quant->setBounds (col.removeFromBottom (44));
        row (b, { inGain, inThr });
    }
    {
        auto b = content (add (r2, r2.getWidth(), "INTERPRETACIÓN"));
        octave->setBounds (b.removeFromBottom (44));
        b.removeFromBottom (4);
        row (b, { glide, kbd, vel, bend });
    }

    // ---- row 3: effects
    auto r3 = Rectangle<int> (M, rowY, kW - 2 * M, 196);
    if (fxOpen) rowY += 204;
    else r3 = r3.withY (-2000);
    {
        auto b = content (add (r3, 250, "DISTORSIÓN"));
        drvOn->setBounds (b.removeFromLeft (52).withHeight (44));
        row (b, { drive, drvTone, drvMix });
    }
    {
        auto b = content (add (r3, 360, "MODULACIÓN"));
        auto bottom = b.removeFromBottom (44);
        modOn->setBounds (bottom.removeFromLeft (60));
        modType->setBounds (bottom);
        row (b, { modRate, modDepth, modFb, modMix });
    }
    {
        auto b = content (add (r3, 430, "Delay"));
        auto bottom = b.removeFromBottom (44);
        dlyPP->setBounds (bottom.removeFromLeft (66));
        dlyDiv->setBounds (bottom);
        auto keys = b.removeFromLeft (66);
        dlyOn->setBounds (keys.removeFromTop (44));
        dlySync->setBounds (keys.removeFromTop (44));
        row (b, { dlyTime, dlyFb, dlyTone, dlyMix });
    }
    {
        auto b = content (add (r3, r3.getWidth(), "Reverb"));
        revOn->setBounds (b.removeFromLeft (52).withHeight (44));
        row (b, { revSize, revDecay, revDamp, revMix });
    }

    int y = topHeight();
    keyboard.setVisible (keysOpen);
    if (keysOpen)
    {
        keyboard.setBounds (Rectangle<int> (0, y, kW, kKeys).reduced (20, 14).withTrimmedTop (4));
        keyboard.setKeyWidth ((float) keyboard.getWidth() / 36.0f);
        y += kKeys;
    }
    advPanel.setVisible (advOpen);
    if (advOpen) advPanel.setBounds (0, y, kW, kAdv);
    updateDim();
    setSize (kW, naturalHeight());
}

// ================================================================ editor
TwoVcoEditor::TwoVcoEditor (TwoVcoProcessor& p) : AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.onLayoutChange = [this] { applyLayout (true); };
    setResizable (true, true);
    setConstrainer (&constrainer);
    const float sc = (float) proc.apvts.state.getProperty ("uiScale", 0.8f);
    applyScale (sc);
}

TwoVcoEditor::~TwoVcoEditor() = default;

// the usable screen: the display the editor is on (or the main one before it is shown), less room for the
// host's title bar. The editor never asks for more than this, so hosts (Live clamps plugin windows to the
// screen) never have to fight our fixed aspect ratio.
Rectangle<int> TwoVcoEditor::screenArea() const
{
    auto& displays = Desktop::getInstance().getDisplays();
    const Displays::Display* d = isShowing() ? displays.getDisplayForRect (getScreenBounds()) : displays.getPrimaryDisplay();
    if (d == nullptr) return { 0, 0, 1440, 900 };
    return d->userArea.withTrimmedTop (60).reduced (10, 0);
}

float TwoVcoEditor::maxScale() const
{
    const auto area = screenArea();
    const float fit = jmin ((float) area.getWidth() / (float) TwoVcoPanel::kW, (float) area.getHeight() / (float) panel.naturalHeight());
    return jlimit (0.3f, 2.0f, fit);
}

void TwoVcoEditor::applyScale (float sc)
{
    const int h = panel.naturalHeight();
    const float hi = maxScale();
    const float lo = jmin (0.5f, hi);
    sc = jlimit (lo, hi, sc);
    adjusting = true;
    constrainer.setFixedAspectRatio ((double) TwoVcoPanel::kW / h);
    constrainer.setSizeLimits (roundToInt (TwoVcoPanel::kW * lo), roundToInt (h * lo), roundToInt (TwoVcoPanel::kW * hi), roundToInt (h * hi));
    setSize (roundToInt (TwoVcoPanel::kW * sc), roundToInt (h * sc));
    adjusting = false;
    resized();
}

void TwoVcoEditor::applyLayout (bool)
{
    // folding keeps the width when it fits; unfolding shrinks the whole panel if it would leave the screen
    applyScale ((float) getWidth() / (float) TwoVcoPanel::kW);
}

void TwoVcoEditor::resized()
{
    // fit the design panel inside whatever size the host gave us, centred, without ever resizing back:
    // answering a host resize with another setSize is what made the window flicker in Live
    const int h = panel.naturalHeight();
    const float sc = jmax (0.1f, jmin ((float) getWidth() / (float) TwoVcoPanel::kW, (float) getHeight() / (float) h));
    const float ox = 0.5f * ((float) getWidth() - TwoVcoPanel::kW * sc);
    const float oy = 0.5f * ((float) getHeight() - h * sc);
    panel.setBounds (0, 0, TwoVcoPanel::kW, h);
    panel.setTransform (AffineTransform::scale (sc).translated (jmax (0.0f, ox), jmax (0.0f, oy)));
    if (! adjusting && std::abs (sc - lastScale) > 0.002f) proc.apvts.state.setProperty ("uiScale", sc, nullptr);
    lastScale = sc;
}
