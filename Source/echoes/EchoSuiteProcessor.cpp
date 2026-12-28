#include "EchoSuiteProcessor.h"
#include "EchoSuiteEditor.h"

namespace
{
    using Values = std::vector<std::pair<const char*, float>>;
    struct Preset { const char* name; int model; float gain; Values values; };      // gain: OUTPUT, so that they all come out alike
    enum { MONO, STEREO, PING }; enum { PRE, CLEAN, OFF }; enum { d16 = 1, d8T, d8, d8D, d4T, d4, d4D, d2 };

    // what a preset does not name goes back to this (the machine's own knobs too)
    const Values& neutral()
    {
        static const Values v { {"sync",0},{"div",3},{"long",0},{"tape",1},{"send",1},{"power",1},{"wow",2},{"wear",1},{"hiss",1.5f},{"dry",PRE},{"in2",0} };
        return v;
    }
    const Values& neutral (int model)
    {
        static const Values v[echoes::kModels] {
            { {"mi_vol1",5},{"mi_vol2",0},{"mi_tone",5},{"mi_strength",5},{"mi_duration",4},{"mi_echotone",7},{"mi_time",210},{"mi_out",MONO} },
            { {"su_vol1",6},{"su_tone1",6.6f},{"su_vol2",0},{"su_tone2",6},{"su_original",6},{"su_rev12",8.4f},{"su_rev34",7.2f},{"su_rev56",6},{"su_strength",6},{"su_duration",4},{"su_echotone",8},
              {"su_echo1",0},{"su_echo2",0},{"su_echo3",1},{"su_reverb",0},{"su_speed",1},{"outmode",MONO} },
            { {"ng_head1",0},{"ng_head2",8},{"ng_head3",0},{"ng_strength",5.5f},{"ng_duration",5},{"ng_echotone",9},{"ng_speed",2},{"outmode",MONO} },
            { {"eb_record",5},{"eb_repeats",4},{"eb_echo",6},{"eb_tone",9},{"eb_time",263},{"outmode",MONO} },
            { {"oc_echo",7},{"oc_reverb",4},{"oc_direct",6},{"oc_time",5},{"oc_oil",4},{"oc_long",1},{"oc_short",0},{"oc_finger",0},{"wear",0},{"hiss",0},{"outmode",MONO} },
            { {"sl_gain",0},{"sl_blend",5},{"sl_repeats",0},{"sl_time",1},{"sl_filter",1},{"wow",0},{"wear",0},{"hiss",0},{"outmode",MONO} },
            { {"di_input",5},{"di_length",4},{"di_volume",7.5f},{"di_treble",6},{"di_selector",1},{"di_switch",3},{"di_speed",5},{"di_finger",0},{"outmode",MONO} },
            { {"sw_modulation",6},{"sw_strength",8},{"sw_duration",5},{"sw_tone",10},{"sw_speed",5},{"sw_echo1",1},{"sw_echo2",0},{"sw_echo3",0},{"sw_headb",0},{"outmode",MONO} },
            { {"sk_level",7},{"sk_sustain",5},{"sk_volume",5},{"sk_time",350},{"outmode",MONO} },
            { {"mz_micro",5},{"mz_repeat",4},{"mz_speed",5},{"mz_treble",5},{"mz_bass",5},{"mz_volume",7},{"mz_mix",4},{"mz_kecho",1},{"mz_khalo",0},{"mz_kreverb",1},{"mz_krepet",0},
              {"mz_head1",1},{"mz_head2",1},{"mz_head3",1},{"mz_head4",1},{"mz_meter",0},{"outmode",MONO} },
            { {"du_echo",7},{"du_reverb",4.5f},{"du_delay",1},{"du_direct",3},{"du_speed",5},{"du_oil",3},{"du_finger",0},{"wear",0},{"hiss",0},{"outmode",MONO} } };
        return v[model];
    }
    const std::vector<Preset>& presets()
    {
        using namespace echoes;
        static const std::vector<Preset> v {
            { "Mini Original",      mini, -0.7f, {} },
            { "Mini Slapback",      mini, -1.1f, { {"mi_tone",6},{"mi_strength",6},{"mi_duration",1},{"mi_echotone",8},{"mi_time",120} } },
            { "Mini Shatter Hall",  mini, -0.2f, { {"mi_strength",6},{"mi_duration",6.5f},{"mi_echotone",8},{"mi_time",60} } },
            { "Mini Dotted Eighth", mini, -0.1f, { {"mi_strength",5.5f},{"mi_duration",4.5f},{"mi_echotone",7.5f},{"sync",1},{"div",d8D},{"long",1},{"dry",CLEAN} } },
            { "Mini Ping-Pong",     mini, -0.2f, { {"mi_tone",6},{"mi_strength",6},{"mi_duration",5.5f},{"sync",1},{"div",d4},{"long",1},{"dry",CLEAN},{"mi_out",PING} } },
            { "Mini Dub Runaway",   mini, -2.4f, { {"mi_strength",7},{"mi_duration",8.6f},{"mi_echotone",4.5f},{"sync",1},{"div",d8D},{"long",1},{"dry",CLEAN},{"wow",3.5f},{"wear",2.5f} } },

            { "Super Presto",       super62, 0.6f, { {"su_echo1",1},{"su_echo3",0},{"su_strength",7},{"su_duration",2},{"su_echotone",9} } },
            { "Super Adagio",       super62, 0.4f, { {"su_speed",0},{"su_duration",6} } },
            { "Instrumental",       super62, 0.2f, { {"su_echo2",1},{"su_speed",0},{"su_strength",6.5f},{"su_duration",5.5f} } },
            { "Magic Reverb",       super62, 0.2f, { {"su_reverb",1},{"su_strength",7.5f},{"su_duration",6} } },
            { "Slow Cathedral",     super62, 1.4f, { {"su_reverb",1},{"su_speed",0},{"su_strength",7.5f},{"su_duration",8},{"su_echotone",6},{"outmode",STEREO} } },
            { "Triplet Heads",      super62, -0.7f, { {"su_echo1",1},{"su_echo2",1},{"su_strength",6.5f},{"su_duration",5},{"sync",1},{"div",d4},{"dry",CLEAN},{"outmode",STEREO} } },
            { "Hot Valves",         super62, -11.9f, { {"su_vol1",10.2f},{"su_echo2",1},{"su_echo3",0},{"su_strength",5} } },

            { "Gold Slapback",      ng4, -0.7f, { {"ng_duration",2},{"ng_echotone",10} } },
            { "Shadow Twang",       ng4, 0.1f, { {"ng_head1",3},{"ng_head2",5},{"ng_head3",8},{"ng_speed",1},{"ng_strength",5},{"ng_duration",6} } },
            { "Gold Triplets",      ng4, -0.2f, { {"ng_head1",6},{"ng_head2",7},{"ng_head3",9},{"ng_strength",5.5f},{"ng_duration",9},{"ng_echotone",8} } },
            { "Gold Quarter",       ng4, 1.3f, { {"ng_head2",0},{"ng_head3",8},{"ng_speed",1},{"ng_duration",7},{"sync",1},{"div",d4},{"dry",CLEAN} } },
            { "Dark And Long",      ng4, 0.9f, { {"ng_head2",5},{"ng_head3",8},{"ng_speed",1},{"ng_strength",6},{"ng_duration",9.5f},{"ng_echotone",3.5f},{"long",1},{"wow",3},{"wear",3},{"outmode",STEREO} } },
            { "Gold Preamp",        ng4, 0.8f, { {"ng_speed",0},{"ng_strength",0} } },

            { "Aux Send",           super62, 0, { {"su_reverb",1},{"su_strength",8},{"dry",OFF},{"outmode",STEREO} } },

            { "Baby Original",      baby, -1.8f, {} },
            { "Baby Slapback",      baby, -2.3f, { {"eb_time",125},{"eb_repeats",1},{"eb_echo",7},{"eb_tone",10} } },
            { "Summer Dance",       baby, -1.4f, { {"eb_time",340},{"eb_repeats",6},{"eb_echo",5.5f},{"eb_tone",7},{"wow",3} } },
            { "Magic Eye Shut",     baby, -5.9f, { {"eb_record",9},{"eb_repeats",5},{"eb_echo",7},{"eb_tone",8} } },
            { "Baby Dotted Eighth", baby, -1.1f, { {"eb_repeats",5},{"eb_echo",6.5f},{"sync",1},{"div",d8D},{"dry",CLEAN},{"outmode",STEREO} } },
            { "Baby Runaway",       baby, -2.7f, { {"eb_repeats",8.4f},{"eb_echo",6},{"eb_tone",5},{"sync",1},{"div",d4},{"dry",CLEAN},{"wow",3.5f},{"wear",3} } },

            { "Sixties Oil",        oilcan, -2.9f, { {"oc_reverb",3.5f},{"oc_oil",3} } },
            { "Liquid Room",        oilcan, -1.9f, { {"oc_echo",8},{"oc_reverb",7},{"oc_direct",5},{"oc_oil",6},{"oc_short",1},{"outmode",STEREO} } },
            { "Seasick Vibrato",    oilcan, -1.9f, { {"oc_echo",10},{"oc_reverb",1},{"oc_direct",0},{"oc_time",3},{"oc_oil",9},{"oc_long",0},{"oc_short",1} } },
            { "Oil In Time",        oilcan, -2, { {"oc_echo",8.5f},{"oc_reverb",6},{"oc_oil",5},{"sync",1},{"div",d8},{"dry",CLEAN},{"outmode",STEREO} } },
            { "Oil Tanker",         oilcan, -1.4f, { {"oc_echo",9},{"oc_reverb",7.5f},{"oc_oil",7},{"oc_short",1},{"sync",1},{"div",d4D},{"dry",CLEAN},{"wow",3},{"wear",4},{"hiss",2},{"outmode",STEREO} } },

            { "Slap 78",            slapback, -0.2f, {} },
            { "Rockabilly Chip",    slapback, -4.2f, { {"sl_blend",4.5f},{"sl_time",0},{"sl_gain",1.5f},{"sl_filter",0} } },
            { "Tight Doubler",      slapback, -1.2f, { {"sl_blend",5},{"sl_time",2},{"sl_filter",0},{"wow",2},{"outmode",STEREO} } },
            { "Gritty Repeats",     slapback, -9.1f, { {"sl_blend",5.5f},{"sl_repeats",6},{"sl_gain",3},{"sl_time",0},{"long",1},{"wear",3} } },
            { "Chip Dub",           slapback, -5.2f, { {"sl_blend",6},{"sl_repeats",7.5f},{"sync",1},{"div",d8D},{"dry",CLEAN},{"wow",1.5f},{"outmode",STEREO} } },

            { "Fourth Head",        disc, -1, {} },
            { "Rome Slapback",      disc, -1.4f, { {"di_selector",0},{"di_switch",1},{"di_volume",8} } },
            { "Three And Four",     disc, -0.6f, { {"di_switch",6},{"di_length",6},{"di_input",5.5f} } },
            { "Swell Of Four",      disc, 1, { {"di_selector",2},{"di_switch",11},{"di_length",6.5f},{"di_treble",4},{"outmode",STEREO} } },
            { "Dark Side Eighths",  disc, -1, { {"sync",1},{"div",d8D},{"di_length",6},{"dry",CLEAN} } },
            { "Wire Runaway",       disc, 0.7f, { {"di_switch",10},{"di_length",9.3f},{"di_treble",3},{"wow",4},{"wear",4},{"hiss",3},{"outmode",STEREO} } },

            { "Alpine Single",      swiss, -6.2f, {} },
            { "Three Peaks",        swiss, -4.9f, { {"sw_echo2",1},{"sw_echo3",1},{"sw_duration",3} } },
            { "Second Head",        swiss, -5.4f, { {"sw_echo2",1},{"sw_headb",1},{"sw_duration",6},{"sw_tone",7} } },
            { "Night Train",        swiss, -5.2f, { {"sw_echo1",0},{"sw_echo3",1},{"sw_duration",7},{"sw_tone",5},{"wow",3},{"wear",3} } },
            { "Clockwork Eighths",  swiss, -5.2f, { {"sync",1},{"div",d8D},{"sw_duration",6.5f},{"dry",CLEAN},{"outmode",STEREO} } },
            { "Avalanche",          swiss, -5.7f, { {"sw_echo2",1},{"sw_echo3",1},{"sw_headb",1},{"sw_duration",9},{"sw_modulation",7},{"sw_tone",6},{"wow",3},{"wear",4},{"outmode",STEREO} } },

            { "Loose Tape",         siren, 0, {} },
            { "Siren Slapback",     siren, 0.5f, { {"sk_time",110},{"sk_sustain",1.5f},{"sk_volume",5.5f} } },
            { "Pocket Plexi",       siren, -4.6f, { {"sk_time",420},{"sk_sustain",7},{"sk_volume",4.5f},{"sk_level",8} } },
            { "Drowned Repeats",    siren, 0.1f, { {"sk_time",600},{"sk_sustain",8},{"sk_volume",7.5f},{"wow",4},{"wear",5} } },
            { "Siren Eighths",      siren, -1.4f, { {"sync",1},{"div",d8D},{"sk_sustain",7},{"dry",CLEAN},{"outmode",STEREO} } },
            { "Air Raid",           siren, -6.1f, { {"sk_time",260},{"sk_sustain",9},{"sk_volume",5},{"sk_level",7.5f},{"wow",4},{"wear",3} } },

            { "Milan By Night",     milano, 0, {} },
            { "Halo Of Four",       milano, 0.2f, { {"mz_kecho",0},{"mz_khalo",1},{"mz_repeat",3},{"mz_mix",3} } },
            { "Galloping Twang",    milano, -1.1f, { {"mz_kecho",0},{"mz_khalo",1},{"mz_kreverb",0},{"mz_head2",0},{"mz_head3",0},{"mz_mix",3.5f},{"mz_treble",7} } },
            { "One-Head Slap",      milano, -0.5f, { {"mz_kecho",0},{"mz_khalo",1},{"mz_kreverb",0},{"mz_head2",0},{"mz_head3",0},{"mz_head4",0},{"mz_mix",4.5f},{"mz_treble",6} } },
            { "Repet. In Eighths",  milano, 0.7f, { {"mz_kecho",0},{"mz_krepet",1},{"mz_repeat",6},{"sync",1},{"div",d8D},{"dry",CLEAN},{"outmode",STEREO} } },
            { "Whole Orchestra",    milano, 0.3f, { {"mz_khalo",1},{"mz_repeat",7.6f},{"mz_mix",2},{"mz_treble",4},{"wow",3},{"wear",4},{"outmode",STEREO} } },

            { "Temple City",        duette, -2, {} },
            { "Duet Slapback",      duette, -1.5f, { {"du_echo",7.5f},{"du_reverb",0.5f},{"du_oil",2} } },
            { "Wet Garage",         duette, -2.5f, { {"du_echo",8.3f},{"du_reverb",7.8f},{"du_delay",2},{"du_oil",5},{"outmode",STEREO} } },
            { "Short Ring",         duette, -4.6f, { {"du_echo",8},{"du_reverb",5.2f},{"du_delay",0} } },
            { "Drum Machine",       duette, -2, { {"du_echo",8.3f},{"du_reverb",6.5f},{"sync",1},{"div",d8D},{"dry",CLEAN},{"outmode",STEREO} } },
            { "Memory Loss",        duette, -3, { {"du_echo",9},{"du_reverb",7.8f},{"du_delay",2},{"du_speed",1},{"du_oil",8},{"dry",CLEAN},{"wow",3},{"wear",5},{"hiss",2},{"outmode",STEREO} } },
        };
        return v;
    }
}

