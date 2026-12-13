#include "TestAudio.h"
#include "TestSignals.h"
#include "fx1/Dynamics.h"
#include "fx1/MatchEq.h"
#include "fx1/PickupSwap.h"
#include "fx1/StringRefresh.h"

#include <catch2/catch_test_macros.hpp>
#include <random>

using namespace strata;
using namespace strata::fx1;

namespace
{
// Analog magnitude of the pickup swap (same formula as tools/dimatch/fit.py pickup_db).
double pickupDb (const PickupModel& m, double f)
{
    const double x = f / m.resonanceHz;
    return -10 * std::log10 ((1 - x * x) * (1 - x * x) + (x / m.q) * (x / m.q));
}

double analogBandDb (const Band& b, double f, double amount)
{
    const double A = std::pow (10.0, b.db * amount / 40);
    const std::complex<double> s (0.0, f / b.hz);
    std::complex<double> h;
    const double sa = std::sqrt (A);
    switch (b.type)
    {
        case Band::Type::Peak: h = (s * s + s * (A / b.q) + 1.0) / (s * s + s / (A * b.q) + 1.0); break;
        case Band::Type::LowShelf: h = A * (s * s + sa / b.q * s + A) / (A * s * s + sa / b.q * s + 1.0); break;
        case Band::Type::HighShelf: h = A * (A * s * s + sa / b.q * s + 1.0) / (s * s + sa / b.q * s + A); break;
    }
    return 20 * std::log10 (std::abs (h));
}

const PickupModel ceramic { false, 2600.0f, 2.4f, 0.0f };
const PickupModel brighter { false, 4000.0f, 1.5f, 0.0f };
const PickupModel active { true, 10000.0f, 0.75f, 0.0f };
} // namespace

TEST_CASE ("pickup swap follows the analog model", "[fx1]")
{
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        PickupSwap swap;
        swap.prepare (sr);
        swap.design (ceramic, brighter, 1.0f);
        for (double f = 50; f < std::min (0.3 * sr, 16000.0); f *= 1.12)
        {
            INFO ("sr " << sr << " f " << f);
            const double want = pickupDb (brighter, f) - pickupDb (ceramic, f) + 20 * std::log10 ((4000.0 * 4000.0) / (2600.0 * 2600.0)) * 0;
            // the swap is normalised to unity at DC, like the analog ratio of the two lowpasses
            // bilinear warping narrows resonances slightly; 0.5 dB is far below audibility
            REQUIRE (std::abs (swap.magnitudeDb (f) - want) < 0.5);
        }
    }
}

TEST_CASE ("pickup swap is neutral at amount 0 and never boosts more than 12 dB", "[fx1]")
{
    PickupSwap swap;
    swap.prepare (48000);
    swap.design (ceramic, active, 0.0f);
    std::mt19937 rng (5);
    std::uniform_real_distribution<float> u (-0.5f, 0.5f);
    for (int i = 0; i < 1000; ++i)
    {
        const float x = u (rng);
        REQUIRE (swap.tick (x) == x);
    }
    swap.design (ceramic, active, 1.0f);
    for (double f = 20; f < 23000; f *= 1.05)
        REQUIRE (swap.magnitudeDb (f) <= PickupSwap::maxBoostDb + 0.1);
}

TEST_CASE ("pickup swap stays stable for random profiles", "[fx1]")
{
    std::mt19937 rng (17);
    std::uniform_real_distribution<float> f (1000.0f, 20000.0f), q (0.3f, 6.0f), a (0.0f, 1.0f);
    for (double sr : { 32000.0, 48000.0, 192000.0 })
        for (int i = 0; i < 200; ++i)
        {
            PickupSwap swap;
            swap.prepare (sr);
            swap.design ({ false, f (rng), q (rng), 0 }, { false, f (rng), q (rng), 0 }, a (rng));
            REQUIRE (swap.stable());
        }
}

