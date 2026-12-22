#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// HIGH GAIN / LOW GAIN input jacks (printed on the rendered panel): click a jack to plug into it; the plugged one gets a ring.
class CenturyJacks : public juce::Component
{
public:
    CenturyJacks (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::Rectangle<float> jack (int i) const;
    int selected = 0;
    juce::ParameterAttachment att;
};

// Live response of the LOW / PARAMID / FREQUENCY / HIGH section.
class EqCurve : public juce::Component
{
public:
    EqCurve (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    bool refresh();   // true if the curve changed
private:
    std::atomic<float> *low, *mid, *freq, *high;
    float last[4] { -1, -1, -1, -1 };
};

// Horizontal gain-reduction meter for the compressor card.
class GrMeter : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void setDb (float d) { if (std::abs (d - db) > 0.05f) { db = d; repaint(); } }
private:
    float db = 0.0f;
};

// The black faceplate: input jacks, PRE and SATURATION, the equalizer with its live curve, POST, and the lamp, which switches the amp off in the suites.
class CenturyFace : public AmpFace
{
public:
    static constexpr int kWidth = 1230;      // the plugin's own size
    CenturyFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    void mouseDown (const juce::MouseEvent&) override;
    int height() const override { return 276; }
private:
    juce::Image tolex, panelImg;   // panelImg: the faceplate rendered in Blender (blender/bass-originales/c3ntury_front.py), 2x
    LampSwitch active;
    CenturyJacks jacks;
    FaceKnob pre, sat, low, paramid, freq, high, post;
    EqCurve curve;
    juce::Rectangle<int> panel, secBrand;
    juce::Rectangle<float> lamp;
    bool lit = true;
};
