#pragma once

// Native device faces. Only the passive surfaces are cached; shafts, lamps,
// switches and the microphone are driven directly by the editor attachments.
#include "ui/Theme.h"

namespace strata::hardware
{
using G = juce::Graphics;
using C = juce::Colour;
using Rect = juce::Rectangle<float>;
using P = juce::Point<float>;
using J = juce::Justification;

inline C hex (unsigned rgb) { return C (0xff000000u | rgb); }
inline void text (G& g, const juce::String& s, Rect r, float px, C colour, bool bold = true, J where = J::centred,
                  float tracking = 0)
{
    g.setFont (theme::font (px, bold).withExtraKerningFactor (tracking));
    g.setColour (colour);
    g.drawFittedText (s, r.toNearestInt(), where, 1, 0.75f);
}

inline void fill (G& g, Rect r, C colour, float round = 0)
{
    g.setColour (colour);
    if (round > 0) g.fillRoundedRectangle (r, round);
    else g.fillRect (r);
}

inline void fade (G& g, Rect r, C top, C bottom, float radius = 0)
{
    g.setGradientFill (juce::ColourGradient (top, r.getTopLeft(), bottom, r.getBottomLeft(), false));
    if (radius > 0) g.fillRoundedRectangle (r, radius);
    else g.fillRect (r);
}

inline void circle (G& g, float x, float y, float radius, C colour)
{
    g.setColour (colour);
    g.fillEllipse (x - radius, y - radius, 2 * radius, 2 * radius);
}

inline void chrome (G& g, float x, float y, float radius, bool reverse = false)
{
    const P d { radius * 0.56f, radius * 0.87f };
    const P c { x, y };
    juce::ColourGradient grad (hex (0x35373a), reverse ? c + d : c - d, hex (0x22252a), reverse ? c - d : c + d, false);
    grad.addColour (0.18, hex (0xeff1ed));
    grad.addColour (0.38, hex (0x909597));
    grad.addColour (0.54, hex (0x3e4246));
    grad.addColour (0.82, hex (0xd8dad6));
    g.setGradientFill (grad);
    g.fillEllipse (x - radius, y - radius, 2 * radius, 2 * radius);
}

inline void screw (G& g, float x, float y)
{
    circle (g, x, y + 0.7f, 4.8f, hex (0x0b0c0c));
    chrome (g, x, y, 4.0f);
    circle (g, x, y, 3.2f, hex (0x55585a));
    g.setColour (hex (0x0a0b0c));
    g.drawLine (x - 2.2f, y - 1.2f, x + 2.2f, y + 1.2f, 1.4f);
    g.drawLine (x + 1.2f, y - 2.2f, x - 1.2f, y + 2.2f, 1.4f);
}

inline void lamp (G& g, float x, float y, bool on, C colour)
{
    circle (g, x, y + 0.6f, 6, hex (0x080a0b));
    chrome (g, x, y, 5.3f);
    circle (g, x, y, 4.6f, hex (0x141519));
    circle (g, x, y, 3.6f, on ? colour : colour.darker (3.4f));
    if (on)
    {
        g.setGradientFill (juce::ColourGradient (colour.withAlpha (0.67f), x, y, colour.withAlpha (0.f), x + 15, y, true));
        g.fillEllipse (x - 15, y - 15, 30, 30);
    }
    circle (g, x - 0.7f, y - 1, on ? 1.8f : 1.2f, juce::Colours::white.withAlpha (on ? 0.92f : 0.24f));
}

inline void shadow (G& g, Rect r, float radius)
{
    for (int j = 14; j > 0; --j)
        fill (g, r.translated (1, 8).expanded ((float) j * 0.85f), juce::Colours::black.withAlpha (0.093f), radius + (float) j * .6f);
}

inline void grain (G& g, Rect r, float strength, float radius = 0, bool horizontal = false)
{
    juce::Graphics::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRoundedRectangle (r, radius);
    g.reduceClipRegion (clip);
    juce::Image tile (juce::Image::ARGB, 128, 128, true);
    juce::Random rng (14504);
    {
        juce::Image::BitmapData map (tile, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < 128; ++y)
        {
            const float row = horizontal ? rng.nextFloat() - 0.5f : 0;
            for (int x = 0; x < 128; ++x)
            {
                const auto f = rng.nextFloat() - 0.5f + row;
                map.setPixelColour (x, y, (f < 0 ? juce::Colours::black : juce::Colours::white).withAlpha (strength * std::abs (f)));
            }
        }
    }
    g.setTiledImageFill (tile, 0, 0, 1.0f);
    g.fillRect (r);
}

inline void mesh (G& g, Rect r, int step, float opacity)
{
    juce::Image tile (juce::Image::ARGB, step * 2, step * 2, true);
    {
        G t (tile);
        for (int i = 0; i < 2; ++i)
        {
            float x = ((float) i + 0.5f) * (float) step;
            circle (t, x, x + 0.45f, (float) step * 0.48f, hex (0x5c5a58));
            circle (t, x, x, (float) step * 0.48f, hex (0x030405));
        }
    }
    g.setTiledImageFill (tile, 0, 0, opacity);
    g.fillRect (r);
}

inline void floor (G& g, bool board)
{
    g.setGradientFill (juce::ColourGradient (hex (0x292a2c), 537, 53, hex (0x07080b), 560, 635, true));
    g.fillAll();
    if (board)
        for (int i = 0; i < 5; ++i)
        {
            const float top = 72.0f + (float) i * 87;
            fade (g, { 0, top, 1120, 14 }, hex (0x050607), hex (0x17191b));
            fill (g, { 0, top + 14, 1120, 1 }, hex (0x44464a));
        }
    grain (g, { 0, 0, 1120, 462 }, .104f);
}

inline void jack (G& g, float x, float y)
{
    circle (g, x, y + 2, 15, hex (0x09090a));
    chrome (g, x, y, 14);
    circle (g, x, y, 11, hex (0x15161a));
    chrome (g, x, y, 9.5f, true);
    circle (g, x, y, 7, hex (0x020304));
}

inline void plug (G& g, float x, float y, float direction)
{
    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::scale (direction, 1).translated (x, y));
    fade (g, { 0, -8, 24, 16 }, hex (0x888a8c), hex (0x08090a), 2);
    fade (g, { 6, -6, 19, 12 }, hex (0x404145), hex (0x090909), 3);
    for (int i = 8; i < 24; i += 3)
        fill (g, { (float) i, -5, 1, 10 }, hex (0x151517));
    fade (g, { 0, -10, 5, 20 }, hex (0xe2e1dd), hex (0x34363a), 1);
}

