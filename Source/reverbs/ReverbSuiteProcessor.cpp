#include "ReverbSuiteProcessor.h"
#include "ReverbSuiteEditor.h"

namespace
{
    using Values = std::vector<std::pair<juce::String, float>>;
    struct Preset { juce::String name; int model; float gain; Values values; };      // gain: OUTPUT, so that they all come out alike
    enum { PRE, CLEAN, OFF };

    // what a preset does not name goes back to this (the machine's own knobs too). The suite is stereo: MONO is there for who wants it
    const Values& neutral()
    {
        static const Values v { {"power",1},{"dry",PRE},{"outmode",1},{"width",1},{"predelay",0},{"tension",5},{"decay",5},{"send",1},{"kickamt",6} };
        return v;
    }
    const Values& neutral (int model)
    {
        static const Values v[reverbs::kModels] {
            {},       // the room's go back to the parameters' own defaults
            { {"sf_gain",6},{"sf_blend",5},{"sf_tone",6},{"sf_reverb",1} },
            { {"ma_intensity",6},{"ma_normal",5},{"ma_dwell",10},{"ma_reverb",1},{"ma_mike",0} },
            { {"ki_direct",5.5f},{"ki_reverb",5},{"ki_dwell",4},{"ki_old",0},{"ki_kill",0} },
            { {"fa_volume",7},{"fa_bass",5},{"fa_treble",6},{"fa_reverb",7},{"fa_lock",0} },
            { {"ne_reverb",4},{"ne_foot",1},{"ne_strong",0} },
            { {"fu_dwell",6},{"fu_mixer",5},{"fu_tone",7},{"fu_reverb",1} },
            { {"sr_intensity",5},{"sr_range",1},{"sr_reverb",1} },
            { {"ri_time",5},{"ri_mode",0},{"ri_tape",2} },
            { {"pi_time",7},{"pi_mode",1},{"pi_two",1} },
            { {"lt_mix",7.5f},{"lt_foot",1},{"lt_size",5},{"lt_tone",5},{"lt_wobble",0} },
            { {"ca_prog",0},{"ca_a",7},{"ca_b",4},{"ca_c",7},{"ca_mix",4.5f},{"ca_effect",1},{"ca_clock",5},{"ca_swirl",5},{"ca_hold",0},{"ca_low",20},{"ca_high",20000},{"ca_comp",0} },
            { {"ni_size",5},{"ni_time",5},{"ni_tone",5},{"ni_speed",3},{"ni_depth",3.5f},{"ni_mix",5},{"ni_bloom",0},{"ni_foot",1},{"ni_sway",1} },
            { {"we_reverb",5},{"we_decay",6},{"we_delay",8},{"we_size",5},{"we_tone",5},{"we_drift",5},{"we_hiss",5} },
            { {"lm_dwell",6},{"lm_mix",6},{"lm_sat",4},{"lm_gate",1},{"lm_thresh",5},{"lm_hold",5},{"lm_release",2.5f} },
            { {"bk_mix",4.5f},{"bk_damp",5},{"bk_decay",4},{"bk_volume",5},{"bk_endless",0},{"bk_foot",1},{"bk_fall",0},{"bk_size",5},{"bk_drift",3},{"bk_lows",5} },
            { {"pl_time",4.7f},{"pl_bass",0},{"pl_mix",4},{"pl_comp",1},{"pl_coils",0} },
            { {"az_room",1},{"az_send",5},{"az_bass",5},{"az_top",10},{"az_mics",5},{"az_steam",5},{"az_mix",4},{"az_tiles",10},{"az_ripple",0} },
        };
        return v[model];
    }
    const std::vector<Preset>& presets()
    {
        using namespace reverbs;
        static const std::vector<Preset> all = []
        {
            std::vector<Preset> v;
            for (size_t i = 0; i < VrEngine::presets().size(); ++i)       // those of V1NT4GE R00M, as they are there: they were already alike
            {
                const auto& p = VrEngine::presets()[i]; Preset q { p.name, room, 0, {} };
                for (auto& [id, value] : p.values) q.values.push_back ({ juce::String ("vr_") + id, value });
                v.push_back (q);
            }
            for (const auto& p : std::vector<Preset> {
                { "Solid Surf",       surf, 0, {} },
                { "Silver Room",      surf, -0.5f, { {"sf_gain",5},{"sf_blend",3},{"sf_tone",3} } },
                { "Big Wave",         surf, -6, { {"sf_gain",10},{"sf_blend",8},{"sf_tone",8} } },
                { "Two Tanks Wide",   surf, -2.5f, { {"sf_gain",8},{"sf_blend",6},{"width",1.4f},{"predelay",18} } },
                { "Fog Bank",         surf, -4.5f, { {"sf_gain",10},{"sf_blend",9},{"sf_tone",1},{"decay",9},{"tension",2},{"predelay",45} } },
                { "Springs On A Send", surf, -8, { {"sf_gain",10},{"sf_blend",10},{"sf_tone",6},{"dry",OFF} } },

                { "Sixty Six",        suitcase, -0.5f, {} },
                { "Beach Luggage",    suitcase, -5, { {"ma_intensity",8.5f},{"ma_normal",4} } },
                { "Mike Jack",        suitcase, -6, { {"ma_intensity",6.5f},{"ma_normal",4},{"ma_mike",1} } },
                { "Small Compartment", suitcase, 0, { {"ma_intensity",8},{"ma_normal",5.5f},{"ma_dwell",4},{"decay",1.5f},{"tension",8} } },
                { "Two Suitcases",    suitcase, -3.5f, { {"ma_intensity",7.5f},{"dry",CLEAN},{"predelay",25},{"width",1.3f} } },
                { "Lost Luggage",     suitcase, -9, { {"ma_intensity",10},{"dry",OFF},{"decay",8},{"tension",3} } },

                { "Stage Center",     kicker, 0.5f, {} },
                { "Anderton 76",      kicker, -4.5f, { {"ki_reverb",7},{"ki_dwell",5},{"ki_old",1} } },
                { "Drip Drop",        kicker, -8.5f, { {"ki_direct",5},{"ki_reverb",7},{"ki_dwell",6.5f},{"tension",3},{"kickamt",7} } },
                { "Loose Coils",      kicker, -7, { {"ki_direct",3},{"ki_reverb",8},{"ki_dwell",5},{"tension",0},{"kickamt",8} } },
                { "Tight Room",       kicker, -1.5f, { {"ki_reverb",7},{"ki_dwell",5},{"tension",10},{"decay",1} } },
                { "Thunder Sheet",    kicker, -12.5f, { {"ki_direct",0},{"ki_reverb",8},{"ki_dwell",5},{"tension",1.5f},{"decay",8.5f},{"kickamt",10},{"width",1.5f} } },

                { "Grey Box",         faro, 1, {} },
                { "Camerano 67",      faro, -1, { {"fa_bass",4},{"fa_treble",8},{"fa_reverb",8.5f} } },
                { "Combo Organ",      faro, -1, { {"input",6},{"fa_volume",5.5f},{"fa_bass",6},{"fa_treble",7},{"fa_reverb",7.5f} } },
                { "Hot Germanium",    faro, 2.5f, { {"input",14},{"fa_volume",4},{"fa_bass",3.5f},{"fa_treble",4.5f},{"fa_reverb",8} } },
                { "Two Lighthouses",  faro, -3, { {"fa_treble",7},{"fa_reverb",9},{"predelay",22},{"width",1.4f} } },
                { "Night Beam",       faro, -2.5f, { {"fa_bass",7},{"fa_treble",3},{"fa_reverb",10},{"dry",OFF},{"decay",9},{"tension",2} } },

                { "Neptune City",     neptune, -9.5f, {} },
                { "One Knob Wash",    neptune, -9, { {"ne_reverb",8.5f} } },
                { "Strong Input",     neptune, 0, { {"ne_reverb",3},{"ne_strong",1} } },
                { "Dirty Trident",    neptune, -16, { {"ne_reverb",5.5f},{"input",9},{"decay",3} } },
                { "Two Grey Boxes",   neptune, -11, { {"ne_reverb",5},{"dry",CLEAN},{"width",1.3f},{"predelay",22} } },
                { "Sea Floor",        neptune, -10, { {"ne_reverb",10},{"dry",OFF},{"decay",9},{"tension",2},{"predelay",35} } },

                { "Break Water",      breaker, -2.5f, {} },
                { "Low Tide",         breaker, 2.5f, { {"fu_dwell",3},{"fu_mixer",3},{"fu_tone",4} } },
                { "Dripping Wet",     breaker, -7.5f, { {"fu_dwell",9},{"fu_mixer",6.5f},{"fu_tone",8} } },
                { "Night Swim",       breaker, 1.5f, { {"fu_dwell",7},{"fu_mixer",7},{"fu_tone",0},{"decay",7},{"tension",3} } },
                { "Two Boxes Apart",  breaker, -4, { {"fu_mixer",6},{"fu_tone",6},{"width",1.4f},{"predelay",20} } },
                { "Springs Only",     breaker, -5.5f, { {"fu_mixer",10},{"fu_tone",6},{"dry",OFF} } },

                { "Sixty One",        jolt, -0.5f, {} },
                { "Grey Cloth",       jolt, -1, { {"sr_intensity",3},{"sr_range",0} } },
                { "Bright Spark",     jolt, -2.5f, { {"sr_intensity",5.5f},{"sr_range",2} } },
                { "Concert Hall Magic", jolt, -3, { {"sr_intensity",8},{"decay",7},{"predelay",20},{"width",1.3f} } },
                { "Storm Far Away",   jolt, -5.5f, { {"sr_intensity",10},{"sr_range",0},{"dry",CLEAN},{"decay",9},{"tension",2},{"predelay",60} } },
                { "Lightning On A Send", jolt, -4.5f, { {"sr_intensity",10},{"sr_range",2},{"dry",OFF} } },

                { "Walnut Sideboard", rainbow, 0, {} },
                { "End Of The Rainbow", rainbow, -2.5f, { {"ri_time",10} } },
                { "Sunday Records",   rainbow, 1, { {"ri_time",3},{"decay",3.5f},{"predelay",12} } },
                { "Dubbing A To B",   rainbow, -1.5f, { {"ri_time",8},{"ri_tape",3} } },
                { "Dubbing B To A Slowly", rainbow, -2, { {"ri_time",10},{"ri_tape",4},{"tension",2},{"decay",8},{"predelay",60} } },
                { "Record Button",    rainbow, 0, { {"ri_time",10},{"ri_mode",2} } },

                { "Walnut Box",       fan, 0, {} },
                { "Listening Room",   fan, 1.5f, { {"pi_time",5},{"decay",3.5f},{"tension",7} } },
                { "Two And A Half Seconds", fan, -5.5f, { {"pi_time",10},{"decay",7},{"width",1.3f} } },
                { "Hi-Fi Salon",      fan, 0.5f, { {"pi_time",7.5f},{"dry",CLEAN},{"predelay",28},{"highcut",6500} } },
                { "Open Fan",         fan, -3, { {"pi_time",9},{"tension",3},{"decay",8},{"predelay",15},{"width",1.6f} } },
                { "Tape Return",      fan, -2.5f, { {"pi_time",10},{"dry",OFF} } },

                { "Siesta",           lizard, -0.5f, { {"lt_tone",6},{"decay",7} } },
                { "White Wall",       lizard, -2, { {"lt_mix",7},{"lt_size",1.5f},{"lt_tone",7.5f},{"decay",6} } },
                { "Hot Stones",       lizard, -1, { {"lt_mix",8.5f},{"lt_tone",3.5f},{"decay",9},{"predelay",15} } },
                { "Lizard Tremble",   lizard, -2.5f, { {"lt_mix",7.5f},{"lt_size",6},{"lt_tone",7},{"lt_wobble",6},{"decay",8.5f},{"width",1.3f} } },
                { "Dry Well",         lizard, -1.5f, { {"lt_mix",7.5f},{"lt_size",9},{"lt_tone",6},{"lt_wobble",2.5f},{"decay",9},{"predelay",30} } },
                { "Only The Tail",    lizard, -4, { {"lt_mix",9},{"lt_size",6.5f},{"lt_tone",7.5f},{"lt_wobble",3},{"decay",10},{"dry",OFF} } },

                { "Nave",             cathedral, -1.6f, { {"predelay",25} } },
                { "Side Chapel",      cathedral, -2.6f, { {"ca_prog",1},{"ca_a",5},{"ca_b",7},{"ca_c",5},{"ca_mix",4} } },
                { "Choir Stalls",     cathedral, -1.8f, { {"ca_prog",2},{"ca_a",6},{"ca_b",3},{"ca_c",6},{"ca_mix",6} } },
                { "Stained Glass",    cathedral, -1, { {"ca_prog",6},{"ca_a",7},{"ca_b",6},{"ca_c",6},{"ca_mix",4.5f},{"predelay",30} } },
                { "Organ Tremulant",  cathedral, 2.8f, { {"ca_prog",4},{"ca_a",6},{"ca_b",9},{"ca_c",7},{"ca_mix",10} } },
                { "Bell Tower",       cathedral, 0, { {"ca_prog",5},{"ca_a",10},{"ca_b",4},{"ca_c",6},{"ca_mix",3.5f} } },
                { "Vespers Backwards", cathedral, -1.5f, { {"ca_prog",7},{"ca_a",7},{"ca_b",5},{"ca_c",5},{"ca_mix",5} } },
                { "Jet Over The Dome", cathedral, -1.5f, { {"ca_prog",3},{"ca_a",6},{"ca_b",1.5f},{"ca_c",8},{"ca_mix",7} } },
                { "Crypt",            cathedral, -1.2f, { {"ca_a",8},{"ca_b",2},{"ca_c",9},{"ca_clock",0},{"predelay",40} } },
                { "Rose Window On A Send", cathedral, -0.3f, { {"ca_a",7},{"ca_b",8},{"ca_c",3},{"ca_mix",10},{"dry",OFF} } },
                { "Held Breath",      cathedral, -3.5f, { {"predelay",35},{"ca_low",180},{"ca_high",6000},{"ca_comp",7} } },
                { "First Fog",        fog, -5.5f, {} },
                { "Breath On Glass",  fog, -4, { {"ni_size",1.5f},{"ni_time",2.5f},{"ni_tone",7},{"ni_depth",2.5f},{"ni_mix",4.5f} } },
                { "Harbour At Six",   fog, -1, { {"ni_size",7},{"ni_time",7},{"ni_tone",4},{"ni_speed",1.5f},{"ni_depth",5},{"ni_bloom",1},{"ni_mix",6} } },
                { "Low Cloud",        fog, -4, { {"ni_size",6},{"ni_time",6},{"ni_tone",1.5f},{"ni_depth",3},{"predelay",25} } },
                { "Seasick",          fog, -5, { {"ni_size",6},{"ni_time",5},{"ni_tone",6},{"ni_speed",6.5f},{"ni_depth",7},{"ni_mix",5.5f} } },
                { "Lost Ship",        fog, -0.5f, { {"ni_size",8},{"ni_time",9},{"ni_tone",3.5f},{"ni_speed",2},{"ni_depth",7.5f},{"ni_bloom",1},{"ni_mix",10},{"dry",OFF} } },

                { "Down The Well",    well, 3, {} },
                { "Stone Steps",      well, 0.5f, { {"we_reverb",4.5f},{"we_decay",4},{"we_delay",4.5f},{"we_tone",6.5f} } },
                { "Rusty Bucket",     well, 1, { {"we_reverb",5.5f},{"we_decay",9.5f},{"we_delay",1.5f},{"we_tone",7} } },
                { "Rope And Pulley",  well, -0.5f, { {"we_reverb",6},{"we_decay",7.5f},{"we_delay",10},{"we_size",6},{"we_drift",10},{"width",1.3f} } },
                { "Deep Water",       well, 0.5f, { {"we_reverb",6},{"we_decay",9.5f},{"we_delay",10},{"we_size",8.5f},{"we_tone",3},{"we_hiss",3},{"predelay",30} } },
                { "Only The Echo Of It", well, 0, { {"we_reverb",10},{"we_decay",8.5f},{"we_delay",9},{"we_size",6.5f},{"we_hiss",3},{"dry",OFF} } },
                { "Slam The Door",    slam, -1.5f, {} },
                { "Sponge Cake",      slam, 1, { {"lm_dwell",5},{"lm_mix",7},{"lm_sat",0},{"lm_gate",0} } },
                { "Hallway In 1984",  slam, -4.5f, { {"lm_dwell",7.5f},{"lm_mix",7},{"lm_sat",7},{"lm_hold",6},{"lm_release",0} } },
                { "Burnt Springs",    slam, -1, { {"lm_dwell",8},{"lm_mix",6.5f},{"lm_sat",8.5f},{"lm_gate",0},{"decay",4} } },
                { "Short Leash",      slam, -3, { {"lm_dwell",6},{"lm_mix",6.5f},{"lm_sat",3},{"lm_thresh",6.5f},{"lm_hold",2},{"lm_release",5},{"tension",7} } },
                { "Next Door Neighbour", slam, -15.5f, { {"lm_dwell",8},{"lm_mix",10},{"lm_sat",6},{"lm_hold",7},{"lm_release",3},{"dry",OFF},{"predelay",30} } },
                { "Look Down",        abyss, -5.9f, {} },
                { "Steps Of Wet Stone", abyss, -6.7f, { {"bk_mix",4},{"bk_damp",7.5f},{"bk_decay",1},{"bk_size",1.5f} } },
                { "No Floor",         abyss, -5.7f, { {"bk_mix",4},{"bk_endless",1},{"bk_decay",5},{"bk_lows",6} } },
                { "Black Water",      abyss, -9, { {"bk_mix",5},{"bk_damp",1.5f},{"bk_decay",8},{"bk_size",8},{"bk_lows",6},{"predelay",40} } },
                { "Rockslide",        abyss, -11, { {"bk_damp",6},{"bk_decay",7},{"bk_size",6.5f},{"bk_drift",8.5f} } },
                { "Edge Of The Howl", abyss, -5.6f, { {"bk_mix",3.5f},{"bk_damp",6.5f},{"bk_endless",1},{"bk_decay",5.8f},{"bk_lows",5},{"predelay",20} } },
                { "Only The Echo Below", abyss, -6.1f, { {"bk_mix",10},{"bk_damp",4},{"bk_decay",9},{"bk_size",7},{"dry",OFF} } },
                { "Two Square Metres", sheet, -3.2f, {} },
                { "Lead Vocal 1971",  sheet, -1.6f, { {"pl_time",6},{"pl_bass",2},{"pl_mix",3.5f},{"predelay",60} } },
                { "Snare On Steel",   sheet, -2.7f, { {"pl_time",2},{"pl_bass",1},{"pl_mix",4.5f} } },
                { "Damper Closed",    sheet, -2.8f, { {"pl_time",0},{"pl_mix",5} } },
                { "Cellar Of The Studio", sheet, -6.7f, { {"pl_time",10},{"pl_mix",4.5f},{"predelay",25},{"pl_coils",1},{"width",1.3f} } },
                { "Steel On A Send",  sheet, -2.8f, { {"pl_time",5.5f},{"pl_bass",1},{"pl_mix",10},{"dry",OFF} } },
                { "Taking The Waters", baths, -3.3f, {} },
                { "Singing In The Shower", baths, -3.5f, { {"az_room",0},{"az_mics",3},{"az_steam",9} } },
                { "Empty Pool",       baths, -2.1f, { {"az_room",2},{"az_mix",3.5f},{"az_steam",3} } },
                { "Night Swimming",   baths, -3.5f, { {"az_room",2},{"az_ripple",7},{"az_top",5.5f},{"az_steam",8},{"decay",6.5f} } },
                { "Turkish Bath",     baths, -4.4f, { {"az_room",1},{"az_steam",10},{"az_ripple",3},{"az_bass",3},{"decay",7},{"predelay",20} } },
                { "Tape Before The Tiles", baths, -2.5f, { {"az_bass",9},{"az_top",7},{"predelay",110},{"az_mics",7} } },
                { "Drums In The Washroom", baths, -4.8f, { {"az_room",0},{"az_send",8.5f},{"az_bass",6.5f},{"az_steam",2},{"decay",3} } },
                { "Half The Tiles Fell Off", baths, -4.5f, { {"az_room",1},{"az_tiles",3},{"az_send",7},{"az_mix",5} } },
                { "Down The Pipe",    baths, -3, { {"az_room",2},{"az_mix",10},{"az_mics",8},{"dry",OFF} } },
            })
                v.push_back (p);
            return v;
        }();
        return all;
    }
}

