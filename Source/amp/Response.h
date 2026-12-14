#pragma once

#include <algorithm>
#include <array>
#include <cmath>

namespace strata::amp
{
// Per-channel control signals from the actual signal arriving at the amp.
// Damping acts on the input. Impact follows the wet path through its latency.
class Response
{
public:
    void prepare (float rate)
    {
        *this = Response {};
        auto pole = [rate] (float ms) { return 1.f - std::exp (-1000.f / (ms * rate)); };
        lowK = pole (1000.f / (6.2831853f * 185.f));
        edgeK = pole (1000.f / (6.2831853f * 1100.f));
        fastK = pole (1.3f);
        bodyK = pole (26.f);
        attackK = pole (0.7f);
        releaseK = pole (13.f);
        loadK = pole (12.f);
        decayK = pole (46.f);
    }

    struct Frame { float input, boost; };

    Frame tick (float x, float damping, float impact, int latency)
    {
        low += lowK * (x - low);
        edge += edgeK * (x - edge);
        const float pick = std::abs (x - edge);
        fast += fastK * (pick - fast);
        body += bodyK * (pick - body);

        // A short excess of pick energy over the recent body. The additive
        // floor prevents silence and low-level hiss driving the full boost.
        const float excess = std::clamp ((fast - 1.65f * body) / (fast + .0025f), 0.f, 1.f);
        attack += (excess > attack ? attackK : releaseK) * (excess - attack);

        // Accumulating low end drives a gentle shelf before saturation.
        // Onsets get a short reprieve so palm mutes keep their initial weight.
        const float bass = std::abs (low);
        load += (bass > load ? loadK : decayK) * (bass - load);
        const float amount = .0086f * damping * (load / (load + .012f)) * (1.f - .8f * attack);
        const float shaped = damping == 0 ? x : x - amount * low;

        // Only the envelope is delayed. No lookahead and no extra signal latency.
        history[pos] = attack;
        const float aligned = history[(pos - (size_t) std::clamp (latency, 0, Size - 1)) & (Size - 1)];
        pos = (pos + 1) & (Size - 1);
        return { shaped, 1.f + .012f * impact * aligned };
    }

private:
    static constexpr int Size = 8192;
    std::array<float, Size> history {};
    size_t pos = 0;
    float lowK = 0, edgeK = 0, fastK = 0, bodyK = 0;
    float attackK = 0, releaseK = 0, loadK = 0, decayK = 0;
    float low = 0, edge = 0, fast = 0, body = 0, attack = 0, load = 0;
};
} // namespace strata::amp
