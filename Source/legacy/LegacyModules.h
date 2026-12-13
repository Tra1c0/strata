#pragma once

// The 0.2 prototype's signal chain split into the six chain stages. Each stage keeps the
// prototype's arithmetic so the chain renders like reference/strata-0.2/dsp.h.

#include "core/IrExchange.h"
#include "core/Module.h"
#include "legacy/LegacyDsp.h"

namespace strata::legacy
{
// FX1: pickup profile filters, envelope-driven attack and compression, 12-unit neural detail layer.
class LegacyDI final : public Module
{
public:
    void prepare (float sampleRate) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

private:
    struct State
    {
        DILayer neural;
        Biquad lo, body, air, edge;
        float fast = 0, slow = 0;
    };
    float tick (State& s, float x, const Values& v) const;

    State state[2];
    float sr = 48000, fl = 0, sl = 0;
};

// FX2: hysteresis gate keyed from the input, plus one of three boost pedals (4x oversampled).
class LegacyPedals final : public Module
{
public:
    void prepare (float sampleRate) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

private:
    struct State
    {
        Biquad boostHP, hump, bright, up[3], down[3];
        float env = 0, gateGain = 0;
        int hold = 0;
    };
    float tick (State& s, float x, float detector, const Values& v) const;

    State state[2];
    float sr = 48000, envRel = 0, attack = 0, release = 0, threshold = 0, boostGain = 0, makeup = 0;
};

// Amp: one to three asymmetric tanh stages (4x oversampled), tone stack, sag.
class LegacyAmp final : public Module
{
public:
    void prepare (float sampleRate) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

private:
    struct State
    {
        Biquad pre, mid, interp[3], decim[3], couple[3], miller[3], stack[4], dc;
        float sag = 0;
    };
    float tick (State& s, float x, const Values& v) const;

    State state[2];
    float sr = 48000, sl = 0, g[3] {}, bias[3] {}, level = 0;
    int stages = 3;
};

// Cab: zero-latency FIR (three factory curves or the user impulse), filters, early reflections.
class LegacyCab final : public Module
{
public:
    explicit LegacyCab (IrExchange& impulses) : irs (impulses) {}

    void prepare (float sampleRate) override;
    void begin (const Values& target) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

private:
    struct State
    {
        Fir cab;
        Biquad hp, lp, focus;
        Buffer room;
    };

    IrExchange& irs;
    State state[2];
    float sr = 48000, cabGain = 1;
    bool hasCab = false;
    uint64_t token = ~uint64_t (0);
    int loaded = -1;
};

// EQ: eight octave bands.
class LegacyEq final : public Module
{
public:
    void prepare (float sampleRate) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

private:
    Biquad bands[2][8];
    float sr = 48000;
};

// FX3: stereo chorus, ping-pong delay, four-line feedback reverb.
class LegacyPost final : public Module
{
public:
    void prepare (float sampleRate) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

private:
    void tick (float& left, float& right, const Values& v);

    Buffer chorus[2], echo[2], lines[4];
    float damp[2] {}, damping[4] {}, decay[4] {};
    int lengths[4] {};
    float sr = 48000, phase = 0, delay = 0;
    bool primed = false;
};
} // namespace strata::legacy
