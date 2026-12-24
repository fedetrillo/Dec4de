#pragma once
// Shared look for the Casero amp plugins (DIC4DE, C3NTURY).
#include <juce_audio_utils/juce_audio_utils.h>

namespace ui
{
    // palette
    const juce::Colour bg        (0xff141517);
    const juce::Colour bar       (0xff17181a);
    const juce::Colour card      (0xff18191c);
    const juce::Colour cardEdge  (0xff26282c);
    const juce::Colour hair      (0xff2a2b2e);
    const juce::Colour text      (0xffeeeeee);
    const juce::Colour textDim   (0xff9a9da2);
    const juce::Colour textFaint (0xff6d7075);
    const juce::Colour accent    (0xff5aa9e6);
    const juce::Colour led       (0xffff4a2e);
    const juce::Colour silver    (0xffd4d7da);
    // the accent for a component: the nearest "accent" property up its parents (a plugin can recolour
    // the shared ADVANCED drawer that way), else the family blue
    inline juce::Colour accentFor (const juce::Component* c)
    {
        for (; c != nullptr; c = c->getParentComponent())
            if (c->getProperties().contains ("accent")) return juce::Colour::fromString (c->getProperties()["accent"].toString());
        return accent;
    }

    struct Fonts
    {
        static Fonts& get();
        juce::Font anton (float h) const;
        juce::Font narrow (float h) const;    // Archivo Narrow SemiBold: panel silkscreen
        juce::Font interBold (float h) const;
        juce::Font interMed (float h) const;
        juce::Font wide (float h) const;      // Michroma: extended 70s logo face
        juce::Typeface::Ptr tAnton, tNarrow, tInterBold, tInterMed, tWide;
    private:
        Fonts();
    };
}

class DecadeLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DecadeLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
};

// Small control-strip knob: label above, value below.
class MiniKnob : public juce::Component
{
public:
    MiniKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
private:
    juce::String label;
    juce::RangedAudioParameter* param = nullptr;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Big faceplate knob with the 0-10 scale printed around it.
class FaceKnob : public juce::Component
{
public:
    FaceKnob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label, juce::Colour cap);
    void paint (juce::Graphics&) override;
    void resized() override;
    // knob diameter (slider bounds), radius of the 0-10 scale, font sizes
    void setGeometry (int sliderSize, float scaleRadius, float numberFont, float labelFont)
    { knobSize = sliderSize; numR = scaleRadius; numF = numberFont; labF = labelFont; resized(); repaint(); }
    // custom scale (spread evenly from min to max) instead of 0..10; label above the knob
    void setScaleLabels (juce::StringArray l) { scale = std::move (l); repaint(); }
    void setLabelOnTop (bool b) { labelTop = b; resized(); repaint(); }
    // 70s style: fluted black skirt with a brushed-aluminium cap
    void setVintage (bool b) { slider.getProperties().set ("vintage", b); slider.repaint(); }
    // printing colour for the scale and the label (dark ink on a light faceplate)
    void setInk (juce::Colour numbers, juce::Colour labelInk) { numInk = numbers; labInk = labelInk; repaint(); }
    // rendered knob (Blender film strip, square cells stacked vertically, drawn at half size): the scale and the
    // label are printed on the rendered panel, so only the knob frame is painted
    void setFilmStrip (juce::Image strip, int frames);
    juce::Slider slider;
private:
    juce::Image film;
    int filmFrames = 0;
    juce::Colour numInk { 0xffececec }, labInk { 0xffeeeeee };
    juce::StringArray scale;
    bool labelTop = false;
    int knobSize = 86;
    float numR = 51.0f, numF = 14.0f, labF = 18.0f;
    juce::String label;
    juce::AudioProcessorValueTreeState::SliderAttachment att;
};

// Row of exclusive buttons bound to a choice parameter.
class Segmented : public juce::Component
{
public:
    // offset: the first cell selects choice index `offset` (several Segmenteds can share one choice parameter)
    Segmented (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels, int offset = 0);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::StringArray labels;
    int selected = 0, first = 0;
    juce::ParameterAttachment att;
};

void drawTracked (juce::Graphics&, const juce::String&, juce::Rectangle<float>, juce::Font, float tracking, juce::Justification);
juce::Image makeTolex (int w, int h);
// a rendered film strip (JPEG, square cells stacked vertically) with each cell's edge faded out in a circle,
// so the knob blends into the rendered panel behind it
juce::Image loadRoundFilmStrip (const void* data, int size);
void paintMeter (juce::Graphics&, juce::Rectangle<int>, float level);
bool meterMoved (float& shown, float level);      // the next level of a meter that falls slowly; false when it would look the same
void paintCard (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, bool active, bool accentEdge);
void paintBrand (juce::Graphics&, juce::Rectangle<float> area, const juce::String& word, float height);
// ZURR4 maker's mark for the top bar: brass bullet + wordmark, fitted to the area
void paintMakerLogo (juce::Graphics&, juce::Rectangle<float> area);
// evenly spaced controls in a row; card = switch (+ selector) on a header line, controls below
void layoutRow (juce::Rectangle<int> row, std::initializer_list<juce::Component*> items, int itemW, int itemH);
juce::Rectangle<int> layoutCardHeader (juce::Rectangle<int> card, juce::Component* toggle, int toggleW, juce::Component* selector, int selectorW);

// Small gear button that offers a few editor sizes (50 / 75 / 100 / 125 % unless told otherwise).
class SizeButton : public juce::Button
{
public:
    SizeButton() : juce::Button ("size") { setTooltip ("Plugin window size"); }
    std::function<float()> getScale;
    std::function<void (float)> setScale;
    std::vector<float> sizes { 0.5f, 0.75f, 1.0f, 1.25f };
    void paintButton (juce::Graphics&, bool over, bool down) override;
    void clicked() override;
};
