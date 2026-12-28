#include "TwoVcoProcessor.h"
#include "TwoVcoEditor.h"

namespace
{
    static constexpr double kOutToFS = 0.5;   // voice output -> dBFS (presets land around -16 dBFS RMS)

    const double kArpBeats[] { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };          // 1/4 1/8 1/8T 1/16 1/16T 1/32
    const double kDlyBeats[] { 1.0, 0.75, 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0 };     // 1/4 1/8. 1/8 1/8T 1/16. 1/16 1/16T

    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; std::vector<fx::PedalRow::On> pedals {}; std::vector<int> order {}; };

    // every preset starts from these (the init patch) and changes what it lists
    const std::vector<std::pair<const char*, float>>& initPatch()
    {
        static const std::vector<std::pair<const char*, float>> v {
            {"v1tune",0},{"v1ar",0},{"v1lfo",0},{"v2tune",0},{"v2fine",0.08f},{"v2wave",0},{"v2pw",50},{"v2pwm",0},{"v2sync",0},{"v2ar",0},{"v2lfo",0},
            {"mix1",8},{"mix2",8},{"mixnoise",0},{"cutoff",1800},{"q",3},{"vcfmode",0},{"vcfar",1},{"vcflfo",0},
            {"mixext",0},{"age",0},{"track",0},{"quant",1},{"ingain",0},{"inthr",-42},{"initial",0},{"vcaar",1},{"vcalfo",0},{"attack",4},{"release",350},{"aramount",5},{"armode",0},{"arrepeat",0},
            {"lfoamount",0},{"lfofreq",5},{"lfowave",2},{"lforange",1},{"glide",0},{"kbdtrack",50},{"velocity",40},{"drift",4},{"octave",0},
            {"arpmode",0},{"arprate",3},{"arpoct",1},{"arpgate",50},{"arpswing",0},{"arplatch",0},{"pattern",0},{"seqlen",16},
            {"drvon",0},{"drive",3},{"drvtone",5},{"drvmix",10},{"modon",0},{"modtype",2},{"modrate",0.6f},{"moddepth",5},{"modfb",3},{"modmix",5},
            {"dlyon",0},{"dlysync",1},{"dlytime",375},{"dlydiv",1},{"dlyfb",35},{"dlytone",5},{"dlymix",25},{"dlypp",1},
            {"revon",0},{"revsize",5},{"revdecay",4},{"revdamp",5},{"revmix",20},{"volume",0},
        };
        return v;
    }

    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            { "Init",              { {"volume",-0.9f} } },
            { "Fat Bass",        { {"v2tune",-12},{"v2wave",1},{"v2pw",40},{"cutoff",260},{"q",4},{"aramount",6},{"release",180},{"octave",-1},{"drvon",1},{"drive",2},{"drvtone",4},{"volume",1.0f} } },
            { "Acid Bass",        { {"mix2",0},{"cutoff",180},{"q",8.2f},{"aramount",7.5f},{"release",160},{"glide",60},{"octave",-1},{"drvon",1},{"drive",5},{"drvtone",6},{"dlyon",1},{"dlydiv",2},{"dlymix",15},{"volume",-1.4f} } },
            { "Sync Lead",         { {"v2tune",7},{"v2sync",1},{"v2ar",1},{"aramount",4},{"cutoff",2600},{"q",2},{"attack",2},{"release",400},{"glide",40},{"lfoamount",1.2f},{"lfofreq",5.5f},{"v1lfo",1},{"dlyon",1},{"dlymix",22},{"revon",1},{"revmix",15},{"volume",-0.7f} } },
            { "Square Lead",     { {"v2wave",1},{"v2pw",30},{"v2pwm",1},{"lfoamount",3},{"lfofreq",4},{"cutoff",2200},{"q",3},{"release",300},{"modon",1},{"modtype",2},{"dlyon",1},{"dlymix",20},{"volume",-0.7f} } },
            { "Analog Pad",     { {"v2fine",0.12f},{"v2wave",1},{"v2pwm",1},{"lfoamount",4},{"lfofreq",2},{"attack",900},{"release",2200},{"cutoff",900},{"q",2},{"aramount",3},{"modon",1},{"modtype",2},{"moddepth",7},{"modmix",6},{"revon",1},{"revsize",8},{"revdecay",7},{"revmix",40},{"volume",-1.0f} } },
            { "Phasing Strings",    { {"v2tune",12},{"v2fine",0.1f},{"attack",400},{"release",1500},{"cutoff",3500},{"q",1},{"aramount",1},{"modon",1},{"modtype",1},{"modrate",0.25f},{"moddepth",8},{"modfb",6},{"modmix",5},{"revon",1},{"revsize",7},{"revdecay",6},{"revmix",30},{"volume",3.1f} } },
            { "Repeat Percussion",  { {"armode",1},{"arrepeat",1},{"attack",1},{"release",120},{"cutoff",900},{"q",7},{"aramount",7},{"mix2",0},{"mixnoise",3},{"dlyon",1},{"dlydiv",5},{"dlymix",25},{"volume",5.2f} } },
            { "Kick And Noise",     { {"mix1",9},{"mix2",0},{"mixnoise",4},{"v1ar",1},{"aramount",8},{"armode",1},{"attack",1},{"release",220},{"cutoff",400},{"q",5},{"octave",-1},{"drvon",1},{"drive",3},{"volume",3.0f} } },
            { "Siberian Wind",            { {"mix1",0},{"mix2",0},{"mixnoise",10},{"vcfmode",1},{"q",8.5f},{"cutoff",900},{"vcflfo",1},{"lfoamount",4},{"lfofreq",1.5f},{"lfowave",2},{"lforange",0},{"attack",1200},{"release",2500},{"aramount",2},{"revon",1},{"revsize",9},{"revdecay",8},{"revmix",45},{"volume",8.1f} } },
            { "Space Siren",   { {"v1lfo",1},{"v2lfo",1},{"lfoamount",7},{"lfofreq",3},{"lfowave",0},{"cutoff",3000},{"q",6},{"initial",6},{"vcaar",1},{"dlyon",1},{"dlyfb",60},{"dlymix",35},{"revon",1},{"revmix",30},{"volume",-1.3f} } },
            { "Bright Arpeggio", { {"arpmode",3},{"arprate",3},{"arpoct",2},{"arpgate",45},{"v2tune",12},{"cutoff",1200},{"q",5},{"aramount",5},{"release",200},{"dlyon",1},{"dlydiv",1},{"dlyfb",40},{"dlymix",30},{"revon",1},{"revmix",18},{"volume",1.2f} } },
            { "Berlin Sequence",  { {"arpmode",6},{"arprate",3},{"arpgate",55},{"v2tune",-12},{"v2wave",1},{"cutoff",500},{"q",6.5f},{"aramount",5},{"release",150},{"vcflfo",1},{"lfoamount",2},{"lfofreq",1},{"lforange",0},{"octave",-1},
                                     {"dlyon",1},{"dlydiv",4},{"dlyfb",45},{"dlymix",28},{"revon",1},{"revmix",20},{"volume",-1.4f} } },
            { "MIDI Pattern",       { {"arpmode",7},{"v2tune",-12},{"v2wave",1},{"cutoff",650},{"q",6},{"aramount",5},{"release",150},{"vcflfo",1},{"lfoamount",1.5f},{"lfofreq",2},{"lforange",0},
                                     {"dlyon",1},{"dlydiv",2},{"dlyfb",40},{"dlymix",25},{"revon",1},{"revmix",15},{"volume",-3.4f} } },
            { "Guitar Synth",    { {"track",2},{"quant",1},{"v2tune",-12},{"v2wave",1},{"v2pw",35},{"cutoff",900},{"q",5},{"aramount",5},{"attack",3},{"release",250},{"glide",25},
                                     {"dlyon",1},{"dlymix",20},{"revon",1},{"revmix",15},{"volume",-2.8f} } },
            { "Filtered Guitar", { {"track",1},{"mix1",0},{"mix2",0},{"mixext",8},{"vcfmode",1},{"cutoff",350},{"q",7},{"aramount",7},{"attack",2},{"release",400},
                                     {"modon",1},{"modtype",1},{"modrate",0.3f},{"modmix",5},{"ingain",12},{"volume",6.8f} } },
            { "Bass Follower",     { {"track",2},{"quant",1},{"mix2",6},{"v2tune",-12},{"cutoff",300},{"q",6},{"aramount",6},{"release",200},{"glide",15},{"drvon",1},{"drive",3},{"volume",-0.3f} } },
            { "Forty Years In A Shed",          { {"age",10},{"v2wave",1},{"v2pwm",1},{"lfoamount",2},{"lfofreq",3},{"cutoff",1400},{"q",4},{"release",500},{"glide",30},{"revon",1},{"revmix",20},{"volume",-3.4f} } },
            { "Broken Distortion",   { {"v2tune",0.1f},{"v2wave",1},{"cutoff",1600},{"q",4},{"release",250},{"drvon",1},{"drive",8},{"drvtone",6},{"modon",1},{"modtype",0},{"modrate",0.2f},{"moddepth",7},{"modfb",8},{"modmix",5},{"volume",-3.5f} } },
            { "Sync Bells",     { {"v2tune",19},{"v2sync",1},{"v2lfo",1},{"lfoamount",2},{"lfofreq",0.5f},{"armode",1},{"attack",1},{"release",900},{"cutoff",5000},{"q",2},{"aramount",2},{"dlyon",1},{"dlymix",30},{"revon",1},{"revsize",7},{"revmix",35},{"volume",1.1f} } },
            { "Soviet Drone",   { {"initial",7},{"vcaar",0},{"v2tune",-5},{"v2wave",1},{"v2pwm",1},{"lfoamount",3},{"lfofreq",1},{"lforange",0},{"vcflfo",1},{"cutoff",700},{"q",6},{"modon",1},{"modtype",1},{"modrate",0.1f},{"moddepth",9},{"modmix",5},{"revon",1},{"revsize",10},{"revdecay",9},{"revmix",45},{"volume",-0.7f} } },
            // ---- with the pedals and the patterns of steps
            { "Red Square Bass",      { {"v2tune",-12},{"v2wave",1},{"v2pw",45},{"cutoff",320},{"q",4.5f},{"aramount",5.5f},{"release",170},{"octave",-1},{"volume",4.0f} }, { { fx::rat, { 4, 4, 3.5f } } } },
            { "Five Year Plan",       { {"arpmode",6},{"arprate",3},{"arpgate",50},{"pattern",1},{"v2tune",-12},{"cutoff",420},{"q",6.8f},{"aramount",5.5f},{"release",140},{"octave",-1},{"volume",0.6f} }, { { fx::champ, { 6, 4, 4 } }, { fx::surf, { 5, 2.5f, 5 }, { 0 } } } },
            { "Tram Number Nine",     { {"arpmode",6},{"arprate",3},{"arpgate",45},{"pattern",3},{"mix2",0},{"cutoff",240},{"q",8},{"aramount",7},{"release",130},{"octave",-1},{"volume",6.7f} }, { { fx::rat, { 5.5f, 4.5f, 3.2f } }, { fx::champ, { 6, 3.5f, 3 } } } },
            { "Orbital Phaser",       { {"v2fine",0.12f},{"attack",350},{"release",1800},{"cutoff",2400},{"q",2},{"aramount",2} }, { { fx::tide, { 6, 2, 5 } }, { fx::surf, { 5, 5, 5 }, { 0 } } } },
            { "Cosmonaut Lead",       { {"v2tune",7},{"v2sync",1},{"v2ar",1},{"aramount",4.5f},{"cutoff",3200},{"q",2.5f},{"release",350},{"glide",45},{"volume",-3.4f} }, { { fx::lover, { 5, 5, 3 } }, { fx::champ, { 7, 4.5f, 4.5f } }, { fx::surf, { 5, 3, 5 }, { 0 } } } },
            { "Tractor Fuzz",         { {"v2wave",1},{"v2tune",-12},{"cutoff",1100},{"q",3},{"aramount",4},{"release",260},{"octave",-1},{"volume",-4.5f} }, { { fx::foot, { 3, 6, 4 } } } },
            { "Chainsaw Commissar",   { {"v2tune",0.08f},{"cutoff",1500},{"q",3},{"release",300},{"glide",20},{"volume",9.8f} }, { { fx::saw, { 3, 6, 6, 7 } }, { fx::champ, { 6.5f, 3.5f, 3 } } } },
            { "Guitar Through Orbit", { {"track",1},{"mix1",0},{"mix2",0},{"mixext",8},{"vcfmode",1},{"cutoff",420},{"q",6.5f},{"aramount",7},{"attack",2},{"release",450},{"ingain",12},{"volume",2.0f} }, { { fx::tide, { 6, 3, 5 } }, { fx::champ, { 7, 4, 4 } } } },
        };
        return p;
    }

    // the patterns that come with it: A1 is that of the first version, B is empty
    const char* const kPatternText[] {
        "C C' G C A# C G C' C C' G C D# F G A#",
        "C . C' C! G/ C' D# C C! . C' A# F!/ G D# A#,",
        "C ~ ~ G C' ~ G ~ D# ~ ~ A# G ~ F ~",
        "C! C C'/ C D# C! . A#,/ C C C'! G/ F# F D# C#",
        "C . . C C . D# . C . . C F . D# .",
        "C C'' G' C C'' D#' C G' C C'' F' C A#' G' D#' C'",
        "C! ~ C C G! ~ F D# C! ~ C C A#,! ~ B, B,",
        "C' G D# C A#, C D# G C' D#' C' G F D# D A#," };
    acid::Pattern written (const char* text)      // as acid's, with '' for two octaves up
    {
        auto p = acid::Pattern::parse (text); auto t = juce::StringArray::fromTokens (text, " ", ""); t.removeEmptyStrings();
        for (int i = 0; i < p.length; ++i) if (t[i].contains ("''")) p.steps[(size_t) i].octave = 2;
        return p;
    }

    // a default 16-step pattern for the sequencer (semitones) - a Berlin-school figure
    const int kSeqDef[16] { 0, 12, 7, 0, 10, 0, 7, 12, 0, 12, 7, 0, 3, 5, 7, 10 };
}

