#include "AllocationCounter.h"
#include "EngineHarness.h"
#include "cab/CabSlot.h"
#include "legacy/IrDecode.h"
#include "legacy/LegacyModules.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <random>

using namespace strata;

namespace
{
std::vector<float> noise (size_t n, float rms, unsigned seed)
{
    std::mt19937 gen (seed);
    std::normal_distribution<float> d (0, rms);
    std::vector<float> x (n);
    for (auto& s : x)
        s = d (gen);
    return x;
}

std::unique_ptr<cab::Convolver> convolver (const std::vector<float>& ir, double rate = 48000)
{
    std::string error;
    auto c = cab::Convolver::build (ir, rate, error);
    INFO (error);
    REQUIRE (c != nullptr);
    return c;
}

std::vector<float> userImpulse (size_t n, unsigned seed, double rate = 48000)
{
    auto raw = noise (n, 0.1f, seed);
    for (size_t i = 0; i < n; ++i)
        raw[i] *= std::exp (-6.0f * (float) i / (float) n);
    std::string error;
    auto ir = cab::prepareImpulse (raw, rate, rate, error);
    REQUIRE (! ir.empty());
    return ir;
}

// Runs a module over a stereo signal chunk by chunk; returns L then R.
std::vector<float> runModule (Module& m, const Values& v, const std::vector<float>& l, const std::vector<float>& r)
{
    const size_t n = l.size();
    std::vector<float> out (2 * n);
    std::copy (l.begin(), l.end(), out.begin());
    std::copy (r.begin(), r.end(), out.begin() + (long) n);
    float detector[ChunkSize] {};
    m.begin (v);
    for (size_t i = 0; i < n; i += ChunkSize)
    {
        const int len = (int) std::min<size_t> (ChunkSize, n - i);
        Chunk c { { out.data() + i, out.data() + n + i }, detector, len };
        m.configure (v);
        m.process (c, v);
    }
    return out;
}

double relativeDb (const std::vector<float>& a, const std::vector<float>& b)
{
    double e = 0, p = 0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        e += ((double) a[i] - b[i]) * ((double) a[i] - b[i]);
        p += (double) b[i] * b[i];
    }
    return 10 * std::log10 (e / p + 1e-30);
}
} // namespace

TEST_CASE ("long impulse convolves like direct convolution", "[cab]")
{
    const auto ir = noise (48000, 0.01f, 5); // one second
    const auto in = noise (6000, 0.1f, 6);
    auto c = convolver (ir);
    std::vector<float> out (in.size());
    for (size_t i = 0; i < in.size(); i += 16)
        c->process (0, in.data() + i, out.data() + i, 16);
    std::vector<float> ref (in.size());
    for (size_t i = 0; i < in.size(); ++i)
    {
        double sum = 0;
        for (size_t k = 0; k <= i; ++k)
            sum += (double) in[i - k] * ir[k];
        ref[i] = (float) sum;
    }
    REQUIRE (relativeDb (out, ref) < -90);
}

TEST_CASE ("impulse files are resampled and trimmed", "[cab]")
{
    std::string error;
    // Two seconds at 44.1 kHz: cut to one second at 48 kHz, faded at the cut.
    const auto two = noise (88200, 0.1f, 7);
    const auto ir = cab::prepareImpulse (two, 44100, 48000, error);
    REQUIRE (ir.size() == 48000);
    REQUIRE (std::abs (ir.back()) < 1e-6f);
    double energy = 0;
    for (float v : ir)
        energy += (double) v * v;
    REQUIRE (std::abs (energy - 0.45 * 0.45) < 1e-3);

    // A 1 kHz tone keeps its pitch through the resampler.
    std::vector<float> tone (4410);
    for (size_t i = 0; i < tone.size(); ++i)
        tone[i] = (float) std::sin (2 * 3.14159265358979 * 1000 * (double) i / 44100);
    const auto up = cab::prepareImpulse (tone, 44100, 96000, error);
    REQUIRE (up.size() == 9600);
    double dot = 0, norm = 0;
    for (size_t i = 200; i < 9400; ++i)
    {
        const double ref = std::sin (2 * 3.14159265358979 * 1000 * (double) i / 96000);
        dot += up[i] * ref;
        norm += (double) up[i] * up[i];
    }
    REQUIRE (dot / std::sqrt (norm * 9200 / 2) > 0.999);

    // Energy is scaled with the rate, so a slot sounds as loud at 96 kHz as at 48 kHz.
    const auto hi = cab::prepareImpulse (two, 44100, 96000, error);
    double e96 = 0;
    for (float v : hi)
        e96 += (double) v * v;
    REQUIRE (std::abs (e96 * 2 - 0.45 * 0.45) < 1e-3);

    REQUIRE (cab::prepareImpulse (std::vector<float> (100, 0.f), 48000, 48000, error).empty());
    REQUIRE (cab::prepareImpulse ({ 1.f, NAN }, 48000, 48000, error).empty());
    REQUIRE (cab::prepareImpulse ({}, 48000, 48000, error).empty());
}

