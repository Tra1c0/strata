#pragma once

#include "fx1/Biquad.h"

namespace strata::fx1
{
// Old strings lose their treble faster than new ones. During the decay of a note this lifts the
// band above 2.5 kHz back towards the treble share the note had 40 ms after its attack (after the
// pick noise), at most +15 dB and only well above the noise floor. amount 0 ... 2; 0 leaves the signal untouched.
class StringRefresh
{
public:
    static constexpr float maxBoostDb = 15.0f;

    void prepare (double sampleRate);
    void set (float amount, float noiseFloorDb = -70.0f);
    float tick (float x);

private:
    double sr = 48000;
    Biquad split;
    float amount = 0, gateLevel = 0, maxGain = 1;
    float envCoeff = 0, peakRelease = 0, gainCoeff = 0;
    float full = 0, high = 0, peak = 0, startRatio = 0, gain = 1;
    int sinceOnset = 0, captureDelay = 0;
};
} // namespace strata::fx1
