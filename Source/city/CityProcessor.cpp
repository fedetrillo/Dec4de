#include "CityProcessor.h"
#include "CityEditor.h"

namespace
{
    struct Preset { const char* name; std::vector<std::pair<const char*, float>> values; };
    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p {
            // the owner's own amp, read off the tape marks: channels bridged
            { "Fede's Tape",     { {"jack",2},{"atten",0},{"normal",5},{"brilliant",2},{"bass",5.5f},{"middle",1.5f},{"treble",3.5f},{"presence",5},{"cabtype",3} } },
            { "Clean Headroom",  { {"jack",0},{"atten",0},{"normal",3},{"brilliant",0},{"bass",5},{"middle",5},{"treble",5},{"presence",4},{"cabtype",2} } },
            { "Brilliant Chime", { {"jack",1},{"atten",0},{"normal",0},{"brilliant",4},{"bass",4},{"middle",6},{"treble",6},{"presence",5},{"cabtype",1} } },
            { "Bridged Roar",    { {"jack",2},{"atten",0},{"normal",9},{"brilliant",6},{"bass",6},{"middle",7},{"treble",6},{"presence",6},{"cabtype",3} } },
            { "Scooped Wall",    { {"jack",2},{"atten",0},{"normal",8},{"brilliant",3},{"bass",8},{"middle",1},{"treble",7},{"presence",7},{"cabtype",2} } },
            { "Attenuated Bass", { {"jack",0},{"atten",1},{"normal",6},{"brilliant",0},{"bass",7},{"middle",5},{"treble",3},{"presence",3},{"cabtype",7} } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout CityProcessor::createLayout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto knob = [&] (const char* id, const char* name, float def)
    { p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 10.0f, 0.01f), def)); };
    auto db = [&] (const char* id, const char* name, float lo, float hi, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, hi, 0.1f), def,
            AudioParameterFloatAttributes().withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + String (v, 1) + " dB"; })));
    };
    auto onoff = [&] (const char* id, const char* name, bool def)
    { p.push_back (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def)); };
    auto unit = [&] (const char* id, const char* name, float def)
    {
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (0.0f, 1.0f, 0.001f), def,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; })));
    };

    db ("input", "Input", -24.0f, 24.0f, 0.0f);
    onoff ("gateon", "Gate", false);
    db ("gatethr", "Gate Threshold", -90.0f, -20.0f, -66.0f);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "jack", 1 }, "Input", StringArray { "Normal", "Brilliant", "Bridged" }, 2));
    onoff ("atten", "Attenuated Input", false);
    knob ("normal", "Normal Volume", 5.0f);
    knob ("brilliant", "Brilliant Volume", 2.0f);
    knob ("bass", "Bass", 5.5f);
    knob ("middle", "Middle", 1.5f);
    knob ("treble", "Treble", 3.5f);
    knob ("presence", "Presence", 5.0f);
    onoff ("bypass", "Bypass", false);
    unit ("sag", "Sag", 0.3f);
    onoff ("cabon", "Cab", true);
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "cabtype", 1 }, "Cab Type", StringArray { "1x12", "2x12", "4x12", "4x12 V30", "1x15", "2x10", "4x10", "8x10", "IR" }, 3));
    onoff ("roomon", "Room", true);
    unit ("roommix", "Room Mix", 0.12f);
    unit ("roomsize", "Room Size", 0.35f);
    db ("output", "Output", -24.0f, 24.0f, 0.0f);
    onoff ("limiton", "Limiter", true);
    onoff ("hq", "HQ", false);
    {
        NormalisableRange<float> lc (20.0f, 400.0f, 1.0f); lc.setSkewForCentre (80.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "lowcut", 1 }, "Low Cut", lc, 20.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v <= 20.5f ? String ("OFF") : String (roundToInt (v)) + " Hz"; })));
        NormalisableRange<float> hc (1500.0f, 20000.0f, 10.0f); hc.setSkewForCentre (6000.0f);
        p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "highcut", 1 }, "High Cut", hc, 20000.0f,
            AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return v >= 19500.0f ? String ("OFF") : String (v / 1000.0f, 1) + " kHz"; })));
    }
    return { p.begin(), p.end() };
}

CityProcessor::CityProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout()) {}

bool CityProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto o = l.getMainOutputChannelSet();
    return o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo();
}

void CityProcessor::processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) {}

int CityProcessor::getNumPrograms() { return (int) presets().size(); }
const juce::String CityProcessor::getProgramName (int i)
{ return juce::isPositiveAndBelow (i, (int) presets().size()) ? juce::String (presets()[(size_t) i].name) : juce::String(); }
void CityProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) presets().size())) return;
    currentProgram = index;
    for (auto& [id, value] : presets()[(size_t) index].values)
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (value));
}
void CityProcessor::getStateInformation (juce::MemoryBlock& d)
{ if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, d); }
void CityProcessor::setStateInformation (const void* data, int size)
{ if (auto xml = getXmlFromBinary (data, size)) apvts.replaceState (juce::ValueTree::fromXml (*xml)); }

juce::AudioProcessorEditor* CityProcessor::createEditor() { return new CityEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new CityProcessor(); }
