#pragma once
// Clips.h - patterns to choose from: the MIDI files of a folder, and the ones TR31NT4 brings. A clip is only its hits, in beats: it becomes patterns
// at the speed and the step one wants, and every hit keeps its place (in hundredths of a step), so swing and triplets survive.
#include "Pattern.h"
#include <vector>

namespace drum
{
struct Clip
{
    struct Note { double beat = 0; int pad = 0, vel = 100; };
    juce::String name; std::vector<Note> notes; double beats = 4, bpm = 0; int lost = 0;      // bpm: what the file says, or 0; lost: notes that are no drum
    bool isEmpty() const { return notes.empty(); }
};
// swing: 0..0.3, how much later every other step comes, as the SWING knob does; it is taken out of the clip, for the knob will put it back
std::vector<Pattern> patternsOf (const Clip&, double speed, double stepBeats, double swing, int most);
Clip clipOf (const Pattern&, const juce::String& name, double stepBeats = 0.25);
Clip readMidi (const juce::File&);                                 // no notes: it could not be read, or has none
constexpr const char* kMidiMark = "TR31NT4";                       // the track name of what it writes itself: there the pads are in its own order
int padOfDrum (int note);                                          // General MIDI, or -1

// what the browser shows: folders of clips. The files are read when they are first asked for
class ClipShelf
{
public:
    struct Item { juce::String name; juce::File file; Clip clip; bool read = false; };
    struct Folder { juce::String name; bool own = false; std::vector<Item> items; };      // own: brought by TR31NT4
    juce::File folder() const; void setFolder (const juce::File&); void scan (const juce::File& fallback);
    std::vector<Folder> folders; const Clip& clip (Item&);
private:
    juce::File root;
};
}
