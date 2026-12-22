#pragma once
// Arcs.h - the lightning in the window of T3SL4, drawn again at every tick of the window's timer. Each coil has its own:
// the interrupter throws streamers into the air, the plasma burns without a break up to the brass balls, the spark gap strikes them.
#include <juce_graphics/juce_graphics.h>

namespace arcs
{
using P = juce::Point<float>;

inline void split (juce::Path& p, P a, P b, float rough, int depth, juce::Random& r)
{
    if (depth == 0) { p.lineTo (b); return; }
    const auto d = b - a; const float len = juce::jmax (0.001f, d.getDistanceFromOrigin());
    const P mid = (a + b) * 0.5f + P (-d.y / len, d.x / len) * (rough * (r.nextFloat() - 0.5f));
    split (p, a, mid, rough * 0.56f, depth - 1, r); split (p, mid, b, rough * 0.56f, depth - 1, r);
}
inline juce::Path bolt (P a, P b, float rough, juce::Random& r, int forks = 0)
{
    juce::Path p; p.startNewSubPath (a); split (p, a, b, rough, 6, r);
    const float len = p.getLength();
    for (int k = 0; k < forks; ++k)
    {
        const P s = p.getPointAlongPath (len * (0.25f + 0.55f * r.nextFloat())), d = (b - a) * (0.20f + 0.25f * r.nextFloat());
        p.startNewSubPath (s); split (p, s, s + d.rotatedAboutOrigin (r.nextFloat() * 1.6f - 0.8f), rough * 0.4f, 4, r);
    }
    return p;
}
// from the glow to the core
inline void burn (juce::Graphics& g, const juce::Path& p, float w, float a, juce::Colour glow, juce::Colour core)
{
    const auto round = [] (float width) { return juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
    g.setColour (glow.withAlpha (0.10f * a)); g.strokePath (p, round (w * 9.0f));
    g.setColour (glow.withAlpha (0.20f * a)); g.strokePath (p, round (w * 4.6f));
    g.setColour (glow.withAlpha (0.55f * a)); g.strokePath (p, round (w * 2.2f));
    g.setColour (core.withAlpha (a));         g.strokePath (p, round (w));
}

// room, top (the middle of the toroid), rx / ry (its half axes) and the balls are in pixels; px: how many one unit of the stage takes
inline void draw (juce::Graphics& g, juce::Rectangle<float> room, P top, float rx, float ry, const P (&balls)[2], float px, int mode, float level, juce::Random& r)
{
    if (level < 0.03f) return;
    juce::Graphics::ScopedSaveState keep (g); g.reduceClipRegion (room.getSmallestIntegerContainer());
    const auto violet = juce::Colour (0xff8a5cff), pale = juce::Colour (0xfff3edff), blue = juce::Colour (0xff6f9dff);
    const float reach = room.getWidth() * 0.5f - rx;
    {   // the air around the toroid
        juce::ColourGradient halo ((mode == 2 ? blue : violet).withAlpha (0.34f * level), top, juce::Colours::transparentBlack, top.translated (room.getWidth() * 0.42f, 0), true);
        g.setGradientFill (halo); g.fillRect (room);
    }
    if (mode == 1)
    {   // it never goes out: a rope of plasma to each ball, bowed by its own heat, thicker with the signal
        for (int s = 0; s < 2; ++s)
        {
            const P from (top.x + (s == 0 ? -rx : rx) * 0.97f, top.y), to = balls[s], way = to - from; juce::Path p; p.startNewSubPath (from);
            const float bow = juce::jmin (from.y - room.getY() - 6.0f * px, (22.0f + 16.0f * r.nextFloat()) * px), a = r.nextFloat() * 6.28f, shake = (2.0f + 7.0f * level) * px;
            for (int i = 1; i <= 24; ++i)
            {
                const float t = (float) i / 24.0f, arch = std::sin (juce::MathConstants<float>::pi * t);
                p.lineTo (from + way * t + P (0.0f, -bow * arch) + P (std::sin (a + 9.0f * t), std::cos (2.0f * a + 13.0f * t)) * (shake * arch));
            }
            burn (g, p.createPathWithRoundedCorners (6.0f * px), (1.6f + 2.6f * level) * px, 0.65f + 0.35f * level, juce::Colour (0xffc06bff), pale);
        }
        for (int s = -1; s <= 1; s += 2)      // and hair on the edge of the toroid
            for (int k = 0; k < 2; ++k)
                burn (g, bolt ({ top.x + (float) s * rx * 0.98f, top.y }, { top.x + (float) s * (rx + (0.15f + 0.35f * r.nextFloat()) * reach * level), top.y + (r.nextFloat() - 0.6f) * 60.0f * px }, 14.0f * px, r), 0.8f * px, 0.55f * level, violet, pale);
        return;
    }
    if (mode == 2)
    {   // bangs: thick, one side or both, and nothing in between
        for (int s = 0; s < 2; ++s)
        {
            if (r.nextFloat() > 0.5f + 0.5f * level) continue;
            const P from (top.x + (s == 0 ? -rx : rx) * 0.97f, top.y + (r.nextFloat() - 0.4f) * ry);
            burn (g, bolt (from, balls[s], 46.0f * px, r, 2), 2.7f * px, 0.75f + 0.25f * level, blue, juce::Colours::white);
            if (r.nextBool()) burn (g, bolt (from, balls[s], 70.0f * px, r, 1), 1.1f * px, 0.7f, blue, pale);
            juce::ColourGradient hit (juce::Colours::white.withAlpha (0.8f), balls[s], juce::Colours::transparentWhite, balls[s].translated (26.0f * px, 0), true);
            g.setGradientFill (hit); g.fillEllipse (juce::Rectangle<float> (52.0f * px, 52.0f * px).withCentre (balls[s]));
        }
        return;
    }
    const int n = 3 + juce::roundToInt (5.0f * level);
    for (int k = 0; k < n; ++k)
    {
        const float side = k % 2 == 0 ? -1.0f : 1.0f, a = (r.nextFloat() - 0.5f) * 2.0f, far = reach * (0.35f + 0.70f * level) * (0.7f + 0.3f * r.nextFloat());
        const P from (top.x + side * rx * std::cos (a * 0.9f), top.y + ry * std::sin (a * 0.9f));
        const P end (from.x + side * far, from.y + a * 0.62f * far - 0.05f * far);
        burn (g, bolt (from, end, 0.34f * far, r, 2), (1.2f + 0.7f * r.nextFloat()) * px, 0.6f + 0.4f * level, violet, pale);
    }
}
}
