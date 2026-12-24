#include "ReverbFaces.h"
#include "ReverbSuiteImg.h"

using namespace juce;

Image reverbPicture (const char* name) { int n = 0; auto* d = ReverbSuiteImg::getNamedResource (name, n); return d != nullptr ? ImageCache::getFromMemory (d, n) : Image(); }

// ---------------------------------------------------------------------------------------------- SpringWindow
namespace { constexpr int kFrames = 16; }

SpringWindow::SpringWindow (ReverbSuiteProcessor& p, bool frame) : proc (p), framed (frame), film (reverbPicture ("spring_window_jpg"))
{
    setMouseCursor (MouseCursor::PointingHandCursor); setTooltip ("Hit the springs: they crash. KICK sets how hard. It can be automated: every change of the Kick parameter is one");
}
void SpringWindow::mouseDown (const MouseEvent&) { proc.kickNow(); }
void SpringWindow::tick()
{
    const float d = 0.4375f * jlimit (-1.0f, 1.0f, proc.swing.load()); const int at = roundToInt ((d < 0.0f ? 1.0f + d : d) * kFrames) % kFrames;
    if (at != shown) { shown = at; repaint(); }
}
void SpringWindow::paint (Graphics& g)
{
    if (! film.isValid()) return;
    const auto r = getLocalBounds().toFloat(); const int h = film.getHeight() / kFrames; g.setImageResamplingQuality (Graphics::highResamplingQuality);
    Graphics::ScopedSaveState keep (g);
    if (framed) { Path p; p.addRoundedRectangle (r, 6.0f); g.reduceClipRegion (p); }
    g.drawImage (film.getClippedImage ({ 0, shown * h, film.getWidth(), h }), r);
    if (framed) { g.setColour (Colour (0xff3a3c42)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f); }
}

// ---------------------------------------------------------------------------------------------- BoxFace
BoxFace::BoxFace (ReverbSuiteProcessor& p, const char* picture, Rectangle<int> box) : ReverbFace (p), part (box), panel (reverbPicture (picture).getClippedImage (box * 2).createCopy().convertedToFormat (Image::ARGB))
{
    setSize (box.getWidth(), box.getHeight());
    Image::BitmapData bits (panel, Image::BitmapData::readWrite); const int w = bits.width, h = bits.height; if (box.getWidth() >= kStageW) return; constexpr float fade = 18.0f;      // the ground it was photographed on melts into the stage
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x)
        if (const float in = (float) jmin (x, w - 1 - x, h - 1 - y) / fade; in < 1.0f) bits.setPixelColour (x, y, bits.getPixelColour (x, y).withMultipliedAlpha (in));
}

void BoxFace::knob (const char* id, const char* strip, float x, float y, float cell, const char* tip)
{
    const auto src = reverbPicture (strip); auto* k = knobs.add (new EmKnob (proc.apvts, id)); k->film = fadeCells (src, src.getWidth(), true); k->slider.setTooltip (tip);
    k->setBounds ((Rectangle<float> (cell, cell).withCentre ({ x, y }) - part.getPosition().toFloat()).toNearestInt()); addAndMakeVisible (k);
}
void BoxFace::lamp (const char* picture, Rectangle<int> at, std::function<bool()> lit)
{
    const auto src = reverbPicture (picture); const bool now = lit(); lamps.push_back ({ fadeCells (src, src.getHeight(), false), at - part.getPosition(), std::move (lit), now });
}
void BoxFace::press (Rectangle<int> at, const char* tip, std::function<void()> action)
{
    auto* b = presses.add (new Press); b->act = [this, f = std::move (action)] { f(); tick(); }; b->setTooltip (tip); b->setMouseCursor (MouseCursor::PointingHandCursor);
    b->setBounds (at - part.getPosition()); addAndMakeVisible (b);
}
void BoxFace::tick() { for (auto& l : lamps) if (const bool now = l.lit(); now != l.shown) { l.shown = now; repaint (l.at); } }
void BoxFace::paint (Graphics& g)
{
    g.setImageResamplingQuality (Graphics::highResamplingQuality); g.drawImage (panel, getLocalBounds().toFloat());
    for (auto& l : lamps) if (l.shown) g.drawImage (l.picture, l.at.toFloat());
}