TEST_CASE ("match EQ follows the analog bands and scales with the amount", "[fx1]")
{
    const std::vector<Band> bands { { Band::Type::LowShelf, 120, 0.7f, -1.5f }, { Band::Type::Peak, 720, 0.9f, 2.0f },
                                    { Band::Type::HighShelf, 7000, 0.7f, 1.0f } };
    for (float amount : { 1.0f, 0.5f })
    {
        MatchEq eq;
        eq.prepare (48000);
        eq.design (bands, amount);
        for (double f = 40; f < 14000; f *= 1.1)
        {
            double want = 0;
            for (const auto& b : bands)
                want += analogBandDb (b, f, amount);
            INFO ("f " << f << " amount " << amount);
            REQUIRE (std::abs (eq.magnitudeDb (f) - want) < 0.3);
        }
    }
    MatchEq off;
    off.prepare (48000);
    off.design (bands, 0.0f);
    REQUIRE (off.tick (0.25f) == 0.25f);
}

TEST_CASE ("dynamics are neutral at zero and even out level differences", "[fx1]")
{
    auto phrase = loadPhrase();
    phrase.resize (96000);
    Dynamics d;
    d.prepare (48000);
    d.set (0, 0);
    for (float x : phrase)
        REQUIRE (std::abs (d.tick (x) - x) < 1.0e-6f);

    // loud and soft bursts: compression narrows the gap
    auto burst = [] (float level) { std::vector<float> v (4800); for (size_t i = 0; i < v.size(); ++i) v[i] = level * std::sin (0.07f * (float) i); return v; };
    auto rms = [] (const std::vector<float>& v) { double s = 0; for (float x : v) s += x * x; return std::sqrt (s / v.size()); };
    Dynamics c;
    c.prepare (48000);
    c.set (1.0f, 0.0f);
    auto loud = burst (0.5f), soft = burst (0.05f);
    for (auto& x : loud) x = c.tick (x);
    c.prepare (48000);
    c.set (1.0f, 0.0f);
    for (auto& x : soft) x = c.tick (x);
    const double gapBefore = 20.0;
    const double gapAfter = 20 * std::log10 (rms (loud) / rms (soft));
    REQUIRE (gapAfter < gapBefore - 6.0);
}

TEST_CASE ("string refresh slows the treble decay of a dull string", "[fx1]")
{
    // Refresh restores the treble *share*: how much faster the 4 kHz band dies than the 500 Hz band.
    // The overall decay of the string is not its job. Window: the early decay (50-400 ms), where dull
    // strings lose their "zing"; the +9 dB cap limits how far into the decay this can hold.
    const float sr = 48000;
    const auto dull = ksPluck (110.0f, sr, 2.0f, 2.0f, 0.9f);
    auto relativeDecay = [&] (const std::vector<float>& x)
    {
        Biquad high, low;
        high.bandPass (4000, 1.4, sr);
        low.bandPass (500, 1.4, sr);
        return bandDecay (x, sr, high, 0.05, 0.35) - bandDecay (x, sr, low, 0.05, 0.35);
    };
    const double before = relativeDecay (dull);

    StringRefresh refresh;
    refresh.prepare (sr);
    refresh.set (1.0f, -90.0f);
    std::vector<float> fresh (dull);
    for (auto& x : fresh) x = refresh.tick (x);
    const double after = relativeDecay (fresh);
    INFO ("treble minus low decay: before " << before << " dB/s, after " << after << " dB/s");
    REQUIRE (before < -5);
    REQUIRE (after > before * 0.5);   // at least half of the extra treble loss is made up
}

TEST_CASE ("string refresh leaves silence, noise and amount 0 alone", "[fx1]")
{
    StringRefresh r;
    r.prepare (48000);
    r.set (1.0f, -70.0f);
    std::mt19937 rng (3);
    std::normal_distribution<float> n (0.0f, std::pow (10.0f, -76.0f / 20.0f));
    double in = 0, out = 0;
    for (int i = 0; i < 96000; ++i)
    {
        const float x = n (rng);
        const float y = r.tick (x);
        in += x * x; out += y * y;
    }
    REQUIRE (10 * std::log10 (out / in) < 1.0);

    StringRefresh off;
    off.prepare (48000);
    off.set (0.0f);
    REQUIRE (off.tick (0.3f) == 0.3f);
}
