#include "amp/Capture.h"
#include "core/Module.h"

#include <NAM/dsp.h>
#include <NAM/get_dsp.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <filesystem>
#include <fstream>
#include <random>
#include <sstream>
#include <vector>

using namespace strata;

namespace
{
std::filesystem::path example (const char* name)
{
    return std::filesystem::path (STRATA_NAM_EXAMPLES) / name;
}

std::string readText (const std::filesystem::path& p)
{
    std::ifstream f (p, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

std::vector<float> noise (int n, float rms, unsigned seed = 7)
{
    std::mt19937 gen (seed);
    std::normal_distribution<float> d (0.0f, rms);
    std::vector<float> x ((size_t) n);
    for (auto& v : x)
        v = d (gen);
    return x;
}

std::vector<float> runCapture (amp::Capture& c, const std::vector<float>& in)
{
    std::vector<float> out (in.size());
    for (size_t i = 0; i < in.size(); i += ChunkSize)
    {
        const int n = (int) std::min<size_t> (ChunkSize, in.size() - i);
        c.process (in.data() + i, out.data() + i, n);
    }
    return out;
}

double errorDb (const std::vector<float>& ours, const std::vector<float>& ref)
{
    double e = 0, r = 0;
    for (size_t i = 0; i < ref.size(); ++i)
    {
        e += ((double) ours[i] - ref[i]) * ((double) ours[i] - ref[i]);
        r += (double) ref[i] * ref[i];
    }
    return 10 * std::log10 (std::max (e, 1e-30) / std::max (r, 1e-30));
}

std::unique_ptr<amp::Capture> loadExample (const char* name, double rate = 48000, amp::Quality q = amp::Quality::Full)
{
    std::string error;
    auto c = amp::Capture::load (readText (example (name)), rate, q, 0.0, error);
    INFO (error);
    REQUIRE (c != nullptr);
    return c;
}
} // namespace

TEST_CASE ("NAM core loads the example LSTM", "[capture]")
{
    auto dsp = nam::get_dsp (example ("lstm.nam"));
    REQUIRE (dsp != nullptr);
    REQUIRE (dsp->GetExpectedSampleRate() > 0);
}

TEST_CASE ("capture matches the NAM reference runtime", "[capture]")
{
    for (const char* name : { "wavenet.nam", "lstm.nam", "wavenet_a1_standard.nam", "A2.nam" })
    {
        INFO (name);
        auto ref = nam::get_dsp (example (name));
        const double rate = ref->GetExpectedSampleRate() > 0 ? ref->GetExpectedSampleRate() : 48000.0;
        const auto in = noise (48000, 0.1f);

        std::vector<float> expected (in.size());
        ref->ResetAndPrewarm (rate, (int) in.size());
        std::vector<float> x = in;
        float* ins[1] = { x.data() };
        float* outs[1] = { expected.data() };
        ref->process (ins, outs, (int) in.size());

        auto c = loadExample (name, rate);
        REQUIRE (c->latency() == 0);
        auto ours = runCapture (*c, in);
        for (auto& v : ours)
            v /= c->outputGain();
        REQUIRE (errorDb (ours, expected) < -80.0);
    }
}

TEST_CASE ("capture reports metadata", "[capture]")
{
    auto c = loadExample ("lstm.nam");
    REQUIRE (c->info().name == "Test LSTM");
    REQUIRE (c->info().hasLoudness);
    REQUIRE (std::abs (c->outputGain() - (float) std::pow (10.0, (-18.0 - c->info().loudness) / 20.0)) < 1e-6f);
    REQUIRE (c->info().hasInputLevel);
    REQUIRE (std::abs (c->info().inputLevelDbu - 18.3) < 1e-5);
    REQUIRE_FALSE (c->info().cabIncluded);
}

TEST_CASE ("gear type decides about the cab", "[capture]")
{
    for (const char* t : { "full-rig", "amp-cab", "amp_cab", "amp_pedal_cab" })
        REQUIRE (amp::isCabIncluded (t));
    for (const char* t : { "amp", "pedal", "", "Full-Rig" })
        REQUIRE_FALSE (amp::isCabIncluded (t));
}

TEST_CASE ("capture resamples a foreign rate", "[capture]")
{
    auto c = loadExample ("lstm.nam", 44100);
    REQUIRE (c->hostRate() == 44100);
    REQUIRE (c->latency() > 0);

    constexpr int n = 44100;
    std::vector<float> in (n);
    for (int i = 0; i < n; ++i)
        in[(size_t) i] = 0.05f * (float) std::sin (2 * M_PI * 1000.0 * i / 44100.0);
    const auto out = runCapture (*c, in);

    int crossings = 0;
    for (int i = n / 2 + 1; i < n; ++i)
    {
        REQUIRE (std::isfinite (out[(size_t) i]));
        if ((out[(size_t) i - 1] < 0) != (out[(size_t) i] < 0))
            ++crossings;
    }
    // 0.5 s of 1 kHz: 1000 zero crossings.
    REQUIRE (crossings > 990);
    REQUIRE (crossings < 1010);
}

// A copy of a capture with `extra` weights added (or removed when negative), another architecture
// name, or no config at all: an incomplete or mismatched model must be refused, never read past its end.
static std::string withWeights (const std::string& text, int extra, const char* architecture = "WaveNet",
                                bool dropConfig = false)
{
    auto j = nlohmann::json::parse (text);
    auto& w = j["weights"];
    if (extra < 0)
        w.erase (w.end() + extra, w.end());
    for (int i = 0; i < extra; ++i)
        w.push_back (0.0);
    j["architecture"] = architecture;
    if (dropConfig)
        j.erase ("config");
    return j.dump();
}

TEST_CASE ("broken captures are rejected", "[capture]")
{
    auto text = readText (example ("lstm.nam"));
    auto future = text;
    future.replace (future.find ("\"0.5.4\""), 7, "\"9.0.0\"");
    const std::string inputs[] = {
        "", "{}", "not json", "[1,2,3]", text.substr (0, text.size() / 2), future,
        R"({"version":"0.5.4","architecture":"LSTM","config":{"num_layers":1,"input_size":1,"hidden_size":3},"weights":[0.1,0.2]})",
        withWeights (readText (example ("wavenet.nam")), -10), withWeights (readText (example ("wavenet.nam")), 10),
        withWeights (readText (example ("wavenet.nam")), 0, "NotAnArchitecture"),
        withWeights (readText (example ("wavenet.nam")), 0, "WaveNet", true),
    };
    for (const auto& s : inputs)
    {
        std::string error;
        INFO (s.substr (0, 60));
        REQUIRE (amp::Capture::load (s, 48000, amp::Quality::Full, 0, error) == nullptr);
        REQUIRE_FALSE (error.empty());
    }
}

TEST_CASE ("slimmable capture switches quality", "[capture]")
{
    auto full = loadExample ("slimmable_container.nam", 48000, amp::Quality::Full);
    auto lite = loadExample ("slimmable_container.nam", 48000, amp::Quality::Lite);
    REQUIRE (full->info().slimmable);
    REQUIRE (lite->quality() == amp::Quality::Lite);
    const auto in = noise (4800, 0.1f);
    REQUIRE (errorDb (runCapture (*full, in), runCapture (*lite, in)) > -60.0);
}

TEST_CASE ("calibration offsets the input", "[capture]")
{
    amp::CaptureInfo info;
    REQUIRE (amp::calibrationDb (info, true, 12) == 0);
    info.hasInputLevel = true;
    info.inputLevelDbu = 18.3;
    REQUIRE (std::abs (amp::calibrationDb (info, true, 12) - (12 - 18.3)) < 1e-12);
    REQUIRE (amp::calibrationDb (info, false, 12) == 0);
}