TEST_CASE ("centered slot A renders like the legacy cab", "[cab]")
{
    IrExchange irs;
    Impulse user;
    user.length = 300;
    const auto raw = noise (300, 0.05f, 9);
    std::copy (raw.begin(), raw.end(), user.data.begin());
    irs.publish (user);
    const auto l = noise (4800, 0.2f, 10), r = noise (4800, 0.2f, 11);
    for (int model = 0; model <= 3; ++model)
    {
        auto v = defaults();
        v[Cabinet] = (float) model;
        v[Room] = 40;
        cab::CabSlot slot (irs);
        legacy::LegacyCab old (irs);
        slot.prepare (48000);
        old.prepare (48000);
        REQUIRE (runModule (slot, v, l, r) == runModule (old, v, l, r));
    }
}

TEST_CASE ("two slots mix with level, pan, delay and phase", "[cab]")
{
    IrExchange irs;
    const auto l = noise (4800, 0.2f, 12);
    auto base = defaults();
    base[LowCut] = 20;
    base[HighCut] = 20000;
    base[Focus] = 30; // focus filter flat (3 - 30 * 0.1 = 0 dB)
    base[Room] = 0;
    auto run = [&] (const Values& v)
    {
        cab::CabSlot slot (irs);
        slot.prepare (48000);
        return runModule (slot, v, l, l);
    };
    auto aOnly = base;
    const auto a = run (aOnly);

    SECTION ("B with inverted phase cancels A")
    {
        auto v = base;
        v[CabBOn] = 1;
        v[CabBPhase] = 1;
        const auto out = run (v);
        double e = 0;
        for (float s : out)
            e += (double) s * s;
        REQUIRE (e < 1e-12);
    }
    SECTION ("B alone panned left is silent on the right")
    {
        auto v = base;
        v[CabAOn] = 0;
        v[CabBOn] = 1;
        v[CabBPan] = -100;
        const auto out = run (v);
        for (size_t i = 0; i < 4800; ++i)
        {
            REQUIRE (out[i] == a[i]);
            REQUIRE (out[4800 + i] == 0.f);
        }
    }
    SECTION ("level and delay")
    {
        auto v = base;
        v[CabALevel] = -6;
        v[CabADelay] = 0.5f; // 24 samples at 48 kHz
        const auto out = run (v);
        const float g = db (-6);
        float worst = 0;
        for (size_t i = 24; i < 4800; ++i)
            worst = std::max (worst, std::abs (out[i] - g * a[i - 24]));
        REQUIRE (worst < 1e-4f); // float rounding through the filters
        for (size_t i = 0; i < 24; ++i)
            REQUIRE (out[i] == 0.f);
    }
    SECTION ("both slots off pass the amp signal")
    {
        auto v = base;
        v[CabAOn] = 0;
        const auto out = run (v);
        for (size_t i = 0; i < 4800; ++i)
            REQUIRE (out[i] == l[i]);
    }
}

