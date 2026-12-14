#pragma once

#include "core/Module.h"
#include <algorithm>
#include <array>
#include <cmath>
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

    // The same poles with a flat (0 dB) response. A band whose gain returns to 0 switches to this, so the
    // part of its state that differs from a plain wire rings out at the pole rate instead of being cut off.
    static Peak flat (double hz, double rate)
    {
        if (hz >= 0.5 * rate)
            return {};
        const auto w = 2.0 * std::numbers::pi * hz / rate;
        const auto sn = std::sin (w);
        const auto alpha = sn * std::sinh (std::log (2.0) / 6.0 * std::min (w / sn, 8.0));
        const auto inv = 1.0 / (1.0 + alpha);
        return { 1.0, -2.0 * std::cos (w) * inv, (1.0 - alpha) * inv, (1.0 - alpha) * inv };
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
        bool ringing = false; // flat, but its state has not died away yet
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
        if (v[Equalizer] < .5f)
        {
            filters = {}; // the EQ switch is a hard switch, as for the broad bank
            return;
        }
        for (size_t i = 0; i < filters.size(); ++i)
        {
            const float g = thirdOctaves[i] < rate * 0.5 ? v[FineFirst + i] : 0.0f;
            auto& f = filters[i];
            if (g != f.gain)
            {
                f.ringing = g == 0.0f;
                f.p = f.ringing ? Peak::flat (thirdOctaves[i], rate) : Peak::design (thirdOctaves[i], rate, g);
                f.gain = g;
            }
            if (g != 0.0f || f.ringing)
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
        // A flat band whose remaining state is inaudible is cleared and no longer computed.
        int kept = 0;
        for (int k = 0; k < count; ++k)
        {
            auto& f = filters[(size_t) active[(size_t) k]];
            if (f.ringing && std::max ({ std::abs (f.z1[0]), std::abs (f.z2[0]), std::abs (f.z1[1]), std::abs (f.z2[1]) }) < 1.0e-10)
                f = {};
            else
                active[(size_t) kept++] = active[(size_t) k];
        }
        count = kept;
    }

    // Bands that are computed now (for tests).
    int activeBands() const noexcept { return count; }
};
} // namespace strata::eq
