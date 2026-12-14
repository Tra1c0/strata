#pragma once

#include "amp/Capture.h"
#include "core/Handoff.h"
#include "core/Module.h"
#include "fx1/Biquad.h"
#include "legacy/LegacyModules.h"

#include <atomic>

namespace strata::amp
{
// amp_model value of the "Capture" entry; 0 ... 2 are the prototype amps.
inline constexpr int CaptureModel = 3;

// Length of the crossfade when a new capture arrives.
inline constexpr float CrossfadeSeconds = 0.020f;

// Amp stage: the prototype amps, or a NAM capture followed by a tone stack.
// Captures arrive through captures() from a loading thread; the slot plays the newest one whose
// sample rate matches and crossfades to it.
class AmpSlot final : public Module
{
public:
    AmpSlot() = default;
    ~AmpSlot() override;

    void prepare (float sampleRate) override;
    void configure (const Values& v) override;
    void process (Chunk& chunk, const Values& v) override;
    // A steadily playing capture runs over the whole block at once (much cheaper than 16-sample calls).
    void processBlock (float* left, float* right, const float* detector, const ChunkPlan& plan) override;

    Handoff<Capture>& captures() { return handoff; }

    // Any thread: fade the current capture out; capture mode then passes the signal unchanged.
    void unload() { unloadRequests.fetch_add (1, std::memory_order_release); }

    // Audio thread: the capture now playing in capture mode contains a cabinet.
    bool cabIncluded (const Values& v) const;

    // The capture now playing (audio thread), or nullptr.
    const Capture* playing() const { return current; }

private:
    void adopt();
    float toneTick (float x);

    legacy::LegacyAmp legacyAmp;
    Handoff<Capture> handoff;
    Capture* current = nullptr;
    Capture* old = nullptr;
    bool fading = false;
    std::atomic<unsigned> unloadRequests { 0 };
    unsigned unloadsSeen = 0;
    int fadePos = 0, fadeLen = 960;
    float sr = 48000, gain = 1, master = 1;
    fx1::Biquad bass, mid, treble, presence;
};
} // namespace strata::amp
