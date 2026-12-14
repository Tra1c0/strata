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

TEST_CASE ("a capture says whether its file names what it contains", "[amp]")
{
    auto text = readExample ("lstm.nam");
    REQUIRE (example ("lstm.nam")->info().gearKnown);
    REQUIRE_FALSE (example ("lstm.nam")->info().cabIncluded);
    const auto at = text.find ("\"gear_type\": \"amp\"");
    REQUIRE (at != std::string::npos);
    text.replace (at, 18, "\"gear_tipo\": \"amp\"");
    const auto unnamed = capture (text);
    REQUIRE (unnamed != nullptr);
    REQUIRE_FALSE (unnamed->info().gearKnown);
    REQUIRE_FALSE (unnamed->info().cabIncluded);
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

// ------------------------------------------------------------------ amp switch in capture mode (P0)
namespace
{
struct Stereo
{
    std::vector<float> l, r;
};

// Two clearly different channels: noise on the left, a 220 Hz tone on the right.
Stereo stereoInput (int n)
{
    Stereo s { noiseSignal (n, 0.08f), std::vector<float> ((size_t) n) };
    for (int i = 0; i < n; ++i)
        s.r[(size_t) i] = 0.12f * (float) std::sin (2 * M_PI * 220.0 * i / 48000.0);
    return s;
}

// Runs the slot over both channels in host blocks of `block` samples, through processBlock with the
// engine's 16-sample grid (block <= BlockSize), or chunk by chunk when block == 0.
template <class F>
Stereo runStereo (amp::AmpSlot& slot, const Stereo& in, int block, F values)
{
    Stereo out = in;
    const int n = (int) in.l.size();
    std::vector<float> detector ((size_t) BlockSize, 0.0f);
    std::vector<Values> snapshots (ChunkPlan::maxChunks);
    for (int pos = 0; pos < n;)
    {
        const int len = std::min (block == 0 ? ChunkSize : block, n - pos);
        ChunkPlan plan;
        for (int done = 0; done < len;)
        {
            const int k = plan.count++;
            const int part = std::min (ChunkSize, len - done);
            snapshots[(size_t) k] = values (pos + done);
            plan.values[k] = &snapshots[(size_t) k];
            plan.reconfigure[k] = true;
            plan.len[k] = part;
            done += part;
        }
        slot.processBlock (out.l.data() + pos, out.r.data() + pos, detector.data(), plan);
        pos += len;
    }
    return out;
}

Stereo runStereo (amp::AmpSlot& slot, const Stereo& in, int block, const Values& v)
{
    return runStereo (slot, in, block, [&] (int) { return v; });
}

// The input delayed by `latency` samples (zeros before).
std::vector<float> delayed (const std::vector<float>& x, int latency)
{
    std::vector<float> y (x.size(), 0.0f);
    for (size_t i = (size_t) latency; i < x.size(); ++i)
        y[i] = x[i - (size_t) latency];
    return y;
}

bool sameAfter (const std::vector<float>& a, const std::vector<float>& b, size_t from)
{
    return std::equal (a.begin() + (long) from, a.end(), b.begin() + (long) from);
}
} // namespace

TEST_CASE ("amp switched off passes both channels dry while a capture is loaded", "[amp][head]")
{
    for (int block : { 0, 32, 64, 128, 256 })
    {
        INFO ("block " << block);
        amp::AmpSlot slot;
        slot.prepare (48000);
        slot.captures().post (example ("wavenet.nam"));
        auto v = flatCapture();
        v[Head] = 0;
        const auto in = stereoInput (9600);
        const auto out = runStereo (slot, in, block, v);
        REQUIRE (slot.playing() != nullptr);
        REQUIRE (sameAfter (out.l, in.l, 2400)); // after the capture's fade-in
        REQUIRE (sameAfter (out.r, in.r, 2400));
    }
}

TEST_CASE ("without a capture both channels pass unchanged", "[amp][head]")
{
    amp::AmpSlot slot;
    slot.prepare (48000);
    const auto in = stereoInput (960);
    const auto out = runStereo (slot, in, 128, flatCapture());
    REQUIRE (out.l == in.l);
    REQUIRE (out.r == in.r);
}

TEST_CASE ("amp off keeps the capture's latency at other host rates", "[amp][head]")
{
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 32, 64, 128, 256 })
        {
            INFO ("rate " << rate << ", block " << block);
            amp::AmpSlot slot;
            slot.prepare ((float) rate);
            auto c = example ("wavenet.nam", rate);
            const int latency = c->latency();
            if (rate != 48000.0)
                REQUIRE (latency > 0);
            slot.captures().post (std::move (c));
            auto v = flatCapture();
            v[Head] = 0;
            const auto in = stereoInput (12000);
            const auto out = runStereo (slot, in, block, v);
            // Amp off must not change the plugin's latency: the dry signal is delayed like the capture.
            REQUIRE (sameAfter (out.l, delayed (in.l, latency), 4000));
            REQUIRE (sameAfter (out.r, delayed (in.r, latency), 4000));
        }
}

