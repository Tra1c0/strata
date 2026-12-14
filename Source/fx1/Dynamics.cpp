#include "fx1/Dynamics.h"

#include <algorithm>
#include <cmath>

namespace strata::fx1
{
namespace
{
float coefficient (double seconds, double sr) { return (float) (1.0 - std::exp (-1.0 / (seconds * sr))); }
} // namespace

void Dynamics::prepare (double sampleRate)
{
    sr = sampleRate;
    envAttack = coefficient (0.003, sr);
    envRelease = coefficient (0.080, sr);
    lpCoeff = (float) (1.0 - std::exp (-2.0 * 3.14159265358979 * 1500.0 / sr));
    fastCoeff = coefficient (0.001, sr);
    slowCoeff = coefficient (0.040, sr);
    env = lp = fast = slow = 0;
}

void Dynamics::set (float c, float p)
{
    comp = std::clamp (c, 0.0f, 4.0f);
    pick = std::clamp (p, 0.0f, 4.0f);
    ratio = 1.0f + 5.0f * comp; // up to 21:1 at the top of the knob
    threshold = std::pow (10.0f, -28.0f / 20.0f);
    // partial make-up so the enhanced DI stays near the input level
    makeup = std::pow (10.0f, 28.0f * (1.0f - 1.0f / ratio) * 0.5f / 20.0f);
}

float Dynamics::tick (float x)
{
    float y = x;
    if (pick > 0)
    {
        lp += (x - lp) * lpCoeff;
        const float hf = x - lp;
        const float a = std::abs (hf);
        fast += (a - fast) * fastCoeff;
        slow += (a - slow) * slowCoeff;
        const float transient = std::clamp ((fast - slow) / (slow + 1.0e-4f), 0.0f, 4.0f);
        y = x + hf * (pick * 1.5f * transient / (1.0f + transient));
    }
    if (comp > 0)
    {
        const float a = std::abs (y);
        env += (a - env) * (a > env ? envAttack : envRelease);
        float gain = makeup;
        if (env > threshold)
            gain *= std::pow (env / threshold, 1.0f / ratio - 1.0f);
        y *= gain;
    }
    return y;
}
} // namespace strata::fx1
