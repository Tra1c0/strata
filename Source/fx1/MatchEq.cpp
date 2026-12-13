#include "fx1/MatchEq.h"

#include <algorithm>

namespace strata::fx1
{
void MatchEq::prepare (double sampleRate)
{
    sr = sampleRate;
    used = 0;
    reset();
}

void MatchEq::reset()
{
    for (auto& f : filters)
        f.reset();
}

void MatchEq::design (const std::vector<Band>& bands, float amount)
{
    const double a = std::clamp ((double) amount, 0.0, 1.0);
    used = 0;
    if (a <= 0.0)
        return;
    for (const auto& b : bands)
    {
        if (used == maxBands)
            break;
        auto& f = filters[(size_t) used++];
        const double hz = std::min ((double) b.hz, 0.45 * sr);
        switch (b.type)
        {
            case Band::Type::Peak: f.peak (hz, b.q, b.db * a, sr); break;
            case Band::Type::LowShelf: f.lowShelf (hz, b.q, b.db * a, sr); break;
            case Band::Type::HighShelf: f.highShelf (hz, b.q, b.db * a, sr); break;
        }
    }
}

void MatchEq::copyCoefficients (const MatchEq& other)
{
    used = other.used;
    for (size_t i = 0; i < filters.size(); ++i)
    {
        auto& to = filters[i];
        const auto& from = other.filters[i];
        to.b0 = from.b0; to.b1 = from.b1; to.b2 = from.b2; to.a1 = from.a1; to.a2 = from.a2;
    }
}

double MatchEq::magnitudeDb (double hz) const
{
    double db = 0;
    for (int i = 0; i < used; ++i)
        db += filters[(size_t) i].magnitudeDb (hz, sr);
    return db;
}
} // namespace strata::fx1
