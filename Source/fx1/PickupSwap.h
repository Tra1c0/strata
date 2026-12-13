#pragma once

#include "fx1/Biquad.h"
#include "fx1/Profile.h"

namespace strata::fx1
{
// Replaces the electrical response of the source pickup by the target's:
// H(s) = target(s) / source(s), both second-order resonant lowpasses. Boost is limited to +12 dB.
class PickupSwap
{
public:
    static constexpr double maxBoostDb = 12.0;

    void prepare (double sampleRate);
    // amount 0 = neutral, 1 = full swap (interpolated geometrically between the two pickups).
    void design (const PickupModel& source, const PickupModel& target, float amount);
    void reset();
    float tick (float x) { return limit.tick (swap.tick (x)); }

    double magnitudeDb (double hz) const;
    // Takes another instance's coefficients, keeping this one's filter state.
    void copyCoefficients (const PickupSwap& other);
    bool stable() const { return swap.stable() && limit.stable(); }

private:
    double sr = 48000;
    Biquad swap, limit;
};
} // namespace strata::fx1
