#include "amp/AmpSlot.h"

#include <algorithm>
#include <cmath>

namespace strata::amp
{
AmpSlot::~AmpSlot()
{
    delete current;
    delete old;
}

void AmpSlot::prepare (float sampleRate)
{
    sr = sampleRate;
    fadeLen = std::max (1, (int) std::lround (CrossfadeSeconds * sr));
    legacyAmp.prepare (sampleRate);
    for (auto* b : { &bass, &mid, &treble, &presence })
        b->reset();
    // A crossfade cannot continue across a reset; the old capture is dropped at once.
    delete old;
    old = nullptr;
    fading = false;
    // A capture built for another rate would play at the wrong pitch; the processor posts a new one.
    if (current != nullptr && std::abs (current->hostRate() - (double) sr) > 0.5)
    {
        delete current;
        current = nullptr;
    }
}

void AmpSlot::configure (const Values& v)
{
    legacyAmp.configure (v);
    gain = db ((v[Gain] - 50.0f) * 0.4f);
    master = db (v[Master]);
    bass.lowShelf (150, 0.7071, v[Bass], sr);
    mid.peak (425, v[Mid] >= 0 ? 0.7 : 1.5, v[Mid], sr);
    treble.highShelf (1800, 0.7071, v[Treble], sr);
    presence.highShelf (4000, 0.7071, v[Presence], sr);
}

bool AmpSlot::cabIncluded (const Values& v) const
{
    return (int) v[Model] == CaptureModel && current != nullptr && current->info().cabIncluded;
}

void AmpSlot::adopt()
{
    if (fading)
        return;
    const unsigned unloads = unloadRequests.load (std::memory_order_acquire);
    if (unloads != unloadsSeen && handoff.canRetire())
    {
        unloadsSeen = unloads;
        if (current != nullptr && ! handoff.hasPending())
        {
            old = current;
            current = nullptr;
            fading = true;
            fadePos = 0;
            return;
        }
    }
    Capture* next = handoff.take();
    if (next == nullptr)
        return;
    if (std::abs (next->hostRate() - (double) sr) > 0.5)
    {
        handoff.retire (next); // built for another sample rate
        return;
    }
    old = current;
    current = next;
    fading = true;
    fadePos = 0;
}

float AmpSlot::toneTick (float x)
{
    return presence.tick (treble.tick (mid.tick (bass.tick (x))));
}

void AmpSlot::processBlock (float* left, float* right, const float* detector, const ChunkPlan& plan)
{
    adopt();
    bool steady = current != nullptr && ! fading;
    for (int k = 0; k < plan.count && steady; ++k)
        steady = (int) (*plan.values[k])[Model] == CaptureModel;
    if (! steady)
    {
        Module::processBlock (left, right, detector, plan);
        return;
    }
    // Pass 1: input gain per chunk (as configure() would set it), then the capture over the whole block.
    float x[BlockSize], wet[BlockSize];
    float g = gain;
    int total = 0;
    for (int k = 0; k < plan.count; ++k)
    {
        if (plan.reconfigure[k])
            g = db (((*plan.values[k])[Gain] - 50.0f) * 0.4f);
        for (int end = total + plan.len[k]; total < end; ++total)
            x[total] = left[total] * g;
    }
    current->process (x, wet, total);
    // Pass 2: tone stack and master per chunk, with that chunk's coefficients.
    for (int k = 0, i = 0; k < plan.count; ++k)
    {
        if (plan.reconfigure[k])
            configure (*plan.values[k]);
        for (int end = i + plan.len[k]; i < end; ++i)
        {
            left[i] = toneTick (wet[i]) * master;
            right[i] = left[i];
        }
    }
}

void AmpSlot::process (Chunk& chunk, const Values& v)
{
    adopt();
    if ((int) v[Model] != CaptureModel)
    {
        // Captures keep arriving while a prototype amp plays; no crossfade is audible here.
        if (fading)
        {
            fading = false;
            handoff.retire (old);
            old = nullptr;
        }
        legacyAmp.process (chunk, v);
        return;
    }

    const int n = chunk.n;
    float* io = chunk.ch[0];
    if (current == nullptr && ! fading)
    {
        std::copy (io, io + n, chunk.ch[1]); // no capture: the signal passes unchanged
        return;
    }

    // Weights of the dry signal and of the (crossfaded) capture output, per sample.
    float x[ChunkSize], wet[ChunkSize], before[ChunkSize], dry[ChunkSize], wetWeight[ChunkSize];
    for (int i = 0; i < n; ++i)
    {
        x[i] = io[i] * gain;
        wetWeight[i] = 1;
    }
    if (current != nullptr)
        current->process (x, wet, n);
    else
        std::fill (wet, wet + n, 0.0f);

    if (fading)
    {
        if (old != nullptr)
            old->process (x, before, n);
        else
            std::fill (before, before + n, 0.0f);
        for (int i = 0; i < n; ++i)
        {
            const float a = std::min (1.0f, (float) (fadePos + i + 1) / (float) fadeLen);
            if (old != nullptr && current != nullptr)
                wet[i] = before[i] + (wet[i] - before[i]) * a;  // capture to capture
            else if (current != nullptr)
                wetWeight[i] = a;                                // from dry
            else
            {
                wet[i] = before[i];                              // to dry
                wetWeight[i] = 1 - a;
            }
        }
        fadePos += n;
        if (fadePos >= fadeLen)
        {
            fading = false;
            handoff.retire (old);
            old = nullptr;
        }
    }
    for (int i = 0; i < n; ++i)
    {
        dry[i] = io[i];
        const float y = toneTick (wet[i]) * master;
        io[i] = dry[i] + (y - dry[i]) * wetWeight[i];
        chunk.ch[1][i] = io[i];
    }
}
} // namespace strata::amp
