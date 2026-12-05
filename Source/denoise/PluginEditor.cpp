#include "PluginEditor.h"
#include "BinaryData.h"

using namespace zurra;

namespace
{
juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

constexpr float kMinF = 20.0f, kMaxF = 20000.0f;
constexpr float kTopDb = -10.0f, kBotDb = -120.0f;
constexpr float kGrMax = 48.0f;
const float kFftOffsetDb = 20.0f * std::log10 ((float) casa::SpectralDenoiser::kFFT / 4.0f);
constexpr float kA0 = juce::MathConstants<float>::pi * 1.25f;
constexpr float kA1 = juce::MathConstants<float>::pi * 2.75f;

juce::String freqLabel (float f)
{
    if (f >= 10000.0f) return juce::String (juce::roundToInt (f / 1000.0f)) + "k";
    if (f >= 1000.0f) return juce::String (f / 1000.0f, 1) + "k";
    return juce::String ((int) std::round (f));
}

// Rótulo al estilo ZURR4 / HON3Y: letra blanca, contorno negro y sombra contorneada desplazada
void drawWordmark (juce::Graphics& g, const juce::Font& f, const juce::String& text,
                   juce::Rectangle<float> area, float shear, bool centred)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (f, text, 0.0f, 0.0f);
    juce::Path p;
    ga.createPath (p);
    p.applyTransform (juce::AffineTransform::shear (-shear, 0.0f));
    auto pb = p.getBounds();
    const float s = juce::jmin (area.getWidth() / pb.getWidth(), area.getHeight() / pb.getHeight());
    p.applyTransform (juce::AffineTransform::translation (-pb.getX(), -pb.getY()).scaled (s));
    pb = p.getBounds();
    const float dx = centred ? area.getCentreX() - pb.getWidth() * 0.5f : area.getX();
    p.applyTransform (juce::AffineTransform::translation (dx, area.getCentreY() - pb.getHeight() * 0.5f));

