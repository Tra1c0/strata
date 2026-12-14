#pragma once

#include "core/Params.h"

namespace strata
{
// Largest chunk the engine hands to a module: the prototype's 16-sample control grid.
inline constexpr int ChunkSize = 16;

// Longest stretch the engine hands to a stage at once (processBlock). Control values still follow
// the 16-sample grid inside it.
inline constexpr int BlockSize = 256;

// A short stretch of the signal, processed in place. Both channels are always present.
struct Chunk
{
    float* ch[2];
    const float* detector; // per-sample input peak after the input trim (gate key)
    int n;                 // 1 ... ChunkSize
};

// The control values for the chunks of one block: chunk k has len[k] samples, plays with values[k],
// and is preceded by configure (values[k]) when reconfigure[k] is set.
struct ChunkPlan
{
    static constexpr int maxChunks = BlockSize / ChunkSize + 1;
    int count = 0;
    int len[maxChunks] {};
    bool reconfigure[maxChunks] {};
    const Values* values[maxChunks] {};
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

    // A whole block (at most BlockSize samples) at once. The default runs the chunks one by one;
    // stages that compute faster in larger blocks (captures) override it.
    virtual void processBlock (float* left, float* right, const float* detector, const ChunkPlan& plan)
    {
        int offset = 0;
        for (int k = 0; k < plan.count; ++k)
        {
            if (plan.reconfigure[k])
                configure (*plan.values[k]);
            Chunk chunk { { left + offset, right + offset }, detector + offset, plan.len[k] };
            process (chunk, *plan.values[k]);
            offset += plan.len[k];
        }
    }
};
} // namespace strata
