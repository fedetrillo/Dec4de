#pragma once
// Sounds.h - every sound there is to choose from: the files of the user's folders, as many as they add, and the ones TR31NT4 makes. It looks for them, and measures them, in its own thread.
#include "Waves.h"

namespace drum
{
struct Sound { juce::String key, name, where, kind; juce::File file; int source = 0; double seconds = -1; };      // source: of SoundShelf::sources. seconds: -1 not yet known, 0 it does not end by itself

class SoundShelf : private juce::Thread
{
public:
    explicit SoundShelf (Library& l) : Thread ("TR31NT4 sounds"), library (l) {} ~SoundShelf() override { stopThread (10000); }
    enum { All = 0, Starred, Synth, Own, FirstFolder };
    struct Source { juce::String name; juce::File folder; int count = 0; }; std::vector<Source> sources;      // the first folder is the one of the pads
    std::vector<juce::File> folders() const; void add (const juce::File&); void remove (const juce::File&);
    void scan(); bool take(); bool isBusy() const { return looking.load(); } void wait();                     // take: true when there is something new
    const std::vector<Sound>& all() const { return sounds; } int locked() const { return shut; }              // locked: the ones only Live can open

    enum Column { Name = 0, Kind, Where, Length }; std::vector<const Sound*> list (int source, const juce::String& search, int pad, Column by, bool down) const;      // pad: only what goes with it, or -1
    bool isStarred (const juce::String& key) const { return stars.contains (starKey (key)); } void star (const juce::String& key);
    static juce::String kindOf (const juce::String& name, const juce::String& folder); static bool goesWith (const juce::String& kind, int pad);
private:
    void run() override; juce::String starKey (const juce::String& key) const; void count();      // a file is remembered by its whole path, whatever the folder of the pads is
    struct Place { juce::File folder; int source; }; Library& library; std::vector<Sound> sounds, ready; std::vector<Place> wanted; juce::StringArray stars; juce::CriticalSection lock; std::atomic<bool> looking { false }, fresh { false }, again { false }; std::atomic<int> shutNow { 0 }; int shut = 0;
};
}
