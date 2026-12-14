#include "core/Engine.h"

#include "amp/AmpSlot.h"
#include "cab/CabSlot.h"
#include "eq/EqStage.h"
#include "fx2/Fx2Stage.h"
#include "fx3/PostStage.h"
#include "fx1/DiEnhancer.h"
#include "legacy/LegacyModules.h"

#include <xmmintrin.h>

namespace strata
{
namespace
{
int slotIndex (Section s)
{
    switch (s)
    {
        case Section::FX1: return 0;
        case Section::FX2: return 1;
        case Section::Amp: return 2;
        case Section::Cab: return 3;
        case Section::EQ: return 4;
        case Section::FX3: return 5;
        case Section::Global: break;
    }
    return 0;
}

void meter (std::atomic<float>& dst, float peak, float decay)
{
    dst.store (std::max (peak, dst.load (std::memory_order_relaxed) * decay), std::memory_order_relaxed);
}
} // namespace

Engine::Engine (IrExchange& impulses, Tuner& t)
    : irs (impulses), tuner (t)
{
    slots[0] = std::make_unique<fx1::DiEnhancer>();
    slots[1] = std::make_unique<fx2::Fx2Stage>();
    auto ampSlot = std::make_unique<amp::AmpSlot>();
    ampStage = ampSlot.get();
    slots[2] = std::move (ampSlot);
    auto cabSlot = std::make_unique<cab::CabSlot> (irs);
    cabStage = cabSlot.get();
    slots[3] = std::move (cabSlot);
    slots[4] = std::make_unique<eq::EqStage>();
    slots[5] = std::make_unique<fx3::PostStage>();
}

Module& Engine::slot (Section section)
{
    return *slots[(size_t) slotIndex (section)];
}

void Engine::prepare (float sampleRate)
{
    sr = std::clamp (sampleRate, 32000.f, 192000.f);
    inputCheck.reset();
    ready = false;
    cabSnap = true;
    tick = 0;
    smooth = 1 - std::exp (-16 / (.006f * sr));
    for (auto& m : slots)
        m->prepare (sr);
    shifter.prepare (sr);
}

void Engine::advance (bool all)
{
    for (int i = 0; i < Count; i++)
    {
        const auto& d = defs[(size_t) i];
        if (! all && ready && ! d.steps)
            continue;
        if (d.steps || ! ready || std::abs (target[(size_t) i] - v[(size_t) i]) < (d.max - d.min) * .00001f)
            v[(size_t) i] = target[(size_t) i];
        else
            v[(size_t) i] = mix (v[(size_t) i], target[(size_t) i], smooth);
    }
    ready = true;
}

void Engine::process (const Values& requested, const float* inL, const float* inR, float* outL, float* outR, int n)
{
    if (n <= 0)
        return;
    const unsigned oldCsr = _mm_getcsr();
    _mm_setcsr (oldCsr | 0x8040); // flush denormals to zero

    // The guitar input: input 2 when selected and present, otherwise input 1.
    const bool second = inR != nullptr && inputSelect.load (std::memory_order_relaxed) == 1;
    const float* guitar = second ? inR : inL;
    inputCheck.process (guitar, n, sr);
    if (tuner.enabled.load (std::memory_order_relaxed))
    {
        if (std::abs (tuner.rate.load() * (float) tuner.div - sr) > 1)
            tuner.prepare (sr);
        for (int i = 0; i < n; i++)
            tuner.feed (sanitize (guitar[i]));
    }

    for (int i = 0; i < Count; ++i)
        target[(size_t) i] = defs[(size_t) i].limit (requested[(size_t) i]);
    for (auto& m : slots)
        m->begin (target);

    float peakIn = 0, peakOut = 0;
    bool update = ! ready || target != v;
    // Discrete changes take effect at the block start; continuous ones follow the 16-sample grid.
    bool pendingStepChange = false;
    if (update && tick)
        for (int p = 0; p < Count; p++)
            if (defs[(size_t) p].steps && v[(size_t) p] != target[(size_t) p])
            {
                pendingStepChange = true;
                break;
            }

    // Each stage runs over up to BlockSize samples at once. The control values of every 16-sample
    // chunk are worked out first, so every stage sees the same values as before at the same samples.
    Values snapshots[ChunkPlan::maxChunks];
    float raw[2][BlockSize], work[2][BlockSize], di[2][BlockSize], detector[BlockSize], key[BlockSize];
    for (int pos = 0; pos < n;)
    {
        const int block = std::min (n - pos, BlockSize);
        ChunkPlan plan;
        float chunkIn[ChunkPlan::maxChunks], chunkOut[ChunkPlan::maxChunks];
        for (int done = 0; done < block;)
        {
            const int k = plan.count++;
            bool reconfigure = false;
            if (pendingStepChange)
            {
                advance (false);
                pendingStepChange = false;
                reconfigure = true;
            }
            if (update && ! tick)
            {
                advance (true);
                update = target != v;
                reconfigure = true;
            }
            const int len = std::min (block - done, int (ChunkSize - tick));
            tick = (tick + (unsigned) len) & 15;
            snapshots[k] = v;
            plan.values[k] = &snapshots[k];
            plan.reconfigure[k] = reconfigure;
            plan.len[k] = len;
            if (reconfigure)
            {
                dbIn = db (v[Input]);
                dbOut = db (v[Output]);
            }
            chunkIn[k] = dbIn;
            chunkOut[k] = dbOut;
            done += len;
        }

        for (int k = 0, i = 0; k < plan.count; ++k)
        {
            shifter.setSemitones (semitones ((*plan.values[k])[Transpose]));
            for (int end = i + plan.len[k]; i < end; ++i)
            {
                // Bypass keeps the original stereo input; the chain gets the selected input on both sides.
                raw[0][i] = sanitize (inL[pos + i]);
                raw[1][i] = inR ? sanitize (inR[pos + i]) : raw[0][i];
                float a = raw[second ? 1 : 0][i], b = a;
                shifter.process (a, b);
                const float peak = std::max (std::abs (a), std::abs (b)) * chunkIn[k];
                peakIn = std::max (peakIn, peak);
                detector[i] = peak;
                work[0][i] = a * chunkIn[k];
                work[1][i] = b * chunkIn[k];
            }
        }

        slots[0]->processBlock (work[0], work[1], detector, plan);
        std::copy (work[0], work[0] + block, di[0]);
        std::copy (work[1], work[1] + block, di[1]);
        if (tapFunction) tapFunction (tapContext, Tap::Di, work[0], work[1], block);
        // Gate key per chunk: the guitar input or the enhanced DI after FX1.
        for (int k = 0, i = 0; k < plan.count; ++k)
        {
            const bool fromDi = (*plan.values[k])[GateKey] > 0.5f;
            for (int end = i + plan.len[k]; i < end; ++i)
                key[i] = fromDi ? std::max (std::abs (di[0][i]), std::abs (di[1][i])) : detector[i];
        }
        slots[1]->processBlock (work[0], work[1], key, plan);
        if (tapFunction) tapFunction (tapContext, Tap::Fx2, work[0], work[1], block);
        slots[2]->processBlock (work[0], work[1], detector, plan);
        if (tapFunction) tapFunction (tapContext, Tap::Amp, work[0], work[1], block);
        {
            // A capture that already contains a cabinet replaces the cab stage (decided per chunk). The cab
            // always runs, so its state is current, and its output fades in or out over 20 ms, together
            // with the amp switch or a change of what the capture contains.
            auto& cabStageRef = *slots[3];
            const float step = 1.0f / (amp::CrossfadeSeconds * sr);
            int offset = 0;
            for (int k = 0; k < plan.count; ++k)
            {
                const auto& vk = *plan.values[k];
                if (plan.reconfigure[k])
                    cabStageRef.configure (vk);
                const float skip = ampStage->cabIncluded (vk) && vk[CabWithCapture] < 0.5f ? 1.0f : 0.0f;
                if (cabSnap)
                {
                    cabSkip = skip;
                    cabSnap = false;
                }
                const int len = plan.len[k];
                float before[2][ChunkSize];
                for (int c = 0; c < 2; ++c)
                    std::copy (work[c] + offset, work[c] + offset + len, before[c]);
                Chunk chunk { { work[0] + offset, work[1] + offset }, detector + offset, len };
                cabStageRef.process (chunk, vk);
                for (int i = 0; i < len; ++i)
                {
                    if (cabSkip != skip)
                        cabSkip = skip > cabSkip ? std::min (skip, cabSkip + step) : std::max (skip, cabSkip - step);
                    if (cabSkip == 0.0f)
                        continue; // the cab alone, unchanged
                    for (int c = 0; c < 2; ++c)
                    {
                        float& y = work[c][offset + i];
                        y = cabSkip == 1.0f ? before[c][i] : y + (before[c][i] - y) * cabSkip;
                    }
                }
                offset += len;
            }
        }
        if (tapFunction) tapFunction (tapContext, Tap::Cab, work[0], work[1], block);
        slots[4]->processBlock (work[0], work[1], detector, plan);
        for (int k = 0, i = 0; k < plan.count; ++k)
        {
            const float solo = (*plan.values[k])[Solo];
            for (int end = i + plan.len[k]; i < end; ++i)
                for (int c = 0; c < 2; ++c)
                    work[c][i] = mix (work[c][i], di[c][i], solo);
        }
        slots[5]->processBlock (work[0], work[1], detector, plan);

        for (int k = 0, i = 0; k < plan.count; ++k)
        {
            const bool bypassed = (*plan.values[k])[Bypass] > 0;
            const float gainOut = chunkOut[k];
            auto master = [&] (float wet, float rawSample)
            {
                if (bypassed)
                    return rawSample;
                float z = sanitize (gainOut * wet);
                if (std::abs (z) > .85f)
                    z = std::copysign (.85f + .14f * std::tanh ((std::abs (z) - .85f) / .14f), z);
                return z;
            };
            for (int end = i + plan.len[k]; i < end; ++i)
            {
                const float x = master (work[0][i], raw[0][i]);
                const float y = master (work[1][i], raw[1][i]);
                peakOut = std::max ({ peakOut, std::abs (x), std::abs (y) });
                outL[pos + i] = outR ? x : (x + y) * .5f;
                if (outR)
                    outR[pos + i] = y;
            }
        }
        if (tapFunction) tapFunction (tapContext, Tap::Output, outL + pos, outR ? outR + pos : outL + pos, block);
        pos += block;
    }

    const float k = std::exp (-(float) n / (sr * .26f));
    meter (inPeak, peakIn, k);
    meter (outPeak, peakOut, k);
    _mm_setcsr (oldCsr);
}
} // namespace strata
