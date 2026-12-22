#pragma once
// PedalDef.h - what the pedal board needs to know about a pedal: its circuit, its controls and its picture.
// To add one: a class around its circuit and an entry at the END of allPedals() (Pedals.cpp); sessions save the position.
#include <memory>
#include <vector>
#include <juce_graphics/juce_graphics.h>

constexpr int kKnobs = 8, kSwitches = 7;

// One pedal's circuit at the oversampled rate, full scale in and out
class PedalVoice
{
public:
    struct Controls { float knob[kKnobs] {}; bool sw[kSwitches] {}; };   // knobs 0..10
    virtual ~PedalVoice() = default;
    virtual std::unique_ptr<PedalVoice> clone() const = 0;               // settled once, copied to every slot
    virtual void prepare (double rate, const Controls&) = 0;
    virtual void reset() = 0;
    virtual void set (const Controls&) = 0;                              // every chunk, before process
    virtual void process (float*, int n) = 0;
    virtual float turn() const { return 0.0f; }                          // 0..1, for a pedal with something that goes round
};

// Where things are on the rendered pedal, in the 560 x 700 stage (the pictures are at 2x)
struct PedalLook
{
    struct Knob { float x, y; const char* strip; };
    struct Piece { juce::Rectangle<float> at; const char* image; bool shownWhen; };   // covers the panel in that state
    const char *panel, *boardPanel;      // on the board, without the maker's logo: the window already shows it
    std::vector<Knob> knobs; float knobCell, knobHit;
    std::vector<Piece> switches; std::vector<juce::Rectangle<float>> switchHit;
    Piece led; juce::Point<float> foot;      // foot {}: this pedal has none, its switches are its footswitches
    struct Lever { int first; const char* neither; juce::Rectangle<float> off; };     // switches first and first + 1 are one three-way lever,
    std::vector<Lever> levers;                                                       // which has neither on when it stands at off, called so
    struct Spin { juce::Rectangle<float> at; const char* strip = nullptr; int frames = 0; } spin;       // pictures of a light at each place of its turn, drawn while the pedal is on
};

struct PedalDef
{
    const char* name; const char* blurb;
    std::vector<const char*> knobs; std::vector<const char*> switches;   // their names
    PedalVoice::Controls defaults;
    std::unique_ptr<PedalVoice> (*make)();
    PedalLook look;
};
const std::vector<PedalDef>& allPedals();                                // slot type 1 is allPedals()[0]; 0 is an empty slot
enum PedalId { pedalNone = 0, pedalRiffsHug, pedalGold51, pedalOctaFuzz, pedalToneBender, pedalRat, pedalScreamer, pedalFuzzFace, pedalRockStack, pedalTrench, pedalOrbit, pedalWaveCutter, pedalWasp };

struct SlotSetting { int type = 0; bool on = true; PedalVoice::Controls controls; };
struct BoardPreset { const char* name; std::vector<SlotSetting> slots; float output = 0.0f; };      // output, dB: all land near -18 dBFS RMS

// The board has five slots; a single pedal is the same plugin with one slot that is always that pedal
struct PedalConfig { const char* name; int slots; int fixed; std::vector<BoardPreset> presets; };
const PedalConfig& pedalConfig();                                        // one per plugin: PedalBoard.cpp, Gold51.cpp