juce::AudioProcessorValueTreeState::ParameterLayout TwoVcoProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const char* id, const char* name, float def)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def)); };
    auto onoff = [&] (const char* id, const char* name, bool def)
    { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto choice = [&] (const char* id, const char* name, StringArray items, int def)
    { p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, items, def)); };
    auto skewed = [&] (const char* id, const char* name, float lo, float hi, float centre, float def, const char* unit, int decimals)
    {
        NormalisableRange<float> r (lo, hi, 0.0f); r.setSkewForCentre (centre);
        const String u (unit);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, r, def,
            AudioParameterFloatAttributes().withLabel (u).withStringFromValueFunction ([u, decimals] (float v, int)
            {
                if (u == "Hz" && v >= 1000.0f) return String (v / 1000.0f, 2) + " kHz";
                return String (v, decimals) + " " + u;
            })));
    };
    auto semis = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.01f), def,
            AudioParameterFloatAttributes().withLabel ("st").withStringFromValueFunction ([] (float v, int)
            { return (v > 0 ? "+" : "") + String (v, 2) + " st"; })));
    };
    auto pct = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v)) + " %"; })));
    };

    // ---- VCO 1
    semis ("v1tune", "VCO 1 Frequency", -24.0f, 24.0f, 0.0f);
    onoff ("v1ar", "VCO 1 AR Mod", false);
    onoff ("v1lfo", "VCO 1 LFO Mod", false);
    // ---- VCO 2
    semis ("v2tune", "VCO 2 Frequency", -24.0f, 24.0f, 0.0f);
    semis ("v2fine", "VCO 2 Fine", -1.0f, 1.0f, 0.08f);
    choice ("v2wave", "VCO 2 Wave", { "Ramp", "Square" }, 0);
    pct ("v2pw", "VCO 2 PW", 5.0f, 95.0f, 50.0f);
    onoff ("v2pwm", "VCO 2 PWM", false);
    onoff ("v2sync", "VCO 2 Sync", false);
    onoff ("v2ar", "VCO 2 AR Mod", false);
    onoff ("v2lfo", "VCO 2 LFO Mod", false);
    // ---- mixer
    knob ("mix1", "Mixer VCO 1", 8.0f);
    knob ("mix2", "Mixer VCO 2", 8.0f);
    knob ("mixnoise", "Mixer Noise", 0.0f);
    knob ("mixext", "Mixer Ext (Guitar)", 0.0f);
    // ---- GUITAR input (an audio input bus: guitar / bass playing the synth)
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "ingain", 1 }, "Guitar Gain", NormalisableRange<float> (-24.0f, 24.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "inthr", 1 }, "Guitar Threshold", NormalisableRange<float> (-70.0f, -10.0f, 0.1f), -42.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));
    choice ("track", "Guitar Follow", { "Off", "Gate", "Note" }, 0);
    onoff ("quant", "Guitar Quantise", true);
    // ---- ESTADO: how old and tired the unit is
    knob ("age", "Condition", 0.0f);
    // ---- SV-VCF
    skewed ("cutoff", "VCF Freq", 20.0f, 18000.0f, 900.0f, 1800.0f, "Hz", 0);
    knob ("q", "VCF Q", 3.0f);
    choice ("vcfmode", "VCF Mode", { "LP", "BP" }, 0);
    onoff ("vcfar", "VCF AR Mod", true);
    onoff ("vcflfo", "VCF LFO Mod", false);
    // ---- VCA / out
    knob ("initial", "VCA Initial", 0.0f);
    onoff ("vcaar", "VCA AR Mod", true);
    onoff ("vcalfo", "VCA LFO Mod", false);
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "volume", 1 }, "Volume", NormalisableRange<float> (-40.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    // ---- AR envelope
    skewed ("attack", "AR Attack", 1.0f, 5000.0f, 150.0f, 4.0f, "ms", 0);
    skewed ("release", "AR Release", 5.0f, 8000.0f, 500.0f, 350.0f, "ms", 0);
    knob ("aramount", "AR Amount", 5.0f);
    choice ("armode", "AR Mode", { "Gate", "Trig" }, 0);
    onoff ("arrepeat", "AR Repeat", false);
    onoff ("oneshot", "One Shot", false);
    // ---- LFO
    knob ("lfoamount", "LFO Amount", 0.0f);
    knob ("lfofreq", "LFO Freq", 5.0f);
    choice ("lfowave", "LFO Wave", { "Ramp", "Rect", "Tri", "Saw" }, 2);
    choice ("lforange", "LFO Range", { "Low", "Hi" }, 1);
    // ---- performance (ADVANCED)
    skewed ("glide", "Glide", 0.0f, 2000.0f, 150.0f, 0.0f, "ms", 0);
    pct ("kbdtrack", "Keyboard Tracking", 0.0f, 100.0f, 50.0f);
    pct ("velocity", "Velocity", 0.0f, 100.0f, 40.0f);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "bendrange", 1 }, "Bend Range", 0, 24, 2));
    knob ("drift", "Analog Drift", 4.0f);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "octave", 1 }, "Octave", -2, 2, 0));
    // ---- ARP / SEQ
    choice ("arpmode", "Arp Mode", { "Off", "Up", "Down", "Up-Down", "Random", "As Played", "Sequencer", "MIDI" }, 0);
    choice ("arprate", "Arp Rate", { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, 3);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "arpoct", 1 }, "Arp Octaves", 1, 4, 1));
    pct ("arpgate", "Arp Gate", 5.0f, 100.0f, 50.0f);
    pct ("arpswing", "Arp Swing", 0.0f, 60.0f, 0.0f);
    onoff ("arplatch", "Arp Latch", false);
    p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "seqlen", 1 }, "Seq Length", 1, kSteps, kSteps));
    for (int i = 0; i < kSteps; ++i)
    {
        const String n = "Seq Step " + String (i + 1);
        p.push_back (std::make_unique<AudioParameterInt> (ParameterID { "seq" + String (i + 1), 1 }, n, -24, 24, kSeqDef[i]));
        p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "seqon" + String (i + 1), 1 }, n + " On", true));
    }
    // ---- FX: distortion
    onoff ("drvon", "Distortion", false);
    knob ("drive", "Dist Drive", 3.0f);
    knob ("drvtone", "Dist Tone", 5.0f);
    knob ("drvmix", "Dist Mix", 10.0f);
    // ---- FX: mod
    onoff ("modon", "Mod FX", false);
    choice ("modtype", "Mod Type", { "Flanger", "Phaser", "Chorus" }, 2);
    skewed ("modrate", "Mod Rate", 0.02f, 10.0f, 0.8f, 0.6f, "Hz", 2);
    knob ("moddepth", "Mod Depth", 5.0f);
    knob ("modfb", "Mod Feedback", 3.0f);
    knob ("modmix", "Mod Mix", 5.0f);
    // ---- FX: delay
    onoff ("dlyon", "Delay", false);
    onoff ("dlysync", "Delay Sync", true);
    skewed ("dlytime", "Delay Time", 10.0f, 2000.0f, 350.0f, 375.0f, "ms", 0);
    choice ("dlydiv", "Delay Division", { "1/4", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T" }, 1);
    pct ("dlyfb", "Delay Feedback", 0.0f, 100.0f, 35.0f);
    knob ("dlytone", "Delay Tone", 5.0f);
    pct ("dlymix", "Delay Mix", 0.0f, 100.0f, 25.0f);
    onoff ("dlypp", "Delay Ping-Pong", true);
    // ---- FX: reverb
    onoff ("revon", "Reverb", false);
    knob ("revsize", "Reverb Size", 5.0f);
    knob ("revdecay", "Reverb Decay", 4.0f);
    knob ("revdamp", "Reverb Damping", 5.0f);
    pct ("revmix", "Reverb Mix", 0.0f, 100.0f, 20.0f);
    // ---- ADVANCED (common module)
    onoff ("limiton", "Limiter", true);
    {
        NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
        NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float v, int)
            { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));
    }
    decade::Advanced::addParameters (p);
    // ---- the patterns of steps, what RANDOM goes by, and the pedals
    { StringArray n; for (int i = 0; i < acid::kPatterns; ++i) n.add (String (i < 8 ? "A" : "B") + String (i % 8 + 1)); choice ("pattern", "Pattern", n, 0); }
    { StringArray n; for (auto& c : acid::scales()) n.add (c.name); choice ("scale", "Random Scale", n, 0); }
    knob ("density", "Random Density", 7.5f); knob ("rndacc", "Random Accents", 2.5f); knob ("rndslide", "Random Slides", 2.0f);
    fx::PedalRow::addParameters (p);
    return { p.begin(), p.end() };
}

