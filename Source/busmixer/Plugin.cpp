#include "Mixer.h"
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new MixerProcessor(); }
