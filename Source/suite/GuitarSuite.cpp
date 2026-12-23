#include "SuiteProcessor.h"

const SuiteConfig& suiteConfig()
{
    static const SuiteConfig c { JucePlugin_Name, { thunderAmp(), sportsmanAmp(), supremAmp(), decadeAmp(),
                                                     mahaffayAmp(), pignoseAmp(), amperAmp(),
                                                     honeyAmp(), tube2Amp(), rockAceAmp(), g257Amp(),
                                                     ps41Amp(), cityAmp(), sansAmp(),
                                                     commanderAmp(), cameranoAmp(), tr70Amp(), mvalveAmp(),
                                                     spectraAmp(), saturnAmp(), crocoAmp(), maderaAmp(), triunfoAmp(), agudoAmp(), gold100Amp() } };
    return c;
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new SuiteProcessor(); }
