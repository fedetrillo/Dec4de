#include "PluginEditor.h"

namespace
{
    const juce::Colour kPanel   (0xff1b1b1d);
    const juce::Colour kPanel2  (0xff26262a);
    const juce::Colour kSilver  (0xffc9ccd1);
    const juce::Colour kAccent  (0xffd9a441);   // amber
    const juce::Colour kRed     (0xffd2473b);
    const juce::Colour kText    (0xffe9e9ea);
}

DecadeLookAndFeel::DecadeLookAndFeel()
{
    setColour (juce::Label::textColourId, kText);
    setColour (juce::ComboBox::backgroundColourId, kPanel2);
    setColour (juce::ComboBox::textColourId, kText);
    setColour (juce::ComboBox::outlineColourId, kSilver.withAlpha (0.4f));
    setColour (juce::PopupMenu::backgroundColourId, kPanel2);
    setColour (juce::TextButton::buttonColourId, kPanel2);
    setColour (juce::TextButton::textColourOffId, kText);
    setColour (juce::Slider::textBoxTextColourId, kText);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
}

void DecadeLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                          float startAngle, float endAngle, juce::Slider&)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float size = juce::jmin (bounds.getWidth(), bounds.getHeight());
    auto r = bounds.withSizeKeepingCentre (size, size);
    const auto c = r.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    // value arc
    juce::Path track, value;
    const float arcR = size * 0.5f - 2.0f;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    value.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (kAccent);
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // knob body (black skirt + silver cap, like the 80s Peavey knobs)
    auto body = r.reduced (size * 0.14f);
    g.setColour (juce::Colours::black);
    g.fillEllipse (body);
    auto cap = body.reduced (body.getWidth() * 0.18f);
    g.setGradientFill (juce::ColourGradient (kSilver.brighter (0.3f), cap.getX(), cap.getY(),
                                             kSilver.darker (0.5f), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);

    // pointer
    juce::Path p;
    const float len = body.getWidth() * 0.5f;
    p.addRoundedRectangle (-1.5f, -len, 3.0f, len * 0.55f, 1.5f);
    g.setColour (juce::Colours::white);
    g.fillPath (p, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void DecadeLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? kRed : kPanel2);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (kSilver.withAlpha (highlighted ? 0.8f : 0.4f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    // LED
    auto led = r.removeFromLeft (r.getHeight()).reduced (r.getHeight() * 0.32f);
    g.setColour (on ? juce::Colours::orange.brighter() : juce::Colours::black);
    g.fillEllipse (led);
    g.setColour (kText);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawFittedText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred, 1, 0.8f);
}

DecadeOctEditor::Knob& DecadeOctEditor::addKnob (const juce::String& paramId, const juce::String& text)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    k->slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    k->label.setText (text, juce::dontSendNotification);
    k->label.setJustificationType (juce::Justification::centred);
    k->label.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, paramId, k->slider);
    auto* raw = k.get();
    byId[paramId] = raw;
    knobs.push_back (std::move (k));
    return *raw;
}

DecadeOctEditor::DecadeOctEditor (DecadeOctProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    addKnob ("input", "INPUT").slider.setTextValueSuffix (" dB");
    addKnob ("pre", "PRE GAIN");
    addKnob ("low", "LOW");
    addKnob ("mid", "MID");
    addKnob ("high", "HIGH");
    addKnob ("post", "POST GAIN");
    addKnob ("output", "OUTPUT").slider.setTextValueSuffix (" dB");
    addKnob ("dry", "DIRECTO");
    addKnob ("up", "+1 OCT");
    addKnob ("down1", "-1 OCT");
    addKnob ("down2", "-2 OCT");
    addKnob ("track", "TRACKING");
    addKnob ("octtone", "TONO OCT");
    addKnob ("roommix", "ROOM");
    addKnob ("roomsize", "TAMANO");

    addAndMakeVisible (satButton);
    satAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "sat", satButton);

    posBox.addItemList ({ "PRE (antes de saturar)", "POST (despues)" }, 1);
    cabBox.addItemList ({ "Sin altavoz", "8\" Decade (interno)", "IR externo" }, 1);
    addAndMakeVisible (posBox);
    addAndMakeVisible (cabBox);
    posAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "octpos", posBox);
    cabAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "cab", cabBox);

    for (auto* l : { &posLabel, &cabLabel, &irLabel })
    {
        l->setJustificationType (juce::Justification::centredLeft);
        l->setFont (juce::FontOptions (12.0f));
        addAndMakeVisible (*l);
    }
    posLabel.setText ("POSICION", juce::dontSendNotification);
    cabLabel.setText ("ALTAVOZ", juce::dontSendNotification);
    irLabel.setText (proc.getIrName().isEmpty() ? "(sin IR)" : proc.getIrName(), juce::dontSendNotification);
    irLabel.setColour (juce::Label::textColourId, kSilver.withAlpha (0.7f));

    addAndMakeVisible (irButton);
    irButton.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Elige una respuesta de impulso (.wav / .aif)",
                                                       juce::File(), "*.wav;*.aif;*.aiff");
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this] (const juce::FileChooser& fc)
            {
                auto f = fc.getResult();
                if (f.existsAsFile())
                {
                    proc.loadImpulseResponse (f);
                    irLabel.setText (f.getFileNameWithoutExtension(), juce::dontSendNotification);
                    if (auto* param = proc.apvts.getParameter ("cab"))
                        param->setValueNotifyingHost (param->convertTo0to1 (2.0f));
                }
            });
    };

    setSize (980, 520);
    startTimerHz (30);
}

