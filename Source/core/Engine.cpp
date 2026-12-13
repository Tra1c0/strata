#include "core/Engine.h"

#include "amp/AmpSlot.h"
#include "cab/CabSlot.h"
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
    slots[1] = std::make_unique<legacy::LegacyPedals>();
    auto ampSlot = std::make_unique<amp::AmpSlot>();
    ampStage = ampSlot.get();
    slots[2] = std::move (ampSlot);
    auto cabSlot = std::make_unique<cab::CabSlot> (irs);
    cabStage = cabSlot.get();
    slots[3] = std::move (cabSlot);
    slots[4] = std::make_unique<legacy::LegacyEq>();
    slots[5] = std::make_unique<legacy::LegacyPost>();
}

Module& Engine::slot (Section section)
{
    return *slots[(size_t) slotIndex (section)];
}

void Engine::prepare (float sampleRate)
{
    sr = std::clamp (sampleRate, 32000.f, 192000.f);
    ready = false;
    tick = 0;
    smooth = 1 - std::exp (-16 / (.006f * sr));
    for (auto& m : slots)
        m->prepare (sr);
}

void Engine::configure (bool advance)
{
    for (int i = 0; i < Count; i++)
    {
        const auto& d = defs[(size_t) i];
        if (! advance && ready && ! d.steps)
            continue;
        if (d.steps || ! ready || std::abs (target[(size_t) i] - v[(size_t) i]) < (d.max - d.min) * .00001f)
            v[(size_t) i] = target[(size_t) i];
        else
            v[(size_t) i] = mix (v[(size_t) i], target[(size_t) i], smooth);
    }
    for (auto& m : slots)
        m->configure (v);
    dbIn = db (v[Input]);
    dbOut = db (v[Output]);
    ready = true;
}

void Engine::process (const Values& requested, const float* inL, const float* inR, float* outL, float* outR, int n)
{
    if (n <= 0)
        return;
    const unsigned oldCsr = _mm_getcsr();
    _mm_setcsr (oldCsr | 0x8040); // flush denormals to zero

    if (tuner.enabled.load (std::memory_order_relaxed))
    {
        if (std::abs (tuner.rate.load() * (float) tuner.div - sr) > 1)
            tuner.prepare (sr);
        for (int i = 0; i < n; i++)
            tuner.feed (sanitize (inL[i]));
    }

    for (int i = 0; i < Count; ++i)
        target[(size_t) i] = defs[(size_t) i].limit (requested[(size_t) i]);
    for (auto& m : slots)
        m->begin (target);

    float peakIn = 0, peakOut = 0;
    bool update = ! ready || target != v;
    // Discrete changes take effect at the block start; continuous ones follow the 16-sample grid.
    if (update && tick)
        for (int p = 0; p < Count; p++)
            if (defs[(size_t) p].steps && v[(size_t) p] != target[(size_t) p])
            {
                configure (false);
                break;
            }

    float raw[2][ChunkSize], work[2][ChunkSize], di[2][ChunkSize], detector[ChunkSize];
    for (int pos = 0; pos < n;)
    {
        if (update && ! tick)
        {
            configure (true);
            update = target != v;
        }
        const int len = std::min (n - pos, int (ChunkSize - tick));
        tick = (tick + (unsigned) len) & 15;

        for (int i = 0; i < len; ++i)
        {
            const float a = sanitize (inL[pos + i]);
            const float b = inR ? sanitize (inR[pos + i]) : a;
            raw[0][i] = a;
            raw[1][i] = b;
            const float peak = std::max (std::abs (a), std::abs (b)) * dbIn;
            peakIn = std::max (peakIn, peak);
            detector[i] = peak;
            work[0][i] = a * dbIn;
            work[1][i] = b * dbIn;
        }

        Chunk chunk { { work[0], work[1] }, detector, len };
        slots[0]->process (chunk, v);
        std::copy (work[0], work[0] + len, di[0]);
        std::copy (work[1], work[1] + len, di[1]);
        for (size_t s = 1; s < 5; ++s)
        {
            // A capture that already contains a cabinet replaces the cab stage.
            if (s == 3 && ampStage->cabIncluded (v) && v[CabWithCapture] < 0.5f)
                continue;
            slots[s]->process (chunk, v);
        }
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < len; ++i)
                work[c][i] = mix (work[c][i], di[c][i], v[Solo]);
        slots[5]->process (chunk, v);

        auto master = [&] (float wet, float rawSample)
        {
            if (v[Bypass])
                return rawSample;
            float z = sanitize (dbOut * wet);
            if (std::abs (z) > .85f)
                z = std::copysign (.85f + .14f * std::tanh ((std::abs (z) - .85f) / .14f), z);
            return z;
        };
        for (int i = 0; i < len; ++i)
        {
            const float x = master (work[0][i], raw[0][i]);
            const float y = master (work[1][i], raw[1][i]);
            peakOut = std::max ({ peakOut, std::abs (x), std::abs (y) });
            outL[pos + i] = outR ? x : (x + y) * .5f;
            if (outR)
                outR[pos + i] = y;
        }
        pos += len;
    }

    const float k = std::exp (-(float) n / (sr * .26f));
    meter (inPeak, peakIn, k);
    meter (outPeak, peakOut, k);
    _mm_setcsr (oldCsr);
}
} // namespace strata