TwoVcoProcessor::TwoVcoProcessor()
    : PluginBase (BusesProperties().withInput ("Guitar", juce::AudioChannelSet::stereo(), false)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pV1Tune = P ("v1tune"); pV1Ar = P ("v1ar"); pV1Lfo = P ("v1lfo");
    pV2Tune = P ("v2tune"); pV2Fine = P ("v2fine"); pV2Wave = P ("v2wave"); pV2Pw = P ("v2pw"); pV2Pwm = P ("v2pwm");
    pV2Sync = P ("v2sync"); pV2Ar = P ("v2ar"); pV2Lfo = P ("v2lfo");
    pMix1 = P ("mix1"); pMix2 = P ("mix2"); pMixN = P ("mixnoise");
    pCut = P ("cutoff"); pQ = P ("q"); pVcfMode = P ("vcfmode"); pVcfAr = P ("vcfar"); pVcfLfo = P ("vcflfo");
    pInitial = P ("initial"); pVcaAr = P ("vcaar"); pVcaLfo = P ("vcalfo"); pVolume = P ("volume");
    pAttack = P ("attack"); pRelease = P ("release"); pArAmt = P ("aramount"); pArMode = P ("armode"); pRepeat = P ("arrepeat"); pOneShot = P ("oneshot");
    pLfoAmt = P ("lfoamount"); pLfoFreq = P ("lfofreq"); pLfoWave = P ("lfowave"); pLfoRange = P ("lforange");
    pGlide = P ("glide"); pKbd = P ("kbdtrack"); pVel = P ("velocity"); pBendRange = P ("bendrange"); pDrift = P ("drift"); pOctave = P ("octave");
    pArpMode = P ("arpmode"); pArpRate = P ("arprate"); pArpOct = P ("arpoct"); pArpGate = P ("arpgate"); pArpSwing = P ("arpswing");
    pArpLatch = P ("arplatch"); pSeqLen = P ("seqlen");
    for (int i = 0; i < kSteps; ++i)
    {
        pSeq[(size_t) i] = apvts.getRawParameterValue ("seq" + juce::String (i + 1));
        pSeqOn[(size_t) i] = apvts.getRawParameterValue ("seqon" + juce::String (i + 1));
    }
    pDrvOn = P ("drvon"); pDrive = P ("drive"); pDrvTone = P ("drvtone"); pDrvMix = P ("drvmix");
    pModOn = P ("modon"); pModType = P ("modtype"); pModRate = P ("modrate"); pModDepth = P ("moddepth"); pModFb = P ("modfb"); pModMix = P ("modmix");
    pDlyOn = P ("dlyon"); pDlySync = P ("dlysync"); pDlyTime = P ("dlytime"); pDlyDiv = P ("dlydiv"); pDlyFb = P ("dlyfb");
    pDlyTone = P ("dlytone"); pDlyMix = P ("dlymix"); pDlyPP = P ("dlypp");
    pRevOn = P ("revon"); pRevSize = P ("revsize"); pRevDecay = P ("revdecay"); pRevDamp = P ("revdamp"); pRevMix = P ("revmix");
    pLimit = P ("limiton");
    pInGain = P ("ingain"); pInThr = P ("inthr"); pTrack = P ("track"); pQuant = P ("quant"); pMixExt = P ("mixext"); pAge = P ("age");
    pPattern = P ("pattern"); pScale = P ("scale"); pDensity = P ("density"); pRndAcc = P ("rndacc"); pRndSlide = P ("rndslide");
    row.bind (apvts, *this); for (size_t i = 0; i < std::size (kPatternText); ++i) bank[i] = written (kPatternText[i]);
    compare.save = [this] (juce::ValueTree& t)
    {
        t.setProperty ("bank", bankText(), nullptr); t.setProperty ("firstVersion", firstVersion.load(), nullptr); t.setProperty ("order", row.orderText(), nullptr); t.setProperty ("program", currentProgram, nullptr);
        for (auto* id : { "patName", "patData" }) t.setProperty (id, apvts.state[id], nullptr);
    };
    compare.load = [this] (const juce::ValueTree& t)
    {
        bankFrom (t["bank"].toString()); firstVersion.store ((bool) t["firstVersion"]); row.orderFrom (t["order"].toString()); currentProgram = t.getProperty ("program", 0);
        juce::MemoryBlock mb; if (t["patData"].toString() != apvts.state["patData"].toString() && mb.fromBase64Encoding (t["patData"].toString()) && mb.getSize() > 0) loadPatternData (mb, t["patName"].toString());
    };
    compare.leave = [] (const juce::String& id) { return id == "oneshot"; };
    adv.bind (apvts);
    held.reserve (32); latched.reserve (32);
    { auto f = factoryPatterns(); loadPatternData (f.front().second, f.front().first); }
}

int TwoVcoProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String TwoVcoProcessor::getProgramName (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) presets().size())) return {};
    return presets()[(size_t) i].name;
}
void TwoVcoProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    auto set = [this] (const char* id, float value)
    {
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (value));
    };
    for (auto& [id, value] : initPatch()) set (id, value);
    for (auto& [id, value] : presets()[(size_t) index].values) set (id, value);      // the patterns stay as they are; a sound that plays one chooses it
    row.apply (presets()[(size_t) index].pedals, presets()[(size_t) index].order);
}

bool TwoVcoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    const auto in = layouts.getMainInputChannelSet();
    const bool inOk = in.isDisabled() || in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo();
    return inOk && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void TwoVcoProcessor::prepareDsp (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    oversampler.reset();
    oversampler.initProcessing ((size_t) kChunk);
    const double osRate = sampleRate * (double) oversampler.getOversamplingFactor();
    voice.prepare (osRate);
    drive.prepare (osRate);
    mod.prepare (sampleRate);
    delay.prepare (sampleRate);
    reverb.prepare (sampleRate);
    tracker.prepare (sampleRate);
    inMono.setSize (1, juce::jmax (samplesPerBlock, kChunk));
    trackKey = -1;
    row.prepare (osRate); hitIn = -1.0; prevSlide = false;
    adv.prepare (sampleRate);
    mono.setSize (1, juce::jmax (samplesPerBlock, kChunk));
    sVol.reset (sampleRate, 0.03);
    sVol.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (pVolume->load(), -40.0f));
    held.clear(); latched.clear(); soundingNote = -1; arpRunning = false; samplesToOff = -1; lastStepCount = -1;
    keyboardState.reset();
    setLatencySamples ((int) std::round (oversampler.getLatencyInSamples()) + adv.latency());
}

// ------------------------------------------------------------------ notes, ARP and SEQ

void TwoVcoProcessor::voiceOn (double note, float vel, bool legato)
{
    note = juce::jlimit (0.0, 127.0, note + 12.0 * (int) pOctave->load());
    voice.noteOn (note, vel, legato);
    soundingNote = note;
}

void TwoVcoProcessor::voiceOff() { voice.noteOff(); soundingNote = -1; }

// the GUITAR input: Gate = the pluck opens the envelope (pitch from the keys); Note = the guitar plays the synth
void TwoVcoProcessor::trackEvent (const decade::PitchTrack::Event& e)
{
    using E = decade::PitchTrack::Event;
    const int mode = (int) pTrack->load();
    if (mode == 1)
    {
        if (e.type == E::On) voice.noteOn (held.empty() ? (soundingNote >= 0 ? soundingNote : 48.0) : juce::jlimit (0.0, 127.0, held.back().note + 12.0 * (int) pOctave->load()), e.vel, false);
        else if (e.type == E::Off && held.empty() && ! arpRunning) voice.noteOff();
        return;
    }
    if (mode != 2) return;
    if (arpMode() != 0)
    {   // the guitar note is the key the ARP / SEQ / pattern plays from
        const int k = juce::jlimit (0, 127, (int) std::round (e.note));
        if (e.type == E::On) { trackKey = k; keyDown (k, e.vel); }
        else if (e.type == E::Move && k != trackKey) { if (trackKey >= 0) keyUp (trackKey); trackKey = k; keyDown (k, e.vel); }
        else if (e.type == E::Off && trackKey >= 0) { keyUp (trackKey); trackKey = -1; }
        return;
    }
    if (e.type == E::On) voiceOn (e.note, e.vel, false);
    else if (e.type == E::Move) { const double n = juce::jlimit (0.0, 127.0, e.note + 12.0 * (int) pOctave->load()); voice.glideTo (n); soundingNote = n; }
    else if (e.type == E::Off && held.empty()) voiceOff();
}

