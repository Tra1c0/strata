// Behaviour of the engine with the legacy modules, ported from the 0.2 prototype tests,
// plus host situations the prototype did not cover.
#include "EngineHarness.h"
#include "TestAudio.h"
#include "legacy/IrDecode.h"

#include <catch2/catch_test_macros.hpp>
#include <cstring>

using namespace strata;

TEST_CASE ("silence, bypass, DI null and tuner at every supported rate", "[engine]")
{
    for (float sr : { 32000.f, 44100.f, 48000.f, 88200.f, 96000.f, 176400.f, 192000.f })
    {
        INFO ("rate " << sr);
        TestRig rig;
        rig.engine.prepare (sr);

        for (float tone : { 46.2493f, 55.f, 82.407f, 110.f, 329.628f, 440.f })
        {
            rig.tuner.prepare (sr);
            for (int i = 0; i < (int) sr / 4; ++i)
                rig.tuner.feed (0.3f * std::sin (2.0f * 3.14159265359f * tone * (float) i / sr));
            REQUIRE (std::abs (1200.0f * std::log2 (rig.tuner.frequency() / tone)) < 7.0f);
        }

        Values v = preset (0);
        float x[513] {}, y[513] {}, z[513] {};
        rig.engine.process (v, x, nullptr, y, z, 513);
        for (float a : y)
            REQUIRE (std::abs (a) < 1.0e-6f);

        for (int j = 0; j < 513; ++j)
            x[j] = 0.12f * std::sin (0.041f * (float) j) + 0.01f;
        v[Bypass] = 1;
        rig.engine.process (v, x, nullptr, y, z, 513);
        REQUIRE (std::memcmp (x, y, sizeof x) == 0);
        REQUIRE (std::memcmp (x, z, sizeof x) == 0);

        v[Bypass] = 0; v[Solo] = 1; v[Enhance] = 0; v[Output] = 0;
        rig.engine.prepare (sr);
        rig.engine.process (v, x, nullptr, y, z, 513);
        for (int j = 0; j < 513; ++j)
            REQUIRE (std::abs (x[j] - y[j]) < 1.0e-6f);

        v[Enhance] = 1; v[Blend] = 0;
        rig.engine.prepare (sr);
        rig.engine.process (v, x, nullptr, y, z, 513);
        for (int j = 0; j < 513; ++j)
            REQUIRE (std::abs (x[j] - y[j]) < 1.0e-6f);
    }
}

TEST_CASE ("non-finite input and random parameters stay finite and bounded", "[engine]")
{
    for (float sr : { 44100.f, 96000.f })
    {
        TestRig rig;
        rig.engine.prepare (sr);
        float x[513] {}, y[513] {}, z[513] {};
        for (int j = 0; j < 513; ++j)
            x[j] = 0.12f * std::sin (0.041f * (float) j) + 0.01f;
        x[0] = NAN;
        x[4] = INFINITY;
        std::mt19937 rnd ((unsigned) sr);
        Values v = preset (0);
        for (int k = 0; k < 110; ++k)
        {
            for (int i = 0; i < Count; ++i)
                v[(size_t) i] = defs[(size_t) i].plain ((float) (rnd() % 101) / 100.0f);
            const int n = 1 + (int) (rnd() % 513);
            rig.engine.process (v, x, nullptr, y, z, n);
            for (int j = 0; j < n; ++j)
            {
                REQUIRE (std::isfinite (y[j]));
                REQUIRE (std::isfinite (z[j]));
                REQUIRE (std::abs (y[j]) <= 1.0f);
                REQUIRE (std::abs (z[j]) <= 1.0f);
            }
        }
    }
}

namespace
{
Values responseBase()
{
    auto base = preset (0);
    base[Delay] = 36; base[TimeMs] = 68; base[Chorus] = 30; base[Reverb] = 33;
    return base;
}
} // namespace

TEST_CASE ("every parameter changes the sound", "[engine]")
{
    const auto input = responseInput();
    const auto base = responseBase();
    for (int i = 0; i < Count; ++i)
    {
        auto a = base, b = base;
        if (i >= Tight && i <= Blend)
            a[Solo] = b[Solo] = 1;
        a[(size_t) i] = defs[(size_t) i].min;
        b[(size_t) i] = defs[(size_t) i].max;
        if (i == Cabinet)
            b[(size_t) i] = 2;
        INFO (defs[(size_t) i].id);
        REQUIRE (rmsDelta (renderStereo (a, input), renderStereo (b, input)) > 1.0e-6f);
    }
}

TEST_CASE ("every model of a selector sounds different", "[engine]")
{
    const auto input = responseInput();
    const auto base = responseBase();
    for (int p : { (int) Pickup, (int) PedalType, (int) Model, (int) Cabinet })
    {
        std::vector<float> modes[3];
        for (int m = 0; m < 3; ++m)
        {
            auto v = base;
            v[(size_t) p] = (float) m;
            modes[m] = renderStereo (v, input);
        }
        for (int m = 0; m < 3; ++m)
            for (int k = 0; k < m; ++k)
                REQUIRE (rmsDelta (modes[m], modes[k]) > 1.0e-5f);
    }
}

