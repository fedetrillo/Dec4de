#include "SuiteProcessor.h"

const SuiteConfig& suiteConfig()
{
    static const SuiteConfig c { JucePlugin_Name, { thunderAmp(), sportsmanAmp(), supremAmp(), decadeAmp(),
                                                     mahaffayAmp(), pignoseAmp(), amperAmp(),
                                                     honeyAmp(), tube2Amp(), rockAceAmp(), g257Amp() } };
    return c;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SuiteProcessor(); }
