#include "legacy/LegacyModules.h"

#include "legacy/data/cabs.h"

#include <cmath>
#include <iterator>

namespace strata::legacy
{
namespace
{
// The prototype designs its oversampling filters with these three Q values.
constexpr float antiAliasQ[] = { .518f, .707f, 1.932f };
} // namespace

// ---------------------------------------------------------------------------------------- FX1
void LegacyDI::prepare (float sampleRate)
{
    sr = sampleRate;
    fl = 1 - std::exp (-1 / (.0013f * sr));
    sl = 1 - std::exp (-1 / (.036f * sr));
    for (auto& s : state)
    {
        s = State {};
        s.edge.low (10700, sr);
    }
}

void LegacyDI::configure (const Values& v)
{
    const int target = int (v[Pickup]);
    for (auto& s : state)
    {
        s.lo.high (25 + .82f * v[Tight], sr, .65f);
        s.body.set (target == 1 ? 340 : 235, .77f, v[Body] + (target == 1 ? 1.4f : -.6f), sr);
        s.air.set (v[Resonance], target == 0 ? 1.43f : .82f, target == 0 ? 4.3f : target == 1 ? 2.7f : 5.1f, sr);
    }
}

float LegacyDI::tick (State& s, float x, const Values& v) const
{
    float d = std::abs (x);
    s.fast += (d - s.fast) * fl;
    s.slow += (d - s.slow) * sl;
    float trans = std::clamp ((s.fast - s.slow) / (.012f + s.slow), 0.f, 1.f);
    float a = std::max (s.fast, s.slow * .85f);
    float compress = 1 / (1 + v[Comp] * .042f * std::max (0.f, a - .064f));
    float upGain = 1 + v[Comp] * .0065f;
    float detail = s.neural.tick (x, sr / 48000);
    float y = s.air.tick (s.body.tick (s.lo.tick (x + s.edge.tick (detail) * (.012f * v[Neural]))));
    y *= compress * upGain * (1 + v[Attack] * .011f * trans);
    if (v[Pickup] == 2)
        y = std::tanh (y * 2.7f) * .41f;
    return mix (x, y, v[Blend] * .01f * v[Enhance]);
}

void LegacyDI::process (Chunk& chunk, const Values& v)
{
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < chunk.n; ++i)
            chunk.ch[c][i] = tick (state[c], chunk.ch[c][i], v);
}

// ---------------------------------------------------------------------------------------- FX2
void LegacyPedals::prepare (float sampleRate)
{
    sr = sampleRate;
    envRel = std::exp (-1 / (.004f * sr));
    attack = 1 - std::exp (-1 / (.00034f * sr));
    for (auto& s : state)
    {
        s = State {};
        for (int j = 0; j < 3; j++)
        {
            s.up[j].low (sr * .442f, sr * 4, antiAliasQ[j]);
            s.down[j].low (sr * .442f, sr * 4, antiAliasQ[j]);
        }
    }
}

void LegacyPedals::configure (const Values& v)
{
    const int ped = int (v[PedalType]);
    threshold = db (v[Threshold]);
    release = 1 - std::exp (-1000 / (v[Release] * sr));
    for (auto& s : state)
    {
        s.boostHP.high (ped == 0 ? 175 : ped == 1 ? 110 : 67, sr, .63f);
        s.hump.set (ped == 1 ? 1130 : 740, .72f, ped == 0 ? 6 : ped == 1 ? 3 : 0, sr);
        s.bright.low (1800 + v[Tone] * 84, sr);
    }
    boostGain = db (v[Drive] * (ped == 2 ? .09f : .215f));
    makeup = db (v[Level]) / (1 + .24f * (boostGain - 1));
}

float LegacyPedals::tick (State& s, float x, float detector, const Values& v) const
{
    if (detector > s.env)
        s.env = detector;
    else
        s.env = detector + (s.env - detector) * envRel;
    if (s.env >= threshold)
        s.hold = int (sr * .012f);
    else if (s.hold > 0)
        --s.hold;
    if (s.hold > 0)
        s.gateGain += attack * (1 - s.gateGain);
    else if (s.env < threshold * .63f)
        s.gateGain -= release * s.gateGain;
    float gated = mix (x, x * s.gateGain, v[Pedals] * v[Gate]);
    if (! v[Pedals] || ! v[Boost])
        return gated;
    float od = s.hump.tick (s.boostHP.tick (gated));
    float amp = 0;
    // Drive uses a four-times oversampled nonlinear path.
    for (int j = 0; j < 4; j++)
    {
        float u = (j == 0 ? 4.f : 0.f) * od;
        for (auto& f : s.up)
            u = f.tick (u);
        if (v[Boost] && v[Pedals])
        {
            u *= boostGain;
            if (v[PedalType] == 0)
                u = std::tanh (u * 1.35f) * .741f;
            if (v[PedalType] == 1)
                u = std::clamp (u, -.41f, .41f);
            u *= makeup;
        }
        for (auto& f : s.down)
            u = f.tick (u);
        amp = u;
    }
    if (v[Pedals] && v[Boost])
        amp = s.bright.tick (amp);
    else
        amp = gated;
    return amp;
}