TEST_CASE ("controls of a switched-off stage have no effect", "[engine]")
{
    const auto input = responseInput();
    const auto base = responseBase();
    const std::pair<Param, Param> pairs[] = { { Enhance, Neural }, { Pedals, Threshold }, { Head, Gain },
        { Speaker, Room }, { Equalizer, Band4 }, { Post, TimeMs }, { Gate, Release }, { Boost, Drive },
        { Delay, Feedback }, { Chorus, Rate }, { Reverb, Decay } };
    for (auto [off, control] : pairs)
    {
        Values a = base;
        a[off] = 0;
        Values b = a;
        b[control] = defs[control].max;
        INFO (defs[off].id << " / " << defs[control].id);
        REQUIRE (rmsDelta (renderStereo (a, input), renderStereo (b, input)) < 1.0e-6f);
    }
}

TEST_CASE ("presets render the same at any block size", "[engine]")
{
    const auto input = responseInput();
    for (int id = 0; id < ProgramCount; ++id)
        REQUIRE (rmsDelta (renderStereo (preset (id), input, 1), renderStereo (preset (id), input, 511)) < 1.0e-6f);
}

TEST_CASE ("parameter changes between blocks are block-size independent", "[engine]")
{
    const auto input = responseInput();
    const int frames = (int) input.size();
    auto dynamic = [&] (int size)
    {
        TestRig rig;
        rig.engine.prepare (48000);
        Values v = preset (0);
        std::vector<float> x ((size_t) frames);
        int pos = 0;
        for (int stop : { 71, 1089, 2289, 3411, 4120, 11637, frames })
        {
            v[Gain] = (float) (stop % 100);
            v[Body] = (float) (stop % 11 - 5);
            v[Head] = (float) (stop % 2);
            while (pos < stop)
            {
                const int n = std::min (size, stop - pos);
                rig.engine.process (v, input.data() + pos, nullptr, x.data() + pos, nullptr, n);
                pos += n;
            }
        }
        return x;
    };
    const auto one = dynamic (1);
    for (int b : { 7, 64, 128, 511, 1024 })
        REQUIRE (rmsDelta (one, dynamic (b)) < 1.0e-7f);
}

TEST_CASE ("in-place buffers and mono input behave like separate buffers", "[engine][review]")
{
    const auto input = responseInput();
    const int n = (int) input.size();
    const auto v = preset (1);
    const auto separate = renderStereo (v, input);

    TestRig rig;
    rig.engine.prepare (48000);
    std::vector<float> left (input), right (input);
    for (int j = 0; j < n; j += 128)
    {
        const int len = std::min (128, n - j);
        rig.engine.process (v, left.data() + j, right.data() + j, left.data() + j, right.data() + j, len);
    }
    // Identical L/R input equals the mono-input render (the prototype also duplicates mono input).
    std::vector<float> joined (left);
    joined.insert (joined.end(), right.begin(), right.end());
    REQUIRE (maxAbsDelta (joined, separate) == 0.0f);
}

TEST_CASE ("oversized blocks and repeated prepare stay finite", "[engine][review]")
{
    TestRig rig;
    std::vector<float> x (8192), y (8192), z (8192);
    for (size_t j = 0; j < x.size(); ++j)
        x[j] = 0.3f * std::sin (0.013f * (float) j);
    for (float sr : { 48000.f, 96000.f, 44100.f })
    {
        rig.engine.prepare (sr);
        rig.engine.process (preset (2), x.data(), nullptr, y.data(), z.data(), 8192);
        for (size_t j = 0; j < y.size(); ++j)
        {
            REQUIRE (std::isfinite (y[j]));
            REQUIRE (std::isfinite (z[j]));
        }
    }
}

TEST_CASE ("broken impulse files are rejected", "[engine][review]")
{
    std::vector<uint8_t> wav = { 'R','I','F','F',40,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
        1,0,1,0,128,187,0,0,0,119,1,0,2,0,16,0,'d','a','t','a',4,0,0,0,255,127,0,0 };
    Impulse ir;
    REQUIRE (decodeIR (wav, ir));

    auto truncated = wav;
    truncated.resize (45);
    REQUIRE_FALSE (decodeIR (truncated, ir));

    auto badBits = wav;
    badBits[34] = 12; // 12-bit PCM is not supported
    REQUIRE_FALSE (decodeIR (badBits, ir));

    // 32-bit float with a NaN sample
    std::vector<uint8_t> nanWav = { 'R','I','F','F',44,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
        3,0,1,0,128,187,0,0,0,238,2,0,4,0,32,0,'d','a','t','a',8,0,0,0, 0,0,128,63, 0,0,192,127 };
    REQUIRE_FALSE (decodeIR (nanWav, ir));

    std::vector<uint8_t> huge (33u * 1024u * 1024u, 0);
    std::copy (wav.begin(), wav.end(), huge.begin());
    REQUIRE_FALSE (decodeIR (huge, ir));
}

TEST_CASE ("long silence after loud input produces no subnormal output", "[engine][review]")
{
    auto x = loadPhrase();
    x.resize (48000);
    x.resize (48000 * 6, 0.0f);
    TestRig rig;
    rig.engine.prepare (48000);
    auto v = preset (4); // long delay and reverb tails
    v[Reverb] = 100;
    v[Decay] = 6;
    std::vector<float> y (x.size()), z (x.size());
    for (size_t j = 0; j < x.size(); j += 256)
        rig.engine.process (v, x.data() + j, nullptr, y.data() + j, z.data() + j, (int) std::min<size_t> (256, x.size() - j));
    for (size_t j = 0; j < y.size(); ++j)
    {
        REQUIRE (std::fpclassify (y[j]) != FP_SUBNORMAL);
        REQUIRE (std::fpclassify (z[j]) != FP_SUBNORMAL);
    }
}
