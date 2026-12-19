#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "SlothProcessor.h"
#include "../ui/Common.h"

// SLOTH editor: three slot cards side by side (plugin picker, EDITAR, SOLO, phase, LEVEL, PAN, meter)
// and a master column with DRY and OUTPUT.
class SlothEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SlothEditor (SlothProcessor&);
    ~SlothEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct SlotCard : public juce::Component
    {
        SlotCard (SlothProcessor&, int index);
        void paint (juce::Graphics&) override;
        void resized() override;
        void refresh();
        void showMenu();

        SlothProcessor& proc;
        const int index;
        juce::ToggleButton onToggle;
        juce::AudioProcessorValueTreeState::ButtonAttachment onAtt;
        juce::TextButton pickBtn, editBtn { "EDITAR" }, soloBtn { "SOLO" }, phaseBtn { "FASE" };
        juce::AudioProcessorValueTreeState::ButtonAttachment soloAtt, phaseAtt;
        MiniKnob level, pan;
        juce::Rectangle<int> plate, meterRect;
        SlothProcessor::SlotInfo info;
        float meter = 0.0f;
    };

    void timerCallback() override;

    SlothProcessor& proc;
    DecadeLookAndFeel lnf;
    std::array<std::unique_ptr<SlotCard>, SlothProcessor::kSlots> cards;
    MiniKnob dry, output;
    juce::TextButton scanBtn { "PLUGINS" };
    SizeButton sizeBtn;
    juce::Rectangle<int> topBar, master, inMeterR, outMeterR;
    float inLv = 0.0f, outLv = 0.0f;
    int lastLatency = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SlothEditor)
};
