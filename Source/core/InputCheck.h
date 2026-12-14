#pragma once

#include <algorithm>
#include <atomic>
#include <cmath>

namespace strata
{
// Four seconds of peaks before trim. Neither audio nor a trim change is stored.
// The UI must explicitly accept the result. Negative values mean pending.
class InputCheck
{
public:
    void start()
    {
        request.fetch_add (1, std::memory_order_release);
    }

    float read() const
    {
        const auto id = request.load (std::memory_order_acquire);
        if (completed.load (std::memory_order_acquire) != id) return -1.f;
        return result.load (std::memory_order_relaxed);
    }

    void reset() { remaining = 0; active = completed.load (std::memory_order_relaxed); }

    void process (const float* x, int n, float rate)
    {
        const auto id = request.load (std::memory_order_acquire);
        if (active != id)
        {
            active = id;
            remaining = (int) (rate * 4);
            peak = 0;
        }
        if (remaining <= 0) return;
        const int use = std::min (n, remaining);
        for (int i = 0; i < use; ++i)
            if (std::isfinite (x[i])) peak = std::max (peak, std::abs (x[i]));
        remaining -= use;
        if (remaining == 0)
        {
            result.store (peak, std::memory_order_relaxed);
            completed.store (active, std::memory_order_release);
        }
    }

    static float trim (float peak)
    {
        const float dbfs = 20 * std::log10 (std::max (peak, 1.e-8f));
        return std::clamp (std::round ((-9.f - dbfs) * 10.f) * .1f, -24.f, 12.f);
    }

private:
    std::atomic<unsigned> request { 0 }, completed { 0 };
    std::atomic<float> result { 0 };
    unsigned active = 0;
    int remaining = 0;
    float peak = 0;
};
} // namespace strata
