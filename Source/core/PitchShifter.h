#pragma once
// Transpose: a delay-line pitch shifter with aligned splices. Two read taps move through a 30 ms
// window at the speed that gives the wanted pitch and crossfade with sin² gains (their sum is
// always 1). When a tap starts over, its new position is chosen within 16 ms so that it lines up
// with the tap that is playing (highest correlation), which keeps the waveform continuous.
// Adds about 15 ... 45 ms of delay (25 ms on average) while active.
// At 0 semitones the input passes unchanged; changes fade over 20 ms.
#include <algorithm>
#include <cmath>
#include <vector>

namespace strata
{
class PitchShifter
{
public:
    // May allocate.
    void prepare (float sampleRate)
    {
        sr = sampleRate;
        window = 0.030f * sr;
        search = (int) (0.016f * sr);
        span = (int) (0.006f * sr);
        size = 1;
        while (size < (int) window + search + span + 16)
            size <<= 1;
        for (auto& b : buffer)
            b.assign ((size_t) size, 0.0f);
        mono.assign ((size_t) size, 0.0f);
        write = 0;
        phase = 0;
        offset[0] = offset[1] = 0;
        wet = 0;
        fadeStep = 1.0f / (0.020f * sr);
        setSemitones (0);
    }

    void setSemitones (float semitones)
    {
        active = std::abs (semitones) > 0.01f;
        if (active)
            step = (1.0f - std::pow (2.0f, semitones / 12.0f)) / window;
    }

    bool idle() const { return ! active && wet <= 0.0f; }

    void process (float& left, float& right)
    {
        buffer[0][(size_t) write] = left;
        buffer[1][(size_t) write] = right;
        mono[(size_t) write] = left + right;
        if (idle())
        {
            write = (write + 1) & (size - 1);
            return;
        }
        wet = active ? std::min (1.0f, wet + fadeStep) : std::max (0.0f, wet - fadeStep);

        // Tap 0 follows `phase`, tap 1 is half a window apart. A tap that wraps starts over aligned.
        const float before[2] = { phase, wrap (phase + 0.5f) };
        phase = wrap (phase + step);
        const float now[2] = { phase, wrap (phase + 0.5f) };
        for (int t = 0; t < 2; ++t)
            if (std::abs (now[t] - before[t]) > 0.5f)
                offset[t] = align (now[t] * window, now[1 - t] * window + offset[1 - t]);

        const float g0 = gain (now[0]), g1 = 1.0f - g0;
        for (int c = 0; c < 2; ++c)
        {
            float& x = c == 0 ? left : right;
            const float shifted = g0 * read (buffer[c], now[0] * window + offset[0])
                                + g1 * read (buffer[c], now[1] * window + offset[1]);
            x += (shifted - x) * wet;
        }
        write = (write + 1) & (size - 1);
    }

private:
    static float wrap (float p) { return p - std::floor (p); }

    static float gain (float p)
    {
        const float s = std::sin (3.14159265f * p);
        return s * s;
    }

    float sample (const std::vector<float>& b, int delay) const { return b[(size_t) ((write - delay) & (size - 1))]; }

    // The extra delay (0 ... search) for a tap restarting at `base` that best matches the tap at `other`.
    float align (float base, float other) const
    {
        const int start = (int) base, ref = (int) other;
        float best = -1.0e30f;
        int bestOffset = 0;
        for (int candidate = 0; candidate <= search; candidate += 2)
        {
            float sum = 0;
            for (int j = 0; j < span; j += 2)
                sum += sample (mono, start + candidate + j + 1) * sample (mono, ref + j + 1);
            if (sum > best)
            {
                best = sum;
                bestOffset = candidate;
            }
        }
        return (float) bestOffset + (base - (float) start);
    }

    float read (const std::vector<float>& b, float delay) const
    {
        const float pos = (float) write - delay - 1.0f;
        const float base = std::floor (pos);
        const float frac = pos - base;
        const int i0 = (int) base & (size - 1), i1 = (i0 + 1) & (size - 1);
        return b[(size_t) i0] + (b[(size_t) i1] - b[(size_t) i0]) * frac;
    }

    std::vector<float> buffer[2], mono;
    float sr = 48000, window = 1440, phase = 0, step = 0, wet = 0, fadeStep = 0;
    float offset[2] {};
    int size = 1, write = 0, search = 768, span = 288;
    bool active = false;
};
} // namespace strata