void reverbs::addMachineParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& p)
{
    using namespace juce;
    auto knob = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (v, 1); })));
    };
    auto onoff = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };

    knob ("sf_gain", "SURF Gain", 6); knob ("sf_blend", "SURF Blend", 5); knob ("sf_tone", "SURF Tone", 6); onoff ("sf_reverb", "SURF Reverb (footswitch)", true);
    knob ("ma_intensity", "M4L3T4 Reverb Intensity", 6); knob ("ma_normal", "M4L3T4 Norm Volume", 5); knob ("ma_dwell", "M4L3T4 Dwell", 10); onoff ("ma_reverb", "M4L3T4 Reverb (footswitch)", true); onoff ("ma_mike", "M4L3T4 Mike Jack", false);
    knob ("ki_direct", "K1CK Direct", 5.5f); knob ("ki_reverb", "K1CK Reverb", 5); knob ("ki_dwell", "K1CK Dwell", 4); onoff ("ki_old", "K1CK 1976", false); onoff ("ki_kill", "K1CK Kill", false);
    knob ("fa_volume", "F4R0 Volume", 7); knob ("fa_bass", "F4R0 Bass", 5); knob ("fa_treble", "F4R0 Treble", 6); knob ("fa_reverb", "F4R0 Reverb", 7); onoff ("fa_lock", "F4R0 Springs Locked", false);
    knob ("ne_reverb", "N3PTUN0 Reverberation", 4); onoff ("ne_foot", "N3PTUN0 Reverb (footswitch)", true); onoff ("ne_strong", "N3PTUN0 Strong Input", false);
    knob ("fu_dwell", "R0MP30L4S Dwell", 6); knob ("fu_mixer", "R0MP30L4S Mixer", 5); knob ("fu_tone", "R0MP30L4S Tone", 7); onoff ("fu_reverb", "R0MP30L4S Reverb (footswitch)", true);
    knob ("sr_intensity", "CH1SP4 Intensity", 5); p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "sr_range", 1 }, "CH1SP4 Range", StringArray { "Bass", "Normal", "Treble" }, 1)); onoff ("sr_reverb", "CH1SP4 Reverb (foot pedal)", true);
    knob ("ri_time", "1R1S Reverberation Time", 5); p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "ri_mode", 1 }, "1R1S Reverberation", StringArray { "On", "Off", "Record" }, 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "ri_tape", 1 }, "1R1S Tape Mode", StringArray { "B", "A", "Off", "A > B", "B > A" }, 2));
    knob ("pi_time", "4B4N1C0 Time", 7); onoff ("pi_mode", "4B4N1C0 Reverberation", true); onoff ("pi_two", "4B4N1C0 Two Spring Tanks", true);
    knob ("lt_mix", "L4G4RT1J4 Mix", 7.5f); onoff ("lt_foot", "L4G4RT1J4 Tail (footswitch)", true); knob ("lt_size", "L4G4RT1J4 Size", 5); knob ("lt_tone", "L4G4RT1J4 Tone", 5); knob ("lt_wobble", "L4G4RT1J4 Wobble", 0);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "ca_prog", 1 }, "C4T3DR4L Program", StringArray { "Hall", "Plate", "Chorus", "Flange", "Tremolo", "Pitch Echo", "Shimmer", "Reverse" }, 0));
    knob ("ca_a", "C4T3DR4L Knob A", 7); knob ("ca_b", "C4T3DR4L Knob B", 4); knob ("ca_c", "C4T3DR4L Knob C", 7); knob ("ca_mix", "C4T3DR4L Mix", 4.5f); onoff ("ca_effect", "C4T3DR4L Effect", true);
    knob ("ca_clock", "C4T3DR4L Clock", 5); knob ("ca_swirl", "C4T3DR4L Swirl", 5); onoff ("ca_hold", "C4T3DR4L Hold", false);
    auto hertz = [&] (const char* id, const char* name, float from, float to, float middle, float def, auto&& says) { NormalisableRange<float> r (from, to, 1.0f); r.setSkewForCentre (middle); p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withStringFromValueFunction (says))); };
    hertz ("ca_low", "C4T3DR4L Reverb Low Cut", 20.0f, 1000.0f, 200.0f, 20.0f, [] (float v, int) { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; });
    hertz ("ca_high", "C4T3DR4L Reverb High Cut", 1000.0f, 20000.0f, 5000.0f, 20000.0f, [] (float v, int) { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; });
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "ca_comp", 1 }, "C4T3DR4L Reverb Compressor", NormalisableRange<float> (0.0f, 10.0f, 0.01f), 0.0f, AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v < 0.005f ? String ("OFF") : String (v, 1); })));
    knob ("ni_size", "N13BL4 Size", 5); knob ("ni_time", "N13BL4 Time", 5); knob ("ni_tone", "N13BL4 Tone", 5); knob ("ni_speed", "N13BL4 Speed", 3); knob ("ni_depth", "N13BL4 Depth", 3.5f); knob ("ni_mix", "N13BL4 Mix", 5);
    onoff ("ni_bloom", "N13BL4 Bloom", false); onoff ("ni_foot", "N13BL4 Tail (footswitch)", true); onoff ("ni_sway", "N13BL4 Modulation", true);
    knob ("we_reverb", "P0Z0 Reverb", 5); knob ("we_decay", "P0Z0 Decay", 6); knob ("we_delay", "P0Z0 Delay", 8); knob ("we_size", "P0Z0 Size", 5); knob ("we_tone", "P0Z0 Tone", 5); knob ("we_drift", "P0Z0 Drift", 5); knob ("we_hiss", "P0Z0 Hiss", 5);
    auto unit = [&] (const char* id, const char* name, float def, String (*text) (float, int)) { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def, AudioParameterFloatAttributes().withStringFromValueFunction (text))); };
    knob ("lm_dwell", "P0RT4Z0 Dwell", 6); knob ("lm_mix", "P0RT4Z0 Mix", 6); knob ("lm_sat", "P0RT4Z0 Saturation", 4); onoff ("lm_gate", "P0RT4Z0 Gate", true);
    unit ("lm_thresh", "P0RT4Z0 Gate Threshold", 5, [] (float v, int) { return String (SlamMachine::thresholdDb (v), 1) + " dB"; }); unit ("lm_hold", "P0RT4Z0 Gate Hold", 5, [] (float v, int) { return String (roundToInt (1000.0 * SlamMachine::holdTime (v))) + " ms"; });
    unit ("lm_release", "P0RT4Z0 Gate Release", 2.5f, [] (float v, int) { return String (roundToInt (1000.0 * SlamMachine::releaseTime (v))) + " ms"; });
    knob ("bk_mix", "4B1SM0 Mix", 4.5f); knob ("bk_damp", "4B1SM0 Damp", 5); knob ("bk_decay", "4B1SM0 Decay", 4); knob ("bk_volume", "4B1SM0 Volume", 5); onoff ("bk_endless", "4B1SM0 Endless Loop", false);
    onoff ("bk_foot", "4B1SM0 On (footswitch)", true); onoff ("bk_fall", "4B1SM0 Fall (footswitch)", false); knob ("bk_size", "4B1SM0 Size", 5); knob ("bk_drift", "4B1SM0 Drift", 3); knob ("bk_lows", "4B1SM0 Lows", 5);
    knob ("pl_time", "PL4NCH4 Reverberation Time", 4.7f); p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "pl_bass", 1 }, "PL4NCH4 Bass Cut", StringArray { "0", "-4 dB", "-10 dB", "-16 dB" }, 0));
    knob ("pl_mix", "PL4NCH4 Mix", 4); onoff ("pl_comp", "PL4NCH4 Compressor", true); onoff ("pl_coils", "PL4NCH4 Two Coils", false);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "az_room", 1 }, "B4LN34R10 Room", StringArray { "Bath", "Chamber", "Pool" }, 1));
    knob ("az_send", "B4LN34R10 Send", 5); knob ("az_bass", "B4LN34R10 Bass Cut", 5); knob ("az_top", "B4LN34R10 Top Cut", 10); knob ("az_mics", "B4LN34R10 Mics", 5); knob ("az_mix", "B4LN34R10 Mix", 4);
    unit ("az_steam", "B4LN34R10 Steam", 5, [] (float v, int) { return String (roundToInt (decade::TiledChamber::humidity (0.1 * v))) + " %"; }); knob ("az_tiles", "B4LN34R10 Tiles", 10); knob ("az_ripple", "B4LN34R10 Ripple", 0);
    VrEngine::addParameters (p, "vr_", "R00M ");
}

