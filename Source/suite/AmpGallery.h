#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "AmpDef.h"
#include "../ui/SuiteKit.h"

// The amps the user starred, by prefix. One file for every session and for both suites.
class Favourites
{
public:
    Favourites();
    bool has (const juce::String& prefix) const { return list.contains (prefix); }
    void toggle (const juce::String& prefix);
    void reload();                  // another window may have changed them
private:
    juce::PropertiesFile file;
    juce::StringArray list;
};

// Every amp of the suite with a picture of its front, filters by gain and the user's favourites.
class AmpGallery : public juce::Component
{
public:
    explicit AmpGallery (const SuiteConfig&);
    ~AmpGallery() override;
    std::function<void (int)> onPick;
    std::function<void()> onClose;
    void open (int selectedAmp);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    enum Filter { all = 0, clean, crunch, highGain, favourites, kFilters };
    class Card;
    struct FilterButton : juce::Component
    {
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override { if (onClick) onClick(); }
        std::function<void()> onClick;
        juce::String text;
        bool on = false;
    };
    void setFilter (int);
    void layoutCards();
    const SuiteConfig& config;
    Favourites favs;
    int filter = all, selected = 0;
    FilterButton filters[kFilters];
    juce::TextButton close { "CLOSE" };
    std::vector<std::unique_ptr<Card>> cards;
    juce::Component grid;
    juce::Viewport view;
    juce::Label empty;
};
