#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "TwoVcoProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"

// 2VC0 editor: a late-Soviet synth panel (black, white silkscreen, short vertical sliders,
// square coloured keys, fluted knobs), labelled in Spanish / English. Resizable (fixed aspect),
// with a fold-away keyboard and the common ADVANCED drawer.
namespace sov
{
    const juce::Colour panel   (0xff111112);
    const juce::Colour panelHi (0xff1b1b1d);
    const juce::Colour ink     (0xffe9e6dc);    // the white silkscreen (a touch warm)
    const juce::Colour inkDim  (0xff8d8b84);
    const juce::Colour red     (0xffd8312a);
    const juce::Colour cyan    (0xff35b9b4);
    const juce::Colour yellow  (0xffe9b92a);
    const juce::Colour white   (0xffe8e6df);
    const juce::Colour orange  (0xffe2702a);

    juce::Font label (float h);   // condensed silkscreen face
    juce::Font title (float h);
}

class SovLnf : public DecadeLookAndFeel
{
public:
    SovLnf();
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    int getSliderThumbRadius (juce::Slider&) override { return 9; }
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return sov::label (15.0f); }
    juce::Font getPopupMenuFont() override { return sov::label (16.0f); }
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
};

// short vertical slider with a printed tick scale, its name underneath
class SovSlider : public juce::Component
{
public:
    SovSlider (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label, bool small = false);
    void paint (juce::Graphics&) override;
    void resized() override;
    void setDimmed (bool d) { dimmed = d; setAlpha (d ? 0.4f : 1.0f); }
    juce::Slider slider;
private:
    juce::String label;
    bool small, dimmed = false;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// big black fluted knob with a 0-10 ring
class SovKnob : public juce::Component
{
public:
    SovKnob (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    juce::String label;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// a square coloured push-key that latches (bool parameter), label underneath
class SovKey : public juce::Component
{
public:
    SovKey (juce::AudioProcessorValueTreeState&, const juce::String& id, const juce::String& label, juce::Colour colour, bool momentary = false);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    juce::RangedAudioParameter* param;
    juce::String label;
    juce::Colour colour;
    bool momentary, pressed = false;
    juce::ParameterAttachment att;
    float value = 0.0f;
};

// a row of interlocked keys for a choice parameter (one lit), each with its caption underneath
class SovChoice : public juce::Component
{
public:
    SovChoice (juce::AudioProcessorValueTreeState&, const juce::String& id, juce::StringArray captions, juce::Colour colour,
               const juce::String& title = {});
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int selected() const { return sel; }
    std::function<void()> onChange;
private:
    juce::Rectangle<float> keyRect (int i) const;
    juce::RangedAudioParameter* param;
    juce::StringArray captions;
    juce::Colour colour;
    juce::String title;
    int sel = 0, first = 0;
    juce::ParameterAttachment att;
};

// a pilot lamp (envelope / LFO)
class SovLamp : public juce::Component
{
public:
    SovLamp (juce::Colour c, const juce::String& label) : colour (c), label (label) {}
    void set (float v) { if (std::abs (v - level) > 0.01f) { level = v; repaint(); } }
    void paint (juce::Graphics&) override;
private:
    juce::Colour colour; juce::String label; float level = 0.0f;
};

// MIDI pattern strip (ARP mode MIDI): piano roll of the loaded .mid, playhead, LOAD and < > through the pattern folder
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (TwoVcoProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void step (int dir);
    TwoVcoProcessor& proc;
    TwoVcoProcessor::Pattern pat;
    int version = -1;
    float pos = -1.0f;
    juce::TextButton load { "CARGAR MIDI" }, prev { "<" }, next { ">" }, folder { "CARPETA" };
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> roll, nameArea;
};

class SovKeyboard : public juce::MidiKeyboardComponent
{
public:
    SovKeyboard (juce::MidiKeyboardState& s) : juce::MidiKeyboardComponent (s, horizontalKeyboard) {}
    void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour lineColour, juce::Colour textColour) override;
    void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver, juce::Colour noteFillColour) override;
};

// The panel at design size; the editor scales it to the window.
class TwoVcoPanel : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1400, kTop = 760, kKeys = 170, kAdv = 470;
    TwoVcoPanel (TwoVcoProcessor&);
    ~TwoVcoPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    int topHeight() const { return 342 + (arpOpen ? 214 : 0) + (fxOpen ? 204 : 0); }
    int naturalHeight() const { return topHeight() + (keysOpen ? kKeys : 0) + (advOpen ? kAdv : 0); }
    std::function<void()> onLayoutChange;
    bool keysOpen = true, advOpen = false, arpOpen = true, fxOpen = true;

private:
    void timerCallback() override;
    void box (juce::Graphics&, juce::Rectangle<int>, const juce::String& title) const;
    void refreshPresets();
    void updateDim();