juce::AudioProcessorValueTreeState::ParameterLayout ReverbSuiteProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto flt = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, std::function<String (float)> txt)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def, AudioParameterFloatAttributes().withStringFromValueFunction ([txt] (float v, int) { return txt (v); })));
    };
    auto knob = [&] (const char* id, const char* name, float def) { flt (id, name, { 0.0f, 10.0f, 0.01f }, def, [] (float v) { return String (v, 1); }); };
    auto db = [&] (const char* id, const char* name) { flt (id, name, { -24.0f, 24.0f, 0.1f }, 0.0f, [] (float v) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; }); };
    auto onoff = [&] (const char* id, const char* name, bool def) { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def) { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };

    StringArray models = reverbs::modelNames(); while (models.size() < 24) models.add ("-");        // room for more machines without moving old automation
    choice ("model", "Machine", models, 0);
    db ("input", "Input"); db ("output", "Output"); onoff ("power", "Power", true);
    choice ("dry", "Dry", { "Preamp", "Clean", "Off" }, 0); choice ("outmode", "Output Mode", { "Mono", "Stereo" }, 1);
    flt ("width", "Width", { 0.0f, 2.0f, 0.001f }, 1.0f, [] (float v) { return String (roundToInt (v * 100.0f)) + " %"; });
    NormalisableRange<float> ms (0.0f, 200.0f, 0.1f); ms.setSkewForCentre (40.0f);
    flt ("predelay", "Pre-Delay", ms, 0.0f, [] (float v) { return String (roundToInt (v)) + " ms"; });
    knob ("tension", "Spring Tension", 5); knob ("decay", "Spring Decay", 5); onoff ("send", "Send To The Springs", true);
    onoff ("kick", "Kick (every change is one)", false); knob ("kickamt", "Kick Strength", 6);
    onoff ("limiton", "Limiter", true);
    NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
    flt ("lowcut", "Low Cut", lc, 20.0f, [] (float v) { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; });
    NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
    flt ("highcut", "High Cut", hc, 20000.0f, [] (float v) { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; });
    reverbs::addMachineParameters (p);
    decade::Advanced::addParameters (p);
    return { p.begin(), p.end() };
}