    const float h = pb.getHeight(), off = h * 0.075f;
    juce::Path sh (p);
    sh.applyTransform (juce::AffineTransform::translation (off, off));
    g.setColour (juce::Colour (0xff0a0a0a));
    g.fillPath (sh);
    g.setColour (juce::Colours::white.withAlpha (0.92f));
    g.strokePath (sh, juce::PathStrokeType (juce::jmax (1.0f, h * 0.022f)));
    g.setColour (juce::Colour (0xff0a0a0a));
    g.strokePath (p, juce::PathStrokeType (h * 0.07f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (juce::Colours::white);
    g.fillPath (p);
}
} // namespace

// =================================================================== Fonts
Fonts::Fonts()
{
    anton    = juce::Typeface::createSystemTypefaceFor (BinaryData::AntonRegular_ttf, BinaryData::AntonRegular_ttfSize);
    medium   = juce::Typeface::createSystemTypefaceFor (BinaryData::FiraSansMedium_ttf, BinaryData::FiraSansMedium_ttfSize);
    semibold = juce::Typeface::createSystemTypefaceFor (BinaryData::FiraSansSemiBold_ttf, BinaryData::FiraSansSemiBold_ttfSize);
}
juce::Font Fonts::logo (float h) const  { return juce::Font (juce::FontOptions().withTypeface (anton).withHeight (h)); }
juce::Font Fonts::label (float h, float k) const
{
    return juce::Font (juce::FontOptions().withTypeface (semibold).withHeight (h)).withExtraKerningFactor (k);
}
juce::Font Fonts::value (float h) const { return juce::Font (juce::FontOptions().withTypeface (medium).withHeight (h)); }

// =================================================================== LookAndFeel
zurra::LookAndFeel::LookAndFeel()
{
    setDefaultSansSerifTypeface (fonts->medium);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

void zurra::LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                           float a0, float a1, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float size = juce::jmin (area.getWidth(), area.getHeight());
    const auto c = area.getCentre();
    const float ang = a0 + pos * (a1 - a0);

    if (s.getComponentID() == "big")
    {
        // Numeración 0-10
        g.setColour (col::text);
        g.setFont (fonts->value (size * 0.085f));
        for (int i = 0; i <= 10; ++i)
        {
            const float a = a0 + (float) i / 10.0f * (a1 - a0);
            const auto p = c.getPointOnCircumference (size * 0.435f, a);
            g.drawText (juce::String (i), juce::Rectangle<float> (24.0f, 16.0f).withCentre (p), juce::Justification::centred);
        }

        const float R = size * 0.285f;
        juce::Path skirt;
        const int teeth = 26;
        for (int j = 0; j <= 720; ++j)
        {
            const float t = (float) j / 720.0f * juce::MathConstants<float>::twoPi;
            const float rr = R * (1.0f + 0.035f * std::cos ((float) teeth * t));
            const juce::Point<float> pt (c.x + rr * std::sin (t), c.y - rr * std::cos (t));
            if (j == 0) skirt.startNewSubPath (pt); else skirt.lineTo (pt);
        }
        skirt.closeSubPath();
        juce::DropShadow (juce::Colours::black.withAlpha (0.75f), (int) (R * 0.45f), { 0, (int) (R * 0.12f) }).drawForPath (g, skirt);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3b3b), c.x, c.y - R,
                                                 juce::Colour (0xff060606), c.x, c.y + R, false));
        g.fillPath (skirt);
        g.setColour (juce::Colours::black);
        g.strokePath (skirt, juce::PathStrokeType (1.0f));

        // Marca blanca en el faldón
        g.setColour (juce::Colours::white);
        g.drawLine ({ c.getPointOnCircumference (R * 0.70f, ang), c.getPointOnCircumference (R * 0.90f, ang) }, R * 0.07f);

        // Tapa metálica cepillada
        const float cr = R * 0.60f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff5f5f5), c.x - cr * 0.35f, c.y - cr * 0.35f,
                                                 juce::Colour (0xff8c8c8c), c.x + cr, c.y + cr, true));
        g.fillEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2);
        for (int k = 0; k < 36; ++k)
        {
            const float a = (float) k / 36.0f * juce::MathConstants<float>::twoPi;
            g.setColour ((k % 2 ? juce::Colours::black : juce::Colours::white).withAlpha (0.045f));
            g.drawLine ({ c, c.getPointOnCircumference (cr * 0.98f, a) }, cr * 0.09f);
        }
        g.setColour (juce::Colour (0xff5e5e5e));
        g.drawEllipse (c.x - cr, c.y - cr, cr * 2, cr * 2, 1.0f);

        // Puntero
        g.setColour (juce::Colour (0xff111111));
        juce::Path ptr;
        ptr.startNewSubPath (c);
        ptr.lineTo (c.getPointOnCircumference (cr * 0.92f, ang));
        g.strokePath (ptr, juce::PathStrokeType (R * 0.085f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        return;
    }

    // ---- Mando pequeño con arco azul ----
    const float R = size * 0.42f;
    juce::Path trackArc, valArc;
    trackArc.addCentredArc (c.x, c.y, R, R, 0.0f, a0, a1, true);
    valArc.addCentredArc (c.x, c.y, R, R, 0.0f, a0, ang, true);
    const juce::PathStrokeType st (size * 0.045f, juce::PathStrokeType::curved, juce::PathStrokeType::butt);
    g.setColour (col::track);
    g.strokePath (trackArc, st);
    g.setColour (col::blue);
    g.strokePath (valArc, st);

    const float br = R * 0.84f;
    juce::Path body;
    body.addEllipse (c.x - br, c.y - br, br * 2, br * 2);
    juce::DropShadow (juce::Colours::black.withAlpha (0.6f), (int) (br * 0.4f), { 0, (int) (br * 0.1f) }).drawForPath (g, body);
    g.setColour (juce::Colour (0xff111214));
    g.fillPath (body);
    g.setColour (juce::Colour (0xff3d4047));
    for (int k = 0; k < 48; ++k)
    {
        const float a = (float) k / 48.0f * juce::MathConstants<float>::twoPi;
        g.drawLine ({ c.getPointOnCircumference (br * 0.80f, a), c.getPointOnCircumference (br * 0.97f, a) }, 1.1f);
    }
    const float fr = br * 0.74f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff383b42), c.x, c.y - fr,
                                             juce::Colour (0xff141518), c.x, c.y + fr, false));
    g.fillEllipse (c.x - fr, c.y - fr, fr * 2, fr * 2);
    g.setColour (juce::Colours::white);
    juce::Path ptr;
    ptr.startNewSubPath (c.getPointOnCircumference (fr * 0.35f, ang));
    ptr.lineTo (c.getPointOnCircumference (fr * 0.90f, ang));
    g.strokePath (ptr, juce::PathStrokeType (size * 0.04f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void zurra::LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&,
                                               bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const float rad = 7.0f;
    if (b.getComponentID() == "learn" && b.getToggleState())
    {
        const float pulse = (float) b.getProperties().getWithDefault ("pulse", 1.0);
        juce::DropShadow (col::red.withAlpha (0.25f + 0.45f * pulse), 20, {}).drawForRectangle (g, r.toNearestInt());
        g.setGradientFill (juce::ColourGradient (col::red.brighter (0.1f), 0, r.getY(), col::red.darker (0.45f), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
    }
    else
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (hi ? 0xff2a2d33 : 0xff25282d), 0, r.getY(),
                                                 juce::Colour (0xff1d1f23), 0, r.getBottom(), false));
        g.fillRoundedRectangle (r, rad);
        g.setColour (juce::Colour (hi ? 0xff50545c : 0xff3c4047));
        g.drawRoundedRectangle (r.reduced (0.5f), rad, 1.2f);
    }
    if (down) { g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (r, rad); }
}