inline void speaker (G& g, float x, float y, float r)
{
    circle (g, x, y, r, hex (0x08090a));
    circle (g, x, y, r - 2, hex (0x414347));
    circle (g, x, y, r - 4, hex (0x101114));
    for (int i = 0; i < 3; ++i)
    {
        circle (g, x, y, r - 7 - (float) i * 3, hex (0x38383a));
        circle (g, x, y, r - 8 - (float) i * 3, hex (0x19191b));
    }
    g.setGradientFill (juce::ColourGradient (hex (0x0c0d0e), x, y, hex (0x535151), x, y + r * .8f, true));
    g.fillEllipse (x - r + 16, y - r + 16, r * 2 - 32, r * 2 - 32);
    circle (g, x, y, r * .34f, hex (0x08090a));
    g.setGradientFill (juce::ColourGradient (hex (0x48484a), x, y - 14, hex (0x0c0c0d), x, y + 14, false));
    g.fillEllipse (x - r * .31f, y - r * .31f, r * .62f, r * .62f);
}

inline void cabinet (G& g, int model)
{
    const bool compact = model == 2;
    Rect r { 392, compact ? 155.f : 51.f, 336, compact ? 196.f : 300.f };
    shadow (g, r, 13);
    fade (g, r, hex (0x5a5a58), hex (0x060708), 12);
    fade (g, r.reduced (2), hex (0x262524), hex (0x101113), 10);
    grain (g, r.reduced (2), .18f, 10);
    fill (g, r.reduced (16), model == 1 ? hex (0xd35e3b) : hex (0xb38c67), 3);
    fill (g, r.reduced (18), hex (0x161617), 2);
    for (float x : { 485.f, 635.f })
        for (float y : { 136.f, 266.f })
            if (! compact || y > 200) speaker (g, x, y, 63);
    grain (g, r.reduced (18), .092f);
    for (float x : { 402.f, 718.f })
        for (float y : { r.getY() + 10, 341.f })
            screw (g, x, y);
    fill (g, { 524, compact ? 175.f : 187.f, 72, 26 }, hex (0x101012), 2);
    text (g, model == 3 ? "IR" : "STRATA", { 525, compact ? 175.f : 187.f, 70, 26 }, 12, hex (0xedd3a1), true, J::centred, .13f);
}

} // namespace strata::hardware
