#include "cab/CabSlot.h"

#include "legacy/data/cabs.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace strata::cab
{
namespace
{
constexpr int MaxDelay = 511; // samples; 1 ms at 192 kHz is 192
} // namespace

CabSlot::~CabSlot()
{
    for (auto& s : slots)
    {
        delete s.current;
        delete s.old;
    }
}

void CabSlot::prepare (float sampleRate)
{
    sr = sampleRate;
    for (int i = 0; i < 3; ++i) bank[i].prepare (i, sr);
    for (auto& slot : slots)
        for (auto& mic : slot.mic) mic.prepare (sr);
    fadeLen = std::max (1, (int) std::lround (CrossfadeSeconds * sr));
    for (int c = 0; c < 2; ++c)
    {
        hp[c] = lp[c] = focus[c] = legacy::Biquad {};
        room[c].init (int (sr * .023f));
    }
    for (auto& s : slots)
    {
        for (auto& f : s.fir)
            f = legacy::Fir {};
        s.firLoaded = false;
        s.loadedModel = -1;
        s.token = ~uint64_t (0);
        for (auto& line : s.delayLine)
            line.fill (0);
        s.delayPos = 0;
        delete s.old;
        s.old = nullptr;
        s.fading = false;
        if (s.current != nullptr && std::abs (s.current->hostRate() - (double) sr) > 0.5)
        {
            delete s.current;
            s.current = nullptr;
        }
    }
}

void CabSlot::begin (const Values& target)
{
    const int models[2] = { (int) target[Cabinet], (int) target[CabBModel] };
    for (int k = 0; k < 2; ++k)
    {
        auto& s = slots[(size_t) k];
        adopt (s);
        const int idx = models[k];
        // Slot A plays the legacy impulse (prototype projects, 48 kHz, ≤ 2048 samples) when no long one is loaded.
        const bool legacyUser = idx == UserImpulse && k == 0;
        if (idx == UserImpulse && ! legacyUser)
        {
            s.firLoaded = false;
            s.loadedModel = idx;
            continue;
        }
        const uint64_t id = irs.published();
        const bool modern = idx != UserImpulse && target[CabGen2] >= .5f;
        if (s.loadedModel == idx && s.modern == modern && (! legacyUser || s.token == id))
            continue;
        s.modern = modern;
        if (modern)
        {
            const auto& ir = bank[idx];
            for (auto& f : s.fir) f.load (ir.ir.data(), ir.length, 1.f, false);
            s.loadedModel = idx;
            s.firLoaded = true;
            continue;
        }
        if (legacyUser && ! irs.claim (id))
            continue;
        const float* curves[] = { legacy::cabinets::GrindAmp, legacy::cabinets::FireAmp, legacy::cabinets::LeadAmp };
        const int sizes[] = { int (std::size (legacy::cabinets::GrindAmp)), int (std::size (legacy::cabinets::FireAmp)),
                              int (std::size (legacy::cabinets::LeadAmp)) };
        const float* curve = legacyUser ? irs.slot (id).data.data() : curves[idx];
        const int size = legacyUser ? (int) irs.slot (id).length : sizes[idx];
        s.firLoaded = size > 0;
        if (s.firLoaded)
            for (auto& f : s.fir)
                f.load (curve, size, sr / (legacyUser ? 48000 : 44100), ! legacyUser);
        if (legacyUser)
        {
            s.token = id;
            irs.release();
        }
        s.loadedModel = idx;
    }
}

void CabSlot::adopt (Slot& s)
{
    if (s.fading)
        return;
    const unsigned unloads = s.unloadRequests.load (std::memory_order_acquire);
    if (unloads != s.unloadsSeen && s.handoff.canRetire())
    {
        s.unloadsSeen = unloads;
        if (s.current != nullptr && ! s.handoff.hasPending())
        {
            s.old = s.current;
            s.current = nullptr;
            s.fading = true;
            s.fadePos = 0;
            return;
        }
    }
    Convolver* next = s.handoff.take();
    if (next == nullptr)
        return;
    if (std::abs (next->hostRate() - (double) sr) > 0.5)
    {
        s.handoff.retire (next); // built for another sample rate
        return;
    }
    s.old = s.current;
    s.current = next;
    s.fading = true;
    s.fadePos = 0;
}

void CabSlot::configure (const Values& v)
{
    for (int c = 0; c < 2; ++c)
    {
        hp[c].high (v[LowCut], sr);
        lp[c].low (v[HighCut], sr, .64f);
        focus[c].set (4120, 1, 3 - v[Focus] * .1f, sr);
    }
    micEdge = .01f * v[Focus];
    cabGain = db (v[CabLevel]);
    const Param on[2] = { CabAOn, CabBOn }, level[2] = { CabALevel, CabBLevel }, pan[2] = { CabAPan, CabBPan },
                phase[2] = { CabAPhase, CabBPhase };
    for (int k = 0; k < 2; ++k)
    {
        auto& s = slots[(size_t) k];
        const float g = db (v[level[k]]) * (v[phase[k]] > 0.5f ? -1.f : 1.f);
        const float p = v[pan[k]] * 0.01f; // balance: the centre leaves both sides at full level
        s.gain[0] = g * std::min (1.f, 1.f - p);
        s.gain[1] = g * std::min (1.f, 1.f + p);
        s.on = v[on[k]] > 0.5f;
    }
}

bool CabSlot::sounds (const Slot& s, int model) const
{
    if (! s.on)
        return false;
    if (model == UserImpulse)
        return s.current != nullptr || s.fading || s.firLoaded;
    return s.firLoaded;
}

void CabSlot::render (Slot& s, int model, int channel, const float* in, float* out, int n)
{
    float wet[ChunkSize], prev[ChunkSize];
    const bool user = model == UserImpulse;
    // The new source: a long user impulse, else the FIR (factory curve or legacy impulse), else silence.
    if (user && s.current != nullptr)
        s.current->process (channel, in, wet, n);
    else if (s.firLoaded)
        for (int i = 0; i < n; ++i)
        {
            const float x = s.fir[channel].tick (in[i]);
            wet[i] = s.modern && ! user ? s.mic[channel].tick (x, micEdge) : x;
        }
    else
        std::fill (wet, wet + n, 0.f);

    if (! s.fading)
    {
        std::copy (wet, wet + n, out);
        return;
    }
    // Crossfade from the replaced user impulse (or nothing) to the new source.
    if (s.old != nullptr)
        s.old->process (channel, in, prev, n);
    else
        std::fill (prev, prev + n, 0.f);
    for (int i = 0; i < n; ++i)
    {
        const float w = std::min (1.f, (float) (s.fadePos + i) / (float) fadeLen);
        out[i] = prev[i] + (wet[i] - prev[i]) * w;
    }
}

void CabSlot::process (Chunk& chunk, const Values& v)
{
    const int models[2] = { (int) v[Cabinet], (int) v[CabBModel] };
    const float delays[2] = { v[CabADelay] * 0.001f * sr, v[CabBDelay] * 0.001f * sr };
    const int n = chunk.n;
    bool any = false;
    for (int k = 0; k < 2; ++k)
        any = any || sounds (slots[(size_t) k], models[k]);

    float sum[2][ChunkSize] {};
    for (int k = 0; k < 2; ++k)
    {
        auto& s = slots[(size_t) k];
        const bool active = sounds (s, models[k]);
        for (int c = 0; c < 2; ++c)
        {
            float y[ChunkSize];
            if (active)
                render (s, models[k], c, chunk.ch[c], y, n);
            const float d = std::clamp (delays[k], 0.f, (float) MaxDelay - 1);
            auto& line = s.delayLine[(size_t) c];
            for (int i = 0; i < n; ++i)
            {
                const float x = active ? y[i] : 0.f;
                int pos = (s.delayPos + i) & MaxDelay;
                line[(size_t) pos] = x;
                float delayed = x;
                if (d > 0)
                {
                    const int whole = (int) d;
                    const float frac = d - (float) whole;
                    const float a = line[(size_t) ((pos - whole) & MaxDelay)];
                    const float b = line[(size_t) ((pos - whole - 1) & MaxDelay)];
                    delayed = a + (b - a) * frac;
                }
                sum[c][i] += delayed * s.gain[c];
            }
        }
        s.delayPos = (s.delayPos + n) & MaxDelay;
        if (s.fading)
        {
            s.fadePos += n;
            if (s.fadePos >= fadeLen)
            {
                s.fading = false;
                s.handoff.retire (s.old);
                s.old = nullptr;
            }
        }
    }

    for (int c = 0; c < 2; ++c)
    {
        const float side = c == 0 ? -1.f : 1.f;
        for (int i = 0; i < n; ++i)
        {
            const float amp = chunk.ch[c][i];
            float y = hp[c].tick (lp[c].tick (focus[c].tick (sum[c][i])));
            room[c].push (y);
            y += v[Room] * .004f * (room[c].tap (sr * (.012f + side * .0017f)) + .67f * room[c].tap (sr * .0203f));
            chunk.ch[c][i] = mix (amp, y * cabGain, v[Speaker] * v[CabMix] * .01f * (any ? 1 : 0));
        }
    }
}
} // namespace strata::cab