void zurra::LookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setColour (col::text);
    g.setFont (fonts->label (b.getComponentID() == "learn" ? 17.0f : 15.0f, 0.2f));
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred);
}

void zurra::LookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hi, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    const float rad = r.getHeight() * 0.5f;
    g.setColour (on ? col::blue : juce::Colour (hi ? 0xff464a51 : 0xff3a3d43));
    g.fillRoundedRectangle (r, rad);
    const float d = r.getHeight() - 6.0f;
    const float tx = on ? r.getRight() - 3.0f - d : r.getX() + 3.0f;
    juce::Path thumb;
    thumb.addEllipse (tx, r.getY() + 3.0f, d, d);
    juce::DropShadow (juce::Colours::black.withAlpha (0.35f), 4, { 0, 1 }).drawForPath (g, thumb);
    g.setColour (juce::Colours::white);
    g.fillPath (thumb);
}

// =================================================================== SpectrumView
float zurra::SpectrumView::freqToX (float f, float w) const
{
    return w * std::log (f / kMinF) / std::log (kMaxF / kMinF);
}

void zurra::SpectrumView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float w = b.getWidth(), h = b.getHeight();
    const float plotH = h - 24.0f;

    g.setColour (col::screen);
    g.fillRoundedRectangle (b, 4.0f);
    g.saveState();
    g.reduceClipRegion (getLocalBounds());

    g.setFont (fonts->value (12.0f));
    for (int fi : { 30, 50, 100, 200, 300, 500, 1000, 2000, 3000, 5000, 10000 })
    {
        const float f = (float) fi;
        const float x = freqToX (f, w);
        g.setColour (col::grid);
        g.drawVerticalLine ((int) x, 0.0f, plotH);
        if (fi == 30 || fi == 100 || fi == 300 || fi == 1000 || fi == 3000 || fi == 10000)
        {
            g.setColour (col::label);
            g.drawText (freqLabel (f) + (fi >= 1000 ? "Hz" : " Hz"), (int) x - 30, (int) plotH + 5, 60, 14, juce::Justification::centred);
        }
    }
    auto dbToY = [&] (float db) { return plotH * (kTopDb - db) / (kTopDb - kBotDb); };
    for (int db = -30; db >= -110; db -= 20)
    {
        const float y = dbToY ((float) db);
        g.setColour (col::grid);
        g.drawHorizontalLine ((int) y, 0.0f, w);
        g.setColour (col::dim);
        g.drawText (juce::String (db), (int) w - 38, (int) y - 14, 32, 13, juce::Justification::right);
    }

    const double sr = proc.uiSampleRate.load();
    const int N = casa::SpectralDenoiser::kFFT, bins = casa::SpectralDenoiser::kBins;
    auto& dn = proc.denoiser;
    const float lnRange = std::log (kMaxF / kMinF);

    auto curve = [&] (auto getDb) -> std::vector<juce::Point<float>>
    {
        std::vector<juce::Point<float>> pts;
        const float step = 2.0f;
        for (float x = 0.0f; x <= w; x += step)
        {
            const float f0 = kMinF * std::exp (lnRange * x / w);
            const float f1 = kMinF * std::exp (lnRange * (x + step) / w);
            const float k0 = (float) (f0 * N / sr), k1 = (float) (f1 * N / sr);
            float v;
            if ((int) k1 - (int) k0 < 1)
            {
                const int k = juce::jlimit (1, bins - 2, (int) k0);
                const float t = juce::jlimit (0.0f, 1.0f, k0 - (float) k);
                v = getDb (k) * (1.0f - t) + getDb (k + 1) * t;
            }
            else
            {
                v = -1e9f;
                for (int k = juce::jmax (1, (int) k0); k <= juce::jmin (bins - 1, (int) k1); ++k)
                    v = juce::jmax (v, getDb (k));
            }
            pts.push_back ({ x, v });
        }
        return pts;
    };

    // Entrada
    {
        auto pts = curve ([&] (int k) { return dn.dispInputDb[(size_t) k].load (std::memory_order_relaxed) - kFftOffsetDb; });
        juce::Path line, fill;
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const float y = juce::jlimit (0.0f, plotH, dbToY (pts[i].y));
            if (i == 0) { line.startNewSubPath (pts[i].x, y); fill.startNewSubPath (pts[i].x, plotH); }
            else line.lineTo (pts[i].x, y);
            fill.lineTo (pts[i].x, y);
        }
        fill.lineTo (w, plotH); fill.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.13f), 0, 0,
                                                 juce::Colours::white.withAlpha (0.02f), 0, plotH, false));
        g.fillPath (fill);
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.strokePath (line, juce::PathStrokeType (1.0f));
    }

    if (proc.uiHasProfile.load())
    {
        // Huella del ruido
        auto pts = curve ([&] (int k) { return dn.dispNoiseDb[(size_t) k].load (std::memory_order_relaxed) - kFftOffsetDb; });
        juce::Path line;
        for (size_t i = 0; i < pts.size(); ++i)
        {
            const float y = juce::jlimit (0.0f, plotH, dbToY (pts[i].y));
            if (i == 0) line.startNewSubPath (pts[i].x, y); else line.lineTo (pts[i].x, y);
        }
        g.setColour (col::amber);
        g.strokePath (line, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Reducción (azul, desde arriba)
        const float grH = plotH * 0.40f;
        auto gp = curve ([&] (int k)
        {
            return -20.0f * std::log10 (juce::jmax (1.0e-6f, dn.dispGain[(size_t) k].load (std::memory_order_relaxed)));
        });
        juce::Path gl, gf;
        gf.startNewSubPath (0.0f, 0.0f);
        for (size_t i = 0; i < gp.size(); ++i)
        {
            const float y = grH * juce::jmin (gp[i].y, kGrMax) / kGrMax;
            if (i == 0) gl.startNewSubPath (gp[i].x, y); else gl.lineTo (gp[i].x, y);
            gf.lineTo (gp[i].x, y);
        }
        gf.lineTo (w, 0.0f); gf.closeSubPath();
        g.setColour (col::blue.withAlpha (0.10f));
        g.fillPath (gf);
        g.setColour (col::blue);
        g.strokePath (gl, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Tonos detectados
        float lastX = -100.0f;
        for (int k = 1; k < bins; ++k)
        {
            if (! dn.isTonal (k) || dn.isTonal (k - 1)) continue;
            int e = k;
            while (e + 1 < bins && dn.isTonal (e + 1)) ++e;
            const int c = (k + e) / 2;
            k = e;
            const float f = (float) (c * sr / N);
            if (f < kMinF || f > kMaxF) continue;
            const float x = freqToX (f, w);
            const float y = juce::jlimit (30.0f, plotH - 4.0f, dbToY (dn.dispNoiseDb[(size_t) c].load() - kFftOffsetDb));
            g.setColour (juce::Colours::white);
            g.fillEllipse (x - 4.0f, y - 4.0f, 8.0f, 8.0f);
            if (x - lastX > 40.0f)
            {
                juce::Rectangle<float> tag (x - 22.0f, y - 27.0f, 44.0f, 17.0f);
                g.setColour (col::amber);
                g.fillRoundedRectangle (tag, 4.0f);
                g.setColour (juce::Colour (0xff1a1206));
                g.setFont (fonts->label (11.5f, 0.02f));
                g.drawText (freqLabel (f), tag, juce::Justification::centred);
                lastX = x;
            }
        }
    }

    // Leyenda
    {
        auto leg = juce::Rectangle<float> (12.0f, plotH - 22.0f, 400.0f, 16.0f);
        g.setFont (fonts->label (11.0f, 0.15f));
        auto item = [&] (juce::Colour c, const juce::String& t, float wid)
        {
            g.setColour (c);
            g.fillRoundedRectangle (leg.getX(), leg.getCentreY() - 1.5f, 14.0f, 3.0f, 1.5f);
            g.setColour (col::label);
            g.drawText (t, leg.withTrimmedLeft (20.0f), juce::Justification::centredLeft);
            leg.removeFromLeft (wid);
        };
        item (juce::Colours::white.withAlpha (0.6f), "INPUT", 76.0f);
        item (col::amber, "NOISE PRINT", 124.0f);
        item (col::blue, "REDUCTION", 110.0f);
    }

    g.restoreState();
    g.setColour (juce::Colour (0xff34363b));
    g.drawRoundedRectangle (b.reduced (0.5f), 4.0f, 1.0f);
}

// =================================================================== Content
namespace layout
{
    const juce::Rectangle<int> topBar      (0, 0, Content::W, 104);
    const juce::Rectangle<int> logoArea    (34, 22, 190, 60);
    const juce::Rectangle<int> statusBox   (420, 30, 440, 46);
    const juce::Rectangle<int> plate       (26, 124, 1228, 316);
    const juce::Rectangle<int> spec        (52, 148, 652, 268);
    const juce::Point<int>     redC        (812, 258), thrC (972, 258);
    const juce::Point<int>     outC        (1188, 52);
    const juce::Rectangle<int> brand       (1080, 150, 174, 264);
    const juce::Point<float>   led         (1167.0f, 352.0f);
    const juce::Rectangle<int> panelLearn  (26, 470, 420, 190);
    const juce::Rectangle<int> panelSpec   (462, 470, 380, 190);
    const juce::Rectangle<int> panelMon    (858, 470, 396, 190);
    const juce::Point<int>     smoC        (572, 590), tonC (732, 590);
    const juce::Rectangle<int> grMeter     (1206, 528, 14, 92);
}

Content::Content (DenoiseProcessor& p) : proc (p), spectrum (p)
{
    setLookAndFeel (&lnf);

    // Textura tipo tolex
    tolex = juce::Image (juce::Image::RGB, 192, 192, false);
    {
        juce::Random rnd (1234);
        for (int y = 0; y < 192; ++y)
            for (int x = 0; x < 192; ++x)
            {
                int v = 25 + rnd.nextInt (9) - 4;
                if (rnd.nextFloat() < 0.18f) v -= 9;
                if (rnd.nextFloat() < 0.06f) v += 10;
                tolex.setPixelAt (x, y, juce::Colour::greyLevel ((float) juce::jlimit (0, 255, v) / 255.0f));
            }
    }

#if ZURRA_HAS_LOGO
    logo = juce::Drawable::createFromImageData (BinaryData::zurralogo_bin, BinaryData::zurralogo_binSize);
#endif

    addAndMakeVisible (spectrum);
    setupSlider (reduction, "reduction", true,  aRed);
    setupSlider (threshold, "threshold", true,  aThr);
    setupSlider (smoothing, "smoothing", false, aSmo);
    setupSlider (tones,     "tones",     false, aTon);
    setupSlider (output,    "output",    false, aOut);

    learnButton.setComponentID ("learn");
    learnButton.setClickingTogglesState (true);
    clearButton.setButtonText ("CLEAR");
    clearButton.onClick = [this] { proc.requestClearProfile(); };
    for (auto* b : { (juce::Button*) &learnButton, (juce::Button*) &clearButton, (juce::Button*) &deltaToggle })
    {
        b->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        addAndMakeVisible (b);
    }
    aLearn = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "learn", learnButton);
    aDelta = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "delta", deltaToggle);
    deltaToggle.onStateChange = [this] { repaint (layout::panelMon); };

    setSize (W, H);
    timerCallback();
    startTimerHz (30);
}