ReverbSuiteProcessor::ReverbSuiteProcessor()
    : PluginBase (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()), machines (reverbs::makeMachines (apvts))
{
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    pModel = P ("model"); pIn = P ("input"); pOut = P ("output"); pPower = powerSwitch = P ("power"); pDry = P ("dry"); pOutMode = P ("outmode"); pWidth = P ("width");
    pPreDelay = P ("predelay"); pSend = P ("send"); pKick = P ("kick"); pKickAmt = P ("kickamt"); pLimit = P ("limiton");
    gTension.bind (apvts, "tension"); gDecay.bind (apvts, "decay");
    adv.bind (apvts);
    setCurrentProgram (0);
    compare.before = [this] { match.forget(); };
    compare.leave = [] (const juce::String& id) { return id == "kick"; };      // it acts, it is not a setting
    compare.save = [this] (juce::ValueTree& t) { t.setProperty ("program", program, nullptr); };
    compare.load = [this] (const juce::ValueTree& t) { program = juce::jlimit (0, getNumPrograms() - 1, (int) t["program"]); };
}

void ReverbSuiteProcessor::setParam (const juce::String& id, float value)
{
    auto* p = apvts.getParameter (id); const float v = p->convertTo0to1 (value);
    if (std::abs (p->getValue() - v) < 1.0e-6f) return;
    p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture();
}

int ReverbSuiteProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String ReverbSuiteProcessor::getProgramName (int i) { return juce::isPositiveAndBelow (i, getNumPrograms()) ? presets()[(size_t) i].name : juce::String(); }
int ReverbSuiteProcessor::programModel (int i) const { return presets()[(size_t) i].model; }
void ReverbSuiteProcessor::setCurrentProgram (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return;
    program = i; const auto& s = presets()[(size_t) i];
    std::map<juce::String, float> want;
    if (s.model == reverbs::room) for (auto* id : VrEngine::sectionIds()) { const auto full = juce::String ("vr_") + id; auto* p = apvts.getParameter (full); want[full] = p->convertFrom0to1 (p->getDefaultValue()); }
    for (const auto* list : { &neutral(), &neutral (s.model), &s.values }) for (auto& [id, v] : *list) want[id] = v;
    want["output"] = s.gain; want["model"] = (float) s.model;
    for (auto& [id, v] : want) if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

bool ReverbSuiteProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    auto ok = [] (const juce::AudioChannelSet& s) { return s == juce::AudioChannelSet::mono() || s == juce::AudioChannelSet::stereo(); };
    return ok (l.getMainOutputChannelSet()) && ok (l.getMainInputChannelSet());
}

reverbs::Common ReverbSuiteProcessor::readCommon() const
{
    reverbs::Common c;
    c.stereo = stereo; c.best = isNonRealtime(); c.original = preamp; c.preDelay = 0.001 * pPreDelay->load(); c.tension = gTension.v; c.decay = gDecay.v; c.send = pSend->load() > 0.5f ? 1.0 : 0.0;
    return c;
}

