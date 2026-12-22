#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

// The front of an amp: its panel with the knobs and switches that belong to the amp itself. The plugin's
// editor and the suite show the same one; `prefix` goes before the ids of the amp's own parameters
// (empty in the plugin). POWER is shared by every amp and never takes a prefix.
class AmpFace : public juce::Component
{
public:
    virtual void tick() {}          // from the editor's timer: lamps, dimmed controls
    virtual int pictureHeight() const { return height(); }   // how much of it goes in the gallery of a suite
    virtual int height() const = 0; // the front is always 1320 wide
};
