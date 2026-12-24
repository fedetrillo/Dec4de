// TunerKit.h - drops the RIFF'S HUG tuner (Tuner.h) into any plugin with a few lines.
//   Processor: a tuner::Feed member; feed.prepare (sr) in prepareToPlay, feed.push (buffer, numIn)
//              at the top of processBlock (the dry input), feed.applyMute (buffer) at the very end.
//   Editor:    a tuner::Kit member built from (proc.tunerFeed, proc.apvts.state); kit.attach (*this)
//              in the constructor, kit.mini.setBounds (...) and kit.big.setBounds (...) in resized().
//   The Kit runs its own 15 Hz timer, keeps A = 430..450 Hz and MUTE in the state (tunerRef,
//   tunerMute) and only mutes while the big tuner is open with MUTE on.
#pragma once
#include "Tuner.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>

namespace tuner
{

class Feed
{
public:
    static constexpr int kLen = 4096;
    float ring[kLen] {};                    // the input decimated to ~12 kHz; the editor reads it
    std::atomic<int> write { 0 };
    std::atomic<bool> muting { false };

    void prepare (double sampleRate)
    {
        sr = sampleRate > 0 ? sampleRate : 44100.0;
        decim = juce::jmax (1, (int) std::round (sr / 12000.0));
        phase = 0; acc = 0.0f;
        gain.reset (sr, 0.02);
        gain.setCurrentAndTargetValue (muting.load() ? 0.0f : 1.0f);
    }
    double rate() const { return sr / (double) decim; }

    void push (const juce::AudioBuffer<float>& b, int numIn)
    {
        const int nc = juce::jmin (numIn, b.getNumChannels()), n = b.getNumSamples();
        if (nc <= 0) return;
        const float k = 1.0f / (float) (nc * decim);
        int w = write.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
        {
            for (int c = 0; c < nc; ++c) acc += b.getReadPointer (c)[i];
            if (++phase >= decim) { ring[w] = acc * k; w = (w + 1) & (kLen - 1); phase = 0; acc = 0.0f; }
        }
        write.store (w, std::memory_order_release);
    }

    void applyMute (juce::AudioBuffer<float>& b)
    {
        gain.setTargetValue (muting.load() ? 0.0f : 1.0f);
        if (! gain.isSmoothing() && gain.getTargetValue() > 0.5f) return;
        const int n = b.getNumSamples(), nc = b.getNumChannels();
        for (int i = 0; i < n; ++i)
        {
            const float g = gain.getNextValue();
            for (int c = 0; c < nc; ++c) b.getWritePointer (c)[i] *= g;
        }
    }
private:
    double sr = 44100.0;
    int decim = 4, phase = 0;
    float acc = 0.0f;
    juce::SmoothedValue<float> gain { 1.0f };
};

// A one-line strip for the top bars of the amp editors: note | 21 dots | cents. Click = big tuner.
class SlimTuner : public juce::Component, public juce::SettableTooltipClient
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
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (Colour (0xff0c0d0e)); g.fillRoundedRectangle (r, 5.0f);
        g.setColour (over ? Colour (0xff4a4d52) : Colour (0xff2a2c30)); g.drawRoundedRectangle (r, 5.0f, 1.0f);
        auto in = r.reduced (9.0f, 0.0f);
        const Colour c = rd.valid ? inTuneColour (rd.cents) : ui::textFaint;
        auto left = in.removeFromLeft (44.0f);
        if (rd.valid)
        {
            const String nm (noteName (rd.note));
            g.setColour (c); g.setFont (F.interBold (15.0f));
            g.drawText (nm, left, Justification::centredLeft);
            const float w = F.interBold (15.0f).getStringWidthFloat (nm);
            g.setColour (ui::textFaint); g.setFont (F.interBold (9.0f));
            g.drawText (String (rd.octave), left.withTrimmedLeft (w + 2.0f).withTrimmedBottom (r.getHeight() * 0.3f), Justification::bottomLeft);
        }
        else
        {
            g.setColour (ui::textFaint); g.setFont (F.interBold (8.5f));
            g.drawText ("TUNER", left, Justification::centredLeft);
        }
        auto right = in.removeFromRight (40.0f);
        g.setColour (ui::textFaint); g.setFont (F.interMed (9.5f));
        g.drawText (rd.valid ? (rd.cents >= 0 ? "+" : "") + String (juce::roundToInt (rd.cents)) + " ct" : String ("-"), right, Justification::centredRight);
        const int n = 21;
        const float cy = in.getCentreY(), x0 = in.getX() + 4.0f, x1 = in.getRight() - 4.0f;
        const int lit = rd.valid ? jlimit (0, n - 1, (int) std::lround (10.0 + rd.cents / 5.0)) : -1;
        for (int i = 0; i < n; ++i)
        {
            const float x = x0 + (x1 - x0) * (float) i / (float) (n - 1);
            const bool centre = i == 10, on = i == lit;
            const float rad = centre ? 3.0f : 2.2f;
            g.setColour (on ? c : centre ? Colour (0xff2f5a3c) : Colour (0xff3a3d42));
            g.fillEllipse (x - rad, cy - rad, 2 * rad, 2 * rad);
            if (on) { g.setColour (c.withAlpha (0.35f)); g.fillEllipse (x - rad - 2.5f, cy - rad - 2.5f, 2 * rad + 5, 2 * rad + 5); }
        }
    }
private:
    Reading rd;
    bool over = false;
};

// Editor side: the strip, the big overlay and the estimator, wired to a Feed and the plugin state.
template <class Mini = SlimTuner>
class KitT : private juce::Timer
{
public:
    Mini mini;
    BigTuner big;

    KitT (Feed& f, juce::ValueTree st) : feed (f), state (std::move (st))
    {
        aRef = (double) state.getProperty ("tunerRef", 440.0);
        big.aRef = aRef;
        big.mute = (bool) state.getProperty ("tunerMute", false);
        mini.setTooltip ("Tuner: click for the big view");
        mini.onClick = [this] { setOpen (! big.isVisible()); };
        big.onClose = [this] { setOpen (false); };
        big.onMute = [this] (bool m) { state.setProperty ("tunerMute", m, nullptr); feed.muting.store (m && big.isVisible()); };
        big.onRef = [this] (double a) { aRef = a; state.setProperty ("tunerRef", a, nullptr); };
        startTimerHz (15);
    }
    ~KitT() override { stopTimer(); feed.muting.store (false); }

    void attach (juce::Component& editor) { editor.addAndMakeVisible (mini); editor.addChildComponent (big); }
    void setOpen (bool open)
    {
        big.setVisible (open);
        if (open) big.toFront (false);
        feed.muting.store (open && big.mute);
    }
    bool isOpen() const { return big.isVisible(); }

    void poll()   // one estimate (the timer calls it; offline renders can too)
    {
        const double hz = est.estimate (feed.ring, Feed::kLen, feed.write.load (std::memory_order_acquire), feed.rate());
        const auto rd = toReading (hz, aRef);
        mini.setReading (rd);
        if (big.isVisible()) big.setReading (rd);
    }

private:
    void timerCallback() override { poll(); }
    Feed& feed;
    juce::ValueTree state;
    Estimator est;
    double aRef = 440.0;
};
using Kit = KitT<SlimTuner>;

} // namespace tuner
