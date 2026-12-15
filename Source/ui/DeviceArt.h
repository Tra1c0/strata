#pragma once
#include "ui/Hardware.h"

// Stationary parts go in Page's per-scale surface cache. All noise uses
// fixed seeds. No pictures of controls or moving parts are composited.
namespace strata::hardware
{
inline void glow (G& g, float x, float y, float r, C colour)
{
    g.setGradientFill (juce::ColourGradient (colour, x, y, colour.withAlpha (0.f), x + r, y, true));
    g.fillEllipse (x - r, y - r, r * 2, r * 2);
}

inline void stroke (G& g, std::initializer_list<P> points, C ink, float width = 1.f, bool solid = false)
{
    juce::Path p;
    p.startNewSubPath (*points.begin());
    for (auto v = points.begin() + 1; v != points.end(); ++v) p.lineTo (*v);
    g.setColour (ink);
    if (solid) { p.closeSubPath(); g.fillPath (p); }
    else g.strokePath (p, juce::PathStrokeType (width, juce::PathStrokeType::curved));
}

inline void ring (G& g, float x, float y, float r, C colour, float w = 1)
{
    g.setColour (colour);
    g.drawEllipse (x - r, y - r, 2 * r, 2 * r, w);
}

inline void casting (G& g, Rect r, C base, float corner, int seed)
{
    const C black = hex (0x020304), white = hex (0xfff8ea);
    fade (g, r.translated (0, 7), base, black, corner);
    fade (g, r, base.interpolatedWith (white, .68f), black, corner);
    fade (g, r.reduced (1.8f), base.interpolatedWith (white, .26f), base.darker (.6f), corner - 1);
    const auto face = r.reduced (5);
    juce::ColourGradient grad (base.brighter (.35f), face.getTopLeft(), base.darker (1.25f), face.getBottomRight(), false);
    grad.addColour (.24, base.brighter (.08f));
    grad.addColour (.58, base.darker (.5f));
    grad.addColour (.87, base.darker (.39f));
    g.setGradientFill (grad);
    g.fillRoundedRectangle (face, corner - 3);
    G::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRoundedRectangle (r, corner);
    g.reduceClipRegion (clip);
    juce::Random rng (seed);
    for (int i = 0; i < 75; ++i)
    {
        const float x = r.getX() + r.getWidth() * rng.nextFloat(), y = r.getY() + r.getHeight() * rng.nextFloat();
        glow (g, x, y, 7 + 46 * rng.nextFloat(), (i % 3 == 0 ? white : black).withAlpha (.047f));
    }
    grain (g, r, .164f, corner);
    for (int j = 0; j < 390; ++j)
    {
        const bool horizontal = j % 3 == 0;
        const float depth = 1.f + 10.f * std::pow (rng.nextFloat(), 3.f);
        const float x = horizontal ? r.getX() + rng.nextFloat() * r.getWidth() : j % 2 ? r.getX() + depth : r.getRight() - depth;
        const float y = ! horizontal ? r.getY() + rng.nextFloat() * r.getHeight() : j % 2 ? r.getY() + depth : r.getBottom() - depth;
        const float d = rng.nextFloat() * 7;
        g.setColour ((j % 5 == 0 ? black : white).withAlpha (.04f + .38f * rng.nextFloat()));
        g.drawLine (x, y, x + (horizontal ? d : 1), y + (horizontal ? 1 : d), .25f + rng.nextFloat() * 1.25f);
    }
    for (int i = 0; i < 64; ++i)
    {
        const float x = r.getX() + r.getWidth() * rng.nextFloat(), y = r.getY() + r.getHeight() * rng.nextFloat();
        const float length = 2.f + rng.nextFloat() * 31;
        g.setColour (white.withAlpha (.045f + rng.nextFloat() * .18f));
        g.drawLine (x, y, x + length, y - length * (.3f + rng.nextFloat()), .48f);
    }
    g.setColour (white.withAlpha (.15f));
    g.drawRoundedRectangle (face.reduced (1), corner - 3, 1);
}

inline void bolt (G& g, float x, float y)
{
    circle (g, x, y + 1, 8, hex (0xb9b7ac).withAlpha (.34f));
    circle (g, x, y, 8, hex (0x09090a));
    screw (g, x, y);
    ring (g, x, y, 5.4f, hex (0x353639), 1.3f);
}

inline void meterFace (G& g, float x, float y, float scale)
{
    G::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::scale (scale).translated (x, y));
    Rect r { -98, -50, 196, 100 };
    shadow (g, r, 6);
    fade (g, r, hex (0x55514b), hex (0x0a0909), 7);
    fill (g, r.reduced (2), hex (0x191819), 6);
    const auto black = hex (0x30251e), red = hex (0x9b2c18);
    g.setGradientFill (juce::ColourGradient (hex (0xffedb2), 0, 22, hex (0x96603b), 0, -70, true));
    g.fillRoundedRectangle (r.reduced (11, 10), 4);
    grain (g, r.reduced (11, 10), .076f);
    for (float dx : { -92.f, 92.f }) for (float dy : { -43.f, 43.f }) screw (g, dx, dy);
    for (int j = 0; j <= 40; ++j)
    {
        const float a = ((float) j - 20) * .028f;
        const float l = j % 5 ? 5.f : 10.f;
        const P c { 0, 108 }, dir { std::sin (a), -std::cos (a) };
        g.setColour (j >= 32 ? red : black);
        g.drawLine (juce::Line<float> (c + dir * 119.f, c + dir * (119 + l)), j % 5 ? .95f : 1.6f);
        if (j % 5 == 0)
        {
            constexpr const char* labels[] = { "-40","30","24","18","12","9","6","3","0" };
            auto at = c + dir * 136.f;
            text (g, labels[j / 5], { at.x - 10, at.y - 6, 20, 12 }, 9, j >= 32 ? red : black);
        }
    }
    text (g, "PEAK    dBFS", { -61, 4, 122, 18 }, 11, black, true, J::centred, .09f);
    fade (g, r.reduced (11, 10).withHeight (10), black.withAlpha (.56f), black.withAlpha (0.f));
    stroke (g, { {-85,-38}, {52,-38}, {-79,23}, {-85,23} }, hex (0xffffff).withAlpha (.103f), 1, true);
}

