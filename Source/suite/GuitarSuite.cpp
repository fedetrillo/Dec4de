#include "SuiteProcessor.h"

const SuiteConfig& suiteConfig()
{
    static const SuiteConfig c { JucePlugin_Name, { thunderAmp(), sportsmanAmp(), supremAmp(), decadeAmp() } };
    return c;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SuiteProcessor(); }
