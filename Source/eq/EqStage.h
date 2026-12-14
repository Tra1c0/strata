#pragma once

#include "core/Module.h"
#include "legacy/LegacyModules.h"

namespace strata::eq
{
// EQ: the prototype's eight octave bands, then the dynamic CHUG band: a bell cut at eq_chug_freq
// that only acts while the low band is loud (palm-muted chugs), by up to eq_chug dB.
class EqStage final : public Module
{
public:
    void prepare (float sampleRate) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

    // Current cut of the CHUG band in dB (>= 0), for tests and a meter.
    float chugCut() const { return cutDb; }

private:
    legacy::LegacyEq bands;
    legacy::Biquad detectHP, detectLP, bell[2];
    float sr = 48000, env = 0, cutDb = 0, attack = 0, release = 0, depth = 0, freq = 120;
};
} // namespace strata::eq