Content::~Content()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void Content::setupSlider (juce::Slider& s, const juce::String& id, bool big,
                           std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& att)
{
    s.setComponentID (big ? "big" : "small");
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    s.setRotaryParameters (kA0, kA1, true);
    s.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    s.setMouseDragSensitivity (big ? 260 : 200);
    addAndMakeVisible (s);
    att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, s);
    if (auto* prm = proc.apvts.getParameter (id))
        s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    s.onValueChange = [this] { repaint(); };
}

float Content::averageReductionDb() const
{
    if (! proc.uiHasProfile.load()) return 0.0f;
    const double sr = proc.uiSampleRate.load();
    const int N = casa::SpectralDenoiser::kFFT;
    double sum = 0; int n = 0;
    for (int k = (int) (200.0 * N / sr); k < juce::jmin (casa::SpectralDenoiser::kBins, (int) (16000.0 * N / sr)); ++k)
    {
        sum += -20.0 * std::log10 (juce::jmax (1.0e-6f, proc.denoiser.dispGain[(size_t) k].load()));
        ++n;
    }
    return n ? (float) (sum / n) : 0.0f;
}

void Content::drawKnobCaption (juce::Graphics& g, const juce::Slider& s, const juce::String& name,
                               const juce::String& value, bool big)
{
    const auto b = s.getBounds().toFloat();
    if (big)
    {
        g.setColour (col::text);
        g.setFont (fonts->label (18.0f, 0.08f));
        g.drawText (name, juce::Rectangle<float> (b.getCentreX() - 90, b.getBottom() - 8, 180, 22), juce::Justification::centred);
        g.setColour (col::dim);
        g.setFont (fonts->value (14.0f));
        g.drawText (value, juce::Rectangle<float> (b.getCentreX() - 90, b.getBottom() + 15, 180, 18), juce::Justification::centred);
    }
    else
    {
        g.setColour (col::label);
        g.setFont (fonts->label (14.0f, 0.22f));
        g.drawText (name, juce::Rectangle<float> (b.getCentreX() - 80, b.getY() - 22, 160, 18), juce::Justification::centred);
        g.setColour (col::text);
        g.setFont (fonts->value (16.0f));
        g.drawText (value, juce::Rectangle<float> (b.getCentreX() - 80, b.getBottom() + 2, 160, 20), juce::Justification::centred);
    }
}

