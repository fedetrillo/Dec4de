#pragma once
// Clips.h - patterns to choose from: the MIDI files of a folder, and the ones TR31NT4 brings. A clip is only its hits, in beats: it becomes patterns
// at the speed and the step one wants, and every hit keeps its place (in hundredths of a step), so swing and triplets survive.
#include "Pattern.h"
#include <deque>
#include <map>
#include <vector>

namespace drum
{
struct Clip
{
    struct Note { double beat = 0; int pad = 0, vel = 100; };
    juce::String name; std::vector<Note> notes; double beats = 4, bpm = 0; int lost = 0; bool waits = false;      // bpm: what the file says, or 0; lost: notes that are no drum; waits: it is being read
    juce::String whole; double wholeStep = 0;                          // one of TR31NT4's own brings the pattern itself, with all that MIDI does not say
    bool isEmpty() const { return notes.empty(); }
};
// swing: 0..0.3, how much later every other step comes, as the SWING knob does; it is taken out of the clip, for the knob will put it back
std::vector<Pattern> patternsOf (const Clip&, double speed, double stepBeats, double swing, int most);
Clip clipOf (const Pattern&, const juce::String& name, double stepBeats = 0.25, double swing = 0);
Clip readMidi (const juce::File&);                                 // no notes: it could not be read, or has none
constexpr const char* kWholeMark = "TR31NT4 pattern ";              // and a text with the pattern itself: step, swing and hits
constexpr const char* kMidiMark = "TR31NT4";                       // the track name of what it writes itself: there the pads are in its own order
int padOfDrum (int note);                                          // General MIDI, or -1

// what the browser shows: folders of clips, from "My patterns", from as many folders as the user adds, packs of Ableton among them, and its own. It looks for them in its own thread,
// and reads there the clips of Live, which are heavy. All but that thread is for the message thread.
class ClipShelf : private juce::Thread
{
public:
    ClipShelf() : Thread ("TR31NT4 patterns") {} ~ClipShelf() override { stopThread (10000); }
    struct Item { juce::String name; juce::File file; Clip clip; bool read = false; };
    struct Folder { juce::String name, group; juce::File root; bool own = false; std::vector<Item> items; };      // own: brought by TR31NT4. group: the folder that the user added
    static juce::File myPatterns(); std::vector<juce::File> roots() const; void add (const juce::File&); void remove (const juce::File&);
    void scan (const juce::File& fallback); bool take(); bool isBusy() const { return looking.load(); } void wait();      // take: true when there is something new in folders. fallback: where they are before anyone says
    std::vector<Folder> folders; const Clip& clip (Item&, bool now = false);                                             // now: not later, even if it takes a while
    static bool isClip (const juce::File& f) { return f.hasFileExtension ("mid;midi;alc"); } static Clip read (const juce::File&); static juce::String nameOf (const juce::File& root);
private:
    void run() override; static std::vector<Folder> look (const juce::File& root, const juce::Thread*); void gather();
    std::vector<juce::File> wanted; std::map<juce::String, std::vector<Folder>> found; std::deque<juce::File> toRead; juce::CriticalSection lock; std::atomic<bool> looking { false }, fresh { false }, again { false }; juce::File first; std::vector<Folder> brought;
};
}
