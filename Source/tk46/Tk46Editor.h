#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Tk46Processor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"

// TK4G editor: the studio line of the family (same language as Denoise: top bar, tolex band,
// black plate with a light edge, screens, 0-10 knobs with brushed caps, blue-arc knobs below).
namespace tk
{
    namespace col
    {
        const juce::Colour bar     (0xff17191d);
        const juce::Colour barLine (0xff26292e);
        const juce::Colour panel   (0xff1b1d21);
        const juce::Colour panelBd (0xff2c2f35);
        const juce::Colour plateBd (0xffd6d8dc);
        const juce::Colour screen  (0xff202125);
        const juce::Colour grid    (0xff2a2c31);
        const juce::Colour gridHi  (0xff3a3d43);
        const juce::Colour text    (0xffeceef2);
        const juce::Colour label   (0xffc9ccd2);
        const juce::Colour dim     (0xff868a93);
        const juce::Colour blue    (0xff4ea4f2);
        const juce::Colour amber   (0xffe9a43b);
        const juce::Colour track   (0xff33363c);
        const juce::Colour segBg   (0xff22252a);
        const juce::Colour segBd   (0xff363a41);
    }

    struct Fonts
    {
        static Fonts& get();
        juce::Font anton (float h) const;
        juce::Font label (float h, float kerning = 0.0f) const;   // Fira Sans SemiBold
        juce::Font value (float h) const;                          // Fira Sans Medium
        juce::Typeface::Ptr tAnton, tMed, tSemi;
    private:
        Fonts();
    };

    // Blender renders (Resources/tk46): the stage + lower panels, and the knob film strips. Empty = vector fallback.
    struct Art
    {
        static Art& get();
        juce::Image stage, bigStrip, smallStrip;
        static void drawFrame (juce::Graphics&, const juce::Image& strip, float pos, juce::Rectangle<float> dest);
    private:
        Art();
    };

    void tkText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&, float tracking, juce::Justification);
    void drawWordmark (juce::Graphics&, const juce::Font&, const juce::String&, juce::Rectangle<float>, float shear);

    struct LookAndFeel : juce::LookAndFeel_V4
    {
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
        juce::Font getPopupMenuFont() override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    };

    // Knob with its caption. Big: 0-10 ring, name and value under it. Small: blue arc, name above, value below.
    class Knob : public juce::Component
    {
    public:
        Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& name, bool big, int knobSize);
        void paint (juce::Graphics&) override;
        void resized() override;
        void bind (const juce::String& paramId);   // TIME swaps between the division and the ms parameter
        void setValueText (std::function<juce::String()> f) { valueText = std::move (f); }
        juce::Slider slider;
        juce::Point<int> centre() const { return getBounds().getPosition() + knobCentre; }
    private:
        juce::AudioProcessorValueTreeState& apvts;
        juce::String name;
        juce::RangedAudioParameter* param = nullptr;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        std::function<juce::String()> valueText;
        bool big;
        int size;
        juce::Point<int> knobCentre;
    };

    // Segmented selector for a choice parameter, caption printed above it.
    class Seg : public juce::Component
    {
    public:
        Seg (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels, const juce::String& caption, int cellW);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        static constexpr int kCellH = 34, kCapH = 18;
    private:
        juce::StringArray labels;
        juce::String caption;
        int cellW, selected = 0;
        juce::ParameterAttachment att;
    };

    // On / off pill for a bool parameter.
    class Toggle : public juce::Component
    {
    public:
        Toggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        bool on = false;
    private:
        juce::ParameterAttachment att;
    };
}

class Tk46Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Tk46Editor (Tk46Processor&);
    ~Tk46Editor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 1440, kH = 742, kDrawer = 438;

private:
    void timerCallback() override;
    void setAdvanced (bool open);
    void refreshPresetBox();
    void paintTopBar (juce::Graphics&);
    void paintPlate (juce::Graphics&);
    void paintPanels (juce::Graphics&);
    void paintCurveScreen (juce::Graphics&, juce::Rectangle<float>);
    void paintEchoScreen (juce::Graphics&, juce::Rectangle<float>);
    float pv (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }

    Tk46Processor& proc;
    tk::LookAndFeel lnf;
    juce::Image tolex;

    tk::Knob inKnob, outKnob;
    tk::Knob drive, tone, time, feedback;
    tk::Knob boost, bias, level;
    tk::Knob tapeBias, wow, flutter, hiss;
    tk::Knob spread, wear, echoLow, echoHigh, mix;
    tk::Seg inputSeg, speedSeg, headSeg, divSeg, modeSeg, outSeg;
    tk::Toggle preToggle, tapeToggle, echoToggle, limitToggle;

    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, advButton { "ADVANCED" };
    SizeButton sizeBtn;
    AdvancedPanel advPanel;
    bool advOpen = false;
    int lastMode = -1;
    float inLv = 0.0f, recLv = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Tk46Editor)
};