TEST_CASE ("user impulses play in either slot", "[cab]")
{
    IrExchange irs;
    const auto ir = userImpulse (24000, 13);
    const auto l = noise (4800, 0.2f, 14);
    auto v = defaults();
    v[LowCut] = 20;
    v[HighCut] = 20000;
    v[Focus] = 30;
    v[Room] = 0;
    v[CabAOn] = 0;
    v[CabBOn] = 1;
    v[CabBModel] = (float) cab::UserImpulse;

    cab::CabSlot slot (irs);
    slot.prepare (48000);
    slot.impulses (1).post (convolver (ir));
    // The first block adopts the impulse; after the crossfade the output is the plain convolution.
    const auto out = runModule (slot, v, l, l);
    REQUIRE (slot.playing (1) != nullptr);
    std::vector<float> ref (l.size()), got (l.size());
    auto direct = convolver (ir);
    direct->process (0, l.data(), ref.data(), (int) l.size());
    // Undo the filters: compare after the fade against the same chain with a direct convolver.
    double e = 0, p = 0;
    legacy::Biquad hp, lp, focus;
    hp.high (20, 48000);
    lp.low (20000, 48000, .64f);
    focus.set (4120, 1, 0, 48000);
    for (size_t i = 0; i < l.size(); ++i)
    {
        const float y = hp.tick (lp.tick (focus.tick (ref[i])));
        if (i >= 960)
        {
            e += ((double) out[i] - y) * ((double) out[i] - y);
            p += (double) y * y;
        }
    }
    // Different block splits round differently inside the FFT; the low-cut filter magnifies that.
    REQUIRE (10 * std::log10 (e / p) < -60);
}

TEST_CASE ("impulse for another rate is ignored", "[cab]")
{
    IrExchange irs;
    cab::CabSlot slot (irs);
    slot.prepare (48000);
    slot.impulses (0).post (convolver (userImpulse (4800, 15, 44100), 44100));
    auto v = defaults();
    v[Cabinet] = (float) cab::UserImpulse;
    runModule (slot, v, noise (64, 0.1f, 1), noise (64, 0.1f, 2));
    REQUIRE (slot.playing (0) == nullptr);
}

TEST_CASE ("no allocation while swapping impulses", "[cab]")
{
    TestRig rig;
    rig.engine.prepare (48000);
    rig.engine.cab().impulses (0).post (convolver (userImpulse (48000, 16)));
    auto later = convolver (userImpulse (20000, 17));
    auto laterB = convolver (userImpulse (30000, 18));
    auto v = defaults();
    v[Cabinet] = (float) cab::UserImpulse;
    v[CabBOn] = 1;
    v[CabBModel] = (float) cab::UserImpulse;
    const auto in = noise (48000, 0.1f, 19);
    std::vector<float> l (128), r (128);
    allocations = 0;
    float worstStep = 0, prev = 0;
    for (size_t i = 0; i + 128 <= in.size(); i += 128)
    {
        if (i == 12800)
            rig.engine.cab().impulses (0).post (std::move (later));
        if (i == 25600)
            rig.engine.cab().impulses (1).post (std::move (laterB));
        if (i == 38400)
            rig.engine.cab().unload (0);
        countAllocations = true;
        rig.engine.process (v, in.data() + i, nullptr, l.data(), r.data(), 128);
        countAllocations = false;
        rig.engine.cab().impulses (0).collect();
        rig.engine.cab().impulses (1).collect();
        for (float s : l)
        {
            REQUIRE (std::isfinite (s));
            worstStep = std::max (worstStep, std::abs (s - prev));
            prev = s;
        }
    }
    REQUIRE (allocations == 0);
    REQUIRE (rig.engine.cab().playing (0) == nullptr);
    REQUIRE (rig.engine.cab().playing (1) != nullptr);
}

TEST_CASE ("a user impulse sounds as loud at 96 kHz as at 48 kHz", "[cab]")
{
    const auto raw = userImpulse (4800, 20); // 0.1 s at 48 kHz, prepared once
    auto level = [&] (double rate)
    {
        std::string error;
        const auto ir = cab::prepareImpulse (raw, 48000, rate, error);
        auto c = convolver (ir, rate);
        const size_t n = (size_t) rate;
        std::vector<float> in (n), out (n);
        for (size_t i = 0; i < n; ++i)
            in[i] = (float) std::sin (2 * 3.14159265358979 * 440 * (double) i / rate);
        c->process (0, in.data(), out.data(), (int) n);
        double e = 0;
        for (size_t i = n / 2; i < n; ++i)
            e += (double) out[i] * out[i];
        return 10 * std::log10 (e / (double) (n / 2));
    };
    REQUIRE (std::abs (level (48000) - level (96000)) < 0.2);
}
