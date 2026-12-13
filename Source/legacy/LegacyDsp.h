#pragma once

// Building blocks of the 0.2 prototype (reference/strata-0.2/dsp.h), unchanged apart from
// formatting, so the legacy modules render like the prototype.

#include "core/Params.h"
#include "legacy/data/weights.h"

#include <array>
#include <vector>
#include <xmmintrin.h>

namespace strata::legacy
{
inline constexpr float pi = 3.14159265359f;

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;

    // kind 0 = peaking EQ with `gain` dB, 1 = high-pass, -1 = low-pass
    void set (float freq, float q, float gain, float sr, int kind = 0)
    {
        float w = 2 * pi * std::min (freq / sr, .46f), c = std::cos (w), s = std::sin (w) / (2 * q), A = db (gain * .5f);
        float k = 1 / (1 + s / A);
        a1 = -2 * c * k;
        a2 = (1 - s / A) * k;
        if (kind == 0)
        {
            b0 = (1 + s * A) * k;
            b1 = a1;
            b2 = (1 - s * A) * k;
        }
        else
        {
            b0 = b2 = (1 + (float) kind * c) * .5f * k;
            b1 = -2 * (float) kind * b0;
        }
    }
    void high (float hz, float sr, float q = .707f) { set (hz, q, 0, sr, 1); }
    void low (float hz, float sr, float q = .707f) { set (hz, q, 0, sr, -1); }
    float tick (float x)
    {
        float y = x * b0 + z1;
        z1 = x * b1 - y * a1 + z2;
        z2 = x * b2 - y * a2;
        return y;
    }
};

struct Buffer
{
    std::vector<float> a;
    int pos = 0;
    void init (int n)
    {
        a.assign ((size_t) n + 3, 0);
        pos = 0;
    }
    void push (float x)
    {
        a[(size_t) pos] = x;
        if (++pos == (int) a.size())
            pos = 0;
    }
    float tap (float age) const
    {
        int n = int (age), i = pos - n;
        if (i < 0)
            i += int (a.size());
        return mix (a[(size_t) i], a[(size_t) (i ? i - 1 : int (a.size()) - 1)], age - (float) n);
    }
};

struct Fir
{
    // Mirrored input history allows a contiguous, zero-block-latency dot product.
    std::array<float, 8192> kernel {};
    std::array<float, 16384> ring {};
    int len = 1, pos = 0;

    void load (const float* ir, int n, float ratio, bool factory)
    {
        len = std::clamp (int ((float) n * ratio + .5f), 1, 8192);
        float peak = 0;
        for (int i = 0; i < len; i++)
        {
            float t = (float) i / ratio;
            int j = int (t);
            kernel[(size_t) i] = mix (ir[std::min (j, n - 1)], j + 1 < n ? ir[j + 1] : 0, t - (float) j);
        }
        if (factory)
        {
            for (int k = 0; k < 2; k++)
                for (int i = len - 1; i > 0; --i)
                    kernel[(size_t) i] = .5f * (kernel[(size_t) i] + kernel[(size_t) i - 1]);
            for (int i = 0; i < len; i++)
                peak += kernel[(size_t) i] * kernel[(size_t) i];
            float gain = .42f / std::sqrt (std::max (.0001f, peak * ratio));
            for (int i = 0; i < len; i++)
                kernel[(size_t) i] *= gain;
        }
        else
            for (int i = 0; i < len; i++)
                kernel[(size_t) i] /= ratio;
    }

    float tick (float x)
    {
        pos = (pos - 1) & 8191;
        ring[(size_t) pos] = ring[(size_t) pos + 8192] = x;
        __m128 sum = _mm_setzero_ps();
        int i = 0;
        auto a = ring.data() + pos;
        for (; i + 3 < len; i += 4)
            sum = _mm_add_ps (sum, _mm_mul_ps (_mm_loadu_ps (a + i), _mm_loadu_ps (kernel.data() + i)));
        float s[4];
        _mm_storeu_ps (s, sum);
        float y = s[0] + s[1] + s[2] + s[3];
        for (; i < len; i++)
            y += kernel[(size_t) i] * a[i];
        return y;
    }
};

// The prototype's 12-unit "neural layer": estimates a treble residual from six causal features.
struct DILayer
{
    float h[40] {};
    int pos = 0;
    float tick (float x, float ratio)
    {
        pos = (pos + 39) % 40;
        h[pos] = x;
        float in[6] = { x };
        int k = 1;
        for (int offset : { 1, 2, 3, 5, 7 })
        {
            float t = (float) offset * ratio;
            int n = int (t);
            in[k++] = x - mix (h[(pos + n) % 40], h[(pos + n + 1) % 40], t - (float) n);
        }
        float y = -layer::zero;
        for (int i = 0; i < 12; i++)
        {
            float z = layer::bias[i];
            for (int j = 0; j < 6; j++)
                z += layer::weights[i][j] * in[j];
            y += std::tanh (z) * layer::output[i];
        }
        return std::clamp (y, -.22f, .22f);
    }
};
} // namespace strata::legacy