void echoes::addMachineParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p)
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def, float top = 10.0f)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, top, 0.01f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    };
    auto onoff = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    knob ("mi_vol1", "M1N1 Volume I", 5); knob ("mi_tone", "M1N1 Tone", 5); knob ("mi_strength", "M1N1 Echo", 5);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "mi_time", 1 }, "M1N1 Tape Slider", NormalisableRange<float> (echotime::kMinMs, echotime::kMaxMs, 0.1f), 210.0f,
        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));
    knob ("mi_duration", "M1N1 Repeats", 4); knob ("mi_echotone", "M1N1 Echo Tone", 7); knob ("mi_vol2", "M1N1 Volume II", 0);
    choice ("mi_out", "M1N1 Output Mode", { "Mono", "Stereo", "Ping-Pong" }, 0);

    knob ("su_vol1", "SUP3R Volume 1", 6, 12); knob ("su_tone1", "SUP3R Tone 1", 6.6f, 12); knob ("su_vol2", "SUP3R Volume 2", 0, 12); knob ("su_tone2", "SUP3R Tone 2", 6, 12);
    knob ("su_original", "SUP3R Original", 6, 12); knob ("su_rev12", "SUP3R Reverb 1-2", 8.4f, 12); knob ("su_rev34", "SUP3R Reverb 3-4", 7.2f, 12); knob ("su_rev56", "SUP3R Reverb 5-6", 6, 12);
    onoff ("su_echo1", "SUP3R Echo 1", false); onoff ("su_echo2", "SUP3R Echo 2", false); onoff ("su_echo3", "SUP3R Echo 3", true); onoff ("su_reverb", "SUP3R Reverb", false);
    choice ("su_speed", "SUP3R Tape Speed", { "Adagio", "Presto" }, 1);
    knob ("su_strength", "SUP3R Reverb Control", 6); knob ("su_duration", "SUP3R Reverb Duration", 4); knob ("su_echotone", "SUP3R Tone Control", 8);

    knob ("ng_head1", "NG4 Head 1", 0); knob ("ng_head2", "NG4 Head 2", 8); knob ("ng_head3", "NG4 Head 3", 0);
    choice ("ng_speed", "NG4 Keys", { "0: Echo Off", "1: Slow", "2: Fast" }, 2);
    knob ("ng_strength", "NG4 Reverb Control", 5.5f); knob ("ng_duration", "NG4 Reverb Duration", 5); knob ("ng_echotone", "NG4 Tone Control", 9);

    knob ("eb_record", "B4BY Record", 5); knob ("eb_repeats", "B4BY Repeats", 4); knob ("eb_echo", "B4BY Echo", 6); knob ("eb_tone", "B4BY Tone", 9);
    NormalisableRange<float> ms ((float) decade::EcoBaby::kMinMs, (float) decade::EcoBaby::kMaxMs, 0.1f); ms.setSkewForCentre (122.5f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "eb_time", 1 }, "B4BY Head Distance", ms, (float) decade::EcoBaby::kStockMs,
        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));

    knob ("oc_echo", "C4N Echo Level", 7); knob ("oc_reverb", "C4N Reverb Level", 4); knob ("oc_direct", "C4N Direct", 6); knob ("oc_oil", "C4N Oil", 4);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "oc_time", 1 }, "C4N Time", NormalisableRange<float> (0.0f, 10.0f, 0.01f), 5.0f,
        AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (decade::OilCan::timeMs (v * 0.1))) + " ms"; })));
    onoff ("oc_long", "C4N Long", true); onoff ("oc_short", "C4N Short", false);

    knob ("sl_gain", "SL4P Gain", 0); knob ("sl_blend", "SL4P Blend", 5); knob ("sl_repeats", "SL4P Repeats", 0);
    choice ("sl_time", "SL4P Time", { "100 ms", "65 ms", "45 ms" }, 1); onoff ("sl_filter", "SL4P Filter", true);

    knob ("di_input", "G1R4 Input Control", 5); knob ("di_length", "G1R4 Length Of Swell", 4); knob ("di_volume", "G1R4 Volume", 7.5f); knob ("di_treble", "G1R4 Bass/Treble", 6); knob ("di_speed", "G1R4 Disc Speed", 5);
    choice ("di_selector", "G1R4 Selector", { "ECHO", "REPEAT", "SWELL" }, 1); choice ("di_switch", "G1R4 Switch", { "1", "2", "3", "4", "1+2", "2+3", "3+4", "1+3", "2+4", "1+2+3", "2+3+4", "1+2+3+4" }, 3); onoff ("di_finger", "G1R4 Finger On The Disc", false);

    knob ("sw_modulation", "4LP3N Modulation", 6); knob ("sw_strength", "4LP3N Strength", 8); knob ("sw_duration", "4LP3N Duration", 5); knob ("sw_tone", "4LP3N Tone", 10); knob ("sw_speed", "4LP3N Tape Speed", 5);
    onoff ("sw_echo1", "4LP3N Echo 1", true); onoff ("sw_echo2", "4LP3N Echo 2", false); onoff ("sw_echo3", "4LP3N Echo 3", false); onoff ("sw_headb", "4LP3N Playback Head B", false);

    knob ("sk_level", "S1R3N4 Record Level", 7); knob ("sk_sustain", "S1R3N4 Sustain", 5); knob ("sk_volume", "S1R3N4 Echo Volume", 5);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "sk_time", 1 }, "S1R3N4 Echo Delay", NormalisableRange<float> ((float) decade::Sireko::kMinMs, (float) decade::Sireko::kMaxMs, 0.1f), 350.0f,
        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " ms"; })));

    knob ("mz_micro", "M1L4N0 Micro", 5); knob ("mz_repeat", "M1L4N0 Repeats", 4); knob ("mz_speed", "M1L4N0 Tape Speed", 5); knob ("mz_treble", "M1L4N0 Treble", 5); knob ("mz_bass", "M1L4N0 Bass", 5); knob ("mz_volume", "M1L4N0 Volume", 7); knob ("mz_mix", "M1L4N0 Echo/Normal", 4);
    onoff ("mz_kecho", "M1L4N0 Key Echo", true); onoff ("mz_khalo", "M1L4N0 Key Halo", false); onoff ("mz_kreverb", "M1L4N0 Key Reverb", true); onoff ("mz_krepet", "M1L4N0 Key Repet", false);
    onoff ("mz_head1", "M1L4N0 Halo Head 1", true); onoff ("mz_head2", "M1L4N0 Halo Head 2", true); onoff ("mz_head3", "M1L4N0 Halo Head 3", true); onoff ("mz_head4", "M1L4N0 Halo Head 4", true);
    choice ("mz_meter", "M1L4N0 Meter", { "Record", "Echo", "Output" }, 0);

    knob ("du_echo", "DU3T0 Echo Volume", 7); knob ("du_reverb", "DU3T0 Reverberation", 4.5f); choice ("du_delay", "DU3T0 Echo Delay", { "1", "2", "3" }, 1);
    knob ("du_direct", "DU3T0 Direct", 3); knob ("du_speed", "DU3T0 Disc Speed", 5); knob ("du_oil", "DU3T0 Oil", 3);
    onoff ("oc_finger", "C4N Finger On The Disc", false); onoff ("du_finger", "DU3T0 Finger On The Disc", false);
}

