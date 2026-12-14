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
    gen2.prepare (sampleRate);
    for (auto& f : resonance) f.reset();
    snapGen = true;
    for (auto& channel : response)
        channel.prepare (sampleRate);
    for (auto* b : { &bass, &mid, &treble, &presence })
        b->reset();
    // A crossfade cannot continue across a reset; the old capture is dropped at once.
    delete old;
    old = nullptr;
    fading = false;
    for (auto& line : dryLine)
        line.fill (0.0f);
    dryPos = 0;
    snapHead = true;
    lagFade = fadeLen; // no tap fade pending; the tap is set below
    // A capture built for another rate would play at the wrong pitch; the processor posts a new one.
    if (current != nullptr && std::abs (current->hostRate() - (double) sr) > 0.5)
    {
        delete current;
        current = nullptr;
    }
    dryLag = oldLag = latency();
}

void AmpSlot::configure (const Values& v)
{
    legacyAmp.configure (v);
    for (auto& f : resonance)
        f.peak (96, 1.23, v[AmpResonance], sr);
    if ((int) v[Model] != CaptureModel)
        gen2.configure (v);
    gain = db ((v[Gain] - 50.0f) * 0.4f);
    master = db (v[Master]);
    bass.lowShelf (150, 0.7071, v[Bass], sr);
    mid.peak (425, v[Mid] >= 0 ? 0.7 : 1.5, v[Mid], sr);
    treble.highShelf (1800, 0.7071, v[Treble], sr);
    presence.highShelf (4000, 0.7071, v[Presence], sr);
}

bool AmpSlot::cabIncluded (const Values& v) const
{
    if ((int) v[Model] != CaptureModel || v[Head] < 0.5f || current == nullptr)
        return false;
    switch (cabOverride.load (std::memory_order_relaxed))
    {
        case 1: return false;
        case 2: return true;
        default: return current->info().cabIncluded;
    }
}

int AmpSlot::latency() const
{
    return current != nullptr ? std::clamp (current->latency(), 0, DelaySize - 1) : 0;
}

void AmpSlot::delayDry (const float* l, const float* r, float* dl, float* dr, int n)
{
    const int lag = latency();
    if (lag != dryLag)
    {
        oldLag = dryLag;
        dryLag = lag;
        lagFade = 0;
    }
    for (int i = 0; i < n; ++i)
    {
        dryLine[0][(size_t) dryPos] = l[i];
        dryLine[1][(size_t) dryPos] = r[i];
        const auto at = (size_t) ((dryPos - dryLag) & (DelaySize - 1));
        dl[i] = dryLine[0][at];
        dr[i] = dryLine[1][at];
        if (lagFade < fadeLen)
        {
            const auto from = (size_t) ((dryPos - oldLag) & (DelaySize - 1));
            const float a = (float) ++lagFade / (float) fadeLen;
            dl[i] = dryLine[0][from] + (dl[i] - dryLine[0][from]) * a;
            dr[i] = dryLine[1][from] + (dr[i] - dryLine[1][from]) * a;
        }
        dryPos = (dryPos + 1) & (DelaySize - 1);
    }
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
    // Whole-block path: a steadily playing capture with the amp switch settled on or off. The capture runs
    // in both cases, so its state is current when the amp is switched on again.
    const float settled = head;
    bool steady = current != nullptr && ! fading && ! snapHead && (settled == 0.0f || settled == 1.0f);
    for (int k = 0; k < plan.count && steady; ++k)
    {
        const auto& vk = *plan.values[k];
        steady = (int) vk[Model] == CaptureModel && (vk[Head] >= 0.5f ? 1.0f : 0.0f) == settled;
    }
    if (! steady)
    {
        Module::processBlock (left, right, detector, plan);
        return;
    }
    // Pass 1: input gain per chunk (as configure() would set it), then the capture over the whole block.
    float x[BlockSize], wet[BlockSize], dl[BlockSize], dr[BlockSize];
    float envelope[BlockSize];
    const int lag = latency();
    float g = gain;
    int total = 0;
    for (int k = 0; k < plan.count; ++k)
    {
        if (plan.reconfigure[k])
            g = db (((*plan.values[k])[Gain] - 50.0f) * 0.4f);
        for (int end = total + plan.len[k]; total < end; ++total)
        {
            const auto& v = *plan.values[k];
            const auto frame = response[0].tick (left[total], v[AmpDamping], v[AmpImpact], lag);
            x[total] = frame.input * g;
            envelope[total] = frame.boost;
        }
    }
    delayDry (left, right, dl, dr, total);
    current->process (x, wet, total);
    // Pass 2: tone stack and master per chunk, with that chunk's coefficients.
    for (int k = 0, i = 0; k < plan.count; ++k)
    {
        if (plan.reconfigure[k])
            configure (*plan.values[k]);
        for (int end = i + plan.len[k]; i < end; ++i)
        {
            const float y = resonance[0].tick (toneTick (wet[i])) * master * envelope[i];
            left[i] = settled > 0.0f ? y : dl[i];
            right[i] = settled > 0.0f ? y : dr[i];
        }
    }
}

