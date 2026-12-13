#pragma once

#include "core/Module.h"
#include "fx1/Dynamics.h"
#include "fx1/MatchEq.h"
#include "fx1/PickupSwap.h"
#include "fx1/StringRefresh.h"
#include "legacy/LegacyDsp.h"

namespace strata::fx1
{
// FX1: turns the DI of "your pickup" towards the "target pickup" profile.
// tight high-pass -> pickup swap -> match EQ -> body -> level -> dynamics -> string refresh,
// plus the prototype's learned treble detail ("Neural v0") at the input, then dry/wet mix.
class DiEnhancer final : public Module
{
public:
    static constexpr double crossfadeSeconds = 0.02;

    void prepare (float sampleRate) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

private:
    struct Chain
    {
        Biquad tight, body;
        PickupSwap swap;
        MatchEq eq;
        Dynamics dynamics;
        StringRefresh refresh;
        float level = 1.0f;
        float run (float x);
    };

    void design (Chain& c, int source, int target, const Values& v) const;

    float sr = 48000;
    Chain chains[2][2];               // [channel][A/B] – B only while cross-fading to a new profile
    int active = 0;
    int source = -1, target = -1;
    int fadeSource = 0, fadeTarget = 0;  // profile of the outgoing chain during a cross-fade
    int fadeLeft = 0, fadeLength = 1;
    legacy::DILayer neural[2];
    legacy::Biquad edge[2];
};
} // namespace strata::fx1
