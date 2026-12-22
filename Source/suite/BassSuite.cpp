#include "SuiteProcessor.h"

const SuiteConfig& suiteConfig()
{
    static const SuiteConfig c { JucePlugin_Name, { ps41Amp(), cityAmp(), sansAmp(), bassKingAmp() } };
    return c;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SuiteProcessor(); }
