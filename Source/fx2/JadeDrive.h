#pragma once

#include "legacy/LegacyDsp.h"

namespace strata::fx2
{
// Mid-hump overdrive for tightening a high-gain amp: the clipped path sees only the mids
// (high-passed at 720 Hz), the clean path loses its lowest end, a tone filter sets the top.
// Soft clipping runs four times oversampled.
class JadeDrive
{
public:
    void prepare (float sampleRate);
    // drive 0 ... 100 %, tone 0 ... 100 %, level in dB.
    void set (float drive, float tone, float levelDb);
    float tick (float x);

private:
    legacy::Biquad clipHP, dryHP, toneLP, presence, up[3], down[3];
    float sr = 48000, gain = 1, level = 1, dryAmount = 0.5f;
};
} // namespace strata::fx2
