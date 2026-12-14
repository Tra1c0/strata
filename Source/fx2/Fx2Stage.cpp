#include "fx2/Fx2Stage.h"

namespace strata::fx2
{
void Fx2Stage::prepare (float sampleRate)
{
    pedals.prepare (sampleRate);
    comp.prepare (sampleRate);
    for (auto& j : jade)
        j.prepare (sampleRate);
}

void Fx2Stage::configure (const Values& v)
{
    pedals.configure (v);
    comp.set (v[CompThreshold], v[CompRatio], v[CompAttack], v[CompRelease], v[CompLevel]);
    for (auto& j : jade)
        j.set (v[Drive], v[Tone], v[Level]);
}

void Fx2Stage::process (Chunk& chunk, const Values& v)
{
    const bool on = v[Pedals] > 0.5f;
    if (on && v[CompOn] > 0.5f)
        for (int i = 0; i < chunk.n; ++i)
            comp.tick (chunk.ch[0][i], chunk.ch[1][i]);

    if ((int) v[PedalType] != JadeType)
    {
        pedals.process (chunk, v);
        return;
    }
    // Jade drive: the prototype stage only gates, then the new pedal runs.
    gateOnly = v;
    gateOnly[Boost] = 0;
    pedals.process (chunk, gateOnly);
    if (on && v[Boost] > 0.5f)
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < chunk.n; ++i)
                chunk.ch[c][i] = jade[c].tick (chunk.ch[c][i]);
}
} // namespace strata::fx2
