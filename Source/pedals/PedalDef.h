#pragma once
// PedalDef.h - what the pedal board needs to know about a pedal: its circuit, its controls and its picture.
// To add one: a class around its circuit and an entry at the END of allPedals() (Pedals.cpp); sessions save the position.
#include <memory>
#include <vector>
#include <juce_graphics/juce_graphics.h>

constexpr int kKnobs = 12, kSwitches = 7;

// The parameters of a pedal belong to its place: "s1type", "s1on", "s1k1".."s1k12", and its switches "s1a", "s1b"...
inline juce::String slotParam (int slot, const juce::String& what) { return "s" + juce::String (slot + 1) + what; }
inline juce::String switchParam (int k) { return juce::String::charToString ((juce::juce_wchar) ('a' + k)); }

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
    virtual float turn() const { return 0.0f; }                          // 0..1, for a pedal with something that goes round, or how much it sparks
};

// Where things are on the rendered pedal, on its stage: 700 high and 560 wide, or more for a wide pedal (the pictures are at 2x)
struct PedalLook
{
    struct Knob { float x, y; const char* strip; float travel = 0.0f, cell = 0.0f; juce::Rectangle<float> film {}; bool across = false; };    // with travel it is a slider: x, y the middle of its way, strip the picture of its cap; across: it goes sideways, 0 at the left. cell: its own size, if not knobCell. film: a treadle, its strip the pictures of all this, heel to toe; what turn() gives is added to it, unless there is a spin to show it
    struct Piece { juce::Rectangle<float> at; const char* image; bool shownWhen; };   // covers the panel in that state
    const char *panel, *boardPanel;      // on the board, without the maker's logo: the window already shows it
    std::vector<Knob> knobs; float knobCell, knobHit;
    std::vector<Piece> switches; std::vector<juce::Rectangle<float>> switchHit;
    Piece led; juce::Point<float> foot;      // foot {}: this pedal has none, its switches are its footswitches
    struct Lever { int first; const char* neither; juce::Rectangle<float> off; };     // switches first and first + 1 are one three-way lever,
    std::vector<Lever> levers;                                                       // which has neither on when it stands at off, called so
    struct Spin { juce::Rectangle<float> at; const char* strip = nullptr; int frames = 0; } spin {};    // pictures of a light at each place of its turn, drawn while the pedal is on
    juce::Rectangle<float> part { 86, 0, 388, 700 };      // what the board shows of the stage, as high as its slot: a wider part makes a wider pedal
    struct Arcs { juce::Rectangle<float> room; juce::Point<float> top; float rx = 0, ry = 0; juce::Point<float> balls[2]; } arcs {};      // the window of the Tesla coil: its toroid, and the balls it strikes. Its spin picture is the window lit
    juce::Rectangle<float> pad {};      // a footswitch that is drawn as a pad: all of it is clicked, not only the usual 80 x 80 around foot
    struct Turns { int second = -1; juce::Rectangle<float> at {}; const char* image = nullptr; } turns {};     // two sounds that take turns while the first lever stands between them: then the footswitch does not turn the pedal off, it moves the switch `second`. led is the lamp of the first sound, this that of the other
    const char* otherCap = nullptr;      // the sliders' cap while the first switch is on
    juce::Rectangle<float> footArea() const { return pad.isEmpty() ? juce::Rectangle<float> (80, 80).withCentre (foot) : pad; }
};

// The menu groups the pedals by these, in columns (PedalWindow::SlotView::menu); the names are in Pedals.cpp. Where a pedal stands in allPedals() does not matter here
enum class PedalKind { fuzz, drive, octave, motion, space, dynamics };
constexpr int kKinds = 6;
const char* kindName (PedalKind);

struct PedalDef
{
    const char* name; const char* blurb; const char* original; PedalKind kind;      // original: the real pedal it is inspired by, or "" for a design of our own
    std::vector<const char*> knobs; std::vector<const char*> switches;   // their names
    PedalVoice::Controls defaults;
    std::unique_ptr<PedalVoice> (*make)();
    PedalLook look;

    // clips hard enough to need 4x while playing too; the rest of the board stays at 2x
    bool hard() const { return kind == PedalKind::fuzz || kind == PedalKind::drive || clips; }
    bool clips = false;       // an octave or a wah with a fuzz inside
};
const std::vector<PedalDef>& allPedals();                                // slot type 1 is allPedals()[0]; 0 is an empty slot
enum PedalId { pedalNone = 0, pedalRiffsHug, pedalGold51, pedalOctaFuzz, pedalToneBender, pedalRat, pedalScreamer, pedalFuzzFace, pedalRockStack, pedalTrench, pedalOrbit, pedalWaveCutter, pedalWasp, pedalSynth, pedalTesla, pedalOilCan, pedalSprings, pedalOpto, pedalThreeVolt, pedalSlapBack, pedalBuzzTone, pedalBopWah, pedalDiver, pedalBigFoot, pedalPikPercussion, pedalThrob, pedalClanger, pedalBingo, pedalTrombone, pedalNoPick, pedalSuitcase, pedalSolidSurf, pedalMohawk, pedalChainSaw, pedalChauffeur, pedalMosto, pedalZip, pedalFly, pedalBarefoot, pedalTornado, pedalBlackSheep, pedalTriPhase, pedalFrenchToast, pedalMistress, pedalBonfire, pedalQuack, pedalDoubleBeat, pedalTide, pedalTwins, pedalChampion, pedalSermon };

// A pedal's own presets (PedalPresets.cpp), for its slot: they change that pedal and nothing else
struct PedalPreset { const char* name; PedalVoice::Controls controls; };
struct PedalPresets { int loud = -1; std::vector<PedalPreset> list; };   // loud: the knob that only says how loud, if it has one
const PedalPresets& pedalPresets (int type);

struct SlotSetting { int type = 0; bool on = true; PedalVoice::Controls controls; };
struct BoardPreset { const char* name; std::vector<SlotSetting> slots; float output = 0.0f; };      // output, dB: all land near -18 dBFS RMS

// The board has five slots; a single pedal is the same plugin with one slot that is always that pedal
struct PedalConfig { const char* name; int slots; int fixed; std::vector<BoardPreset> presets; };
const PedalConfig& pedalConfig();                                        // one per plugin: PedalBoard.cpp, Gold51.cpp
