#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "../ui/Common.h"
#include "../ui/AmpFace.h"

// The front is a Blender render (Resources/g257): one plate at 2x plus filmstrips cut out of the same
// camera, pixel for pixel, for whatever moves. Render pixel (x, y) sits at (x / 2, kTop + y / 2) of the front.
namespace g257ui
{
    static constexpr float kTop = 9.06f;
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

// The recorder: reels that turn with the tape, the magic eye on `drive`, the VOLUME scale, the BOOST knob (the shared
// one) and the three keys.
class G257Face : public AmpFace
{
public:
    static constexpr int kWidth = 1440;      // the plugin's own size
    G257Face (juce::AudioProcessorValueTreeState&, const juce::String& prefix);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick() override;
    int height() const override { return 474; }
private:
    std::atomic<float>* pTape;
    const bool inSuite;                      // the suite has the maker's name on top already
    G257Scale volume;
    G257Key keyAudio, keyTape, keyEcho;
    G257Knob boostKnob;
    juce::Rectangle<int> eyeRect, reelL, reelR;
    float eyeLv = 0, reelAngle = 0, reelSpeed = 0;
};
