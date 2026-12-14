#pragma once

#include "amp/Capture.h"
#include "amp/Response.h"
#include "amp/Gen2.h"
#include "core/Handoff.h"
#include "core/Module.h"
#include "fx1/Biquad.h"
#include "legacy/LegacyModules.h"

#include <array>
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

    // Audio thread: the capture now playing in capture mode contains a cabinet (false while the amp is off).
    bool cabIncluded (const Values& v) const;

    // Any thread: what the capture contains, overriding its file. 0 = as the file says, 1 = amp only, 2 = full rig.
    void setCabOverride (int mode) { cabOverride.store (mode, std::memory_order_relaxed); }

    // The capture now playing (audio thread), or nullptr.
    const Capture* playing() const { return current; }

private:
    void adopt();
    float toneTick (float x);
    // Writes the input to the dry delay line and returns it delayed by the playing capture's latency, so
    // switching the amp off neither moves the signal in time nor changes the latency the host was told.
    void delayDry (const float* l, const float* r, float* dl, float* dr, int n);
    int latency() const;

    fx1::Biquad resonance[2];
    Response response[2];
    Gen2 gen2;
    float genMix = 0;
    bool snapGen = true;
    legacy::LegacyAmp legacyAmp;
    Handoff<Capture> handoff;
    Capture* current = nullptr;
    Capture* old = nullptr;
    bool fading = false;
    std::atomic<unsigned> unloadRequests { 0 };
    std::atomic<int> cabOverride { 0 };
    unsigned unloadsSeen = 0;
    int fadePos = 0, fadeLen = 960;
    float sr = 48000, gain = 1, master = 1;
    // Weight of the amp (power switch) in capture mode, faded over fadeLen samples.
    float head = 1;
    bool snapHead = true; // after prepare(): take the switch position without a fade
    static constexpr int DelaySize = 8192; // power of two, longer than any capture latency
    std::array<std::array<float, DelaySize>, 2> dryLine {};
    int dryPos = 0;
    // When the latency changes (a capture arrives, leaves or is replaced), the dry tap moves from
    // oldLag to dryLag over fadeLen samples instead of jumping.
    int dryLag = 0, oldLag = 0, lagFade = 0;
    fx1::Biquad bass, mid, treble, presence;
};
} // namespace strata::amp
