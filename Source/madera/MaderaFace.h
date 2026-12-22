#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <atomic>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// Black beak knob.
class MdKnob : public juce::Component
{
public:
    MdKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    ~MdKnob() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<juce::String (double)> valueText;      // what to print under the knob, instead of the number
    juce::Image film;                                    // Blender film strip with its shadow (square cells stacked vertically, 2x)
    juce::Slider slider;
private:
    struct Lnf : juce::LookAndFeel_V4 { void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override {} } lnf;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// VOLUMEN: a steel triangle that travels along a slanted slot. It covers the slot and its scale, and answers there only.
class MdSlide : public juce::Slider
{
public:
    MdSlide (juce::AudioProcessorValueTreeState&, const juce::String& paramId, bool mirrored);
    void paint (juce::Graphics&) override;
    bool hitTest (int x, int y) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    static juce::Rectangle<int> area (bool mirrored);    // on the front
    juce::Image handle;
private:
    juce::Point<float> at (double proportion) const;     // where the corner that rides in the slot is
    double along (juce::Point<float>) const;             // the nearest place in the slot, 0..1
    const bool mirror;
    double grab = 0.0;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// A toggle. It shows the piece of the "all on" render under it while its parameter is on.
class MdSwitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    MdSwitch (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image lit;
private:
    bool on = false;
    juce::ParameterAttachment att;
};

// One of the four jacks: the plug shows while the guitar goes there, and a click moves it.
class MdJack : public juce::Component, public juce::SettableTooltipClient
{
public:
    MdJack (juce::AudioProcessorValueTreeState&, const juce::String& prefix, int channel, bool low);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    juce::Image lit;
private:
    int routed = 0; const int channel; bool lowNow = false; const bool low;
    juce::ParameterAttachment att, lowAtt;
};

// M4DER4 1000's front: blond wood between aluminium mouldings, a slide for each VOLUMEN and ten beak knobs.
class MaderaFace : public AmpFace
{
public:
    MaderaFace (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    ~MaderaFace() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 360; }
private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::String prefix;
    juce::Image panelImg;                    // the front rendered in Blender (2x), everything off
    juce::OwnedArray<MdKnob> knobs;          // GRAVES, MEDIOS, AGUDOS, PRESENCIA, AGUDOS, GRAVES, ENVIO, NIVEL, VELOCIDAD, INTENSIDAD
    MdSlide vol1, vol2;
    juce::OwnedArray<MdSwitch> switches;     // STANDBY, RED (power), BRILLANTE I and II
    juce::OwnedArray<MdJack> jacks;
    juce::TextButton syncBtn { "SYNC" };
    juce::AudioProcessorValueTreeState::ButtonAttachment syncAtt;
    struct SmallKey : juce::LookAndFeel_V4
    {
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    } smallKey;
};
