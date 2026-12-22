#include "PedalDef.h"
const PedalConfig& pedalConfig()
{
    auto s = [] (float volume, float tone, float bias, bool high) { return std::vector<SlotSetting> { { pedalGold51, true, { { volume, tone, bias }, { high } } } }; };
    static const PedalConfig c { "G0LD 51", 1, pedalGold51, {
        { "As Drawn", s (6, 5, 10, true), 3 }, { "Glass Push", s (7.5f, 6.5f, 10, true), 0 }, { "Hot Machine", s (10, 5.5f, 10, true), -8 },
        { "Low Volts", s (8.5f, 5.5f, 10, false), 8 }, { "Chewy Fuzz", s (10, 5, 7, false), 3 }, { "Cold Spit", s (10, 6.5f, 1, false), 10 } } };
    return c;
}
