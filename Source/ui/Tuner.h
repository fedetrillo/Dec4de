// Tuner.h - a small chromatic tuner for the pedal-format editors (RIFF'S HUG first).
// The processor keeps a ring of its input, decimated to ~12 kHz; the editor runs the pitch
// estimate (YIN) on the message thread from its timer, so the audio thread only copies samples.
//   MiniTuner: note + a row of 21 dots in the bottom bar; click to open the big one.
//   BigTuner:  overlay with the note, a +-50 cent needle, Hz / cents, A = 430..450 Hz and MUTE.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <vector>
#include "Common.h"

namespace tuner
{

struct Reading
{
    bool valid = false;
    double hz = 0.0, cents = 0.0;   // cents from the nearest note
    int note = 0, octave = 0;       // note 0 = C
};

inline const char* noteName (int n)
{
    static const char* names[12] { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names[((n % 12) + 12) % 12];
}

// YIN on the newest `len` samples of the ring. Returns hz (0 = no clear pitch).
class Estimator
{
public:
    double estimate (const float* ring, int ringLen, int writeIdx, double rate, double minHz = 28.0, double maxHz = 1400.0)
    {
        const int len = 2048;
        const int tauMax = std::min (len / 2, (int) (rate / minHz)), tauMin = std::max (2, (int) (rate / maxHz));
        buf.resize ((size_t) len); d.assign ((size_t) tauMax + 1, 0.0);
        double energy = 0.0;
        for (int i = 0; i < len; ++i)
        {
            buf[(size_t) i] = ring[(writeIdx - len + i + ringLen * 4) % ringLen];
            energy += (double) buf[(size_t) i] * buf[(size_t) i];
        }
        if (energy / len < 1.0e-8) return 0.0;            // below about -80 dBFS: silence
        const int W = len - tauMax;
        for (int tau = 1; tau <= tauMax; ++tau)
        {
            double s = 0.0;
            for (int i = 0; i < W; ++i) { const double v = buf[(size_t) i] - buf[(size_t) (i + tau)]; s += v * v; }
            d[(size_t) tau] = s;
        }
        // cumulative mean normalised difference
        double run = 0.0; d[0] = 1.0;
        for (int tau = 1; tau <= tauMax; ++tau) { run += d[(size_t) tau]; d[(size_t) tau] = run > 0.0 ? d[(size_t) tau] * tau / run : 1.0; }
        int best = -1;
        for (int tau = tauMin; tau < tauMax; ++tau)
            if (d[(size_t) tau] < 0.12)
            {
                while (tau + 1 < tauMax && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau;
                best = tau; break;
            }
        if (best < 0) return 0.0;
        // parabolic interpolation around the dip
        const double a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
        const double den = a - 2.0 * b + c;
        const double t = best + (std::abs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0);
        return rate / t;
    }
private:
    std::vector<float> buf;
    std::vector<double> d;
};

inline Reading toReading (double hz, double aRef)
{
    Reading r;
    if (hz <= 0.0) return r;
    const double midi = 69.0 + 12.0 * std::log2 (hz / aRef);
    const int n = (int) std::lround (midi);
    r.valid = true; r.hz = hz; r.cents = 100.0 * (midi - n); r.note = n; r.octave = n / 12 - 1;
    return r;
}

inline juce::Colour inTuneColour (double cents)
{
    const double a = std::abs (cents);
    return a < 3.0 ? juce::Colour (0xff50dc78) : a < 12.0 ? juce::Colour (0xffe6c84a) : juce::Colour (0xffe6643c);
}

// ---------------------------------------------------------------- the small one, in the bottom bar
class MiniTuner : public juce::Component, public juce::SettableTooltipClient
{
public:
    std::function<void()> onClick;
    void setReading (const Reading& r) { if (r.valid != rd.valid || std::abs (r.cents - rd.cents) > 0.4 || r.note != rd.note) { rd = r; repaint(); } }
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto& F = ui::Fonts::get();
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (Colour (0xff0c0d0e)); g.fillRoundedRectangle (r, 6.0f);
        g.setColour (over ? Colour (0xff4a4d52) : Colour (0xff2a2c30)); g.drawRoundedRectangle (r, 6.0f, 1.0f);
        auto in = r.reduced (10.0f, 5.0f);
        auto left = in.removeFromLeft (52.0f);
        g.setFont (F.interBold (8.5f)); g.setColour (ui::textFaint);
        g.drawText ("TUNER", left.removeFromTop (12.0f), Justification::centredLeft);
        const Colour c = rd.valid ? inTuneColour (rd.cents) : ui::textFaint;
        g.setColour (c); g.setFont (F.interBold (22.0f));
        const String nm = rd.valid ? String (noteName (rd.note)) : String ("-");
        g.drawText (nm, left.withWidth (34.0f), Justification::centredLeft);
        if (rd.valid) { g.setColour (ui::textFaint); g.setFont (F.interBold (10.0f)); g.drawText (String (rd.octave), left.withTrimmedLeft (nm.length() > 1 ? 32.0f : 19.0f).withTrimmedTop (2.0f), Justification::topLeft); }
        auto dots = in.withTrimmedBottom (14.0f);
        const int n = 21;
        const float cy = dots.getCentreY(), x0 = dots.getX() + 6.0f, x1 = dots.getRight() - 6.0f;
        const int lit = rd.valid ? jlimit (0, n - 1, (int) std::lround (10.0 + rd.cents / 5.0)) : -1;
        for (int i = 0; i < n; ++i)
        {
            const float x = x0 + (x1 - x0) * (float) i / (float) (n - 1);
            const bool centre = i == 10, on = i == lit;
            const float rad = centre ? 3.4f : 2.5f;
            g.setColour (on ? c : centre ? Colour (0xff2f5a3c) : Colour (0xff3a3d42));
            g.fillEllipse (x - rad, cy - rad, 2 * rad, 2 * rad);
            if (on) { g.setColour (c.withAlpha (0.35f)); g.fillEllipse (x - rad - 3, cy - rad - 3, 2 * rad + 6, 2 * rad + 6); }
        }
        g.setColour (ui::textFaint); g.setFont (F.interMed (9.5f));
        g.drawText (rd.valid ? (rd.cents >= 0 ? "+" : "") + String (juce::roundToInt (rd.cents)) + " ct" : String ("play a note"),
                    in.removeFromBottom (13.0f), Justification::centred);
    }
private:
    Reading rd;
    bool over = false;
};

// ---------------------------------------------------------------- the big one, over the pedal
class BigTuner : public juce::Component
{
public:
    std::function<void()> onClose;
    std::function<void (bool)> onMute;
    std::function<void (double)> onRef;
    double aRef = 440.0;
    bool mute = false;

    void setReading (const Reading& r)
    {
        rd = r;
        // the needle eases toward the reading so it does not jitter
        if (r.valid) shown = shown + 0.45 * (r.cents - shown);
        repaint();
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const auto p = e.position;
        if (closeR.contains (p) || ! panel().toFloat().contains (p)) { if (onClose) onClose(); return; }   // x or a click outside closes
        if (muteR.contains (p)) { mute = ! mute; if (onMute) onMute (mute); repaint(); return; }
        if (refDown.contains (p)) { aRef = std::max (430.0, aRef - 1.0); if (onRef) onRef (aRef); repaint(); return; }
        if (refUp.contains (p)) { aRef = std::min (450.0, aRef + 1.0); if (onRef) onRef (aRef); repaint(); return; }
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto& F = ui::Fonts::get();
        g.fillAll (Colours::black.withAlpha (0.6f));
        auto p = panel().toFloat();
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (p.translated (0, 6).expanded (3), 14.0f);
        g.setColour (Colour (0xff0e0f11)); g.fillRoundedRectangle (p, 13.0f);
        g.setColour (Colour (0xff303236)); g.drawRoundedRectangle (p, 13.0f, 1.5f);
        g.setColour (ui::textFaint); g.setFont (F.interBold (13.0f));
        g.drawText ("TUNER", p.withHeight (46.0f), Justification::centred);
        closeR = Rectangle<float> (30, 30).withCentre ({ p.getRight() - 26.0f, p.getY() + 23.0f });
        g.setColour (ui::textDim);
        g.drawLine (closeR.getX() + 9, closeR.getY() + 9, closeR.getRight() - 9, closeR.getBottom() - 9, 1.8f);
        g.drawLine (closeR.getRight() - 9, closeR.getY() + 9, closeR.getX() + 9, closeR.getBottom() - 9, 1.8f);

        // arc scale, -50..+50 cents over +-55 degrees
        const float cx = p.getCentreX(), cy = p.getY() + 240.0f, R = 165.0f;
        auto ang = [] (double c) { return (float) juce::degreesToRadians (-90.0 + 1.1 * juce::jlimit (-50.0, 50.0, c)); };
        for (int c = -50; c <= 50; c += 5)
        {
            const float a = ang (c), r0 = R - (c % 25 == 0 ? 17.0f : 9.0f);
            g.setColour (c == 0 ? Colour (0xff50dc78) : Colour (0xff787b80));
            g.drawLine (cx + r0 * std::cos (a), cy + r0 * std::sin (a), cx + R * std::cos (a), cy + R * std::sin (a), c % 25 == 0 ? 2.5f : 1.5f);
        }
        g.setFont (F.interMed (10.0f)); g.setColour (ui::textFaint);
        for (int c : { -50, -25, 25, 50 })
        {
            const float a = ang (c), rr = R + 15.0f;
            g.drawText ((c > 0 ? "+" : "") + String (c), Rectangle<float> (36, 14).withCentre ({ cx + rr * std::cos (a), cy + rr * std::sin (a) }), Justification::centred);
        }
        const Colour col = rd.valid ? inTuneColour (shown) : ui::textFaint;
        if (rd.valid)
        {
            const float a = ang (shown);
            g.setColour (col);
            g.drawLine (cx + (R - 45) * std::cos (a), cy + (R - 45) * std::sin (a), cx + (R + 3) * std::cos (a), cy + (R + 3) * std::sin (a), 4.0f);
        }
        // note
        const String nm = rd.valid ? String (noteName (rd.note)) : String ("-");
        g.setColour (col); g.setFont (F.interBold (76.0f));
        auto noteR = Rectangle<float> (160, 84).withCentre ({ cx, p.getY() + 165.0f });
        g.drawText (nm, noteR, Justification::centred);
        if (rd.valid)
        {
            g.setColour (ui::textFaint); g.setFont (F.interBold (23.0f));
            const float w = F.interBold (76.0f).getStringWidthFloat (nm);
            g.drawText (String (rd.octave), Rectangle<float> (40, 30).withPosition (cx + w * 0.5f + 4.0f, p.getY() + 160.0f), Justification::centredLeft);
        }
        g.setColour (ui::text); g.setFont (F.interMed (14.0f));
        g.drawText (rd.valid ? String (rd.hz, 1) + " Hz   \xc2\xb7   " + (rd.cents >= 0 ? "+" : "") + String (juce::roundToInt (rd.cents)) + " cents" : String ("play a single note"),
                    Rectangle<float> (p.getWidth(), 20).withPosition (p.getX(), p.getY() + 250.0f), Justification::centred);
        // A reference and MUTE
        const float y = p.getY() + 278.0f;
        g.setFont (F.interMed (11.5f));
        refDown = Rectangle<float> (22, 22).withCentre ({ cx - 118.0f, y + 11 });
        refUp = Rectangle<float> (22, 22).withCentre ({ cx - 18.0f, y + 11 });
        g.setColour (ui::textDim);
        g.drawText ("-", refDown, Justification::centred); g.drawText ("+", refUp, Justification::centred);
        g.drawText ("A = " + String ((int) aRef) + " Hz", Rectangle<float> (80, 22).withCentre ({ cx - 68.0f, y + 11 }), Justification::centred);
        muteR = Rectangle<float> (74, 22).withCentre ({ cx + 70.0f, y + 11 });
        g.setColour (mute ? ui::led : Colour (0xff26282c)); g.fillRoundedRectangle (muteR, 4.0f);
        g.setColour (mute ? Colours::white : ui::textDim); g.setFont (F.interBold (11.0f));
        g.drawText ("MUTE", muteR, Justification::centred);
    }
private:
    juce::Rectangle<int> panel() const { return getLocalBounds().withSizeKeepingCentre (jmin (getWidth() - 40, 420), 316); }
    static int jmin (int a, int b) { return a < b ? a : b; }
    Reading rd;
    double shown = 0.0;
    juce::Rectangle<float> closeR, muteR, refDown, refUp;
};

} // namespace tuner
