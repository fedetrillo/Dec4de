#pragma once
// Live.h - the clips of Ableton Live (.alc): XML inside a gzip, with the notes and the rack that plays them, whose pads have names. Only the notes are read.
// The sounds of its packs are kept so that only Live can open them, and here they are left alone.
#include "Clips.h"

namespace drum
{
Clip readLive (const juce::File&);                                 // no notes: it could not be read, or it is a clip of audio
bool holdsNotes (const juce::File& alc);                           // without reading all of it
int padOfName (const juce::String& name);                          // what a pad of a rack is, by its name; kPerc and kShaker for what has no pad of its own; -1 if it is no drum
constexpr int kPerc = 100, kShaker = 101;
bool isLivePack (const juce::File& folder); juce::String livePackName (const juce::File& pack);
std::vector<juce::File> livePacksIn (const juce::File& folder);    // itself, or those inside, three folders down at most
}
