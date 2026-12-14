#pragma once
#include "core/InputCheck.h"

#include "core/IrExchange.h"
#include "core/Module.h"
#include "core/Params.h"
#include "core/PitchShifter.h"
#include "core/Tuner.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <memory>

namespace strata::amp { class AmpSlot; }
namespace strata::cab { class CabSlot; }

namespace strata
{
// The Strata signal chain: input select → transpose → input trim → FX1 → FX2 → Amp → Cab → EQ → (DI solo) → FX3 → output.
// Runs on the audio thread after prepare(); never allocates there.
class Engine
{
public:
    Engine (IrExchange& impulses, Tuner& tuner);

    // Resets everything for a new sample rate (clamped to 32 ... 192 kHz). May allocate.
    void prepare (float sampleRate);

    // Processes n samples. inR / outR may be nullptr (mono). Input and output may share memory.
    void process (const Values& target, const float* inL, const float* inR, float* outL, float* outR, int n);

    // Any thread: which input carries the guitar (0 = input 1, 1 = input 2). The selected input feeds both
    // channels up to the cab; stereo starts at the cab stage. Bypass passes the original stereo input.
    void setInputChannel (int channel) { inputSelect.store (std::clamp (channel, 0, 1), std::memory_order_relaxed); }
    int inputChannel() const { return inputSelect.load (std::memory_order_relaxed); }

    InputCheck inputCheck;
    float inputPeak() const { return inPeak.load (std::memory_order_relaxed); }
    float outputPeak() const { return outPeak.load (std::memory_order_relaxed); }

    Module& slot (Section section);

    // The amp stage, for handing over captures.
    amp::AmpSlot& amp() { return *ampStage; }

    // The cab stage, for handing over impulses.
    cab::CabSlot& cab() { return *cabStage; }

    // Offline diagnostics (strata-render): measuring points after FX1 (the enhanced DI), FX2, the amp,
    // the cab stage and the output. The function gets each block once per point, both channels.
    // Set it before processing, never while a host is calling process().
    enum class Tap { Di, Fx2, Amp, Cab, Output };
    using TapFunction = void (*) (void* context, Tap point, const float* l, const float* r, int n);
    void setTap (TapFunction function, void* context) { tapFunction = function; tapContext = context; }

private:
    // Moves the smoothed values one grid step towards the target (only the stepped ones unless `all`).
    void advance (bool all);

    IrExchange& irs;
    PitchShifter shifter; // Transpose, before everything else
    Tuner& tuner;
    std::array<std::unique_ptr<Module>, 6> slots; // FX1, FX2, Amp, Cab, EQ, FX3
    amp::AmpSlot* ampStage = nullptr;
    cab::CabSlot* cabStage = nullptr;

    Values v {}, target {};
    float sr = 48000, smooth = 0, dbIn = 1, dbOut = 1;
    bool ready = false;
    unsigned tick = 0;
    std::atomic<float> inPeak { 0 }, outPeak { 0 };
    std::atomic<int> inputSelect { 0 };
    // How much of the cab stage is skipped because the capture already contains a cabinet (0 ... 1),
    // faded like the amp switch so the cab never cuts in or out. Set at once after prepare().
    float cabSkip = 0;
    bool cabSnap = true;
    TapFunction tapFunction = nullptr;
    void* tapContext = nullptr;
};
} // namespace strata
