#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "TwoVcoProcessor.h"

// provisional: generic editor until the Soviet-panel design is drawn
class TwoVcoEditor : public juce::GenericAudioProcessorEditor
{
public:
    explicit TwoVcoEditor (TwoVcoProcessor& p) : juce::GenericAudioProcessorEditor (p) { setSize (700, 800); }
};
