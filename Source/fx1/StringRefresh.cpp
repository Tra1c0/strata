#include "fx1/StringRefresh.h"

#include <algorithm>

namespace strata::fx1
{
void StringRefresh::prepare (double sampleRate)
{
    sr = sampleRate;
    split.highPass (2500.0, 0.707, sr);
    split.reset();
    envCoeff = (float) (1.0 - std::exp (-1.0 / (0.020 * sr)));
    peakRelease = (float) std::exp (-1.0 / (1.5 * sr));
    gainCoeff = (float) (1.0 - std::exp (-1.0 / (0.010 * sr)));
    maxGain = std::pow (10.0f, maxBoostDb / 20.0f);
    full = high = peak = startRatio = 0;
    gain = 1;
    sinceOnset = 0;
    captureDelay = (int) (0.040 * sr);
}

void StringRefresh::set (float a, float noiseFloorDb)
{
    amount = std::clamp (a, 0.0f, 2.0f); // 2 restores the lost treble fully (up to maxBoostDb)
    gateLevel = std::pow (10.0f, (noiseFloorDb + 10.0f) / 10.0f); // power, 10 dB above the floor
}

float StringRefresh::tick (float x)
{
    const float hf = split.tick (x);
    if (amount <= 0)
        return x;
    // Reference is the band below the split (fundamental and low partials), which old strings keep.
    const float low = x - hf;
    full += (low * low - full) * envCoeff;
    high += (hf * hf - high) * envCoeff;
    // A new note: the level climbs above the slowly falling peak. Its treble share is taken
    // 40 ms later, so the pick noise of the attack does not count as treble to restore.
    peak *= peakRelease;
    if (full > peak)
    {
        peak = full;
        sinceOnset = 0;
        startRatio = 0;
    }
    else if (++sinceOnset == captureDelay)
    {
        startRatio = high / (full + 1e-20f);
    }
    float target = 1.0f;
    if (full > gateLevel && startRatio > 0)
    {
        const float ratio = high / (full + 1e-20f);
        const float lost = startRatio / std::max (ratio, 1e-9f);   // power ratio lost since the attack
        target = std::clamp (std::pow (lost, 0.5f * amount), 1.0f, maxGain);
    }
    gain += (target - gain) * gainCoeff;
    return x + (gain - 1.0f) * hf;
}
} // namespace strata::fx1
