#pragma once

#include "fx1/Biquad.h"
#include <algorithm>
#include <cmath>

namespace strata::fx1
{
// Pick dynamics keyed by the original, input-trimmed guitar. Keep one detector per
// channel outside the profile crossfade. No lookahead and no injected noise.
class TouchResponse
{
public:
    void prepare (double sr)
    {
        auto coeff = [sr] (double ms) { return (float) (1.0 - std::exp (-1000.0 / (ms * sr))); };
        rise = coeff (0.65);
        fall = coeff (38.0);
        shortTime = coeff (1.0);
        longTime = coeff (30.0);
        smooth = coeff (2.5);
        sense.reset();
        sense.bandPass (1800, 0.65, sr);
        colour.reset();
        colour.bandPass (2400, 0.8, sr);
        level = fast = slow = accent = 0;
    }

    float tick (float dry, float wet, float amount)
    {
        // A peak follower spans several cycles of the lowest string. Quieter
        // strokes drive the amp less. The lower bound keeps sustain audible.
        const float peak = std::abs (dry);
        level += (peak - level) * (peak > level ? rise : fall);
        const float energy = std::abs (sense.tick (dry));
        fast += (energy - fast) * shortTime;
        slow += (energy - slow) * longTime;
        const float onset = std::clamp ((fast - 1.4f * slow) / (fast + 0.0007f), 0.f, 1.f);
        accent += (onset - accent) * smooth;
        const float presence = colour.tick (wet);
        if (amount <= 0)
            return wet;

        // Bounded expansion around a calibrated input, plus a short upper-mid
        // accent that follows the stroke. Steady hiss alone must not open it.
        const float strength = level / (level + 0.065f);
        const float gain = 0.30f + 1.05f * strength;
        const float attack = accent * std::min (1.f, level * 70.f);
        const float shaped = gain * (wet + attack * (0.26f * wet + 2.4f * presence));
        return wet + amount * (shaped - wet);
    }

private:
    Biquad sense, colour;
    float level = 0, fast = 0, slow = 0, accent = 0;
    float rise = 0, fall = 0, shortTime = 0, longTime = 0, smooth = 0;
};
} // namespace strata::fx1
