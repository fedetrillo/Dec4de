#pragma once

#include "VrProcessor.h"
#include "VrBody.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"

// V1NT4GE R00M editor: the studio line of the family (as Denoise and TK4G): top bar, the body of VrBody.h, the shared ADVANCED drawer.
class VrView : public juce::Component, private juce::Timer
{
public:
    explicit VrView (VrProcessor&);
    ~VrView() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int kW = 1440, kH = 1016, kDrawer = 438;
    std::function<void()> onLayoutChange;          // the drawer opened or closed
    std::function<void (float)> onScaleRequest;    // the gear menu asked for a size
    std::function<float()> currentScale;

private:
    void timerCallback() override;
    void setAdvanced (bool open);
    void refreshPresetBox();
    void paintTopBar (juce::Graphics&);

    VrProcessor& proc;
    vrui::LookAndFeel lnf;
    VrBody body;
    vrui::Knob inKnob, outKnob;
    vrui::Toggle limitToggle;

    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, advButton { "ADVANCED" };
    SizeButton sizeBtn;
    AdvancedPanel advPanel;
    bool advOpen = false;
    float inLv = 0.0f, outLv = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VrView)
};

// The plugin window: the view is drawn at 1440 wide and scaled to whatever size the window is
// dragged to (the corner keeps the proportions). The size is remembered with the session.
class VrEditor : public juce::AudioProcessorEditor
{
public:
    explicit VrEditor (VrProcessor&);
    void resized() override;

private:
    void applyScale (float s);
    void updateLimits();
    float scale() const { return (float) getWidth() / (float) VrView::kW; }

    VrProcessor& proc;
    VrView view;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VrEditor)
};