void LegacyPedals::process (Chunk& chunk, const Values& v)
{
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < chunk.n; ++i)
            chunk.ch[c][i] = tick (state[c], chunk.ch[c][i], chunk.detector[i], v);
}

// ---------------------------------------------------------------------------------------- Amp
void LegacyAmp::prepare (float sampleRate)
{
    sr = sampleRate;
    sl = 1 - std::exp (-1 / (.036f * sr));
    for (auto& s : state)
    {
        s = State {};
        for (int j = 0; j < 3; j++)
        {
            s.interp[j].low (sr * .442f, sr * 4, antiAliasQ[j]);
            s.decim[j].low (sr * .442f, sr * 4, antiAliasQ[j]);
        }
        s.dc.high (26, sr);
    }
}

void LegacyAmp::configure (const Values& v)
{
    const int m = int (v[Model]);
    const float gain = v[Gain] * .01f;
    stages = m == 2 ? 1 : m == 1 ? 2 : 3;
    g[0] = db ((m == 2 ? 3 : 11) + gain * (m == 2 ? 12 : 22));
    g[1] = db (7 + gain * (m == 1 ? 19 : 11));
    g[2] = db (3 + gain * 9);
    level = .34f * db (v[Master]) * (m == 2 ? 1.85f : 1);
    for (int j = 0; j < 3; j++)
        bias[j] = (j == 1 ? -.13f : .085f) * (m == 1 ? 1.6f : 1);
    for (auto& s : state)
    {
        s.pre.high ((m == 0 ? 90 : m == 1 ? 68 : 34) + gain * 30, sr);
        s.mid.set (m == 1 ? 840 : 1150, .84f, m == 2 ? 0 : 3 + gain * 2, sr);
        for (int j = 0; j < 3; j++)
        {
            s.couple[j].high (j == 0 ? 26 : m == 0 ? 121 : 73, sr * 4, .64f);
            s.miller[j].low (j == 0 ? 10900 : m == 1 ? 5250 : 6900, sr * 4, .65f);
        }
        s.stack[0].set (115, .78f, v[Bass] + (m == 0 ? 4.f : 2.f), sr);
        s.stack[1].set (672, .73f, v[Mid] - (m == 0 ? 3.5f : 1), sr);
        s.stack[2].set (3280, .83f, v[Treble] + (m == 0 ? 2.3f : 0), sr);
        s.stack[3].set (4700, 1.15f, v[Presence], sr);
    }
}

float LegacyAmp::tick (State& s, float x, const Values& v) const
{
    if (! v[Head])
        return x;
    float a = s.mid.tick (s.pre.tick (x)), y = 0;
    for (int j = 0; j < 4; j++)
    {
        float u = j == 0 ? 4 * a : 0;
        for (auto& f : s.interp)
            u = f.tick (u);
        for (int i = 0; i < stages; i++)
        {
            float st = s.couple[i].tick (u) * g[i];
            u = s.miller[i].tick (std::tanh (st + bias[i]) - std::tanh (bias[i]));
        }
        for (auto& f : s.decim)
            u = f.tick (u);
        y = u;
    }
    y = s.dc.tick (y);
    for (auto& filter : s.stack)
        y = filter.tick (y);
    s.sag += (std::abs (y) - s.sag) * sl;
    y = std::tanh (y * 1.19f / (1 + .22f * s.sag)) * level;
    return mix (x, y, v[Head]);
}

void LegacyAmp::process (Chunk& chunk, const Values& v)
{
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < chunk.n; ++i)
            chunk.ch[c][i] = tick (state[c], chunk.ch[c][i], v);
}

// ---------------------------------------------------------------------------------------- Cab
void LegacyCab::prepare (float sampleRate)
{
    sr = sampleRate;
    for (auto& s : state)
    {
        s.cab = Fir {};
        s.hp = s.lp = s.focus = Biquad {};
        s.room.init (int (sr * .023f));
    }
    token = ~uint64_t (0);
    loaded = -1;
    hasCab = false;
}

void LegacyCab::begin (const Values& target)
{
    const uint64_t id = irs.published();
    const int idx = int (target[Cabinet]);
    if (token == id && loaded == idx)
        return;
    if (! irs.claim (id))
        return;
    const auto& ir = irs.slot (id);
    const float* curves[] = { cabinets::GrindAmp, cabinets::FireAmp, cabinets::LeadAmp, ir.data.data() };
    const int sizes[] = { int (std::size (cabinets::GrindAmp)), int (std::size (cabinets::FireAmp)),
                          int (std::size (cabinets::LeadAmp)), int (ir.length) };
    hasCab = sizes[idx] > 0;
    if (hasCab)
        for (auto& s : state)
            s.cab.load (curves[idx], sizes[idx], sr / (idx == 3 ? 48000 : 44100), idx != 3);
    token = id;
    loaded = idx;
    irs.release();
}

