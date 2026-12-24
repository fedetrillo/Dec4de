#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "Ps41Processor.h"
#include "Ps41Face.h"
#include "../ui/Common.h"
#include "../ui/AdvancedPanel.h"
#include "../ui/TunerKit.h"

// Black pointer knob drawn from the Blender filmstrip; legends are on the rendered plate.
class Ps41Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Ps41Editor (Ps41Processor&);
    ~Ps41Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void setParam (const char* id, float v);

    Ps41Processor& proc;
    DecadeLookAndFeel lnf;

    MiniKnob inKnob, thrKnob, outKnob, lowCut, highCut;
    juce::ToggleButton hqToggle, gateToggle, limitToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment hqAtt, gateAtt, limitAtt;
    juce::TextButton autoBtn { "AUTO" };
    SizeButton sizeBtn;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" };

    MiniKnob roomMix, roomSize;
    juce::ToggleButton roomToggle;
    juce::AudioProcessorValueTreeState::ButtonAttachment roomAtt;
    Ps41Face face;

    juce::Rectangle<int> topBar, stage, logoSlot, inMeter, outMeter, grRect;
    juce::Rectangle<int> cRoom;
    // ADVANCED drawer (ui/AdvancedPanel.h), shared with DIC4DE, G2S7, B1-15R...
    AdvancedTab advButton;
    AdvancedPanel advPanel;
    bool advOpen = false;
    void setAdvanced (bool open);
    float inLv = 0, outLv = 0, grLv = 0;

    tuner::Kit tuner { proc.tunerFeed, proc.apvts.state };   // slim strip under the presets, big view over the stage

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Ps41Editor)
};
