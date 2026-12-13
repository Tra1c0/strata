#include "fx1/PickupSwap.h"

#include <algorithm>

namespace strata::fx1
{
namespace
{
// Angular frequency pre-warped so the digital resonance lands where the analog one is.
double warped (double hz, double sr)
{
    return 2 * sr * std::tan (pi * std::min (hz, 0.45 * sr) / sr);
}
} // namespace

void PickupSwap::prepare (double sampleRate)
{
    sr = sampleRate;
    swap.identity();
    limit.identity();
    reset();
}

void PickupSwap::reset()
{
    swap.reset();
    limit.reset();
}

double PickupSwap::magnitudeDb (double hz) const
{
    return 20 * std::log10 (std::abs (swap.response (hz, sr) * limit.response (hz, sr)) + 1e-30);
}

void PickupSwap::design (const PickupModel& source, const PickupModel& target, float amount)
{
    const double a = std::clamp ((double) amount, 0.0, 1.0);
    if (a <= 0.0 || (source.resonanceHz == target.resonanceHz && source.q == target.q))
    {
        swap.identity();
        limit.identity();
        return;
    }
    const double fs = source.resonanceHz, qs = source.q;
    const double ft = fs * std::pow ((double) target.resonanceHz / fs, a);
    const double qt = qs * std::pow ((double) target.q / qs, a);
    const double ws = warped (fs, sr), wt = warped (ft, sr);
    const double g = (wt * wt) / (ws * ws);
    // numerator: source poles become zeros; denominator: target poles. Unity gain at DC.
    swap.fromAnalog (g, g * ws / qs, g * ws * ws, 1.0, wt / qt, wt * wt, sr);
    limit.identity();

    // Keep the largest boost at or below +12 dB with a high-shelf cut around the target resonance.
    auto peakDb = [this]
    {
        double best = -300;
        for (int i = 0; i <= 96; ++i)
        {
            const double hz = 30.0 * std::pow ((0.49 * sr) / 30.0, i / 96.0);
            best = std::max (best, magnitudeDb (hz));
        }
        return best;
    };
    double excess = peakDb() - maxBoostDb;
    double cut = 0;
    for (int iteration = 0; excess > 0.05 && iteration < 6; ++iteration)
    {
        cut += excess;
        limit.highShelf (std::min (ft * 0.7, 0.4 * sr), 0.7, -cut, sr);
        excess = peakDb() - maxBoostDb;
    }
}
} // namespace strata::fx1
