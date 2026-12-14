#include "fx2/Compressor.h"

#include <algorithm>
#include <cmath>

namespace strata::fx2
{
void Compressor::prepare (double sampleRate)
{
    sr = sampleRate;
    reductionDb = 0;
}

void Compressor::set (float thresholdDb, float ratio, float attackMs, float releaseMs, float levelDb)
{
    threshold = thresholdDb;
    slope = 1.0f - 1.0f / std::max (1.0f, ratio);
    attack = (float) (1.0 - std::exp (-1.0 / (std::max (0.05f, attackMs) * 0.001 * sr)));
    release = (float) (1.0 - std::exp (-1.0 / (std::max (5.0f, releaseMs) * 0.001 * sr)));
    makeup = std::pow (10.0f, levelDb / 20.0f);
}

void Compressor::tick (float& left, float& right)
{
    const float peak = std::max (std::abs (left), std::abs (right));
    const float levelDb = 20.0f * std::log10 (peak + 1.0e-9f);
    constexpr float knee = 6.0f;
    const float over = levelDb - threshold;
    float wanted = 0;
    if (over > knee * 0.5f)
        wanted = over * slope;
    else if (over > -knee * 0.5f)
        wanted = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
    reductionDb += (wanted - reductionDb) * (wanted > reductionDb ? attack : release);
    const float gain = std::pow (10.0f, -reductionDb / 20.0f) * makeup;
    left *= gain;
    right *= gain;
}
} // namespace strata::fx2