void TwoVcoProcessor::keyDown (int note, float vel)
{
    for (auto it = held.begin(); it != held.end(); ++it) if (it->note == note) { held.erase (it); break; }
    const bool wasEmpty = held.empty();
    if (held.size() < 32) held.push_back ({ note, vel });

    if (arpMode() == 0)
    {
        voiceOn (note, vel, ! wasEmpty);        // legato while another key is down (GLIDE slides)
        return;
    }
    const bool latch = pArpLatch->load() > 0.5f;
    if (latch && wasEmpty && latchArmed) latched.clear();     // a fresh chord replaces the latched one
    latchArmed = false;
    for (auto it = latched.begin(); it != latched.end(); ++it) if (it->note == note) { latched.erase (it); break; }
    if (latched.size() < 32) latched.push_back ({ note, vel });
    if (! arpRunning)
    {
        arpRunning = true; arpIndex = 0; arpDir = 1; seqIndex = 0; stepPos = 0.0; hitIn = -1.0; prevSlide = false;
        patFree = 0.0; lastPatBeat = -1.0; patOffAt = -1.0;
        if (arpMode() != 7) arpTick();          // start on the key press when free-running
    }
}

void TwoVcoProcessor::keyUp (int note)
{
    for (auto it = held.begin(); it != held.end(); ++it) if (it->note == note) { held.erase (it); break; }

    if (arpMode() == 0)
    {
        if (held.empty()) voiceOff();
        else if (std::abs (soundingNote - juce::jlimit (0, 127, held.back().note + 12 * (int) pOctave->load())) > 0.01)
            voiceOn (held.back().note, held.back().vel, true);   // fall back to the last key still held
        return;
    }
    const bool latch = pArpLatch->load() > 0.5f;
    if (latch) { if (held.empty()) latchArmed = true; return; }
    for (auto it = latched.begin(); it != latched.end(); ++it) if (it->note == note) { latched.erase (it); break; }
    if (latched.empty()) { arpRunning = false; voiceOff(); samplesToOff = -1; hitIn = -1.0; }
}

void TwoVcoProcessor::arpTick()
{
    if (latched.empty()) return;
    const int mode = arpMode();
    int note = -1; float vel = latched.back().vel;
    const int octs = juce::jlimit (1, 4, (int) pArpOct->load());

    if (mode == 6 && ! (firstVersion.load() && chosen() == 0)) { stepTick(); return; }
    if (mode == 6)
    {
        nowPattern.store (0); dress (false, false);
        const int len = juce::jlimit (1, kSteps, (int) pSeqLen->load());
        seqIndex %= len;
        const int s = seqIndex;
        seqIndex = (seqIndex + 1) % len;
        currentStep.store (s);
        if (pSeqOn[(size_t) s]->load() < 0.5f) { voiceOff(); return; }      // a rest
        note = latched.back().note + (int) pSeq[(size_t) s]->load();
    }
    else
    {
        std::array<int, 32> notes {}; int n = 0;       // as many as `latched` has room for
        if (mode == 5) { for (auto& h : latched) if (n < (int) notes.size()) notes[(size_t) n++] = h.note; }
        else
        {
            for (auto& h : latched) if (n < (int) notes.size()) notes[(size_t) n++] = h.note;
            std::sort (notes.begin(), notes.begin() + n);
        }
        const int total = n * octs;
        auto noteAt = [&] (int i) { return notes[(size_t) (i % n)] + 12 * (i / n); };
        if (mode == 2) { arpIndex %= total; note = noteAt (total - 1 - arpIndex); arpIndex = (arpIndex + 1) % total; }
        else if (mode == 3)
        {
            if (total == 1) note = noteAt (0);
            else
            {
                arpIndex = juce::jlimit (0, total - 1, arpIndex);
                note = noteAt (arpIndex);
                if (arpIndex + arpDir >= total || arpIndex + arpDir < 0) arpDir = -arpDir;
                arpIndex += arpDir;
            }
        }
        else if (mode == 4) { rng = rng * 1664525u + 1013904223u; note = noteAt ((int) ((rng >> 8) % (uint32_t) total)); }
        else { arpIndex %= total; note = noteAt (arpIndex); arpIndex = (arpIndex + 1) % total; }
        currentStep.store (-1);
    }
    voiceOn (note, vel, false);
    samplesToOff = gateLen;
}

// ---- the patterns of steps. A plain one (no accents, slides, ties or repeats) sounds as in the first version
void TwoVcoProcessor::dress (bool accent, bool slides)
{
    slidNow = slides; auto p = base; if (accent) p.arAmount = juce::jmin (1.0, p.arAmount + 0.18); if (slides) p.glideMs = juce::jmax (p.glideMs, 70.0);
    voice.setParams (p);
}
void TwoVcoProcessor::stepHit()
{
    const auto& p = live[(size_t) playingPattern]; bool any = false; for (int i = 0; i < p.length; ++i) any = any || (p.steps[(size_t) i].kind == acid::Step::play && p.steps[(size_t) i].accent);
    const float v = latched.back().vel; dress (current.accent, prevSlide);
    voiceOn (latched.back().note + current.pitch(), ! any ? v : current.accent ? 1.0f : 0.7f * v, prevSlide && voice.isGateOn());      // what has accents plays the rest softer
    prevSlide = false;
}
void TwoVcoProcessor::stepTick()
{
    if (seqIndex == 0 || seqIndex >= live[(size_t) playingPattern].length) { seqIndex = 0; playingPattern = chosen(); }      // another pattern waits for the end of this one
    const auto& p = live[(size_t) playingPattern]; const int i = seqIndex; seqIndex = (i + 1) % p.length;
    const auto& s = p.steps[(size_t) i]; const bool holds = seqIndex != 0 && p.steps[(size_t) seqIndex].kind == acid::Step::tie;
    currentStep.store (i); nowPattern.store (playingPattern); hitIn = -1.0; hitsLeft = 0;
    if (s.kind == acid::Step::tie)
    {
        prevSlide = voice.isGateOn() && s.slide; samplesToOff = holds || s.slide || ! voice.isGateOn() ? -1.0 : gateLen; return;
    }
    if (s.kind == acid::Step::rest || dieRoll.nextInt (10) >= s.chance) { voiceOff(); prevSlide = false; return; }
    current = s; hitsLeft = s.hits - 1; hitGap = stepLen / s.hits; stepHit();
    samplesToOff = hitsLeft > 0 ? juce::jmax (8.0, gateLen / s.hits) : s.slide || holds ? -1.0 : gateLen;
    if (hitsLeft > 0) hitIn = hitGap; else prevSlide = s.slide;
}
void TwoVcoProcessor::setStepPattern (int i, const acid::Pattern& p)
{
    { const juce::SpinLock::ScopedLockType l (bankLock); bank[(size_t) i] = p; }
    if (i == 0) firstVersion.store (false); ++bankVersion;
}
acid::Dice TwoVcoProcessor::dice() const { return { (int) pScale->load(), pDensity->load() * 0.1, pRndAcc->load() * 0.1, pRndSlide->load() * 0.1 }; }
void TwoVcoProcessor::randomise() { auto p = stepPattern (chosen()); acid::randomise (p, juce::Random::getSystemRandom(), dice()); setStepPattern (chosen(), p); }
void TwoVcoProcessor::mutate() { auto p = stepPattern (chosen()); acid::mutate (p, juce::Random::getSystemRandom(), dice()); setStepPattern (chosen(), p); }
juce::String TwoVcoProcessor::bankText() const { juce::StringArray t; for (int i = 0; i < acid::kPatterns; ++i) t.add (stepPattern (i).toText()); return t.joinIntoString ("|"); }
void TwoVcoProcessor::bankFrom (const juce::String& text)
{
    const auto t = juce::StringArray::fromTokens (text, "|", ""); if (t.size() != acid::kPatterns) return;
    std::array<acid::Pattern, acid::kPatterns> b;
    for (int i = 0; i < acid::kPatterns; ++i)
    {
        b[(size_t) i] = acid::Pattern::fromText (t[i]); const auto steps = juce::StringArray::fromTokens (t[i], " ", "");
        for (int k = 1; k < steps.size() && k <= acid::kSteps; ++k) if (const auto v = juce::StringArray::fromTokens (steps[k], ",", ""); v.size() >= 6) b[(size_t) i].steps[(size_t) k - 1].octave = (juce::int8) juce::jlimit (-2, 2, v[2].getIntValue());      // here they go two octaves away
    }
    { const juce::SpinLock::ScopedLockType l (bankLock); bank = b; }
    ++bankVersion;
}
void TwoVcoProcessor::bankFromFirstVersion()
{
    acid::Pattern p; p.length = juce::jlimit (1, kSteps, (int) pSeqLen->load());
    for (int i = 0; i < kSteps; ++i)
    {
        auto& s = p.steps[(size_t) i]; if (pSeqOn[(size_t) i]->load() < 0.5f) continue;
        const int v = (int) pSeq[(size_t) i]->load(), o = v >= 0 ? v / 12 : -((11 - v) / 12); s.kind = acid::Step::play; s.octave = (juce::int8) o; s.note = (juce::int8) (v - 12 * o);
    }
    setStepPattern (0, p); firstVersion.store (true);
}
juce::File TwoVcoProcessor::exportMidi (int i) const
{
    const auto p = stepPattern (i); juce::MidiMessageSequence seq; const double step = 480.0 * kArpBeats[juce::jlimit (0, 5, (int) pArpRate->load())], gate = 0.01 * pArpGate->load();
    for (int n = 0; n < p.length; ++n)
    {
        const auto& s = p.steps[(size_t) n]; if (s.kind != acid::Step::play) continue;
        int end = n + 1; while (end < p.length && p.steps[(size_t) end].kind == acid::Step::tie) ++end;
        const bool slides = p.steps[(size_t) end - 1].slide; const double hit = step / s.hits;
        for (int h = 0; h < s.hits; ++h)
        {
            const double on = n * step + h * hit; double off = on + hit * gate;
            if (h == s.hits - 1) off = slides ? end * step + step * 0.1 : end * step - (1.0 - gate) * (end > n + 1 ? step : hit);      // a slide overlaps the next one: legato
            const int key = juce::jlimit (0, 127, 48 + s.pitch()); seq.addEvent (juce::MidiMessage::noteOn (1, key, (juce::uint8) (s.accent ? 120 : 80)), on); seq.addEvent (juce::MidiMessage::noteOff (1, key), off);
        }
    }
    seq.sort(); seq.updateMatchedPairs(); seq.addEvent (juce::MidiMessage::endOfTrack(), p.length * step);
    juce::MidiFile f; f.setTicksPerQuarterNote (480); f.addTrack (seq);
    auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("2VC0 " + juce::String (i < 8 ? "A" : "B") + juce::String (i % 8 + 1) + ".mid"); file.deleteFile();
    if (juce::FileOutputStream o (file); o.openedOk()) f.writeTo (o);
    return file;
}

