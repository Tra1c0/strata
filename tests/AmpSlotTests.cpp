#include "EngineHarness.h"
#include "amp/AmpSlot.h"
#include "core/Handoff.h"

#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <new>
#include <sstream>
#include <thread>

using namespace strata;

// ------------------------------------------------------------------ allocation counter
#include "AllocationCounter.h"

thread_local bool countAllocations = false;
thread_local long allocations = 0;

void* operator new (std::size_t size)
{
    if (countAllocations)
        ++allocations;
    if (void* p = std::malloc (size ? size : 1))
        return p;
    throw std::bad_alloc();
}
void operator delete (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }

namespace
{
std::string readExample (const char* name)
{
    std::ifstream f (std::filesystem::path (STRATA_NAM_EXAMPLES) / name, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

std::unique_ptr<amp::Capture> capture (const std::string& text, double rate = 48000)
{
    std::string error;
    auto c = amp::Capture::load (text, rate, amp::Quality::Full, 0.0, error);
    INFO (error);
    REQUIRE (c != nullptr);
    return c;
}

std::unique_ptr<amp::Capture> example (const char* name, double rate = 48000)
{
    return capture (readExample (name), rate);
}

Values flatCapture()
{
    auto v = defaults();
    v[Model] = (float) amp::CaptureModel;
    v[Gain] = 50;
    v[Bass] = v[Mid] = v[Treble] = v[Presence] = v[Master] = 0;
    return v;
}

// Runs the slot alone over mono input, chunk by chunk; `between` is called before each chunk.
template <class F>
std::vector<float> runSlot (amp::AmpSlot& slot, const Values& v, const std::vector<float>& in, F between)
{
    std::vector<float> out (in.size()), right (ChunkSize);
    float detector[ChunkSize] {};
    for (size_t i = 0; i < in.size(); i += ChunkSize)
    {
        const int n = (int) std::min<size_t> (ChunkSize, in.size() - i);
        between (i);
        std::copy (in.begin() + (long) i, in.begin() + (long) i + n, out.begin() + (long) i);
        Chunk c { { out.data() + i, right.data() }, detector, n };
        slot.configure (v);
        slot.process (c, v);
    }
    return out;
}

std::vector<float> runSlot (amp::AmpSlot& slot, const Values& v, const std::vector<float>& in)
{
    return runSlot (slot, v, in, [] (size_t) {});
}

std::vector<float> noiseSignal (int n, float rms = 0.1f)
{
    std::mt19937 gen (3);
    std::normal_distribution<float> d (0, rms);
    std::vector<float> x ((size_t) n);
    for (auto& s : x)
        s = d (gen);
    return x;
}

float maxStep (const std::vector<float>& x, size_t from = 1)
{
    float m = 0;
    for (size_t i = std::max<size_t> (from, 1); i < x.size(); ++i)
        m = std::max (m, std::abs (x[i] - x[i - 1]));
    return m;
}
} // namespace

TEST_CASE ("handoff passes objects without losing any", "[amp]")
{
    static std::atomic<int> destroyed { 0 };
    struct Item { ~Item() { ++destroyed; } };
    destroyed = 0;
    {
        Handoff<Item> h;
        std::atomic<bool> done { false }, finished { false };
        std::thread reader ([&]
        {
            Item* held = nullptr;
            while (! done.load() || h.hasPending())
                if (Item* next = h.take())
                {
                    h.retire (held);
                    held = next;
                }
            while (! h.canRetire())
                std::this_thread::yield();
            h.retire (held);
            finished = true;
        });
        for (int i = 0; i < 1000; ++i)
        {
            h.post (std::make_unique<Item>());
            h.collect();
        }
        done = true;
        while (! finished.load())
            h.collect();
        reader.join();
        h.collect();
    }
    REQUIRE (destroyed.load() == 1000);
}

TEST_CASE ("amp slot plays the capture in capture mode", "[amp]")
{
    amp::AmpSlot slot;
    slot.prepare (48000);
    slot.captures().post (example ("wavenet.nam"));
    const auto in = noiseSignal (9600);
    const auto out = runSlot (slot, flatCapture(), in);

    auto ref = example ("wavenet.nam");
    std::vector<float> expected (in.size());
    for (size_t i = 0; i < in.size(); i += ChunkSize)
        ref->process (in.data() + i, expected.data() + i, ChunkSize);

    double e = 0, r = 0;
    for (size_t i = 960; i < in.size(); ++i)
    {
        e += std::pow ((double) out[i] - expected[i], 2);
        r += std::pow ((double) expected[i], 2);
    }
    REQUIRE (r > 0);
    REQUIRE (10 * std::log10 (e / r + 1e-30) < -80);
}

TEST_CASE ("amp slot without capture passes the signal", "[amp]")
{
    amp::AmpSlot slot;
    slot.prepare (48000);
    const auto in = noiseSignal (480);
    REQUIRE (runSlot (slot, flatCapture(), in) == in);
}

TEST_CASE ("switching captures does not click", "[amp]")
{
    std::vector<float> in (48000);
    for (size_t i = 0; i < in.size(); ++i)
        in[i] = 0.1f * (float) std::sin (2 * M_PI * 110.0 * (double) i / 48000.0);

    auto steady = [&] (const char* name)
    {
        amp::AmpSlot s;
        s.prepare (48000);
        s.captures().post (example (name));
        return maxStep (runSlot (s, flatCapture(), in), 2000);
    };
    const float limit = 2 * std::max (steady ("wavenet.nam"), steady ("lstm.nam"));

    amp::AmpSlot slot;
    slot.prepare (48000);
    slot.captures().post (example ("wavenet.nam"));
    auto second = example ("lstm.nam");
    const auto out = runSlot (slot, flatCapture(), in, [&] (size_t i)
    {
        if (i == 24000)
            slot.captures().post (std::move (second));
    });
    for (float x : out)
        REQUIRE (std::isfinite (x));
    REQUIRE (maxStep (out, 2000) <= limit);
    REQUIRE (slot.playing() != nullptr);
    REQUIRE (slot.playing()->info().name == "Test LSTM");
}

TEST_CASE ("capture for another rate is ignored", "[amp]")
{
    amp::AmpSlot slot;
    slot.prepare (48000);
    slot.captures().post (example ("wavenet.nam", 44100));
    const auto in = noiseSignal (480);
    REQUIRE (runSlot (slot, flatCapture(), in) == in);
    REQUIRE (slot.playing() == nullptr);
}

TEST_CASE ("no allocation on the audio thread", "[amp]")
{
    TestRig rig;
    rig.engine.prepare (48000);
    rig.engine.amp().captures().post (example ("wavenet.nam"));
    auto later = example ("A2.nam");
    const auto v = flatCapture();
    const auto in = noiseSignal (48000);
    std::vector<float> l (128), r (128);

    allocations = 0;
    for (size_t i = 0; i + 128 <= in.size(); i += 128)
    {
        if (i == 24000)
            rig.engine.amp().captures().post (std::move (later));
        countAllocations = true;
        rig.engine.process (v, in.data() + i, nullptr, l.data(), r.data(), 128);
        countAllocations = false;
        rig.engine.amp().captures().collect();
    }
    REQUIRE (allocations == 0);
    REQUIRE (rig.engine.amp().playing()->info().name != "");
}

TEST_CASE ("full-rig capture bypasses the cab", "[amp]")
{
    auto text = readExample ("lstm.nam");
    const auto at = text.find ("\"gear_type\": \"amp\"");
    REQUIRE (at != std::string::npos);
    text.replace (at, 18, "\"gear_type\": \"full-rig\"");

    auto render = [&] (float cabinet, float useCab)
    {
        TestRig rig;
        rig.engine.prepare (48000);
        rig.engine.amp().captures().post (capture (text));
        auto v = flatCapture();
        v[Cabinet] = cabinet;
        v[CabWithCapture] = useCab;
        const auto in = noiseSignal (4864); // a whole number of 128-sample blocks
        std::vector<float> l (in.size()), r (in.size());
        for (size_t i = 0; i < in.size(); i += 128)
            rig.engine.process (v, in.data() + i, nullptr, l.data() + i, r.data() + i, 128);
        return l;
    };
    REQUIRE (render (0, 0) == render (1, 0));
    REQUIRE (render (0, 1) != render (1, 1));
}

TEST_CASE ("large host blocks render like small ones", "[amp]")
{
    auto render = [&] (int block)
    {
        TestRig rig;
        rig.engine.prepare (48000);
        rig.engine.amp().captures().post (example ("wavenet.nam"));
        const auto in = noiseSignal (8192);
        std::vector<float> l (in.size()), r (in.size());
        for (size_t i = 0; i < in.size(); i += (size_t) block)
            rig.engine.process (flatCapture(), in.data() + i, nullptr, l.data() + i, r.data() + i, block);
        return l;
    };
    REQUIRE (render (2048) == render (128));
}

TEST_CASE ("a capture posted during a crossfade still arrives", "[amp][review]")
{
    amp::AmpSlot slot;
    slot.prepare (48000);
    slot.captures().post (example ("wavenet.nam"));
    const auto in = noiseSignal (48000);
    auto b = example ("lstm.nam");
    auto c = example ("wavenet.nam");
    runSlot (slot, flatCapture(), in, [&] (size_t i)
    {
        if (i == 4800) slot.captures().post (std::move (b));
        if (i == 4800 + 160) slot.captures().post (std::move (c)); // B is still fading in
    });
    REQUIRE (slot.playing() != nullptr);
    REQUIRE (slot.playing()->info().name != "Test LSTM");
}

TEST_CASE ("unload during a crossfade still unloads", "[amp][review]")
{
    amp::AmpSlot slot;
    slot.prepare (48000);
    slot.captures().post (example ("wavenet.nam"));
    const auto in = noiseSignal (48000);
    auto b = example ("lstm.nam");
    const auto out = runSlot (slot, flatCapture(), in, [&] (size_t i)
    {
        if (i == 4800) slot.captures().post (std::move (b));
        if (i == 4800 + 160) slot.unload();
    });
    REQUIRE (slot.playing() == nullptr);
    REQUIRE (std::equal (out.end() - 480, out.end(), in.end() - 480)); // dry again
}

TEST_CASE ("a capture renders the same in whole blocks and in 16-sample chunks", "[amp][block]")
{
    for (const char* name : { "wavenet.nam", "A2.nam" })
    {
        auto render = [&] (int block)
        {
            TestRig rig;
            rig.engine.prepare (48000);
            rig.engine.amp().captures().post (example (name));
            const auto in = noiseSignal (24000);
            std::vector<float> l (in.size()), r (in.size());
            auto v = flatCapture();
            for (size_t i = 0; i < in.size(); i += (size_t) block)
            {
                // Knobs move every 240 samples in both runs, so the per-chunk coefficients are exercised.
                const float t = (float) (i / 240 * 240);
                v[Gain] = 50.0f + 30.0f * std::sin (t * 0.0005f);
                v[Treble] = 6.0f * std::cos (t * 0.0003f);
                rig.engine.process (v, in.data() + i, nullptr, l.data() + i, r.data() + i,
                                    (int) std::min<size_t> ((size_t) block, in.size() - i));
            }
            return l;
        };
        const auto chunked = render (16), whole = render (240);
        double e = 0, p = 0;
        for (size_t i = 2400; i < chunked.size(); ++i) // after the first crossfade
        {
            e += ((double) whole[i] - chunked[i]) * ((double) whole[i] - chunked[i]);
            p += (double) chunked[i] * chunked[i];
        }
        INFO (name);
        REQUIRE (10 * std::log10 (e / p + 1e-30) < -80);
    }
}
