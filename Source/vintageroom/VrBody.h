#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "VrEngine.h"

// The front of V1NT4GE R00M without its top bar: black plate with a light edge, the room drawn from above on the left screen,
// CHARACTER and DECAY as the big knobs, a gain-reduction VU and the WET / DRY fader; SPEAKER, ROOM, MICS, TK46 PREAMP, FET
// COMPRESSOR and GATE panels below. The plugin shows it whole; the reverb suite in two pages, with one row of panels at a time.
namespace vrui
{
    namespace col
    {
        const juce::Colour bar     (0xff17191d);
        const juce::Colour barLine (0xff26292e);
        const juce::Colour panel   (0xff1b1d21);
        const juce::Colour panelBd (0xff2c2f35);
        const juce::Colour plate   (0xff222324);
        const juce::Colour plateBd (0xffd6d8dc);
        const juce::Colour screen  (0xff17191d);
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
        juce::Font label (float h, float kerning = 0.0f) const;
        juce::Font value (float h) const;
        juce::Typeface::Ptr tAnton, tMed, tSemi;
    private:
        Fonts();
    };

    struct Art
    {
        static Art& get();
        juce::Image bigStrip, smallStrip;
        static void drawFrame (juce::Graphics&, const juce::Image& strip, float pos, juce::Rectangle<float> dest);
    private:
        Art();
    };

    void text (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&, float tracking, juce::Justification);
    void drawWordmark (juce::Graphics&, const juce::Font&, const juce::String&, juce::Rectangle<float>, float shear);

    struct LookAndFeel : juce::LookAndFeel_V4
    {
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override;
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
        juce::Font getPopupMenuFont() override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    };

    // Knob with its caption. Big: tick ring (0-10 or custom end labels), name and value under it.
    // Small: blue arc, name above, value below.
    class Knob : public juce::Component
    {
    public:
        Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& name, bool big, int knobSize);
        void paint (juce::Graphics&) override;
        void resized() override;
        void setEndLabels (juce::String lo, juce::String hi) { endLo = std::move (lo); endHi = std::move (hi); repaint(); }
        void setValueText (std::function<juce::String()> f) { valueText = std::move (f); }
        juce::Slider slider;
    private:
        juce::AudioProcessorValueTreeState& apvts;
        juce::String name, endLo, endHi;
        juce::RangedAudioParameter* param = nullptr;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
        std::function<juce::String()> valueText;
        bool big;
        int size;
        juce::Point<int> knobCentre;
    };

    // Segmented selector for a choice (or bool) parameter.
    class Seg : public juce::Component
    {
    public:
        Seg (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels, int cellW);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        static constexpr int kCellH = 34;
    private:
        juce::StringArray labels;
        int cellW, selected = 0;
        juce::ParameterAttachment att;
    };

    // The 1176-style ratio keys: 4, 8, 12, 20 and ALL (all buttons in).
    class RatioKeys : public juce::Component
    {
    public:
        RatioKeys (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        static constexpr int kKeyW = 46, kGap = 7;
    private:
        int selected = 0;
        juce::ParameterAttachment att;
    };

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

class VrBody : public juce::Component
{
public:
    VrBody (juce::AudioProcessorValueTreeState&, const juce::String& prefix, VrEngine&, bool paged);
    ~VrBody() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick (float outPeak);       // from the window's timer, 30 times a second
    void setPage (int);              // 0: speaker, room, mics; 1: preamp, compressor, gate
    int getPage() const { return page; }

    static constexpr int kW = 1440, kTop = 104, kH = 1016, kPagedH = 740;      // what is above kTop is left empty, for the plugin's bar

private:
    void paintPlate (juce::Graphics&);
    void paintRoom (juce::Graphics&, juce::Rectangle<float>);
    void paintMeter (juce::Graphics&, juce::Rectangle<float>);
    void paintPanels (juce::Graphics&);
    float pv (const char* id) const { return apvts.getRawParameterValue (prefix + id)->load(); }

    juce::String id (const char* name) const { return prefix + name; }
    bool shows (int p) const { return ! paged || page == p; }

    juce::AudioProcessorValueTreeState& apvts;
    const juce::String prefix;
    VrEngine& engine;
    const bool paged;
    int page = 0;
    const juce::Rectangle<int> pPre { 26, paged ? 462 : 738, 372, 262 }, pComp { 412, paged ? 462 : 738, 628, 262 }, pGate { 1054, paged ? 462 : 738, 360, 262 };
    vrui::LookAndFeel lnf;

    vrui::Knob character, decay;
    vrui::Knob push, spkTone, aim;
    vrui::Knob size, early, diffusion, predelay, loDecay, hiDecay;
    vrui::Knob distance, height, spread, closeMic;
    vrui::Knob drive, tone, bias, level;
    vrui::Knob compIn, compOut, attack, release, knee, grit, compMix, width;
    vrui::Knob gThresh, gHold, gRelease, gRange;
    vrui::Seg cabSeg, micSeg, monoSeg, inputSeg, orderSeg, hpfSeg, posSeg, meterSeg, keySeg;
    vrui::RatioKeys ratio;
    vrui::Toggle spkToggle, roomToggle, micToggle, preToggle, compToggle, gateToggle;
    juce::Slider mixFader;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAtt;

    float needle = 0.0f, hot = 0.0f, gateLamp = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VrBody)
};