TEST_CASE ("through the whole engine, amp off with a capture is the dry input delayed by its latency", "[amp][head]")
{
    // Host blocks above the engine's 256-sample block are split inside the engine.
    for (double rate : { 44100.0, 48000.0, 96000.0 })
        for (int block : { 32, 64, 128, 512 })
        {
            INFO ("rate " << rate << ", block " << block);
            TestRig rig;
            rig.engine.prepare ((float) rate);
            auto c = example ("wavenet.nam", rate);
            const int latency = c->latency();
            rig.engine.amp().captures().post (std::move (c));
            auto v = flatCapture();
            v[Head] = 0;
            v[Enhance] = v[Pedals] = v[Speaker] = v[Equalizer] = v[Post] = 0;
            v[Input] = v[Output] = 0;
            const auto in = noiseSignal (12288, 0.08f);
            std::vector<float> l (in.size()), r (in.size());
            for (size_t i = 0; i < in.size(); i += (size_t) block)
                rig.engine.process (v, in.data() + i, nullptr, l.data() + i, r.data() + i,
                                    (int) std::min<size_t> ((size_t) block, in.size() - i));
            REQUIRE (sameAfter (l, delayed (in, latency), 4000));
            REQUIRE (sameAfter (r, delayed (in, latency), 4000));
        }
}

TEST_CASE ("switching the amp off and on in capture mode is smooth and exact", "[amp][head]")
{
    std::vector<float> tone (48000);
    for (size_t i = 0; i < tone.size(); ++i)
        tone[i] = 0.1f * (float) std::sin (2 * M_PI * 110.0 * (double) i / 48000.0);
    const Stereo in { tone, tone };

    auto steadyStep = [&] (float head)
    {
        amp::AmpSlot s;
        s.prepare (48000);
        s.captures().post (example ("wavenet.nam"));
        auto v = flatCapture();
        v[Head] = head;
        return maxStep (runStereo (s, in, 128, v).l, 4000);
    };
    const float limit = 2 * std::max (steadyStep (1), steadyStep (0));

    for (int block : { 0, 128 })
    {
        INFO ("block " << block);
        amp::AmpSlot slot;
        slot.prepare (48000);
        slot.captures().post (example ("wavenet.nam"));
        auto on = flatCapture(), off = on;
        off[Head] = 0;
        const auto out = runStereo (slot, in, block, [&] (int i) { return i >= 16000 && i < 32000 ? off : on; });
        REQUIRE (maxStep (out.l, 4000) <= limit);
        REQUIRE (maxStep (out.r, 4000) <= limit);
        // Once the switch has faded, amp off is exactly dry and amp on is exactly the capture again.
        REQUIRE (std::equal (out.l.begin() + 20000, out.l.begin() + 32000, in.l.begin() + 20000));
        amp::AmpSlot ref;
        ref.prepare (48000);
        ref.captures().post (example ("wavenet.nam"));
        const auto expected = runStereo (ref, in, block, on);
        REQUIRE (std::equal (out.l.begin() + 36000, out.l.end(), expected.l.begin() + 36000));
    }
}

