#pragma once

#include "cab/Impulse.h"
#include "cab/Gen2Cab.h"
#include "core/Handoff.h"
#include "core/IrExchange.h"
#include "core/Module.h"
#include "legacy/LegacyDsp.h"

#include <array>
#include <atomic>

namespace strata::cab
{
// Value of cab_model / cab_b_model that plays a user impulse.
inline constexpr int UserImpulse = 3;

// Length of the crossfade when a new impulse arrives.
inline constexpr float CrossfadeSeconds = 0.020f;

// Cab stage: two impulse slots (A, B), each with level, balance, delay and phase, then the
// prototype's filters (low cut, high cut, mic edge, room). Factory curves play through the
// prototype's FIR, so slot A alone renders exactly like the prototype cab. User impulses up to
// one second play through a zero-latency FFT convolver handed over by impulses().
class CabSlot final : public Module
{
public:
    explicit CabSlot (IrExchange& legacyImpulse) : irs (legacyImpulse) {}
    ~CabSlot() override;

    void prepare (float sampleRate) override;
    void begin (const Values& target) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;

    // Long user impulses for slot 0 (A) or 1 (B), from a loading thread.
    Handoff<Convolver>& impulses (int slot) { return slots[(size_t) (slot & 1)].handoff; }

    // Any thread: fade slot's user impulse out. Slot A then falls back to the legacy impulse.
    void unload (int slot) { slots[(size_t) (slot & 1)].unloadRequests.fetch_add (1, std::memory_order_release); }

    // Audio thread: the user impulse slot plays now, or nullptr.
    const Convolver* playing (int slot) const { return slots[(size_t) (slot & 1)].current; }

private:
    struct Slot
    {
        legacy::Fir fir[2];
        ConeMic mic[2];
        bool modern = false;
        bool firLoaded = false;
        int loadedModel = -1;
        uint64_t token = ~uint64_t (0);

        Handoff<Convolver> handoff;
        Convolver* current = nullptr;
        Convolver* old = nullptr;
        bool fading = false;
        int fadePos = 0;
        std::atomic<unsigned> unloadRequests { 0 };
        unsigned unloadsSeen = 0;

        std::array<std::array<float, 512>, 2> delayLine {};
        int delayPos = 0;
        float gain[2] { 1, 1 };
        bool on = true;
    };

    void adopt (Slot& s);
    bool sounds (const Slot& s, int model) const;
    void render (Slot& s, int model, int channel, const float* in, float* out, int n);

    Gen2Cab bank[3];
    float micEdge = 0;
    IrExchange& irs;
    std::array<Slot, 2> slots;
    legacy::Biquad hp[2], lp[2], focus[2];
    legacy::Buffer room[2];
    float sr = 48000, cabGain = 1;
    int fadeLen = 960;
};
} // namespace strata::cab