juce::AudioProcessorValueTreeState::ParameterLayout EchoSuiteProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    };
    auto db = [&] (const char* id, const char* name)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
            AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    };
    auto onoff = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    StringArray models = echoes::modelNames(); while (models.size() < 12) models.add ("-");        // room for more machines without moving old automation
    choice ("model", "Machine", models, 0);
    db ("input", "Input"); db ("output", "Output"); onoff ("power", "Power", true);
    onoff ("sync", "Sync", false); choice ("div", "Division", echotime::divisionNames(), 3); choice ("long", "Tape Length", { "Original", "Long (x4)" }, 0);
    onoff ("tape", "Tape Motor", true); onoff ("send", "Echo Send (footswitch)", true);
    knob ("wow", "Wow", 2.0f); knob ("wear", "Wear", 1.0f); knob ("hiss", "Hiss", 1.5f);
    choice ("dry", "Dry", { "Preamp", "Clean", "Off" }, 0); choice ("outmode", "Output Mode", { "Mono", "Stereo" }, 0); choice ("in2", "Input II Source", { "Same as I", "Side-chain" }, 0);
    onoff ("limiton", "Limiter", true);
    NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
    NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int) { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));
    echoes::addMachineParameters (p);
    decade::Advanced::addParameters (p);
    choice ("tapemodel", "Tape Model", { "Classic", "Magnetic" }, 0);
    return { p.begin(), p.end() };
}