void TwoVcoProcessor::patternAdvance (double before, double now)
{
    const juce::SpinLock::ScopedTryLockType l (patLock);
    if (! l.isLocked() || pattern.events.empty() || latched.empty()) return;
    const double L = pattern.lengthBeats;
    const double p1 = now - L * std::floor (now / L);
    patternPos.store ((float) p1);
    if (before < 0.0 || now - before > L * 0.5) before = now - 1.0e-9;     // first sample / jumps: no catch-up burst
    const double p0 = before - L * std::floor (before / L);
    auto crossed = [&] (double t) { return p0 <= p1 ? (t > p0 && t <= p1) : (t > p0 || t <= p1); };
    for (auto& e : pattern.events)
        if (crossed (e.start))
        {
            const auto& key = latched.back();
            voiceOn (key.note + e.offset, juce::jlimit (0.05f, 1.0f, e.vel * (0.4f + 0.6f * key.vel)), false);
            samplesToOff = juce::jmax (8.0, e.len * sr * 60.0 / curBpm);
        }
}

void TwoVcoProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn()) keyDown (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) keyUp (m.getNoteNumber());
    else if (m.isPitchWheel())
    { const double b = (m.getPitchWheelValue() - 8192) / 8192.0; shownBend.store ((float) b); voice.setPitchBend (b * pBendRange->load()); }
    else if (m.isAllNotesOff() || m.isAllSoundOff())
    { held.clear(); latched.clear(); arpRunning = false; voiceOff(); }
}

// ------------------------------------------------------------------ audio

