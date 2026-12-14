#pragma once

#include "core/Module.h"
#include <numbers>

namespace strata::eq
{
// Constant fractional bandwidth peaking filter. Use double precision for the
// 20 Hz band at 192 kHz. The editor uses the same transfer function as audio.
struct Peak
{
    double b0 = 1, b1 = 0, b2 = 0, a2 = 0; // a1 == b1

    static Peak design (double hz, double rate, double gain, bool fine = true)
    {
        if (gain == 0 || hz >= 0.5 * rate)
            return {};
        const auto w = 2.0 * std::numbers::pi * hz / rate;
        const auto a = std::pow (10.0, gain / 40.0);
        const auto sn = std::sin (w);
        // RBJ digital bandwidth correction. Bound the expansion near Nyquist.
        const auto alpha = fine ? sn * std::sinh (std::log (2.0) / 6.0 * std::min (w / sn, 8.0))
                                : sn / (2.0 * 1.22);
        const auto inv = 1.0 / (1.0 + alpha / a);
        return { (1.0 + alpha * a) * inv, -2.0 * std::cos (w) * inv,
                 (1.0 - alpha * a) * inv, (1.0 - alpha / a) * inv };
    }

    double magnitudeSquared (double cosine, double sine) const noexcept
    {
        // Multiply numerator and denominator by exp(j*w) for numerical stability.
        const auto norm = [=, this] (double first, double last)
        {
            const double r = (first + last) * cosine + b1, i = (first - last) * sine;
            return r * r + i * i;
        };
        return norm (b0, b2) / std::max (1.0e-30, norm (1.0, a2));
    }
};

class GraphicBank
{
    struct Filter
    {
        Peak p;
        double z1[2] {}, z2[2] {};
        float gain = 0;
    };
    std::array<Filter, thirdOctaves.size()> filters {};
    std::array<int, thirdOctaves.size()> active {};
    int count = 0;
    double rate = 48000;

public:
    void prepare (double sr) noexcept
    {
        rate = sr;
        filters = {};
        count = 0;
    }

    void configure (const Values& v) noexcept
    {
        count = 0;
        for (size_t i = 0; i < filters.size(); ++i)
        {
            const float g = v[Equalizer] >= .5f && thirdOctaves[i] < rate * 0.5 ? v[FineFirst + i] : 0.0f;
            auto& f = filters[i];
            if (g != f.gain)
            {
                if (g == 0.0f)
                    f = {};
                else
                {
                    f.p = Peak::design (thirdOctaves[i], rate, g);
                    f.gain = g;
                }
            }
            if (g != 0.0f)
                active[(size_t) count++] = (int) i;
        }
    }

    void process (Chunk& chunk) noexcept
    {
        if (count == 0) return;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < chunk.n; ++i)
            {
                double x = chunk.ch[c][i];
                for (int k = 0; k < count; ++k)
                {
                    auto& f = filters[(size_t) active[(size_t) k]];
                    const auto y = f.p.b0 * x + f.z1[c];
                    f.z1[c] = f.p.b1 * (x - y) + f.z2[c];
                    f.z2[c] = f.p.b2 * x - f.p.a2 * y;
                    x = y;
                }
                chunk.ch[c][i] = (float) x;
            }
    }
};
} // namespace strata::eq