EchoSuiteProcessor::EchoSuiteProcessor()
    : PluginBase (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withInput ("Input II", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()), machines (echoes::makeMachines (apvts))
{
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pModel = P ("model"); pIn = P ("input"); pOut = P ("output"); pLong = P ("long"); pSync = P ("sync"); pDiv = P ("div"); pTape = P ("tape"); pTapeModel = P ("tapemodel"); pSend = P ("send"); pPower = powerSwitch = P ("power");
    pDry = P ("dry"); pOutMini = P ("mi_out"); pOutMode = P ("outmode"); pIn2 = P ("in2"); pLimit = P ("limiton");
    gWow.bind (apvts, "wow"); gWear.bind (apvts, "wear"); gHiss.bind (apvts, "hiss");
    adv.bind (apvts);
    setCurrentProgram (0);
    compare.before = [this] { match.forget(); };
    compare.leave = [] (const juce::String& id) { return id.endsWith ("_finger"); };      // it acts, it is not a setting
    compare.save = [this] (juce::ValueTree& t) { t.setProperty ("program", program, nullptr); };
    compare.load = [this] (const juce::ValueTree& t) { program = juce::jlimit (0, getNumPrograms() - 1, (int) t["program"]); };
}

void EchoSuiteProcessor::setParam (const juce::String& id, float value)
{
    auto* p = apvts.getParameter (id); const float v = p->convertTo0to1 (value);
    if (std::abs (p->getValue() - v) < 1.0e-6f) return;
    p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture();
}

int EchoSuiteProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String EchoSuiteProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, getNumPrograms()) ? juce::String (presets()[(size_t) i].name) : juce::String(); }
int EchoSuiteProcessor::programModel (int i) const { return presets()[(size_t) i].model; }
void EchoSuiteProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return;
    program = i; const auto& s = presets()[(size_t) i];
    std::map<juce::String, float> want;
    for (const auto* list : { &neutral(), &neutral (s.model), &s.values }) for (auto& [id, v] : *list) want[id] = v;
    want["output"] = s.gain; want["model"] = (float) s.model;
    for (auto& [id, v] : want) if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