    TwoVcoProcessor& proc;
    juce::AudioProcessorValueTreeState& s;
    SovLnf lnf;
    juce::OwnedArray<juce::Component> owned;
    template <typename T, typename... A> T& make (A&&... a) { auto* c = new T (std::forward<A> (a)...); owned.add (c); addAndMakeVisible (c); return *c; }

    // sections: each is a list of components laid out inside its box
    struct Section { juce::String title; juce::Rectangle<int> r; };
    std::vector<Section> sections;

    // named controls that need layout
    SovChoice *track, *lfoWave, *lfoRange, *v2Wave, *vcfMode, *arMode, *arpMode, *arpRate, *arpOct, *modType, *dlyDiv, *octave;
    SovSlider *inGain, *inThr, *mixExt, *lfoAmt, *lfoFreq, *v2Fine, *v2Pw, *mix1, *mix2, *mixN, *attack, *release, *arAmt, *initial, *volume,
              *glide, *kbd, *vel, *drift, *bend, *arpGate, *arpSwing, *seqLen,
              *drive, *drvTone, *drvMix, *modRate, *modDepth, *modFb, *modMix, *dlyTime, *dlyFb, *dlyTone, *dlyMix,
              *revSize, *revDecay, *revDamp, *revMix;
    SovKnob *age, *v1Tune, *v2Tune, *cutoff, *q;
    SovKey *quant, *v1Ar, *v1Lfo, *v2Pwm, *v2Sync, *v2Ar, *v2Lfo, *vcfAr, *vcfLfo, *vcaAr, *vcaLfo, *repeat, *oneShot, *arpLatch,
           *drvOn, *modOn, *dlyOn, *dlySync, *dlyPP, *revOn;
    std::array<SovSlider*, TwoVcoProcessor::kSteps> steps {};
    std::array<SovKey*, TwoVcoProcessor::kSteps> stepOn {};
    SovLamp *envLamp, *lfoLamp, *inLamp;
    PatternView* patView;

    juce::ComboBox presetBox;
    juce::TextButton keysBtn { "TECLADO" }, advBtn { "ADVANCED" }, arpBtn { "ARP / SEQ" }, fxBtn { "EFECTOS" };
    std::vector<juce::Component*> arpComps, fxComps;
    SovKeyboard keyboard;
    AdvancedPanel advPanel;
    int lastStep = -2;
    juce::Rectangle<int> seqStrip;
};

class TwoVcoEditor : public juce::AudioProcessorEditor
{
public:
    explicit TwoVcoEditor (TwoVcoProcessor&);
    ~TwoVcoEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (sov::panel); }
private:
    void applyLayout (bool keepWidth);
    void applyScale (float);
    float maxScale() const;
    juce::Rectangle<int> screenArea() const;
    TwoVcoProcessor& proc;
    TwoVcoPanel panel;
    juce::ComponentBoundsConstrainer constrainer;
    bool adjusting = false;
    float lastScale = 0.0f;
};
