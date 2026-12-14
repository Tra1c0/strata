#include "fx1/DiEnhancer.h"

#include <algorithm>

namespace strata::fx1
{
namespace
{
// Knob law of Pick, Compression, String refresh and Neural layer: linear up to 50 % (1 at 50 %),
// then steeper, so the upper half reaches four times the 50 % amount. Behind a high-gain amp
// the lower range alone was barely audible (docs/Phase-2-Bericht.md, "Reglerwirkung").
float knob (float percent)
{
    const float x = std::clamp (percent, 0.0f, 100.0f) / 50.0f;
    return x <= 1.0f ? x : 1.0f + 3.0f * (x - 1.0f);
}
} // namespace

float DiEnhancer::Chain::run (float x)
{
    if (! tight.isIdentity()) x = tight.tick (x);
    x = swap.tick (x);
    x = eq.tick (x);
    if (! body.isIdentity()) x = body.tick (x);
    x *= level;
    x = dynamics.tick (x);
    return refresh.tick (x);
}

void DiEnhancer::prepare (float sampleRate)
{
    sr = sampleRate;
    (void) factorySources(); // parse the shipped profiles here, never on the audio thread
    (void) factoryTargets();
    for (auto& channel : chains)
        for (auto& c : channel)
        {
            c = Chain {};
            c.tight.identity();
            c.body.identity();
            c.swap.prepare (sr);
            c.eq.prepare (sr);
            c.dynamics.prepare (sr);
            c.refresh.prepare (sr);
        }
    for (int i = 0; i < 2; ++i)
    {
        touch[i].prepare (sr);
        neural[i] = legacy::DILayer {};
        edge[i] = legacy::Biquad {};
        edge[i].low (10700, sr);
    }
    active = 0;
    source = target = -1;
    fadeLeft = 0;
    designed[0] = designed[1] = DesignKey {};
    fadeLength = std::max (1, (int) (crossfadeSeconds * sr));
}

void DiEnhancer::design (int slot, int src, int tgt, const Values& v)
{
    const auto& from = factorySources()[(size_t) src];
    const auto& to = factoryTargets()[(size_t) tgt];
    const float match = v[Match] * 0.01f;
    auto& first = chains[0][slot];
    auto& second = chains[1][slot];

    const DesignKey key { src, tgt, match };
    if (! (designed[slot] == key))
    {
        first.swap.design (from.pickup, to.pickup, match);
        first.eq.design (to.eq, match);
        second.swap.copyCoefficients (first.swap);
        second.eq.copyCoefficients (first.eq);
        designed[slot] = key;
    }
    for (auto* c : { &first, &second })
    {
        if (v[Tight] > 0) c->tight.highPass (25.0 + 1.25 * v[Tight], 0.65, sr);
        else c->tight.identity();
        if (v[Body] != 0) c->body.peak (240.0, 0.77, v[Body], sr);
        else c->body.identity();
        c->level = db ((to.pickup.levelDb - from.pickup.levelDb) * match);
        c->dynamics.set (to.comp * knob (v[Comp]), to.pick * knob (v[Pick]));
        c->refresh.set (knob (v[Refresh]) * 0.5f);
    }
}

void DiEnhancer::configure (const Values& v)
{
    const int src = std::clamp ((int) v[Source], 0, (int) factorySources().size() - 1);
    const int tgt = std::clamp ((int) v[Target], 0, (int) factoryTargets().size() - 1);
    if (source < 0)
    {
        source = src;
        target = tgt;
    }
    else if (src != source || tgt != target)
    {
        // New profile: continue from the running chain's state, then fade over to it.
        const int next = 1 - active;
        for (auto& channel : chains)
            channel[next] = channel[active];
        designed[next] = designed[active];
        active = next;
        fadeLeft = fadeLength;
        fadeSource = source;
        fadeTarget = target;
        source = src;
        target = tgt;
    }
    design (active, source, target, v);
    // the outgoing chain keeps its old profile, but follows the knobs
    if (fadeLeft > 0)
        design (1 - active, fadeSource, fadeTarget, v);
}

void DiEnhancer::process (Chunk& chunk, const Values& v)
{
    const float wet = v[Blend] * 0.01f * v[Enhance];
    const float detail = knob (v[Neural]) * 0.6f;
    for (int i = 0; i < chunk.n; ++i)
    {
        const float fade = fadeLeft > 0 ? 1.0f - (float) fadeLeft / (float) fadeLength : 1.0f;
        for (int c = 0; c < 2; ++c)
        {
            const float x = chunk.ch[c][i];
            const float d = neural[c].tick (x, sr / 48000.0f);
            const float in = x + edge[c].tick (d) * detail;
            float y = chains[c][active].run (in);
            if (fadeLeft > 0)
                y = mix (chains[c][1 - active].run (in), y, fade);
            y = touch[c].tick (x, y, v[Touch] * 0.01f);
            chunk.ch[c][i] = mix (x, y, wet);
        }
        if (fadeLeft > 0)
            --fadeLeft;
    }
}
} // namespace strata::fx1