bool EchoSuiteProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto ok = [] (const juce::AudioChannelSet& s) { return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };
    if (! ok (l.getMainOutputChannelSet()) || ! ok (l.getMainInputChannelSet())) return false;
    const auto side = l.inputBuses.size() > 1 ? l.inputBuses.getReference (1) : juce::AudioChannelSet::disabled();
    return side.isDisabled() || ok (side);
}

echoes::Common EchoSuiteProcessor::readCommon() const
{
    echoes::Common c;
    c.motor = pTape->load() > 0.5f; c.send = pSend->load() > 0.5f; c.sync = pSync->load() > 0.5f; c.longTape = pLong->load() > 0.5f; c.power = pPower->load() > 0.5f;
    c.syncMs = echotime::syncedMs ((int) pDiv->load(), hostBpm.load());
    c.output = output; c.wow = gWow.v; c.wear = gWear.v; c.hiss = gHiss.v; c.magnetic = pTapeModel->load() > 0.5f; c.original = preamp;
    return c;
}

void EchoSuiteProcessor::prepareDsp (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    const int maxBlock = juce::jmax (samplesPerBlock, kChunk);
    const size_t stages = sampleRate < 80000.0 ? 1 : 0;
    for (auto [os, chans] : { std::pair { &upsampler, 4 }, std::pair { &downsampler, 2 } })
    {
        *os = std::make_unique<juce::dsp::Oversampling<float>> ((size_t) chans, stages, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true);
        (*os)->initProcessing ((size_t) kChunk);
    }
    const int latency = (int) std::round (upsampler->getLatencyInSamples());
    dryDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, 2 }); dryDelay.setDelay ((float) latency);
    const int dry = (int) pDry->load();
    for (auto [s, v] : { std::pair { &sInGain, juce::Decibels::decibelsToGain (pIn->load()) }, std::pair { &sOutGain, juce::Decibels::decibelsToGain (pOut->load()) },
                         std::pair { &sPower, pPower->load() > 0.5f ? 1.0f : 0.0f }, std::pair { &sClean, dry == 1 ? 1.0f : 0.0f } })
    { s->reset (sampleRate, 0.03); s->setCurrentAndTargetValue (v); }
    for (auto* g : { &gWow, &gWear, &gHiss }) g->go (1.0);
    preamp = dry == 0 ? 1.0 : 0.0; fade = 1.0f;
    playing = juce::jlimit (0, (int) echoes::kModels - 1, model()); output = wantedOutput (playing);
    for (auto& m : machines) m->prepare (sampleRate * (double) upsampler->getOversamplingFactor(), readCommon());
    adv.prepare (sampleRate); match.prepare (sampleRate);
    for (auto& d : dcBlock) { d.setLowPass (sampleRate, 8.0); d.reset(); }
    work.setSize (4, maxBlock); clean.setSize (2, maxBlock);
    setLatencySamples (latency + adv.latency());
}