void TwoVcoProcessor::render (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numOut = getTotalNumOutputChannels();
    keyboardState.processNextMidiBuffer (midi, 0, numSamples, true);
    if (numSamples > mono.getNumSamples()) mono.setSize (1, numSamples);

    // ---- tempo
    double bpm = 120.0, ppq = 0.0; bool playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 400.0, *b);
            if (auto q = pos->getPpqPosition()) ppq = *q;
            playing = pos->getIsPlaying();
        }
    const double samplesPerBeat = sr * 60.0 / bpm;
    curBpm = bpm;
    const double stepBeats = kArpBeats[juce::jlimit (0, 5, (int) pArpRate->load())];
    stepLen = stepBeats * samplesPerBeat;
    gateLen = juce::jmax (8.0, stepLen * pArpGate->load() * 0.01);
    const double swing = pArpSwing->load() * 0.01;

    // ---- voice parameters
    decade::TwoVco::Params vp;
    vp.vco1Tune = pV1Tune->load(); vp.vco1Ar = pV1Ar->load() > 0.5f; vp.vco1Lfo = pV1Lfo->load() > 0.5f;
    vp.vco2Tune = pV2Tune->load(); vp.vco2Fine = pV2Fine->load(); vp.vco2Square = pV2Wave->load() > 0.5f;
    vp.pw = pV2Pw->load() * 0.01; vp.pwm = pV2Pwm->load() > 0.5f; vp.sync = pV2Sync->load() > 0.5f;
    vp.vco2Ar = pV2Ar->load() > 0.5f; vp.vco2Lfo = pV2Lfo->load() > 0.5f;
    vp.mix1 = pMix1->load() / 10.0; vp.mix2 = pMix2->load() / 10.0; vp.mixNoise = pMixN->load() / 10.0;
    vp.cutoffHz = pCut->load(); vp.q = pQ->load() / 10.0; vp.bandPass = pVcfMode->load() > 0.5f;
    vp.vcfAr = pVcfAr->load() > 0.5f; vp.vcfLfo = pVcfLfo->load() > 0.5f; vp.kbdTrack = pKbd->load() * 0.01;
    vp.initial = pInitial->load() / 10.0; vp.vcaAr = pVcaAr->load() > 0.5f; vp.vcaLfo = pVcaLfo->load() > 0.5f;
    vp.attackMs = pAttack->load(); vp.releaseMs = pRelease->load(); vp.arAmount = pArAmt->load() / 10.0;
    vp.trigMode = pArMode->load() > 0.5f; vp.repeat = pRepeat->load() > 0.5f;
    vp.lfoWave = (int) pLfoWave->load(); vp.lfoAmount = pLfoAmt->load() / 10.0;
    {
        const double k = pLfoFreq->load() / 10.0;
        vp.lfoHz = pLfoRange->load() > 0.5f ? 0.3 * std::pow (100.0, k) : 0.02 * std::pow (100.0, k);   // HI 0.3-30 Hz, LOW 0.02-2 Hz
    }
    vp.glideMs = pGlide->load(); vp.velocity = pVel->load() * 0.01; vp.drift = pDrift->load() / 10.0;
    vp.mixExt = pMixExt->load() / 10.0; vp.age = pAge->load() / 10.0;
    base = vp; if (arpMode() == 6 && arpRunning && currentStep.load() >= 0) dress (current.accent && voice.isGateOn() && ! (firstVersion.load() && chosen() == 0), slidNow); else voice.setParams (vp);
    voice.updateRates();
    if (handMoved.exchange (false)) { shownBend.store (handBend.load()); voice.setPitchBend (handBend.load() * pBendRange->load()); }
    if (const int v = bankVersion.load(); v != liveVersion) { const juce::SpinLock::ScopedTryLockType l (bankLock); if (l.isLocked()) { live = bank; liveVersion = v; } }

    const bool oneShot = pOneShot->load() > 0.5f;
    if (oneShot && ! oneShotPrev) voice.oneShot();
    oneShotPrev = oneShot;

    // arp switched off while running: hand back to the keys
    if (arpMode() == 0 && arpRunning) { arpRunning = false; latched.clear(); if (held.empty()) voiceOff(); }

    const bool drvOn = pDrvOn->load() > 0.5f;
    drive.set (pDrive->load() / 10.0, pDrvTone->load() / 10.0, pDrvMix->load() / 10.0);

    // ---- the GUITAR input (if the host feeds the input bus)
    const int numIn = getTotalNumInputChannels();
    if (numSamples > inMono.getNumSamples()) inMono.setSize (1, numSamples);
    float* gin = inMono.getWritePointer (0);
    {
        const float g = juce::Decibels::decibelsToGain (pInGain->load()) / (float) juce::jmax (1, numIn);
        float pk = 0.0f;
        for (int i = 0; i < numSamples; ++i)
        {
            float v = 0.0f;
            for (int c = 0; c < numIn; ++c) v += buffer.getReadPointer (c)[i];
            gin[i] = v * g;
            pk = juce::jmax (pk, std::abs (gin[i]));
        }
        inLevel.store (pk);
    }
    tracker.setThresholdDb (pInThr->load());
    const bool tracking = numIn > 0 && (int) pTrack->load() != 0;
    const bool quant = pQuant->load() > 0.5f;
    const bool extOn = numIn > 0 && pMixExt->load() > 0.001f;

    // ---- voice, sample-accurate MIDI and ARP clock, rendered 2x
    auto midiIt = midi.cbegin();
    float* m = mono.getWritePointer (0);
    const double ppqPerSample = bpm / 60.0 / sr;
    for (int start = 0; start < numSamples; start += kChunk)
    {
        const int n = juce::jmin (kChunk, numSamples - start);
        float* chans[] = { m + start };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) n);
        if (extOn) block.copyFrom (juce::dsp::AudioBlock<float> (&gin, 1, (size_t) start, (size_t) n));
        else block.clear();
        juce::dsp::AudioBlock<float> up = oversampler.processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int factor = (int) oversampler.getOversamplingFactor();
        for (int i = 0; i < n; ++i)
        {
            const int pos = start + i;
            while (midiIt != midi.cend() && (*midiIt).samplePosition <= pos)
            {
                handleMidi ((*midiIt).getMessage());
                ++midiIt;
            }
            if (tracking)
                if (const auto ev = tracker.process (gin[pos], quant); ev.type != decade::PitchTrack::Event::None) trackEvent (ev);
            if (arpRunning && arpMode() == 7)
            {
                const double beat = playing ? ppq + pos * ppqPerSample : (patFree += ppqPerSample) - ppqPerSample;
                patternAdvance (lastPatBeat, beat);
                lastPatBeat = beat;
                if (samplesToOff > 0.0) { samplesToOff -= 1.0; if (samplesToOff <= 0.0) voice.noteOff(); }
            }
            else if (arpRunning && arpMode() != 0)
            {
                bool tick = false;
                if (playing)
                {
                    // locked to the host grid (with swing on the off-beats)
                    const double q = ppq + pos * ppqPerSample;
                    const auto count = (int64_t) std::floor (q / stepBeats);
                    const double frac = q / stepBeats - (double) count;
                    const double swingAt = (count & 1) ? swing * 0.5 : 0.0;
                    if (count != lastStepCount && frac >= swingAt) { lastStepCount = count; tick = true; }
                }
                else
                {
                    stepPos += 1.0;
                    const double thisLen = stepLen * (1.0 + ((lastStepCount & 1) ? -swing * 0.5 : swing * 0.5));
                    if (stepPos >= thisLen) { stepPos -= thisLen; ++lastStepCount; tick = true; }
                }
                if (tick) arpTick();
                else if (hitIn > 0.0 && (hitIn -= 1.0) <= 0.0)
                {
                    const bool last = --hitsLeft <= 0; stepHit(); samplesToOff = last && current.slide ? -1.0 : juce::jmax (8.0, gateLen / current.hits); hitIn = last ? -1.0 : hitGap; prevSlide = last && current.slide;
                }
                if (samplesToOff > 0.0) { samplesToOff -= 1.0; if (samplesToOff <= 0.0) voice.noteOff(); }
            }
            for (int k = 0; k < factor; ++k)
            {
                double s = voice.process (extOn ? u[i * factor + k] : 0.0);
                if (drvOn) s = drive.process (s);
                u[i * factor + k] = (float) (kOutToFS * s);
            }
        }
        row.process (u, n * factor, bpm);
        for (int i = 0; i < n * factor; ++i) u[i] *= (float) (1.0 / kOutToFS);
        oversampler.processSamplesDown (block);
    }
    while (midiIt != midi.cend()) { handleMidi ((*midiIt).getMessage()); ++midiIt; }
    if (! playing) lastStepCount = arpRunning ? lastStepCount : -1;

    envMeter.store ((float) voice.envValue());
    lfoMeter.store ((float) voice.lfoValue());
    cutoffMeter.store ((float) voice.cutoffNow());

    // ---- stereo FX
    const bool modOn = pModOn->load() > 0.5f, dlyOn = pDlyOn->load() > 0.5f, revOn = pRevOn->load() > 0.5f;
    mod.set ((int) pModType->load(), pModRate->load(), pModDepth->load() / 10.0, pModFb->load() / 10.0, pModMix->load() / 10.0);
    {
        const double ms = pDlySync->load() > 0.5f ? 1000.0 * 60.0 / bpm * kDlyBeats[juce::jlimit (0, 6, (int) pDlyDiv->load())]
                                                   : (double) pDlyTime->load();
        delay.set (juce::jmin (2000.0, ms), pDlyFb->load() * 0.01, pDlyTone->load() / 10.0, pDlyMix->load() * 0.01, pDlyPP->load() > 0.5f);
    }
    reverb.set (pRevSize->load() / 10.0, pRevDecay->load() / 10.0, pRevDamp->load() / 10.0, pRevMix->load() * 0.01);

    sVol.setTargetValue (pVolume->load() <= -39.9f ? 0.0f : juce::Decibels::decibelsToGain (pVolume->load()));
    const bool limitOn = pLimit->load() > 0.5f;
    adv.update();
    float peak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const double x = m[i] * kOutToFS;
        double l = x, r = x;
        if (modOn) mod.process (l, r, l, r);
        if (dlyOn) delay.process (l, r, l, r);
        if (revOn) reverb.process (l, r, l, r);
        const double g = sVol.getNextValue();
        float fl = (float) (g * adv.cut (l, 0));
        float fr = (float) (g * adv.cut (r, 1));
        adv.finish (fl, fr, limitOn, (float) x);
        if (numOut >= 2) { buffer.getWritePointer (0)[i] = fl; buffer.getWritePointer (1)[i] = fr; }
        else if (numOut == 1) buffer.getWritePointer (0)[i] = 0.5f * (fl + fr);
        peak = juce::jmax (peak, std::abs (fl), std::abs (fr));
    }
    for (int c = 2; c < numOut; ++c) buffer.clear (c, 0, numSamples);
    adv.endBlock();
    outLevel.store (peak); running.store (arpRunning);
    limitGR.store (adv.gainReduction());
}

// ------------------------------------------------------------------ MIDI patterns

