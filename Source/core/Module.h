#pragma once

#include "core/Params.h"

namespace strata
{
// Largest chunk the engine hands to a module: the prototype's 16-sample control grid.
inline constexpr int ChunkSize = 16;

// A short stretch of the signal, processed in place. Both channels are always present.
struct Chunk
{
    float* ch[2];
    const float* detector; // per-sample input peak after the input trim (gate key)
    int n;                 // 1 ... ChunkSize
};

// One stage of the chain (FX1, FX2, Amp, Cab, EQ, FX3).
// prepare() may allocate; begin(), configure() and process() run on the audio thread
// and must not allocate, lock or block.
class Module
{
public:
    virtual ~Module() = default;

    // New sample rate; resets all state.
    virtual void prepare (float sampleRate) = 0;

    // Start of a host block, with the unsmoothed target values.
    virtual void begin (const Values& target) { (void) target; }

    // Recompute coefficients from (smoothed) values. Called on the 16-sample grid.
    virtual void configure (const Values& v) = 0;

    virtual void process (Chunk& chunk, const Values& v) = 0;
};
} // namespace strata
