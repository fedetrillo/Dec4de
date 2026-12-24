#include "ScreenField.h"
#include "../ui/Common.h"

using namespace juce;

static Font bold (float h) { return ui::Fonts::get().interBold (h); }

ScreenField::ScreenField (AudioProcessorValueTreeState& s, const String& id, const String& n, const String& tip) : param (s.getParameter (id)), name (n) { jassert (param != nullptr); setTooltip (tip); setMouseCursor (isList() ? MouseCursor::PointingHandCursor : MouseCursor::UpDownResizeCursor); refresh(); }
ScreenField::ScreenField (const String& n, const String& tip, std::function<int()> g, std::function<void (int)> s, int low, int high) : name (n), get (std::move (g)), set (std::move (s)), lo (low), hi (high) { setTooltip (tip); setMouseCursor (MouseCursor::UpDownResizeCursor); refresh(); }
void ScreenField::refresh() { auto t = param != nullptr ? param->getCurrentValueAsText() : String (get()); if (param != nullptr && param->getLabel().isEmpty() && dynamic_cast<AudioParameterFloat*> (param) != nullptr) t = String (param->convertFrom0to1 (param->getValue()), 1); if (std::exchange (shown, t) != t) repaint(); }
void ScreenField::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.5f, 2.0f); g.setColour (isMouseOverOrDragging() ? ui::accentFor (this).withMultipliedBrightness (0.45f) : ui::accentFor (this).withMultipliedSaturation (0.38f).withBrightness (0.115f)); g.fillRoundedRectangle (r, 4.0f);
    const bool small = getWidth() < 90; const float h = small ? 8.5f : 10.0f; auto in = r.reduced (small ? 4.0f : 6.0f, 0.0f); g.setFont (bold (h)); g.setColour (Colour (0xffbcaab3)); g.drawText (name, in, Justification::centredLeft);
    g.setFont (bold (small ? 11.5f : 13.0f)); g.setColour (Colours::white); auto t = shown.toUpperCase(); if (small) t = t.replace (" BARS", " BAR");
    g.drawText (t, in.withTrimmedLeft (GlyphArrangement::getStringWidth (bold (h), name) + (small ? 3.0f : 5.0f)), Justification::centredRight);
}
void ScreenField::mouseDown (const MouseEvent&)
{
    dragged = false; if (param != nullptr) { start = param->getValue(); if (! isList()) param->beginChangeGesture(); } else start = (float) get();
}
void ScreenField::mouseDrag (const MouseEvent& e)
{
    if (isList() || (! dragged && e.getDistanceFromDragStart() < 3)) return; dragged = true; const float by = (float) (e.getDistanceFromDragStartX() - e.getDistanceFromDragStartY());
    if (param == nullptr) set (jlimit (lo, hi, roundToInt (start + by / 6.0f)));
    else if (dynamic_cast<AudioParameterBool*> (param) == nullptr) param->setValueNotifyingHost (jlimit (0.0f, 1.0f, start + by / (e.mods.isShiftDown() ? 900.0f : 220.0f)));
    refresh();
}
void ScreenField::mouseUp (const MouseEvent& e)
{
    if (param == nullptr) return;
    if (! isList()) { if (! dragged && dynamic_cast<AudioParameterBool*> (param) != nullptr) param->setValueNotifyingHost (param->getValue() > 0.5f ? 0.0f : 1.0f); param->endChangeGesture(); refresh(); return; }
    if (! e.mouseWasClicked()) return;
    auto* c = static_cast<AudioParameterChoice*> (param); const auto pick = [c] (int i) { c->beginChangeGesture(); c->setValueNotifyingHost (c->convertTo0to1 ((float) i)); c->endChangeGesture(); };
    if (c->choices.size() == 2) { pick (1 - c->getIndex()); refresh(); return; }
    PopupMenu m; m.setLookAndFeel (&getLookAndFeel()); for (int i = 0; i < c->choices.size(); ++i) m.addItem (i + 1, c->choices[i], true, i == c->getIndex());
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (this).withParentComponent (getTopLevelComponent()).withMinimumWidth (getWidth()), [safe = SafePointer<ScreenField> (this), pick] (int r) { if (safe && r > 0) { pick (r - 1); safe->refresh(); } });
}
void ScreenField::mouseDoubleClick (const MouseEvent&) { if (param == nullptr || isList() || dynamic_cast<AudioParameterBool*> (param) != nullptr) return; param->setValueNotifyingHost (param->getDefaultValue()); refresh(); }