TEST_CASE ("a capture changed while the amp is off plays when it is switched on", "[amp][head]")
{
    amp::AmpSlot slot;
    slot.prepare (48000);
    slot.captures().post (example ("wavenet.nam"));
    auto on = flatCapture(), off = on;
    off[Head] = 0;
    auto second = example ("lstm.nam");
    const auto in = stereoInput (24000);
    const auto out = runStereo (slot, in, 128, [&] (int i)
    {
        if (i == 6016)
            slot.captures().post (std::move (second));
        return i < 12032 ? off : on;
    });
    REQUIRE (slot.playing() != nullptr);
    REQUIRE (slot.playing()->info().name == "Test LSTM");
    REQUIRE (sameAfter (std::vector<float> (out.l.begin(), out.l.begin() + 12000),
                        std::vector<float> (in.l.begin(), in.l.begin() + 12000), 9000)); // still dry
    REQUIRE (! std::equal (out.l.begin() + 16000, out.l.end(), in.l.begin() + 16000)); // the new capture plays
    for (float x : out.l)
        REQUIRE (std::isfinite (x));
}

TEST_CASE ("amp off with a full-rig capture keeps the cab", "[amp][head]")
{
    auto text = readExample ("lstm.nam");
    const auto at = text.find ("\"gear_type\": \"amp\"");
    REQUIRE (at != std::string::npos);
    text.replace (at, 18, "\"gear_type\": \"full-rig\"");

    auto render = [&] (float cabinet)
    {
        TestRig rig;
        rig.engine.prepare (48000);
        rig.engine.amp().captures().post (capture (text));
        auto v = flatCapture();
        v[Head] = 0;
        v[Cabinet] = cabinet;
        const auto in = noiseSignal (4864);
        std::vector<float> l (in.size()), r (in.size());
        for (size_t i = 0; i < in.size(); i += 128)
            rig.engine.process (v, in.data() + i, nullptr, l.data() + i, r.data() + i, 128);
        return l;
    };
    // No amp, so no cabinet from the capture: the cab stage plays and its model matters.
    REQUIRE (render (0) != render (1));
}

TEST_CASE ("the guitar on input 2 reaches the chain when selected", "[amp][input]")
{
    auto render = [] (int channel)
    {
        TestRig rig;
        rig.engine.prepare (48000);
        rig.engine.setInputChannel (channel);
        const auto guitar = noiseSignal (4864, 0.1f); // a whole number of 128-sample blocks
        const std::vector<float> silent (guitar.size(), 0.0f);
        auto v = defaults();
        v[Gate] = 0;
        std::vector<float> l (guitar.size()), r (guitar.size());
        for (size_t i = 0; i < guitar.size(); i += 128)
            rig.engine.process (v, silent.data() + i, guitar.data() + i, l.data() + i, r.data() + i, 128);
        double e = 0;
        for (size_t i = 2400; i < l.size(); ++i) e += (double) l[i] * l[i] + (double) r[i] * r[i];
        return e;
    };
    REQUIRE (render (0) < 1.0e-12); // input 1 is silent
    REQUIRE (render (1) > 1.0e-3);
}

TEST_CASE ("bypass keeps the original stereo input whatever input is selected", "[amp][input]")
{
    TestRig rig;
    rig.engine.prepare (48000);
    rig.engine.setInputChannel (1);
    const auto in = stereoInput (1024);
    auto v = defaults();
    v[Bypass] = 1;
    std::vector<float> l (in.l.size()), r (in.r.size());
    for (size_t i = 0; i < in.l.size(); i += 128)
        rig.engine.process (v, in.l.data() + i, in.r.data() + i, l.data() + i, r.data() + i, 128);
    REQUIRE (l == in.l);
    REQUIRE (r == in.r);
}