void ReverbSuiteProcessor::prepareDsp (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate; const int maxBlock = juce::jmax (samplesPerBlock, reverbs::Machine::kChunk);
    for (auto* g : { &gTension, &gDecay }) g->go (1.0);
    const int dry = (int) pDry->load(); preamp = dry == 0 ? 1.0 : 0.0; fade = 1.0f; playing = model(); stereo = pOutMode->load() > 0.5f; pad = pKick->load() > 0.5f;
    late = 0; for (auto& m : machines) { m->prepare (sampleRate, maxBlock, readCommon()); late = juce::jmax (late, m->latency()); }
    for (auto* d : { &dryDelay, &wetDelay }) d->prepare ({ sampleRate, (juce::uint32) maxBlock, 2 });
    dryDelay.setDelay ((float) late); wetDelay.setDelay ((float) (late - machines[(size_t) playing]->latency()));
    for (auto [s, v] : { std::pair { &sInGain, juce::Decibels::decibelsToGain (pIn->load()) }, std::pair { &sOutGain, juce::Decibels::decibelsToGain (pOut->load()) }, std::pair { &sPower, pPower->load() > 0.5f ? 1.0f : 0.0f },
                         std::pair { &sClean, dry == 1 && reverbs::hasOutput (playing) ? 1.0f : 0.0f }, std::pair { &sWidth, reverbs::hasOutput (playing) ? pWidth->load() : 1.0f } })
    { s->reset (sampleRate, 0.03); s->setCurrentAndTargetValue (v); }
    adv.prepare (sampleRate); match.prepare (sampleRate);
    for (auto& d : dcBlock) { d.setLowPass (sampleRate, 8.0); d.reset(); }
    work.setSize (2, maxBlock); clean.setSize (2, maxBlock);
    setLatencySamples (late + adv.latency());
}

