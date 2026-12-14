#pragma once

#include "core/Module.h"
#include "legacy/LegacyModules.h"

#include <vector>

namespace strata::fx3
{
// FX3: the doubler (Phase 3, off by default), then the prototype's chorus, delay and reverb.
// The doubler replaces the right side with a second take: the same signal, delayed by
// doubler_spread with slow, irregular movement and a slightly different tone, so the two sides
// sound like two performances panned apart.
class PostStage final : public Module
{
public:
    void prepare (float sampleRate) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

private:
    legacy::LegacyPost post;
    std::vector<float> line;
    int pos = 0;
    double phaseA = 0, phaseB = 0;
    float sr = 48000, spread = 0;
    legacy::Biquad tone, lowCut;
};
} // namespace strata::fx3
