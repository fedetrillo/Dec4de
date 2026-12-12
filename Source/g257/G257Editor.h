#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "G257Processor.h"
#include "../ui/Common.h"
#include "../ui/TunerKit.h"

// The front is a Blender render (Resources/g257): one plate at 2x plus filmstrips cut out of the same
// camera, pixel for pixel, for whatever moves. Render pixel (x, y) sits at editor (x / 2, kTop + y / 2).
namespace g257ui
{
    constexpr float kTop = 95.06f;
    inline juce::Rectangle<float> rr (int x0, int y0, int x1, int y1)
    {
        return { (float) x0 * 0.5f, kTop + (float) y0 * 0.5f, (float) (x1 - x0) * 0.5f, (float) (y1 - y0) * 0.5f };
    }
    inline juce::Point<float> rp (int x, int y) { return { (float) x * 0.5f, kTop + (float) y * 0.5f }; }
    enum Sprite { plate, reel0, reel1, knob, eye, keyRed, keyYellow, keyGreen };
    const juce::Image& image (Sprite);
    // draws frame f of a vertical filmstrip (frames stacked top to bottom) at half size, top-left at 'at'
    void drawFrame (juce::Graphics&, Sprite, int frames, int f, juce::Point<float> at);
    juce::Rectangle<float> frameRect (Sprite, int frames, juce::Point<float> at);
}

// The chrome VOLUME scale along the front of the case (0..100), dragged sideways.
class G257Scale : public juce::Component, public juce::SettableTooltipClient
{
public:
    G257Scale (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    float trackX0() const, trackX1() const;
    void setFromX (float x);
    juce::RangedAudioParameter* param;
    float value = 40.0f;
    juce::ParameterAttachment att;
};

// One of the coloured piano keys. mode: 0 = lit when the bool param is off (click: off),
// 1 = lit when on (click: on), 2 = toggles.
class G257Key : public juce::Component, public juce::SettableTooltipClient
{
public:
    G257Key (juce::AudioProcessorValueTreeState&, const juce::String& paramId, int mode, juce::Colour, const juce::String& legend);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isDown() const { return mode == 0 ? ! on : on; }
private:
    int mode;
    bool on = false;
    juce::Colour colour;
    juce::String legend;
    juce::ParameterAttachment att;
};

// Cream bakelite knob for the deck (BOOST), label above, value below.
class G257Knob : public juce::Component
{
public:
    G257Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    ~G257Knob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    } lnf;
    juce::Rectangle<int> valueArea;
    juce::String label;
    juce::RangedAudioParameter* param;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

class G257Slide : public juce::Component
{
public:
    G257Slide (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~G257Slide() override;
    void resized() override { slider.setBounds (getLocalBounds()); }
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4
    {
        void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Advanced mode: real-time spectrum (input in grey, output in colour) with the six dynamic EQ
// bands drawn on top as draggable nodes (drag = freq / gain, wheel = Q, double-click = 0 dB).
class G257Analyzer : public juce::Component, private juce::Timer
{
public:
    explicit G257Analyzer (G257Processor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void updateSpectrum();
    int selected = 0;
    std::function<void (int)> onSelect;
    static juce::Colour bandColour (int b);
private:
    void timerCallback() override { updateSpectrum(); repaint(); }
    float xForFreq (double f) const;
    double freqForX (float x) const;
    float yForEq (double db) const;
    float yForSpec (double db) const;
    juce::Point<float> nodePos (int b) const;      // 0..5 bands, 6 = LOW CUT, 7 = HIGH CUT
    juce::RangedAudioParameter* bp (int b, const char* what) const;
    G257Processor& proc;
    static constexpr int kOrder = 12, kN = 1 << kOrder;
    juce::dsp::FFT fft { kOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kN, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> work, specPre, specPost;   // per column, dB
    juce::Rectangle<float> plot;
    int dragging = -1;
    float lastY = 0.0f;
    bool primed = false;
};

class G257Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit G257Editor (G257Processor&);
    ~G257Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void paintCase (juce::Graphics&);
    void refreshPresetBox();

    G257Processor& proc;
    DecadeLookAndFeel lnf;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    G257Scale volume;
    G257Key keyAudio, keyTape, keyEcho;

    MiniKnob tapeRec, tapeWow, tapeHiss;
    juce::ToggleButton tapeToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment tapeAtt;
    MiniKnob echoTime, echoRep, echoMix;
    juce::ToggleButton echoToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment echoAtt;
    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;

    juce::ToggleButton cabToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment cabAtt;
    Segmented cabType;
    juce::TextButton irButton { "LOAD IR" };
    G257Slide lid;
    std::unique_ptr<juce::FileChooser> chooser;

    // advanced drawer
    juce::TextButton advButton;
    bool advOpen = false;
    void setAdvanced (bool open);
    void updateLimiterMode();
    struct TabLnf : DecadeLookAndFeel
    {
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    } tabLnf;
    struct BandLnf : DecadeLookAndFeel
    {
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    } bandLnf;
    void selectBand (int b);
    G257Analyzer analyzer;
    juce::ToggleButton eqToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment eqAtt;
    MiniKnob lowCut2, highCut2;
    Segmented lowSlope, highSlope;
    juce::OwnedArray<juce::ToggleButton> bandOn;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> bandOnAtt;
    juce::OwnedArray<Segmented> bandType;
    juce::OwnedArray<MiniKnob> bandKnobs;   // 3 per band: FREQ GAIN Q
    // advanced limiter
    juce::ToggleButton limToggle2, limAuto, limSoft;
    juce::AudioProcessorValueTreeState::ButtonAttachment limAtt2, limAutoAtt, limSoftAtt;
    MiniKnob limGain, limCeil, limRel, limSoftness;
    Segmented limMode;
    G257Knob boostKnob;
    std::array<juce::Rectangle<int>, 8> cols;   // LC, bands 1..6, HC
    juce::Rectangle<int> cLim, grBig, headRect;

    juce::Rectangle<int> topBar, stage, caseRect, deck, eyeRect, reelL, reelR, badge, grille, scaleRect,
                         logoSlot, inMeter, outMeter, grRect, cTape, cEcho, cCab, cRoom, irNameRect, lidLabel,
                         advBar, drawer, cGraph, cBand;
    float inLv = 0, outLv = 0, grLv = 0, eyeLv = 0, reelAngle = 0, reelSpeed = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the recorder

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (G257Editor)
};
