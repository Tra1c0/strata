#include "fx3/PostStage.h"

#include <algorithm>
#include <cmath>

namespace strata::fx3
{
void PostStage::prepare (float sampleRate)
{
    sr = sampleRate;
    post.prepare (sampleRate);
    line.assign ((size_t) (0.05f * sr) + 4, 0.0f); // up to 30 ms spread plus movement
    pos = 0;
    phaseA = phaseB = 0;
    spread = 0;
    tone = lowCut = legacy::Biquad {};
    tone.set (2400, .9f, -1.5f, sr);  // the second take is a touch darker in the upper mids
    lowCut.high (90, sr);
}

void PostStage::configure (const Values& v)
{
    post.configure (v);
    const float want = v[DoublerSpread] * 0.001f * sr;
    spread = spread <= 0 ? want : spread + (want - spread) * 0.2f;
}

void PostStage::process (Chunk& chunk, const Values& v)
{
    const float amount = v[Doubler] * 0.01f * v[Post] * (1 - v[Solo]);
    if (amount > 0)
    {
        const int size = (int) line.size();
        const double stepA = 0.37 / sr, stepB = 0.113 / sr;
        for (int i = 0; i < chunk.n; ++i)
        {
            const float mid = 0.5f * (chunk.ch[0][i] + chunk.ch[1][i]);
            line[(size_t) pos] = mid;
            // Two slow sines that never line up: the timing drifts by up to ±0.9 ms like a second player.
            phaseA += stepA;
            phaseB += stepB;
            if (phaseA >= 1) phaseA -= 1;
            if (phaseB >= 1) phaseB -= 1;
            const float wobble = (float) (0.0006 * std::sin (6.283185307 * phaseA) + 0.0003 * std::sin (6.283185307 * phaseB)) * sr;
            const float d = std::clamp (spread + wobble, 1.0f, (float) size - 3);
            const int whole = (int) d;
            const float frac = d - (float) whole;
            const float a = line[(size_t) ((pos - whole + size) % size)];
            const float b = line[(size_t) ((pos - whole - 1 + size) % size)];
            const float take = tone.tick (lowCut.tick (a + (b - a) * frac));
            chunk.ch[1][i] += (take - chunk.ch[1][i]) * amount;
            pos = (pos + 1) % size;
        }
    }
    post.process (chunk, v);
}
} // namespace strata::fx3