void Content::paint (juce::Graphics& g)
{
    using namespace layout;
    g.fillAll (juce::Colour (0xff141518));

    // ---- Zona central texturada ----
    g.setTiledImageFill (tolex, 0, 0, 1.0f);
    g.fillRect (0, topBar.getBottom(), W, 346);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (0, topBar.getBottom(), W, 2);

    // ---- Barra superior ----
    g.setColour (col::bar);
    g.fillRect (topBar);
    g.setColour (col::barLine);
    g.fillRect (0, topBar.getBottom() - 1, W, 1);

    if (logo != nullptr)
        logo->drawWithin (g, logoArea.toFloat(), juce::RectanglePlacement::xLeft | juce::RectanglePlacement::yMid, 1.0f);
    else
        drawWordmark (g, fonts->logo (80.0f), "ZURR4", logoArea.toFloat().reduced (8.0f, 4.0f), 0.0f, true);

    g.setColour (juce::Colour (0xff2c2f35));
    g.fillRoundedRectangle (262.0f, 26.0f, 4.0f, 54.0f, 2.0f);
    g.fillRoundedRectangle (1110.0f, 26.0f, 4.0f, 54.0f, 2.0f);
    g.fillRoundedRectangle (1262.0f, 26.0f, 4.0f, 54.0f, 2.0f);

    // Caja de estado (estilo selector de presets)
    {
        auto r = statusBox.toFloat();
        g.setColour (juce::Colour (0xff22252a));
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (juce::Colour (0xff363a41));
        g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.2f);

        juce::String t; juce::Colour dot;
        const int nt = proc.uiNumTones.load();
        if (learnButton.getToggleState())  { t = u8 ("Listening\xe2\x80\xa6  ") + juce::String (proc.uiLearnedSeconds.load(), 1) + " s"; dot = col::red; }
        else if (proc.uiHasProfile.load()) { t = u8 ("Noise Print  \xc2\xb7  ") + juce::String (nt) + (nt == 1 ? " tone" : " tones"); dot = col::amber; }
        else                               { t = "No Noise Print"; dot = juce::Colour (0xff50545b); }
        g.setColour (dot);
        g.fillEllipse (r.getX() + 20, r.getCentreY() - 4.5f, 9, 9);
        g.setColour (col::text);
        g.setFont (fonts->value (19.0f));
        g.drawText (t, r.withTrimmedLeft (44).withTrimmedRight (20), juce::Justification::centredLeft);
    }
    drawKnobCaption (g, output, "OUTPUT", juce::String (output.getValue(), 1) + " dB", false);

    // ---- Placa principal ----
    {
        auto pr = plate.toFloat();
        juce::DropShadow (juce::Colours::black.withAlpha (0.8f), 24, { 0, 6 }).drawForRectangle (g, plate);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d1d1d), 0, pr.getY(), juce::Colour (0xff141414), 0, pr.getBottom(), false));
        g.fillRoundedRectangle (pr, 12.0f);
        g.setColour (col::plateBd);
        g.drawRoundedRectangle (pr.reduced (1.5f), 12.0f, 3.0f);

        g.setColour (col::amber);
        g.fillRect (730.0f, 410.0f, 324.0f, 2.0f);
        g.setColour (juce::Colour (0xff34363b));
        g.fillRect ((float) brand.getX(), (float) brand.getY(), 1.0f, (float) brand.getHeight());

        // Marca del producto
        auto br = brand.toFloat().withTrimmedLeft (12.0f);
        drawWordmark (g, fonts->logo (90.0f), "DENOISE", { br.getX() + 15, 198.0f, br.getWidth() - 30, 58.0f }, 0.12f, true);
        g.setColour (col::amber);
        g.setFont (fonts->label (12.5f, 0.32f));
        g.drawText ("SPECTRAL", juce::Rectangle<float> (br.getX(), 276.0f, br.getWidth(), 18.0f), juce::Justification::centred);
        g.drawText ("NOISE REDUCER", juce::Rectangle<float> (br.getX(), 296.0f, br.getWidth(), 18.0f), juce::Justification::centred);

        // LED de la huella
        const bool learning = learnButton.getToggleState();
        const bool active = proc.uiHasProfile.load();
        const juce::Colour lc = learning ? col::red : col::amber;
        const float lit = learning ? (0.35f + 0.65f * pulse) : (active ? 1.0f : 0.0f);
        const float lr = 11.0f;
        g.setColour (juce::Colour (0xff2e2e2e));
        g.fillEllipse (led.x - lr - 4, led.y - lr - 4, (lr + 4) * 2, (lr + 4) * 2);
        g.setColour (juce::Colour (0xff0c0c0c));
        g.drawEllipse (led.x - lr - 4, led.y - lr - 4, (lr + 4) * 2, (lr + 4) * 2, 1.2f);
        if (lit > 0.01f)
        {
            g.setGradientFill (juce::ColourGradient (lc.withAlpha (0.45f * lit), led.x, led.y,
                                                     lc.withAlpha (0.0f), led.x + lr * 3.2f, led.y, true));
            g.fillEllipse (led.x - lr * 3.2f, led.y - lr * 3.2f, lr * 6.4f, lr * 6.4f);
        }
        g.setGradientFill (juce::ColourGradient (lc.brighter (0.6f).interpolatedWith (juce::Colour (0xff3a2b14), 1.0f - lit),
                                                 led.x - lr * 0.3f, led.y - lr * 0.3f,
                                                 lc.darker (0.5f).interpolatedWith (juce::Colour (0xff1c140a), 1.0f - lit),
                                                 led.x + lr, led.y + lr, true));
        g.fillEllipse (led.x - lr, led.y - lr, lr * 2, lr * 2);
        g.setColour (col::label);
        g.setFont (fonts->value (12.0f));
        g.drawText ("PRINT", juce::Rectangle<float> (led.x - 40, led.y + 18, 80, 16), juce::Justification::centred);
    }
    drawKnobCaption (g, reduction, "REDUCTION", juce::String (reduction.getValue(), 1) + " dB", true);
    drawKnobCaption (g, threshold, "THRESHOLD", juce::String (threshold.getValue(), 1) + " dB", true);

    // ---- Paneles inferiores ----
    auto panelBg = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (col::panel);
        g.fillRoundedRectangle (r.toFloat(), 12.0f);
        g.setColour (col::panelBd);
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 12.0f, 1.2f);
        g.setColour (col::text);
        g.setFont (fonts->label (19.0f, 0.28f));
        g.drawText (title, r.getX() + 26, r.getY() + 18, 200, 26, juce::Justification::centredLeft);
    };

    panelBg (panelLearn, "LEARN");
    {
        juce::String l1, l2;
        if (learnButton.getToggleState())
        { l1 = u8 ("Listening\xe2\x80\xa6 ") + juce::String (proc.uiLearnedSeconds.load(), 1) + " s"; l2 = "Press again to save the print."; }
        else if (proc.uiHasProfile.load())
        { l1 = "Print saved with the session."; l2 = "Re-learn for a new guitar, pickup or room."; }
        else
        { l1 = u8 ("Guitar plugged in, don\xe2\x80\x99t play."); l2 = u8 ("Press LEARN NOISE, wait 3\xe2\x80\x93" "5 s, press again."); }
        g.setFont (fonts->value (14.5f));
        g.setColour (col::label);
        g.drawText (l1, panelLearn.getX() + 26, 606, 380, 18, juce::Justification::centredLeft);
        g.setColour (col::dim);
        g.drawText (l2, panelLearn.getX() + 26, 626, 380, 18, juce::Justification::centredLeft);
    }

    panelBg (panelSpec, "SPECTRAL");
    drawKnobCaption (g, smoothing, "SMOOTHING", juce::String ((int) smoothing.getValue()) + " %", false);
    drawKnobCaption (g, tones,     "TONES",     "+" + juce::String (tones.getValue(), 1) + " dB", false);

    panelBg (panelMon, "DELTA");
    {
        g.setFont (fonts->value (14.5f));
        g.setColour (deltaToggle.getToggleState() ? col::blue : col::label);
        g.drawText (deltaToggle.getToggleState() ? "Hearing only what is removed" : "Listen to what is being removed",
                    panelMon.getX() + 26, 530, 300, 18, juce::Justification::centredLeft);

        g.setColour (col::label);
        g.setFont (fonts->label (13.0f, 0.22f));
        g.drawText ("PRINT TONES", panelMon.getX() + 26, 572, 200, 16, juce::Justification::centredLeft);
        juce::StringArray tl;
        if (proc.uiHasProfile.load())
        {
            const double sr = proc.uiSampleRate.load();
            const int N = casa::SpectralDenoiser::kFFT, bins = casa::SpectralDenoiser::kBins;
            std::vector<std::pair<float, float>> found; // (dB, Hz)
            for (int k = 1; k < bins; ++k)
            {
                if (! proc.denoiser.isTonal (k) || proc.denoiser.isTonal (k - 1)) continue;
                int e = k; while (e + 1 < bins && proc.denoiser.isTonal (e + 1)) ++e;
                const int c = (k + e) / 2; k = e;
                found.push_back ({ proc.denoiser.dispNoiseDb[(size_t) c].load(), (float) (c * sr / N) });
            }
            std::sort (found.begin(), found.end(), [] (const auto& a, const auto& b) { return a.first > b.first; });
            for (size_t i = 0; i < juce::jmin<size_t> (4, found.size()); ++i)
                tl.add (freqLabel (found[i].second) + "Hz");
        }
        g.setColour (col::text);
        g.setFont (fonts->value (16.0f));
        g.drawText (tl.isEmpty() ? u8 ("\xe2\x80\x94") : tl.joinIntoString (u8 ("  \xc2\xb7  ")),
                    panelMon.getX() + 26, 594, 290, 22, juce::Justification::centredLeft);

        // Medidor GR
        const float gr = averageReductionDb();
        auto m = grMeter.toFloat();
        g.setColour (col::label);
        g.setFont (fonts->label (13.0f, 0.2f));
        g.drawText ("GR", m.withY (m.getY() - 22).withHeight (16).expanded (20, 0), juce::Justification::centred);
        g.setColour (juce::Colour (0xff111214));
        g.fillRoundedRectangle (m, 3.0f);
        g.setColour (col::panelBd);
        g.drawRoundedRectangle (m, 3.0f, 1.0f);
        g.setColour (col::blue);
        g.fillRoundedRectangle (m.withHeight (m.getHeight() * juce::jlimit (0.0f, 1.0f, gr / 40.0f)).reduced (2.0f, 0.0f), 2.0f);
        g.setColour (col::text);
        g.setFont (fonts->value (14.0f));
        g.drawText ((gr >= 0.5f ? "-" : "") + juce::String (juce::roundToInt (gr)) + " dB",
                    m.withY (m.getBottom() + 4).withHeight (18).expanded (30, 0), juce::Justification::centred);
    }
}

