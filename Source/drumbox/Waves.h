#pragma once
// Waves.h - what TR31NT4's pads play: the waves it makes by itself, and the files of the folder the user gives it.
// No sample travels with the plugin: a session keeps the names, and the files stay where they are.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_data_structures/juce_data_structures.h>
#include "../dsp/DrumSynth.h"

namespace drum
{
struct Wave : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Wave>;
    juce::String key, name; juce::AudioBuffer<float> data; double rate = 48000.0; bool loops = false;      // loops: one turn of a synth wave, played at C3
    decade::DrumRecipe recipe; bool synth = false;                                                            // synth: made while it sounds; the data is only its picture
    int channels() const { return data.getNumChannels(); } int length() const { return data.getNumSamples(); }
};

struct Builtin { const char* name; const char* group; };
const std::vector<Builtin>& builtins();                 // their keys are "@" and the name
Wave::Ptr makeBuiltin (const juce::String& name);       // nullptr if there is none
// SYNTH: the whole recipe is in its key, "~Kick Sub:0,33,30,...", so kits and sessions keep it as they keep any other sound
struct Model { const char* name; const char* group; decade::DrumRecipe recipe; };
const std::vector<Model>& models();
inline bool isSynth (const juce::String& key) { return key.startsWithChar ('~'); }
decade::DrumRecipe recipeOf (const juce::String& key); juce::String synthKey (const juce::String& name, const decade::DrumRecipe&); const Model* modelOf (const juce::String& key);

class Library
{
public:
    Library();
    static bool isAudio (const juce::File& f) { return f.hasFileExtension ("wav;aif;aiff;flac"); }
    // the folder: the same for every TR31NT4 of this computer
    juce::File folder() const { return root; } void setFolder (const juce::File&, bool keep = true); void scan();
    struct Entry { juce::File file; juce::String path; };         // path: from the folder, with /
    const std::vector<Entry>& files() const { return found; }

    Wave::Ptr load (const juce::String& key);               // "" and what is missing give nullptr
    juce::String keyFor (const juce::File&) const;          // inside the folder, its path from there; outside, the whole one
    juce::File fileFor (const juce::String& key) const;     // a file that moved is looked for by its name
    static juce::String nameOf (const juce::String& key);
    static bool isLocked (const juce::File&); double secondsOf (const juce::File&);      // only Live can open it; 0: nobody can. From any thread
    juce::String labelOf (const juce::String& key) const;   // its name, or the one a names.txt beside it gives ("01.wav = Claves")
    static std::map<juce::String, juce::String> namesIn (const juce::File& dir);      // of that names.txt, by file name
    void tidy();                                            // lets go of what nobody plays
    // a kit out of the folder, or of a part of it: what each pad finds by the names of the files. Empty where there was nothing
    std::array<juce::String, 12> kitFrom (const juce::String& part, juce::Random* any = nullptr) const;
    static int roleOf (const juce::String& name);           // the pad a file name belongs to, or -1
private:
    juce::AudioFormatManager formats; juce::File root; std::vector<Entry> found; std::map<juce::String, Wave::Ptr> cache; std::map<juce::String, juce::String> labels; static constexpr int kMostFiles = 20000; static constexpr double kMostSeconds = 30.0;
};
}
