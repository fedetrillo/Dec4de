// AdvancedPanel.h - the ADVANCED drawer shared by the family (UI side of ui/Advanced.h):
// a vertical ADVANCED tab for the control strip, and the drawer under it with the real-time
// analyser (input grey, output blue) and the six EQ bands as draggable nodes, the band
// columns with LOW / HIGH CUT and their slopes, and the limiter / clipper box.
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "Common.h"
#include "Advanced.h"

// Analyser + EQ curve. Drag a point = frequency / gain, wheel or shift-drag = Q, double-click = 0 dB.
// LC / HC nodes move the output filters.
class AdvancedAnalyzer : public juce::Component, private juce::Timer
{
public:
    AdvancedAnalyzer (juce::AudioProcessorValueTreeState&, decade::Advanced&);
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
    static void wake (juce::AudioProcessorValueTreeState&, int band);      // the EQ on, and that band of it
    static juce::Colour bandColour (int b);
private:
    void timerCallback() override { if (isShowing()) { updateSpectrum(); repaint(); } }
    float xForFreq (double f) const;
    double freqForX (float x) const;
    float yForEq (double db) const;
    float yForSpec (double db) const;
    juce::Point<float> nodePos (int b) const;      // 0..5 bands, 6 = LOW CUT, 7 = HIGH CUT
    juce::RangedAudioParameter* bp (int b, const char* what) const;
    juce::AudioProcessorValueTreeState& apvts;
    decade::Advanced& adv;
    static constexpr int kOrder = 12, kN = 1 << kOrder;
    juce::dsp::FFT fft { kOrder };
    juce::dsp::WindowingFunction<float> window { (size_t) kN, juce::dsp::WindowingFunction<float>::hann };
    std::vector<float> work, specPre, specPost;   // per column, dB
    juce::Rectangle<float> plot;
    int dragging = -1;
    float lastY = 0.0f;
    bool primed = false;
};

// The vertical tab (word bottom to top), lit in the accent colour while the drawer is open.
class AdvancedTab : public juce::TextButton
{
public:
    AdvancedTab();
    ~AdvancedTab() override;
private:
    struct Lnf : DecadeLookAndFeel
    {
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    } lnf;
};

// The whole drawer. limitGR = the processor's gain-reduction meter (linear, 0 = none).
class AdvancedPanel : public juce::Component, private juce::Timer
{
public:
    AdvancedPanel (juce::AudioProcessorValueTreeState&, decade::Advanced&, std::atomic<float>& limitGR);
    ~AdvancedPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void selectBand (int b);
    void visibilityChanged() override { if (! isVisible()) endSolo(); }
    // limiter box with the scrolling waveform (in / out / gain reduction, ceiling and threshold lines)
    // between its switches and its knobs; opt-in: only the newer plugins
    // use it (Fede), the older ones keep the plain GR bar
    void setWaveView (bool on);
private:
    void paintWave (juce::Graphics&) const;
    void timerCallback() override;
    void updateLimiterMode();
    void endSolo();
    struct BandLnf : DecadeLookAndFeel
    {
        void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    } bandLnf;
    juce::AudioProcessorValueTreeState& apvts;
    std::atomic<float>& grSource;
    AdvancedAnalyzer analyzer;
    juce::ToggleButton eqToggle, soloToggle;      // SOLO: the selected band by itself, while the drawer is open
    juce::AudioProcessorValueTreeState::ButtonAttachment eqAtt;
    MiniKnob lowCut, highCut;
    Segmented lowSlope, highSlope;
    juce::OwnedArray<juce::ToggleButton> bandOn;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> bandOnAtt;
    juce::OwnedArray<Segmented> bandType;
    juce::OwnedArray<MiniKnob> bandKnobs;   // 3 per band: FREQ GAIN Q
    juce::ToggleButton limToggle, limAuto, limSoft;
    juce::AudioProcessorValueTreeState::ButtonAttachment limAtt, limAutoAtt, limSoftAtt;
    MiniKnob limGain, limCeil, limRel, limSoftness;
    Segmented limMode;
    std::array<juce::Rectangle<int>, 8> cols;   // LC, bands 1..6, HC
    juce::Rectangle<int> cGraph, cBand, cLim, grBig, cWave;
    float grLv = 0.0f;
    decade::Advanced& advRef;
    bool waveView = false;
};