DecadeOctEditor::~DecadeOctEditor()
{
    setLookAndFeel (nullptr);
}

void DecadeOctEditor::timerCallback()
{
    meter = juce::jmax (proc.outLevel.load(), meter * 0.85f);
    octMeter = juce::jmax (proc.octEnv.load(), octMeter * 0.85f);
    repaint (ampArea.getRight() - 30, 0, 30, 60);
    repaint (octArea.withHeight (40));
}

void DecadeOctEditor::paint (juce::Graphics& g)
{
    g.fillAll (kPanel);

    auto section = [&] (juce::Rectangle<int> r, const juce::String& title)
    {
        g.setColour (kPanel2);
        g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (kSilver.withAlpha (0.18f));
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
        g.setColour (kSilver);
        g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
        g.drawText (title, r.reduced (14, 8).removeFromTop (20), juce::Justification::centredLeft);
    };

    // header plate
    auto header = getLocalBounds().removeFromTop (56).reduced (14, 8);
    g.setColour (kSilver);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("DECADE", header, juce::Justification::centredLeft);
    g.setColour (kAccent);
    g.setFont (juce::FontOptions (15.0f, juce::Font::italic));
    g.drawText ("+ octavador + room", header.withTrimmedLeft (120), juce::Justification::centredLeft);
    g.setColour (kSilver.withAlpha (0.5f));
    g.setFont (juce::FontOptions (11.0f));
    g.drawText ("modelo de circuito del preamp ~1980", header, juce::Justification::centredRight);

    section (ampArea, "AMPLIFICADOR");
    section (octArea, "OCTAVADOR (analogico)");
    section (roomArea, "ALTAVOZ + ROOM");

    // output meter
    auto m = juce::Rectangle<int> (ampArea.getRight() - 22, ampArea.getY() + 10, 8, 40);
    g.setColour (juce::Colours::black);
    g.fillRect (m);
    const float lv = juce::jlimit (0.0f, 1.0f, (juce::Decibels::gainToDecibels (meter, -60.0f) + 60.0f) / 60.0f);
    g.setColour (meter > 0.98f ? kRed : kAccent);
    g.fillRect (m.withTop (m.getBottom() - (int) (lv * (float) m.getHeight())));

    // octaver tracking LED
    auto led = juce::Rectangle<float> ((float) octArea.getRight() - 26.0f, (float) octArea.getY() + 12.0f, 12.0f, 12.0f);
    g.setColour (octMeter > 0.002f ? juce::Colours::limegreen : juce::Colours::black);
    g.fillEllipse (led);
}

void DecadeOctEditor::resized()
{
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (48);

    ampArea = area.removeFromTop (190);
    area.removeFromTop (10);
    octArea = area.removeFromLeft (area.getWidth() * 62 / 100);
    area.removeFromLeft (10);
    roomArea = area;

    auto place = [this] (const juce::String& id, juce::Rectangle<int> r)
    {
        auto* k = byId[id];
        k->label.setBounds (r.removeFromTop (18));
        k->slider.setBounds (r);
    };

    // amp row: INPUT | PRE | [SAT] | LOW MID HIGH | POST | OUTPUT
    {
        auto r = ampArea.reduced (14, 0).withTrimmedTop (34).withTrimmedBottom (12);
        const int w = r.getWidth() / 8;
        place ("input", r.removeFromLeft (w));
        place ("pre", r.removeFromLeft (w));
        satButton.setBounds (r.removeFromLeft (w).withSizeKeepingCentre (w - 8, 34));
        place ("low", r.removeFromLeft (w));
        place ("mid", r.removeFromLeft (w));
        place ("high", r.removeFromLeft (w));
        place ("post", r.removeFromLeft (w));
        place ("output", r.removeFromLeft (w));
    }
    // octaver
    {
        auto r = octArea.reduced (14, 0).withTrimmedTop (34).withTrimmedBottom (10);
        auto top = r.removeFromTop (28);
        posLabel.setBounds (top.removeFromLeft (70));
        posBox.setBounds (top.removeFromLeft (210).reduced (0, 2));
        r.removeFromTop (6);
        const int w = r.getWidth() / 6;
        for (auto id : { "dry", "down2", "down1", "up", "track", "octtone" })
            place (id, r.removeFromLeft (w));
    }
    // speaker + room
    {
        auto r = roomArea.reduced (14, 0).withTrimmedTop (34).withTrimmedBottom (10);
        auto top = r.removeFromTop (28);
        cabLabel.setBounds (top.removeFromLeft (64));
        cabBox.setBounds (top.reduced (0, 2));
        auto row2 = r.removeFromTop (28);
        irButton.setBounds (row2.removeFromLeft (110).reduced (0, 2));
        irLabel.setBounds (row2.reduced (6, 0));
        r.removeFromTop (4);
        const int w = r.getWidth() / 2;
        place ("roommix", r.removeFromLeft (w));
        place ("roomsize", r.removeFromLeft (w));
    }
}