void ReverbSuiteProcessor::render (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples(), numIn = getTotalNumInputChannels(), numOut = getTotalNumOutputChannels();
    if (numSamples == 0) return;
    if (numSamples > work.getNumSamples()) { work.setSize (2, numSamples); clean.setSize (2, numSamples); }
    for (int c = 0; c < 2; ++c) if (numIn > 0) work.copyFrom (c, 0, buffer, juce::jmin (c, numIn - 1), 0, numSamples); else work.clear (c, 0, numSamples);
    if (autoSamplesLeft.load() > 0)
    {
        const float pk = juce::jmax (autoPeak.load(), work.getMagnitude (0, 0, numSamples), work.getMagnitude (1, 0, numSamples)); autoPeak.store (pk);
        if (autoSamplesLeft.fetch_sub (numSamples) <= numSamples)
        {
            autoSamplesLeft.store (0);
            if (pk > 1.0e-4f) { autoResultDb.store (juce::jlimit (-24.0f, 24.0f, -10.0f - juce::Decibels::gainToDecibels (pk))); autoReady.store (true); }
        }
    }

    const int dry = (int) pDry->load(), wantModel = model(); const bool wantStereo = pOutMode->load() > 0.5f, shared = reverbs::hasOutput (wantModel);
    sInGain.setTargetValue (juce::Decibels::decibelsToGain (pIn->load())); sOutGain.setTargetValue (juce::Decibels::decibelsToGain (pOut->load())); sPower.setTargetValue (pPower->load() > 0.5f ? 1.0f : 0.0f);
    sClean.setTargetValue (dry == 1 && shared ? 1.0f : 0.0f); sWidth.setTargetValue (shared ? pWidth->load() : 1.0f);      // the room has a WET / DRY and a WIDTH of its own
    if (const bool now = pKick->load() > 0.5f; now != pad) { pad = now; machines[(size_t) playing]->kick (0.15 + 0.085 * pKickAmt->load()); }

    float inPeak = 0.0f;
    for (int start = 0; start < numSamples; start += reverbs::Machine::kChunk)
    {
        const int n = juce::jmin (reverbs::Machine::kChunk, numSamples - start);
        const double glide = 1.0 - std::exp (-(double) n / (0.03 * sr));
        for (auto* g : { &gTension, &gDecay }) g->go (glide);
        preamp += ((dry == 0 ? 1.0 : 0.0) - preamp) * glide;
        const bool changing = wantModel != playing || (wantStereo != stereo && shared);
        if (changing && fade <= 0.0f)
        {
            playing = wantModel; stereo = wantStereo; machines[(size_t) playing]->reset (readCommon());      // it starts in silence
            wetDelay.reset(); wetDelay.setDelay ((float) (late - machines[(size_t) playing]->latency()));
        }
        float* x[2] { work.getWritePointer (0, start), work.getWritePointer (1, start) };
        for (int i = 0; i < n; ++i)
        {
            const float g = sInGain.getNextValue(); for (int k = 0; k < 2; ++k) { x[k][i] *= g; clean.setSample (k, start + i, x[k][i]); }
            inPeak = juce::jmax (inPeak, std::abs (x[0][i]), std::abs (x[1][i]));
        }
        machines[(size_t) playing]->process (x[0], x[1], n, readCommon());
        const float step = (float) (1.0 / (0.02 * sr));
        for (int i = 0; i < n; ++i) { fade = juce::jlimit (0.0f, 1.0f, fade + (changing && (wantModel != playing || (wantStereo != stereo && shared)) ? -step : step)); x[0][i] *= fade; x[1][i] *= fade; }
    }
    inLevel.store (inPeak); swing.store ((float) machines[(size_t) playing]->swinging()); squeeze.store ((float) machines[(size_t) playing]->reduction()); gateOpen.store ((float) machines[(size_t) playing]->open());

    const bool limitOn = pLimit->load() > 0.5f; float peak = 0.0f; adv.update(); match.begin (pOut->load(), true);
    for (int i = 0; i < numSamples; ++i)
    {
        const float pw = sPower.getNextValue(), cl = sClean.getNextValue(), g = sOutGain.getNextValue(), wide = sWidth.getNextValue(); float v[2], w[2], in = 0.0f;
        for (int k = 0; k < 2; ++k) { wetDelay.pushSample (k, work.getSample (k, i)); w[k] = (float) dcBlock[k].highPass (wetDelay.popSample (k)); }
        const float mid = 0.5f * (w[0] + w[1]), side = 0.5f * (w[0] - w[1]) * wide; w[0] = mid + side; w[1] = mid - side;
        for (int k = 0; k < 2; ++k)
        {
            dryDelay.pushSample (k, clean.getSample (k, i)); const float d = dryDelay.popSample (k); in += 0.5f * d;
            v[k] = (float) (g * adv.cut (pw * (w[k] + cl * d) + (1.0f - pw) * d, k));     // POWER off: the untouched input
        }
        adv.finish (v[0], v[1], limitOn, in); match.push (in, v[0], v[1]);
        if (numOut >= 2) { buffer.setSample (0, i, v[0]); buffer.setSample (1, i, v[1]); }
        else if (numOut == 1) buffer.setSample (0, i, 0.5f * (v[0] + v[1]));
        peak = juce::jmax (peak, std::abs (v[0]), std::abs (v[1]));
    }
    for (int k = numOut; k < buffer.getNumChannels(); ++k) buffer.clear (k, 0, numSamples);
    adv.endBlock(); outLevel.store (peak); limitGR.store (adv.gainReduction()); match.end (adv.gainReduction());
}

void ReverbSuiteProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState(); state.setProperty ("stateVersion", zurra::kStateVersion, nullptr); state.setProperty ("program", program, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}
void ReverbSuiteProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size); if (! xml || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml); apvts.replaceState (state); match.forget();
    for (auto* prm : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
            if (auto child = state.getChildWithProperty ("id", rp->paramID); child.isValid())
                if (const float v = rp->convertTo0to1 ((float) child.getProperty ("value")); std::abs (rp->getValue() - v) > 1.0e-4f) rp->setValueNotifyingHost (v);
    program = juce::jlimit (0, getNumPrograms() - 1, (int) state.getProperty ("program", 0));
}

juce::AudioProcessorEditor* ReverbSuiteProcessor::createEditor() { return new ReverbSuiteEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ReverbSuiteProcessor(); }