void LegacyCab::configure (const Values& v)
{
    for (auto& s : state)
    {
        s.hp.high (v[LowCut], sr);
        s.lp.low (v[HighCut], sr, .64f);
        s.focus.set (4120, 1, 3 - v[Focus] * .1f, sr);
    }
    cabGain = db (v[CabLevel]);
}

void LegacyCab::process (Chunk& chunk, const Values& v)
{
    for (int c = 0; c < 2; ++c)
    {
        auto& s = state[c];
        const float side = c == 0 ? -1.f : 1.f;
        for (int i = 0; i < chunk.n; ++i)
        {
            const float amp = chunk.ch[c][i];
            float y = s.hp.tick (s.lp.tick (s.focus.tick (s.cab.tick (amp))));
            s.room.push (y);
            y += v[Room] * .004f * (s.room.tap (sr * (.012f + side * .0017f)) + .67f * s.room.tap (sr * .0203f));
            chunk.ch[c][i] = mix (amp, y * cabGain, v[Speaker] * v[CabMix] * .01f * (hasCab ? 1 : 0));
        }
    }
}

// ----------------------------------------------------------------------------------------- EQ
void LegacyEq::prepare (float sampleRate)
{
    sr = sampleRate;
    for (auto& channel : bands)
        for (auto& b : channel)
            b = Biquad {};
}

void LegacyEq::configure (const Values& v)
{
    constexpr float freq[] = { 80, 160, 320, 640, 1250, 2500, 5000, 10000 };
    for (auto& channel : bands)
        for (int i = 0; i < 8; i++)
            channel[i].set (freq[i], 1.22f, v[(size_t) (Band1 + i)], sr);
}

void LegacyEq::process (Chunk& chunk, const Values& v)
{
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < chunk.n; ++i)
        {
            const float y = chunk.ch[c][i];
            float eq = y;
            for (auto& band : bands[c])
                eq = band.tick (eq);
            chunk.ch[c][i] = mix (y, eq, v[Equalizer]);
        }
}

// ---------------------------------------------------------------------------------------- FX3
void LegacyPost::prepare (float sampleRate)
{
    sr = sampleRate;
    phase = 0;
    primed = false;
    for (int c = 0; c < 2; ++c)
    {
        chorus[c].init (int (sr * .038f));
        echo[c].init (int (sr));
        damp[c] = 0;
    }
    int j = 0;
    for (float t : { .0297f, .0371f, .0411f, .0437f })
    {
        lengths[j] = int (sr * t) | 1;
        lines[j].init (lengths[j]);
        damping[j++] = 0;
    }
}

void LegacyPost::configure (const Values& v)
{
    for (int i = 0; i < 4; i++)
        decay[i] = std::pow (.001f, (float) lengths[i] / (sr * v[Decay]));
    if (! primed)
        delay = v[TimeMs] * .001f * sr;
    primed = true;
}

void LegacyPost::tick (float& left, float& right, const Values& v)
{
    float x[2] = { left, right }, g = v[Post] * (1 - v[Solo]);
    phase += v[Rate] / sr;
    if (phase >= 1)
        --phase;
    delay += (v[TimeMs] * .001f * sr - delay) * .0004f;
    float wet[2] {};
    for (int i = 0; i < 2; i++)
    {
        chorus[i].push (x[i]);
        x[i] = mix (x[i], chorus[i].tap (sr * (.016f + .0035f * std::sin (2 * pi * phase + 2 * i))), v[Chorus] * .005f);
        wet[i] = echo[i].tap (delay);
        damp[i] += .46f * (wet[i] - damp[i]);
    }
    for (int i = 0; i < 2; i++)
    {
        echo[i].push ((i ? .3f : 1.f) * x[i] + v[Feedback] * .01f * damp[1 - i]);
        x[i] += v[Delay] * .008f * wet[i];
    }
    float total = 0;
    for (int i = 0; i < 4; i++)
    {
        damping[i] += .45f * (lines[i].tap (float (lengths[i])) - damping[i]);
        total += damping[i];
    }
    for (int i = 0; i < 4; i++)
        lines[i].push (.38f * x[i % 2] + decay[i] * (damping[i] - total * .5f));
    left = mix (left, x[0] + v[Reverb] * .008f * (damping[0] + damping[3]), g);
    right = mix (right, x[1] + v[Reverb] * .008f * (damping[1] - damping[2]), g);
}

void LegacyPost::process (Chunk& chunk, const Values& v)
{
    for (int i = 0; i < chunk.n; ++i)
        tick (chunk.ch[0][i], chunk.ch[1][i], v);
}
} // namespace strata::legacy