void AmpSlot::process (Chunk& chunk, const Values& v)
{
    adopt();
    const int n = chunk.n;
    float* l = chunk.ch[0];
    float* r = chunk.ch[1];
    float dl[ChunkSize], dr[ChunkSize];
    delayDry (l, r, dl, dr, n);
    const float target = v[Head] >= 0.5f ? 1.0f : 0.0f;
    if (snapHead)
    {
        head = target;
        snapHead = false;
    }

    if ((int) v[Model] != CaptureModel)
    {
        // Captures keep arriving while a prototype amp plays; no crossfade is audible here.
        if (fading)
        {
            fading = false;
            handoff.retire (old);
            old = nullptr;
        }
        head = target; // the prototype amps follow the switch themselves
        if (target == 0)
        {
            // Keep the detectors warm during bypass without touching either dry channel.
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                    response[c].tick (chunk.ch[c][i], 0, 0, 0);
            return;
        }
        float boosts[2][ChunkSize];
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const auto frame = response[c].tick (chunk.ch[c][i], v[AmpDamping], v[AmpImpact], 0);
                chunk.ch[c][i] = frame.input;
                boosts[c][i] = frame.boost;
            }
        const float requested = v[AmpGen2];
        if (snapGen)
        {
            genMix = requested;
            snapGen = false;
        }
        // Render both engines only while changing generation. The original
        // signal path stays bit-identical when the new controls are off.
        float modern[2][ChunkSize] {};
        if (requested > 0 || genMix > 0)
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < n; ++i)
                    modern[c][i] = gen2.tick (c, chunk.ch[c][i]);
        if (requested < 1 || genMix < 1)
            legacyAmp.process (chunk, v);
        const float step = 1.f / (float) fadeLen;
        for (int i = 0; i < n; ++i)
        {
            genMix = requested > genMix ? std::min (requested, genMix + step) : std::max (requested, genMix - step);
            for (int c = 0; c < 2; ++c)
            {
                auto& y = chunk.ch[c][i];
                if (genMix == 1) y = modern[c][i];
                else
                {
                    y = resonance[c].tick (y);
                    if (genMix > 0) y += genMix * (modern[c][i] - y);
                }
                y *= boosts[c][i];
            }
        }
        return;
    }

    if (current == nullptr && ! fading)
    {
        head = target;
        return; // no capture: both channels pass unchanged
    }

    // Weights of the (crossfaded) capture output against the dry signal, per sample.
    float x[ChunkSize], wet[ChunkSize], before[ChunkSize], wetWeight[ChunkSize], envelope[ChunkSize];
    const int lag = latency();
    for (int i = 0; i < n; ++i)
    {
        const auto frame = response[0].tick (l[i], v[AmpDamping], v[AmpImpact], lag);
        x[i] = frame.input * gain;
        envelope[i] = frame.boost;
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
    // The amp switch fades between the capture (mono on both sides) and the dry stereo input.
    const float step = 1.0f / (float) fadeLen;
    for (int i = 0; i < n; ++i)
    {
        head = target > head ? std::min (target, head + step) : std::max (target, head - step);
        const float y = resonance[0].tick (toneTick (wet[i])) * master * envelope[i];
        const float w = wetWeight[i] * head;
        l[i] = dl[i] + (y - dl[i]) * w;
        r[i] = dr[i] + (y - dr[i]) * w;
    }
}
} // namespace strata::amp
