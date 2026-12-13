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
    Capture* next = handoff.take();
    if (next == nullptr)
        return;
    if (std::abs (next->hostRate() - (double) sr) > 0.5)
    {
        handoff.retire (next); // built for another sample rate
        return;
    }
    old = current;
    fromDry = old == nullptr;
    current = next;
    fading = true;
    fadePos = 0;
}

float AmpSlot::toneTick (float x)
{
    return presence.tick (treble.tick (mid.tick (bass.tick (x))));
}

void AmpSlot::process (Chunk& chunk, const Values& v)
{
    if ((int) v[Model] != CaptureModel)
    {
        legacyAmp.process (chunk, v);
        return;
    }

    adopt();
    const int n = chunk.n;
    float* io = chunk.ch[0];
    if (current == nullptr)
    {
        std::copy (io, io + n, chunk.ch[1]); // no capture: the signal passes unchanged
        return;
    }

    float x[ChunkSize], wet[ChunkSize], before[ChunkSize];
    for (int i = 0; i < n; ++i)
        x[i] = io[i] * gain;
    current->process (x, wet, n);
    if (fading)
    {
        if (fromDry)
            std::copy (io, io + n, before);
        else
            old->process (x, before, n);
        for (int i = 0; i < n; ++i)
        {
            const float a = std::min (1.0f, (float) (fadePos + i) / (float) fadeLen);
            wet[i] = before[i] + (wet[i] - before[i]) * a;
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
        const float y = toneTick (wet[i]) * master;
        io[i] = y;
        chunk.ch[1][i] = y;
    }
}
} // namespace strata::amp
