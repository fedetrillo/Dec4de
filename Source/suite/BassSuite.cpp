#include "SuiteProcessor.h"

const SuiteConfig& suiteConfig()
{
    static const SuiteConfig c { JucePlugin_Name, { b400Amp(), centuryAmp(), b115Amp(), ps41Amp(), cityAmp(), sansAmp(), bassKingAmp(), sinmarcAmp(), siberiaAmp(), coliseumAmp(), futuramaAmp(), barbaraAmp(), agudoBassAmp() } };
    return c;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SuiteProcessor(); }
