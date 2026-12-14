#pragma once

#include "legacy/LegacyDsp.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace strata::cab
{
// Original synthetic cabinet responses, not measurements of commercial boxes.
// Build once per host rate. The near reflection and resonant peaks represent
// cabinet geometry and cone breakup. Both slots can use the same immutable IR.
struct Gen2Cab
{
    static constexpr int Max = 2304;
    std::array<float, Max> ir {};
    int length = 0;

    void prepare (int voice, float rate)
    {
        legacy::Biquad hp, bass, cut, throat, bite, cone, notch, roll, air;
        const bool heavy = voice == 0, open = voice == 2;
        hp.high (open ? 78.f : 69.f, rate, .72f);
        bass.set (heavy ? 101.f : 122.f, 1.65f, heavy ? 3.2f : 2.f, rate);
        cut.set (heavy ? 309.f : 362.f, .84f, open ? -1.5f : -3.4f, rate);
        throat.set (open ? 690.f : 785.f, 2.2f, heavy ? -2.7f : 1.2f, rate);
        bite.set (heavy ? 1780.f : 1510.f, 1.6f, heavy ? 3.1f : 1.5f, rate);
        cone.set (open ? 3540.f : 3190.f, 2.7f, heavy ? 5.2f : 3.4f, rate);
        notch.set (heavy ? 4090.f : 3790.f, 4.f, -4.f, rate);
        roll.low (open ? 6700.f : heavy ? 5130.f : 4650.f, rate, .89f);
        air.low (open ? 7200.f : 6120.f, rate, .66f);
        length = std::min (Max, (int) std::lround (rate * .012f));
        const int reflection = (int) std::lround (rate * (open ? .00048f : .00073f));
        for (int i = 0; i < length; ++i)
        {
            float x = i == 0 ? 1.f : (i == reflection ? -.14f : 0.f);
            x = throat.tick (cut.tick (bass.tick (hp.tick (x))));
            x = air.tick (roll.tick (notch.tick (cone.tick (bite.tick (x)))));
            ir[(size_t) i] = x * std::min (1.f, (length - 1 - i) / (.002f * rate));
        }
    }
};

// A second, shaded acoustic path adds progressively more path-length
// difference towards the rim. It never advances the direct path.
struct ConeMic
{
    std::array<float, 32> line {};
    int pos = 0;
    float shade = 0, shelf = 0, travel = 0;

    void prepare (float rate)
    {
        *this = ConeMic {};
        shelf = 1.f - std::exp (-6.2831853f * 2650.f / rate);
        travel = rate * .034f / 343.f;
    }

    float tick (float x, float edge)
    {
        shade += shelf * (x - shade);
        line[(size_t) pos] = shade;
        const float d = travel * edge;
        const int n = (int) d;
        const float a = line[(size_t) ((pos - n) & 31)];
        const float b = line[(size_t) ((pos - n - 1) & 31)];
        pos = (pos + 1) & 31;
        return x + .56f * edge * ((a + (b - a) * (d - n)) - x);
    }
};
} // namespace strata::cab
