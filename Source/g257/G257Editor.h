#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "G257Processor.h"
#include "G257Face.h"
#include "../ui/Common.h"
#include "../ui/TunerKit.h"
#include "../echomini/EchoWidgets.h"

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

    G257Face face;

    MiniKnob tapeRec, tapeWow, tapeHiss;
    EmSegmented tapeModel;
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
    std::array<juce::Rectangle<int>, 8> cols;   // LC, bands 1..6, HC
    juce::Rectangle<int> cLim, grBig;

    juce::Rectangle<int> topBar, stage, logoSlot, inMeter, outMeter, grRect, cTape, cEcho, cCab, cRoom, irNameRect, lidLabel,
                         advBar, drawer, cGraph, cBand;
    float inLv = 0, outLv = 0, grLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the recorder

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (G257Editor)
};