TEST_CASE ("what a capture contains can be set against its file", "[amp][head]")
{
    // The example capture says "amp": by default the cab plays; set to full rig, the cab is skipped.
    auto render = [&] (int mode, float cabinet)
    {
        TestRig rig;
        rig.engine.prepare (48000);
        rig.engine.amp().captures().post (example ("lstm.nam"));
        rig.engine.amp().setCabOverride (mode);
        auto v = flatCapture();
        v[Cabinet] = cabinet;
        const auto in = noiseSignal (4864);
        std::vector<float> l (in.size()), r (in.size());
        for (size_t i = 0; i < in.size(); i += 128)
            rig.engine.process (v, in.data() + i, nullptr, l.data() + i, r.data() + i, 128);
        return l;
    };
    REQUIRE (render (0, 0) != render (0, 1)); // file says amp: cab plays
    REQUIRE (render (1, 0) != render (1, 1)); // amp only: cab plays
    REQUIRE (render (2, 0) == render (2, 1)); // full rig: cab skipped
}

TEST_CASE ("a capture arriving or leaving at a foreign rate does not click while the amp is off", "[amp][head]")
{
    // At 44.1 kHz the capture is resampled and has latency; the dry tap must glide to it, not jump.
    const double rate = 44100;
    std::vector<float> tone (32768);
    for (size_t i = 0; i < tone.size(); ++i)
        tone[i] = 0.3f * (float) std::sin (2 * M_PI * 200.0 * (double) i / rate);
    const Stereo in { tone, tone };
    amp::AmpSlot slot;
    slot.prepare ((float) rate);
    auto first = example ("wavenet.nam", rate);
    REQUIRE (first->latency() > 0);
    auto v = flatCapture();
    v[Head] = 0;
    const auto out = runStereo (slot, in, 128, [&] (int i)
    {
        if (i == 8192)
            slot.captures().post (std::move (first));
        if (i == 20480)
            slot.unload();
        return v;
    });
    const float steady = maxStep (tone, 1);
    REQUIRE (maxStep (out.l, 1) <= 1.5f * steady);
    REQUIRE (maxStep (out.r, 1) <= 1.5f * steady);
}

TEST_CASE ("switching the amp with a full-rig capture fades the cab in and out", "[amp][head]")
{
    auto text = readExample ("lstm.nam");
    const auto at = text.find ("\"gear_type\": \"amp\"");
    REQUIRE (at != std::string::npos);
    text.replace (at, 18, "\"gear_type\": \"full-rig\"");
    std::vector<float> tone (48000);
    for (size_t i = 0; i < tone.size(); ++i)
        tone[i] = 0.1f * (float) std::sin (2 * M_PI * 110.0 * (double) i / 48000.0);

    // head(i) gives the switch position at sample i; cabMode overrides what the capture contains.
    auto render = [&] (auto head, int cabMode)
    {
        TestRig rig;
        rig.engine.prepare (48000);
        rig.engine.amp().captures().post (capture (text));
        rig.engine.amp().setCabOverride (cabMode);
        auto v = flatCapture();
        v[Enhance] = v[Pedals] = v[Equalizer] = v[Post] = 0;
        v[Output] = 0;
        std::vector<float> l (tone.size()), r (tone.size());
        for (size_t i = 0; i < tone.size(); i += 128)
        {
            v[Head] = head (i);
            rig.engine.process (v, tone.data() + i, nullptr, l.data() + i, r.data() + i, 128);
        }
        return l;
    };
    const float on = maxStep (render ([] (size_t) { return 1.0f; }, 0), 4000);
    const float off = maxStep (render ([] (size_t) { return 0.0f; }, 0), 4000);
    const float limit = 2 * std::max (on, off);
    const auto toggled = render ([] (size_t i) { return i >= 16000 && i < 32000 ? 0.0f : 1.0f; }, 0);
    REQUIRE (maxStep (toggled, 4000) <= limit);

    // Changing what the capture contains while it plays fades as well.
    TestRig rig;
    rig.engine.prepare (48000);
    rig.engine.amp().captures().post (capture (text));
    auto v = flatCapture();
    v[Enhance] = v[Pedals] = v[Equalizer] = v[Post] = 0;
    v[Output] = 0;
    std::vector<float> l (tone.size()), r (tone.size());
    for (size_t i = 0; i < tone.size(); i += 128)
    {
        if (i == 16000) rig.engine.amp().setCabOverride (1);
        if (i == 32000) rig.engine.amp().setCabOverride (0);
        rig.engine.process (v, tone.data() + i, nullptr, l.data() + i, r.data() + i, 128);
    }
    const float amponly = maxStep (render ([] (size_t) { return 1.0f; }, 1), 4000);
    REQUIRE (maxStep (l, 4000) <= 2 * std::max (on, amponly));
}

