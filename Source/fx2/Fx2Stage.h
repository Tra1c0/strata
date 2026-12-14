#pragma once

#include "core/Module.h"
#include "fx2/Compressor.h"
#include "fx2/JadeDrive.h"
#include "legacy/LegacyModules.h"

namespace strata::fx2
{
// Value of pedal_type for the Jade drive; 0 ... 2 are the prototype's pedals.
inline constexpr int JadeType = 3;

// FX2: compressor (Phase 3, off by default) → prototype gate and pedals → Jade drive.
// With the compressor off and a prototype pedal it renders exactly like the prototype.
class Fx2Stage final : public Module
{
public:
    void prepare (float sampleRate) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

private:
    legacy::LegacyPedals pedals;
    Compressor comp;
    JadeDrive jade[2];
    Values gateOnly {};
};
} // namespace strata::fx2