bool TwoVcoProcessor::loadPatternData (const juce::MemoryBlock& mb, const juce::String& name)
{
    juce::MemoryInputStream in (mb, false);
    juce::MidiFile mf;
    if (! mf.readFrom (in)) return false;
    const int tpq = mf.getTimeFormat();
    if (tpq <= 0) return false;                                   // SMPTE timing: not a musical loop
    Pattern np;
    struct N { double s, e; int n; float v; };
    std::vector<N> notes;
    for (int t = 0; t < mf.getNumTracks(); ++t)
    {
        juce::MidiMessageSequence seq (*mf.getTrack (t));
        seq.updateMatchedPairs();
        for (int i = 0; i < seq.getNumEvents(); ++i)
        {
            auto* ev = seq.getEventPointer (i);
            if (! ev->message.isNoteOn() || ev->message.getChannel() == 10) continue;   // skip drums
            const double st = ev->message.getTimeStamp() / tpq;
            const double en = ev->noteOffObject != nullptr ? ev->noteOffObject->message.getTimeStamp() / tpq : st + 0.25;
            notes.push_back ({ st, juce::jmax (st + 1.0 / 64.0, en), ev->message.getNoteNumber(), ev->message.getFloatVelocity() });
        }
    }
    if (notes.empty()) return false;
    std::sort (notes.begin(), notes.end(), [] (const N& a, const N& b) { return a.s < b.s || (a.s == b.s && a.n > b.n); });
    // monosynth: one note per onset (the highest, which usually carries the line)
    std::vector<N> mono;
    for (auto& n : notes) if (mono.empty() || std::abs (mono.back().s - n.s) > 1.0e-6) mono.push_back (n);
    const double first = std::floor (mono.front().s / 4.0) * 4.0;  // start on the bar the music starts in
    double end = 0.0;
    for (auto& n : mono) end = juce::jmax (end, n.e - first);
    np.lengthBeats = juce::jlimit (1.0, 128.0, std::ceil (end / 4.0 - 1.0e-6) * 4.0);
    if (end <= 2.0) np.lengthBeats = juce::jmax (1.0, std::ceil (end));
    const int root = mono.front().n;
    np.lowest = 127; np.highest = 0;
    for (size_t i = 0; i < mono.size(); ++i)
    {
        auto& n = mono[i];
        double len = n.e - n.s;
        if (i + 1 < mono.size()) len = juce::jmin (len, mono[i + 1].s - n.s);   // legato lines stay mono
        const double st = n.s - first;
        if (st >= np.lengthBeats) break;
        np.events.push_back ({ st, juce::jmax (1.0 / 64.0, len * 0.98), n.n - root, n.v });
        np.lowest = juce::jmin (np.lowest, n.n - root); np.highest = juce::jmax (np.highest, n.n - root);
    }
    np.name = name;
    np.data = mb;
    {
        const juce::SpinLock::ScopedLockType l (patLock);
        std::swap (pattern, np);
    }
    apvts.state.setProperty ("patName", name, nullptr);
    apvts.state.setProperty ("patData", mb.toBase64Encoding(), nullptr);
    ++patternVersion;
    return true;
}

bool TwoVcoProcessor::loadPattern (const juce::File& f)
{
    juce::MemoryBlock mb;
    if (! f.loadFileAsData (mb)) return false;
    if (! loadPatternData (mb, f.getFileNameWithoutExtension())) return false;
    // grow the library: keep a copy in the pattern folder
    auto folder = patternFolder();
    if (! f.isAChildOf (folder))
    {
        auto dst = folder.getChildFile (f.getFileName());
        if (! dst.existsAsFile()) f.copyFileTo (dst);
    }
    return true;
}

std::vector<std::pair<juce::String, juce::MemoryBlock>> TwoVcoProcessor::factoryPatterns()
{
    std::vector<std::pair<juce::String, juce::MemoryBlock>> out;
        // factory patterns (written once): {beat, length, note, velocity}
        struct F { const char* name; double bars; std::vector<std::array<double, 4>> notes; };
        const std::vector<F> factory {
            { "Berlin 1", 1, { {0,.25,45,1},{.25,.25,57,.7},{.5,.25,52,.8},{.75,.25,45,.7},{1,.25,55,.9},{1.25,.25,45,.7},{1.5,.25,52,.8},{1.75,.25,57,.7},
                               {2,.25,45,1},{2.25,.25,57,.7},{2.5,.25,52,.8},{2.75,.25,45,.7},{3,.25,48,.9},{3.25,.25,50,.7},{3.5,.25,52,.8},{3.75,.25,55,.7} } },
            { "Acid 303", 1, { {0,.2,36,1},{.25,.2,36,.6},{.5,.45,48,1},{1,.2,36,.6},{1.25,.2,39,.8},{1.5,.2,36,.6},{1.75,.45,46,1},{2.25,.2,36,.6},
                               {2.5,.2,43,.9},{2.75,.2,36,.6},{3,.45,48,1},{3.5,.2,41,.8},{3.75,.2,39,.7} } },
            { "Italo Octavas", 1, { {0,.2,40,1},{.25,.2,52,.7},{.5,.2,40,.9},{.75,.2,52,.7},{1,.2,40,1},{1.25,.2,52,.7},{1.5,.2,40,.9},{1.75,.2,52,.7},
                                    {2,.2,43,1},{2.25,.2,55,.7},{2.5,.2,43,.9},{2.75,.2,55,.7},{3,.2,38,1},{3.25,.2,50,.7},{3.5,.2,38,.9},{3.75,.2,50,.7} } },
            { "Funk Bajo", 2, { {0,.4,40,1},{.75,.2,40,.7},{1,.2,52,.9},{1.5,.2,50,.7},{1.75,.4,47,.9},{2.5,.2,40,.8},{3,.2,43,.9},{3.25,.2,45,.8},{3.5,.4,40,1},
                                {4,.4,40,1},{4.75,.2,40,.7},{5,.2,52,.9},{5.5,.2,55,.8},{5.75,.2,52,.7},{6,.4,50,.9},{6.75,.2,47,.8},{7,.6,45,1} } },
            { "Melodia Espacial", 2, { {0,1.4,60,.9},{1.5,.5,63,.8},{2,1.9,67,.9},{4,.5,70,.8},{4.5,.5,68,.7},{5,1,67,.9},{6,.5,63,.8},{6.5,1.4,65,.9} } },
        };
        for (auto& f : factory)
        {
            juce::MidiMessageSequence seq;
            for (auto& n : f.notes)
            {
                seq.addEvent (juce::MidiMessage::noteOn (1, (int) n[2], (float) n[3]), n[0] * 480.0);
                seq.addEvent (juce::MidiMessage::noteOff (1, (int) n[2]), (n[0] + n[1]) * 480.0);
            }
            seq.addEvent (juce::MidiMessage::endOfTrack(), f.bars * 4.0 * 480.0);
            seq.updateMatchedPairs();
            juce::MidiFile mf; mf.setTicksPerQuarterNote (480); mf.addTrack (seq);
            juce::MemoryOutputStream os;
            mf.writeTo (os);
            out.push_back ({ juce::String (f.name), os.getMemoryBlock() });
        }
    return out;
}

juce::File TwoVcoProcessor::patternFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Zurra").getChildFile ("2VC0").getChildFile ("Patrones");
    if (! dir.isDirectory())
    {
        dir.createDirectory();
        for (auto& [name, mb] : factoryPatterns())
            dir.getChildFile (name + ".mid").replaceWithData (mb.getData(), mb.getSize());
    }
    return dir;
}

void TwoVcoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState(); state.setProperty ("stateVersion", zurra::kStateVersion, nullptr);
    state.setProperty ("program", currentProgram, nullptr); state.setProperty ("bank", bankText(), nullptr); state.setProperty ("firstVersion", firstVersion.load(), nullptr); state.setProperty ("order", row.orderText(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void TwoVcoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (state);
            currentProgram = (int) state.getProperty ("program", 0);
            if (state.hasProperty ("bank")) { bankFrom (state["bank"].toString()); firstVersion.store ((bool) state["firstVersion"]); row.orderFrom (state["order"].toString()); }
            else bankFromFirstVersion();
            juce::MemoryBlock mb;
            if (mb.fromBase64Encoding (state.getProperty ("patData").toString()) && mb.getSize() > 0)
                loadPatternData (mb, state.getProperty ("patName").toString());
        }
}

juce::AudioProcessorEditor* TwoVcoProcessor::createEditor() { return new TwoVcoEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TwoVcoProcessor(); }