void Content::resized()
{
    using namespace layout;
    spectrum.setBounds (spec);
    reduction.setBounds (juce::Rectangle<int> (168, 168).withCentre (redC));
    threshold.setBounds (juce::Rectangle<int> (168, 168).withCentre (thrC));
    smoothing.setBounds (juce::Rectangle<int> (78, 78).withCentre (smoC));
    tones.setBounds     (juce::Rectangle<int> (78, 78).withCentre (tonC));
    output.setBounds    (juce::Rectangle<int> (54, 54).withCentre (outC));
    learnButton.setBounds (52, 528, 240, 62);
    clearButton.setBounds (308, 528, 112, 62);
    deltaToggle.setBounds (panelMon.getX() + 120, 487, 66, 34);
}

void Content::timerCallback()
{
    const bool learning = learnButton.getToggleState();
    if (learning)
    {
        pulsePhase += 0.13f;
        pulse = 0.5f + 0.5f * std::sin (pulsePhase);
        learnButton.getProperties().set ("pulse", pulse);
        learnButton.setButtonText (u8 ("\xe2\x97\x8f  STOP & SAVE"));
        learnButton.repaint();
    }
    else
    {
        learnButton.setButtonText ("LEARN NOISE");
    }
    spectrum.repaint();
    repaint (layout::statusBox);
    repaint (juce::Rectangle<int> (1100, 320, 140, 70));    // LED
    repaint (layout::panelLearn.withTrimmedTop (130));
    repaint (layout::panelMon.withTrimmedTop (90));
}

// =================================================================== Editor
DenoiseEditor::DenoiseEditor (DenoiseProcessor& p)
    : AudioProcessorEditor (&p), content (p)
{
    addAndMakeVisible (content);
    setResizable (true, true);
    setResizeLimits ((int) (zurra::Content::W * 0.55), (int) (zurra::Content::H * 0.55),
                     (int) (zurra::Content::W * 1.6), (int) (zurra::Content::H * 1.6));
    getConstrainer()->setFixedAspectRatio ((double) zurra::Content::W / (double) zurra::Content::H);
    setSize ((int) (zurra::Content::W * 0.85), (int) (zurra::Content::H * 0.85));
}

void DenoiseEditor::resized()
{
    const float s = (float) getWidth() / (float) zurra::Content::W;
    content.setTransform (juce::AffineTransform::scale (s));
    content.setBounds (0, 0, zurra::Content::W, zurra::Content::H);
}
