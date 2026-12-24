#pragma once
#include "SixProcessor.h"
class SixEditor : public juce::GenericAudioProcessorEditor { public: explicit SixEditor (SixProcessor& p) : GenericAudioProcessorEditor (p) {} };
