#include "fx2/JadeDrive.h"

#include <cmath>

namespace strata::fx2
{
namespace
{
constexpr float antiAliasQ[] = { .518f, .707f, 1.932f };
} // namespace

void JadeDrive::prepare (float sampleRate)
{
    sr = sampleRate;
    clipHP = dryHP = toneLP = presence = legacy::Biquad {};
    for (int j = 0; j < 3; ++j)
    {
        up[j] = down[j] = legacy::Biquad {};
        up[j].low (sr * .442f, sr * 4, antiAliasQ[j]);
        down[j].low (sr * .442f, sr * 4, antiAliasQ[j]);
    }
}

void JadeDrive::set (float drive, float tone, float levelDb)
{
    clipHP.high (720, sr, .6f);
    dryHP.high (160, sr, .6f);
    // Tone: 0 % = dark (900 Hz), 100 % = open (7 kHz) with a presence lift; a wide, audible range.
    const float t = std::clamp (tone, 0.0f, 100.0f) * 0.01f;
    toneLP.low (900.0f * std::pow (7000.0f / 900.0f, t), sr, .7f);
    presence.set (3200, .8f, -4.0f + 10.0f * t, sr);
    gain = std::pow (10.0f, (6.0f + 0.36f * std::clamp (drive, 0.0f, 100.0f)) / 20.0f); // +6 ... +42 dB
    level = std::pow (10.0f, levelDb / 20.0f);
    dryAmount = 0.5f;
}

float JadeDrive::tick (float x)
{
    const float mids = clipHP.tick (x) * gain;
    float clipped = 0;
    for (int j = 0; j < 4; ++j)
    {
        float u = (j == 0 ? 4.f : 0.f) * mids;
        for (auto& f : up)
            u = f.tick (u);
        // Diode-like soft clip, slightly asymmetric.
        u = u >= 0 ? std::tanh (u) : std::tanh (u * 1.12f) / 1.12f;
        for (auto& f : down)
            u = f.tick (u);
        clipped = u; // the last of the four sub-samples, as in the prototype's pedals
    }
    const float y = dryHP.tick (x) * dryAmount + clipped * 0.35f;
    return presence.tick (toneLP.tick (y)) * level;
}
} // namespace strata::fx2