inline void needle (G& g, float x, float y, float scale, float db)
{
    G::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::scale (scale).translated (x, y));
    constexpr float steps[] = { -40, -30, -24, -18, -12, -9, -6, -3, 0 };
    float t = 0;
    for (int j = 0; j < 8; ++j)
        t += juce::jlimit (0.f, 1.f, (db - steps[j]) / (steps[j + 1] - steps[j]));
    const float a = (t - 4) * .14f;
    const P tip { 124 * std::sin (a), 108 - 124 * std::cos (a) };
    g.setColour (hex (0x2c1810).withAlpha (.4f)); g.drawLine (3, 41, tip.x + 3, tip.y + 2, 2.4f);
    g.setColour (hex (0x4d1308)); g.drawLine (0, 41, tip.x, tip.y, 1.8f);
    fill (g, { -21, 33, 42, 12 }, hex (0x181415), 6);
}

inline void wing (G& g, float x, int model)
{
    const Rect r {x,51,310,300};
    shadow (g,r,10);
    casting (g,r,hex (0x2d2e30),9,(int)x);
    fill (g,r.reduced (15),hex (0x787777),4);
    fill (g,r.reduced (17),hex (0x0d0e10),3);
    for (float dx : {86.f,224.f}) for (float h : {135.f,267.f})
    {
        if (model==2 && h<200) continue;
        speaker (g,x+dx,h,64);
    }
    const auto cloth = r.reduced (18);
    fill (g,cloth,hex (0x111113).withAlpha (.42f));
    for (float u=x+18;u<x+293;u+=6)
    {
        fill (g,{u,69,1.3f,264},hex (0x080809));
        fill (g,{u+1,69,1,264},hex (0x656462).withAlpha (.46f));
    }
    for (float v=69;v<334;v+=6)
    {
        fill (g,{x+18,v,274,1.3f},hex (0x060607));
        fill (g,{x+18,v+1,274,1},hex (0x767473).withAlpha (.48f));
    }
    grain (g,cloth,.093f);
    for (float dx : {11.f,299.f}) for (float h : {63.f,339.f}) screw (g,x+dx,h);
}
inline void sideMic (G& g, float x, float edge, float sign, bool enabled)
{
    G::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::scale (sign,1).translated (x,267));
    const auto ink = enabled ? hex (0xffb594) : hex (0x92908a);
    const float u = edge*.60f;
    glow (g,u,0,29,ink.withAlpha (.20f));
    ring (g,u,0,19,ink,.96f);
    for (float d : {-1.f,1.f})
    {
        stroke (g,{{u+11*d,0},{u+33*d,0}},ink,1.1f);
        stroke (g,{{u,11*d},{u,33*d}},ink,1.1f);
    }
    const float a=std::atan2 (82.f,80.f+u);
    g.addTransform (juce::AffineTransform::rotation (-a).translated (u,0));
    fade (g,{-150,-5,114,10},hex (0x494a49),hex (0x030304),4);
    fade (g,{-81,-8,64,16},hex (0x707073),hex (0x0b0b0d),4);
    fade (g,{-39,-10,33,20},hex (0xb7af9f),hex (0x262727),4);
    grain (g,{-39,-10,33,20},.45f,4);
    fill (g,{-41,-11,5,22},hex (0x141414));
}
} // namespace strata::hardware