// ---------------------------------------------------------------------------------------------- RoomFace
RoomFace::RoomFace (ReverbSuiteProcessor& p) : ReverbFace (p), body (p.apvts, "vr_", p.roomEngine(), true)
{
    constexpr float k = (float) kW / (float) VrBody::kW;      // what it leaves empty for a bar of its own stays above, out of sight
    body.setBounds (0, 0, VrBody::kW, VrBody::kPagedH); body.setTransform (AffineTransform::scale (k).translated (0.0f, -k * (float) VrBody::kTop));
    addAndMakeVisible (body); setSize (kW, kH);
}

namespace
{
const char* const kFootTip = "Footswitch: off = the untouched input goes through (ADVANCED and OUTPUT stay on)";

class SurfFace : public BoxFace
{
public:
    explicit SurfFace (ReverbSuiteProcessor& p) : BoxFace (p, "blend_panel_jpg", { 86, 0, 540, 700 })
    {
        knob ("sf_gain", "blend_knob_gain_jpg", 188, 266, 82, "Gain: how hard the springs are driven");
        knob ("sf_blend", "blend_knob_blend_jpg", 291, 266, 82, "Blend: from the straight sound to the springs");
        knob ("sf_tone", "blend_knob_tone_jpg", 394, 266, 82, "Tone of the springs");
        lamp ("blend_wet_on_jpg", { 212, 462, 48, 48 }, [this] { return on ("sf_reverb"); }); lamp ("blend_led_on_jpg", { 500, 320, 48, 48 }, [this] { return on ("power"); });
        press ({ 196, 526, 80, 80 }, "Reverb: silences the springs, as the original's own footswitch", [this] { toggle ("sf_reverb"); });
        press ({ 436, 526, 80, 80 }, kFootTip, [this] { toggle ("power"); });
    }
};

class SuitcaseFace : public BoxFace
{
public:
    explicit SuitcaseFace (ReverbSuiteProcessor& p) : BoxFace (p, "case_panel_jpg", { 86, 0, 460, 700 })
    {
        knob ("ma_intensity", "case_knob_intensity_jpg", 290, 318, 96, "Reverb Intensity: how loud the springs are");
        knob ("ma_normal", "case_knob_normal_jpg", 436, 318, 96, "Norm Volume: the straight sound, through the valves");
        knob ("ma_dwell", "case_knob_dwell_jpg", 290, 448, 60, "Dwell: how hard the springs are driven. 10 is the original, which has no knob for it");
        lamp ("case_reverb_on_jpg", { 340, 574, 32, 32 }, [this] { return on ("ma_reverb"); }); lamp ("case_mike_jpg", { 86, 260, 136, 212 }, [this] { return on ("ma_mike"); });
        lamp ("case_led_on_jpg", { 410, 414, 52, 52 }, [this] { return on ("power"); });
        press ({ 376, 550, 80, 80 }, "Reverb: silences the springs, as the original's own footswitch", [this] { toggle ("ma_reverb"); });
        press ({ 134, 252, 72, 214 }, "Which jack you are plugged into: INSTR. or MIKE, which has more gain", [this] { toggle ("ma_mike"); });
        press ({ 176, 550, 80, 80 }, kFootTip, [this] { toggle ("power"); });
    }
};

class KickerFace : public BoxFace
{
public:
    explicit KickerFace (ReverbSuiteProcessor& p) : BoxFace (p, "spring_panel_jpg", { 86, 0, 620, 700 }), springs (p, false)
    {
        struct { const char *id, *tip; } k[] { { "ki_direct", "Direct: the straight sound" }, { "ki_reverb", "Reverb: how loud the springs are" }, { "ki_dwell", "Dwell: how hard the springs are driven" },
                                               { "tension", "Tension of the springs: slack ones are long and slow" }, { "kickamt", "Kick: how hard the pad below hits the springs" } };
        for (int i = 0; i < 5; ++i) knob (k[i].id, "spring_knob_jpg", 170.0f + 113.0f * (float) i, 338, 78, k[i].tip);
        lamp ("spring_1976_jpg", { 530, 530, 68, 126 }, [this] { return on ("ki_old"); }); lamp ("spring_kill_jpg", { 598, 530, 76, 126 }, [this] { return on ("ki_kill"); });
        lamp ("spring_led_on_jpg", { 162, 484, 48, 48 }, [this] { return on ("power"); });
        press ({ 532, 518, 60, 112 }, "1976: the circuit as the magazine printed it", [this] { toggle ("ki_old"); });
        press ({ 602, 518, 60, 112 }, "Kill: silences the springs", [this] { toggle ("ki_kill"); });
        press ({ 314, 490, 164, 164 }, "Kick the springs", [this] { proc.kickNow(); });
        press ({ 146, 546, 80, 80 }, kFootTip, [this] { toggle ("power"); });
        springs.setBounds (Rectangle<int> (128, 52, 536, 190) - part.getPosition()); addAndMakeVisible (springs);
    }
    void tick() override { BoxFace::tick(); springs.tick(); }
private:
    SpringWindow springs;
};

class FaroFace : public BoxFace
{
public:
    explicit FaroFace (ReverbSuiteProcessor& p) : BoxFace (p, "far_panel_jpg", { 0, 0, 420, 700 })
    {
        struct { const char *id, *tip; } k[] { { "fa_volume", "Volume: at the way out, after everything else" }, { "fa_bass", "Bass" }, { "fa_treble", "Treble" }, { "fa_reverb", "Reverb: how much of the springs joins the straight sound" } };
        for (int i = 0; i < 4; ++i) knob (k[i].id, "far_knob_jpg", 84.0f + 84.0f * (float) i, 460, 70, k[i].tip);
        lamp ("far_locked_jpg", { 64, 252, 74, 96 }, [this] { return on ("fa_lock"); }); lamp ("far_on_jpg", { 142, 534, 36, 52 }, [this] { return on ("power"); }); lamp ("far_led_jpg", { 122, 618, 48, 48 }, [this] { return on ("power"); });
        press ({ 62, 240, 86, 118 }, "Locked: the lever that holds the springs still to carry the box. No reverb", [this] { toggle ("fa_lock"); });
        press ({ 140, 530, 40, 60 }, "Off: the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
    }
};

class NeptuneFace : public BoxFace
{
public:
    explicit NeptuneFace (ReverbSuiteProcessor& p) : BoxFace (p, "nep_panel_jpg", { 0, 0, 700, 700 })
    {
        knob ("ne_reverb", "nep_knob_jpg", 212, 298, 84, "Reverberation: 0 is only the straight sound, 10 only the springs. There is plenty from 1 on, as in the original");
        lamp ("nep_strong_jpg", { 0, 190, 136, 178 }, [this] { return on ("ne_strong"); }); lamp ("nep_power_on_jpg", { 572, 260, 96, 84 }, [this] { return on ("power"); });
        lamp ("nep_led_on_jpg", { 412, 250, 52, 52 }, [this] { return on ("power"); }); lamp ("nep_wet_on_jpg", { 334, 590, 32, 32 }, [this] { return on ("ne_foot"); });
        press ({ 290, 540, 120, 150 }, "Foot switch: silences the springs, as the original's own", [this] { toggle ("ne_foot"); });
        press ({ 50, 195, 90, 150 }, "Which jack you are plugged into: NORMAL, or STRONG for hot signals, which stays cleaner", [this] { toggle ("ne_strong"); });
        press ({ 572, 260, 96, 84 }, "Mains: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
    }
};

class BreakerFace : public BoxFace
{
public:
    explicit BreakerFace (ReverbSuiteProcessor& p) : BoxFace (p, "surf_panel_jpg", { 0, 0, 700, 700 })
    {
        knob ("fu_dwell", "surf_knob_dwell_jpg", 386, 98, 58, "Dwell: how hard the springs are driven");
        knob ("fu_mixer", "surf_knob_mixer_jpg", 482, 98, 58, "Mixer: from the straight sound to the springs. At 10 the straight sound is still there, duller: the original is like that. DRY OFF takes it away");
        knob ("fu_tone", "surf_knob_tone_jpg", 578, 98, 58, "Tone of the springs");
        lamp ("surf_led_on_jpg", { 72, 72, 52, 52 }, [this] { return on ("power"); }); lamp ("surf_reverb_on_jpg", { 388, 598, 32, 32 }, [this] { return on ("fu_reverb"); });
        press ({ 424, 574, 80, 80 }, "Reverb: silences the springs, as the original's own cut-off pedal", [this] { toggle ("fu_reverb"); });
        press ({ 196, 574, 80, 80 }, kFootTip, [this] { toggle ("power"); });
    }
};

class FanFace : public BoxFace
{
public:
    explicit FanFace (ReverbSuiteProcessor& p) : BoxFace (p, "fan_panel_jpg", { 0, 0, 1320, 540 }), film (reverbPicture ("fan_film_jpg"))
    {
        knob ("pi_time", "fan_knob_jpg", 615, 413, 124, "Time: how loud the springs are, which is what the original's knob does. The fan of light opens with it. DECAY makes them longer");
        lamp ("fan_on_jpg", { 138, 361, 104, 104 }, [this] { return on ("power"); }); lamp ("fan_mode_jpg", { 783, 361, 104, 104 }, [this] { return on ("pi_mode"); });
        lamp ("fan_two_jpg", { 1028, 361, 104, 104 }, [this] { return on ("pi_two"); }); lamp ("fan_led_jpg", { 163, 144, 34, 34 }, [this] { return on ("power"); });
        press ({ 134, 330, 112, 130 }, "Power: off = the untouched input goes through (ADVANCED and OUTPUT stay on)", [this] { toggle ("power"); });
        press ({ 779, 330, 112, 130 }, "Mode: off silences the springs and puts out the fan", [this] { toggle ("pi_mode"); });
        press ({ 1024, 330, 112, 130 }, "Springs: ONE tank for both sides, as the original, or TWO, one for each", [this] { toggle ("pi_two"); });
        shown = frame();
    }
    void tick() override { BoxFace::tick(); if (const int f = frame(); f != shown) { shown = f; repaint (window); } }
    void paint (Graphics& g) override
    {
        BoxFace::paint (g); const int h = film.getHeight() / (kOut + 1); g.drawImage (film.getClippedImage ({ 0, shown * h, film.getWidth(), h }), window.toFloat());
    }
private:
    static constexpr int kOut = 33;                      // 33 openings of the fan, and the window with its lamps out
    int frame() const { return on ("power") && on ("pi_mode") ? roundToInt (value ("pi_time") * 0.1f * (float) (kOut - 1)) : kOut; }
    const Image film; const Rectangle<int> window { 411, 103, 408, 116 }; int shown = 0;
};
}

std::unique_ptr<ReverbFace> makeReverbFace (int model, ReverbSuiteProcessor& p)
{
    switch (model)
    {
        case reverbs::surf:     return std::make_unique<SurfFace> (p);
        case reverbs::suitcase: return std::make_unique<SuitcaseFace> (p);
        case reverbs::kicker:   return std::make_unique<KickerFace> (p);
        case reverbs::faro:     return std::make_unique<FaroFace> (p);
        case reverbs::neptune:  return std::make_unique<NeptuneFace> (p);
        case reverbs::breaker:  return std::make_unique<BreakerFace> (p);
        case reverbs::fan:      return std::make_unique<FanFace> (p);
        default:                return std::make_unique<RoomFace> (p);
    }
}