TEST_CASE ("Gen 2 controls cannot leak into a bypassed NAM or bypass the cabinet twice", "[amp][head][gen2]")
{
    const auto guitar = noiseSignal (16384, .04f);
    for (int cab : { 1, 2 })
    {
        std::vector<float> outputs[2];
        for (int on : { 0, 1 })
        {
            TestRig rig;
            rig.engine.prepare (48000);
            rig.engine.amp().captures().post (example ("wavenet.nam"));
            rig.engine.amp().setCabOverride (cab);
            auto v = flatCapture();
            v[Head] = (float) on;
            v[Enhance] = v[Pedals] = v[Equalizer] = v[Post] = 0;
            v[AmpGen2] = v[CabGen2] = 1;
            v[AmpDamping] = v[AmpImpact] = 85;
            v[AmpResonance] = 4;
            std::array<std::vector<float>, 5> taps;
            rig.engine.setTap ([] (void* context, Engine::Tap point, const float* l, const float*, int n)
            {
                auto& dest = (*static_cast<decltype (taps)*> (context))[(size_t) point];
                dest.insert (dest.end(), l, l + n);
            }, &taps);
            outputs[on].resize (guitar.size());
            rig.engine.process (v, guitar.data(), nullptr, outputs[on].data(), nullptr, (int) guitar.size());
            const auto& pre = taps[(size_t) Engine::Tap::Fx2];
            const auto& head = taps[(size_t) Engine::Tap::Amp];
            const auto& speaker = taps[(size_t) Engine::Tap::Cab];
            REQUIRE (head.size() == guitar.size());
            REQUIRE (sameAfter (pre, head, 4096) == (on == 0));
            REQUIRE (sameAfter (head, speaker, 4096) == (on == 1 && cab == 2));
        }
        REQUIRE (rmsDelta (outputs[0], outputs[1]) > 1.e-4f);
    }
}

TEST_CASE ("Gen 2 gives three different heads without relying on FX or a cabinet", "[amp][gen2]")
{
    const auto input = responseInput();
    auto v = defaults();
    v[Enhance] = v[Pedals] = v[Equalizer] = v[Speaker] = v[Post] = 0;
    v[AmpGen2] = 1;
    auto normal = [] (std::vector<float> x)
    {
        double energy = 0;
        for (float a : x) energy += a * a;
        const float scale = (float) std::sqrt ((double) x.size() / energy);
        for (auto& a : x) a *= scale;
        return x;
    };
    for (float rate : { 32000.f, 44100.f, 48000.f, 96000.f, 192000.f })
    {
        std::vector<float> heads[3];
        for (int m = 0; m < 3; ++m)
        {
            v[Model] = (float) m;
            const auto raw = renderStereo (v, input, 31, rate);
            REQUIRE (maxAbsDelta (raw, renderStereo (v, input, 512, rate)) < 1.e-5f);
            heads[m] = normal (raw);
            for (int j = 0; j < m; ++j) REQUIRE (rmsDelta (heads[j], heads[m]) > .05f);
            auto old = v;
            old[AmpGen2] = 0;
            REQUIRE (rmsDelta (heads[m], normal (renderStereo (old, input, 128, rate))) > .05f);
        }
    }
}

TEST_CASE ("The G2 path is silent at rest and does not allocate in process", "[amp][gen2]")
{
    TestRig rig;
    rig.engine.prepare (48000);
    float x[512] {}, y[512] {};
    for (int i = 7; i < 10; ++i)
    {
        auto v = preset (i);
        allocations = 0;
        countAllocations = true;
        rig.engine.process (v, x, nullptr, y, nullptr, 512);
        countAllocations = false;
        REQUIRE (allocations == 0);
        for (float sample : y) REQUIRE (sample == 0.f);
    }
}
