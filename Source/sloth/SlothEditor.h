#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SlothProcessor.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"

// SLOTH editor: three columns, each a chain of six plugin slots (power, number, name, window button; "+"
// when empty), with a channel strip below (fader, PAN, SOLO / MUTE / FASE, meter). Presets on the top bar,
// master column (DRY, OUTPUT) on the right.
class SlothEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SlothEditor (SlothProcessor&);
    ~SlothEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    // level meter, green -> yellow -> orange -> red, with a peak-hold line; and its dBFS scale
    static void paintLevel (juce::Graphics&, juce::Rectangle<int> bar, float level, float hold);
    static void paintScale (juce::Graphics&, juce::Rectangle<int> bar, juce::Rectangle<int> labels, juce::Justification);
    static float meterPos (float gain);   // 0 (-60 dB) .. 1 (+6 dB)

    // line drawing of the face beside the name (white strokes)
    static void paintFace (juce::Graphics&, juce::Rectangle<float> area, juce::Colour ink);

private:
    struct Lnf : public DecadeLookAndFeel
    {
        void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                               juce::Slider::SliderStyle, juce::Slider&) override;
        // console-style S / M / Ø keys: lit with their own colour when on
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    };

    struct SlotRow : public juce::Component, public juce::SettableTooltipClient
    {
        SlotRow (SlothProcessor&, int col, int pos);
        void paint (juce::Graphics&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
        void refresh();
        void showMenu();
        bool bypassed() const;
        juce::Rectangle<int> powerArea() const { return getLocalBounds().removeFromLeft (34); }
        juce::Rectangle<int> windowArea() const { return getLocalBounds().removeFromRight (34); }

        SlothProcessor& proc;
        const int col, pos;
        SlothProcessor::SlotInfo info;
        bool lastBypass = false;
    };

    struct Column : public juce::Component
    {
        Column (SlothProcessor&, int col);
        void paint (juce::Graphics&) override;
        void resized() override;
        void refresh();

        SlothProcessor& proc;
        const int col;
        std::array<std::unique_ptr<SlotRow>, SlothProcessor::kChain> rows;
        juce::Slider fader;
        juce::AudioProcessorValueTreeState::SliderAttachment faderAtt;
        juce::TextButton soloBtn { "S" }, muteBtn { "M" }, phaseBtn;
        juce::AudioProcessorValueTreeState::ButtonAttachment soloAtt, muteAtt, phaseAtt;
        MiniKnob panL, panR;
        juce::Rectangle<int> head, chainArea, strip, meterRect, scaleRect, valueRect;
        float meter = 0.0f, hold = 0.0f;
        int holdAge = 0;
        int latency = -1, align = 0;
        bool flipped = false;
    };

    // everything is laid out at the design size inside `holder`, which is scaled to the window: the window
    // resizes freely from the corner (aspect kept), no size menu needed
    struct Holder : public juce::Component
    {
        std::function<void (juce::Graphics&)> painter;
        void paint (juce::Graphics& g) override { if (painter) painter (g); }
    };
    Holder holder;
    int baseW() const;
    int baseH() const;
    void layout();
    void paintContent (juce::Graphics&);
    void applyLimits();

    void timerCallback() override;
    void refreshPresets();
    void savePresetDialog();

    SlothProcessor& proc;
    Lnf lnf;
    std::array<std::unique_ptr<Column>, SlothProcessor::kCols> columns;
    MiniKnob dry, output;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "SAVE" };
    juce::TextButton advBtn { "ADVANCED" }, alignBtn { "ALIGN" }, alignReset { "X" };
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);
    juce::Rectangle<int> alignMsgR;
    int lastAlignState = -1;
    juce::String lastAlignMsg;
    juce::Rectangle<int> topBar, logoArea, latArea, makerArea, master, inMeterR, outMeterR;   // latArea: in MEZCLA
    juce::Array<juce::File> presets;
    juce::String shownPreset;
    float inLv = 0.0f, outLv = 0.0f, inHold = 0.0f, outHold = 0.0f;
    int inAge = 0, outAge = 0;
    juce::Rectangle<int> masterScaleR;
    int lastLatency = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlothEditor)
};
