#pragma once

#include "fx1/Biquad.h"
#include "fx1/Profile.h"

#include <array>
#include <vector>

namespace strata::fx1
{
// The profile's EQ bands (RBJ peak and shelves); amount scales every band gain.
class MatchEq
{
public:
    void prepare (double sampleRate);
    void design (const std::vector<Band>& bands, float amount);
    void reset();
    float tick (float x)
    {
        for (int i = 0; i < used; ++i)
            x = filters[(size_t) i].tick (x);
        return x;
    }
    double magnitudeDb (double hz) const;
    // Takes another instance's coefficients, keeping this one's filter state.
    void copyCoefficients (const MatchEq& other);

private:
    double sr = 48000;
    std::array<Biquad, maxBands> filters {};
    int used = 0;
};
} // namespace strata::fx1