void EchoSuiteProcessor::render (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    if (numSamples == 0) return;
    if (numSamples > work.getNumSamples()) { work.setSize (4, numSamples); clean.setSize (2, numSamples); }
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto bpm = pos->getBpm(); bpm.hasValue() && *bpm > 1.0) hostBpm.store (*bpm);

    {   // INPUT I (main bus) and INPUT II (the same, or the side-chain)
        const bool side = pIn2->load() > 0.5f; auto main = getBusBuffer (buffer, true, 0); const int nm = main.getNumChannels();
        for (int c = 0; c < 2; ++c) if (nm > 0) work.copyFrom (c, 0, main, juce::jmin (c, nm - 1), 0, numSamples); else work.clear (c, 0, numSamples);
        juce::AudioBuffer<float> aux; if (side && getBusCount (true) > 1 && getBus (true, 1)->isEnabled()) aux = getBusBuffer (buffer, true, 1);
        const int na = aux.getNumChannels();
        for (int c = 0; c < 2; ++c)
            if (! side) work.copyFrom (2 + c, 0, work, c, 0, numSamples);
            else if (na > 0) work.copyFrom (2 + c, 0, aux, juce::jmin (c, na - 1), 0, numSamples);
            else work.clear (2 + c, 0, numSamples);
    }
    if (autoSamplesLeft.load() > 0)
    {
        const float pk = juce::jmax (autoPeak.load(), work.getMagnitude (0, 0, numSamples), work.getMagnitude (1, 0, numSamples)); autoPeak.store (pk);
        if (autoSamplesLeft.fetch_sub (numSamples) <= numSamples)
        {
            autoSamplesLeft.store (0);
            if (pk > 1.0e-4f) { autoResultDb.store (juce::jlimit (-24.0f, 24.0f, -10.0f - juce::Decibels::gainToDecibels (pk))); autoReady.store (true); }
        }
    }

    const int dry = (int) pDry->load(), wantModel = juce::jlimit (0, (int) echoes::kModels - 1, model()), wantOutput = wantedOutput (wantModel);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load())); sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load()));
    sPower.setTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f); sClean.setTargetValue (dry == 1 ? 1.0f : 0.0f);

    float inPeak = 0.0f;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        const double glide = 1.0 - std::exp (-(double) n / (0.015 * sr));
        for (auto* g : { &gWow, &gWear, &gHiss }) g->go (glide);
        preamp += ((dry == 0 ? 1.0 : 0.0) - preamp) * glide;
        const bool changing = wantModel != playing || wantOutput != output;
        if (changing && fade <= 0.0f)
        {
            output = wantOutput;
            if (wantModel != playing) { playing = wantModel; machines[(size_t) playing]->reset (readCommon()); }      // it starts with an empty tape
        }
        auto& machine = *machines[(size_t) playing];
        machine.set (readCommon(), glide);

        float* x[4]; for (int k = 0; k < 4; ++k) x[k] = work.getWritePointer (k, start);
        for (int i = 0; i < n; ++i)
        {
            const float g = sInGain.getNextValue(); for (auto* ch : x) ch[i] *= g;
            inPeak = juce::jmax (inPeak, std::abs (x[0][i]), std::abs (x[1][i]));
            for (int k = 0; k < 2; ++k) clean.setSample (k, start + i, x[k][i]);
            if (output == 0) { x[0][i] = 0.5f * (x[0][i] + x[1][i]); x[2][i] = 0.5f * (x[2][i] + x[3][i]); x[1][i] = x[0][i]; x[3][i] = x[2][i]; }
        }
        juce::dsp::AudioBlock<float> inBlock (x, 4, (size_t) n), outBlock (x, 2, (size_t) n);
        auto up = upsampler->processSamplesUp (inBlock);
        auto wet = downsampler->processSamplesUp (outBlock);      // only for its buffer at the high rate
        const float* u[4]; for (int k = 0; k < 4; ++k) u[k] = up.getChannelPointer ((size_t) k);
        float* y[2] { wet.getChannelPointer (0), wet.getChannelPointer (1) };
        for (int i = 0; i < (int) up.getNumSamples(); ++i)
        {
            const double a[2] { u[0][i], u[1][i] }, b[2] { u[2][i], u[3][i] }; double o[2];
            machine.process (a, b, o); y[0][i] = (float) o[0]; y[1][i] = (float) o[1];
        }
        downsampler->processSamplesDown (outBlock);

        const float step = (changing && fade > 0.0f ? -1.0f : 1.0f) / (0.015f * (float) sr);      // 15 ms out, 15 ms in
        if (step < 0.0f || fade < 1.0f) for (int i = 0; i < n; ++i) { fade = juce::jlimit (0.0f, 1.0f, fade + step); x[0][i] *= fade; x[1][i] *= fade; }
    }
    inLevel.store (inPeak); recLevel.store ((float) machines[(size_t) playing]->recordLevel());
    for (int k = 0; k < 6; ++k) headMs[k].store ((float) machines[(size_t) playing]->times[k]);

    const int numOut = getMainBusNumOutputChannels(); const bool limitOn = pLimit->load() > 0.5f;
    adv.update(); match.begin (pOut->load(), true);
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const float pw = sPower.getNextValue(), cl = sClean.getNextValue(), g = sOutGain.getNextValue(); float v[2], in = 0.0f;
        for (int k = 0; k < 2; ++k)
        {
            dryDelay.pushSample (k, clean.getSample (k, i)); const float d = dryDelay.popSample (k); in += 0.5f * d;
            const float w = (float) dcBlock[k].highPass (work.getSample (k, i)) + cl * d;
            v[k] = (float) (g * adv.cut (pw * w + (1.0f - pw) * d, k));     // POWER off: the untouched input
        }
        adv.finish (v[0], v[1], limitOn, in); match.push (in, v[0], v[1]);
        if (numOut >= 2) { buffer.setSample (0, i, v[0]); buffer.setSample (1, i, v[1]); }
        else if (numOut == 1) buffer.setSample (0, i, 0.5f * (v[0] + v[1]));
        peak = juce::jmax (peak, std::abs (v[0]), std::abs (v[1]));
    }
    for (int k = numOut; k < buffer.getNumChannels(); ++k) buffer.clear (k, 0, numSamples);
    adv.endBlock(); outLevel.store (peak); limitGR.store (adv.gainReduction()); match.end (adv.gainReduction());
}

void EchoSuiteProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState(); state.setProperty ("stateVersion", zurra::kStateVersion, nullptr); state.setProperty ("program", program, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}
void EchoSuiteProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size); if (! xml || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml); apvts.replaceState (state); match.forget();
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (auto child = state.getChildWithProperty ("id", rp->paramID); child.isValid())
                if (const float v = rp->convertTo0to1 ((float) child.getProperty ("value")); std::abs (rp->getValue() - v) > 1.0e-4f) rp->setValueNotifyingHost (v);
    program = juce::jlimit (0, getNumPrograms() - 1, (int) state.getProperty ("program", 0));
}

juce::AudioProcessorEditor* EchoSuiteProcessor::createEditor() { return new EchoSuiteEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new EchoSuiteProcessor(); }
