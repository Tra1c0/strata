#include "EngineHarness.h"
#include "eq/EqStage.h"
#include "fx2/Compressor.h"
#include "fx2/Fx2Stage.h"
#include "fx2/JadeDrive.h"

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <random>

using namespace strata;

namespace
{
constexpr double Pi = 3.14159265358979323846;

std::vector<float> sine (float hz, float amp, int n, float sr = 48000)
{
    std::vector<float> x ((size_t) n);
    for (int i = 0; i < n; ++i)
        x[(size_t) i] = amp * (float) std::sin (2 * Pi * hz * i / sr);
    return x;
}

double rmsDb (const std::vector<float>& x, size_t from = 0)
{
    double e = 0;
    for (size_t i = from; i < x.size(); ++i)
        e += (double) x[i] * x[i];
    return 10 * std::log10 (e / (double) (x.size() - from) + 1e-30);
}

// Level of one frequency in a signal (single-bin DFT over the tail).
double toneDb (const std::vector<float>& x, float hz, size_t from, float sr = 48000)
{
    double re = 0, im = 0;
    for (size_t i = from; i < x.size(); ++i)
    {
        re += x[i] * std::cos (2 * Pi * hz * (double) i / sr);
        im += x[i] * std::sin (2 * Pi * hz * (double) i / sr);
    }
    return 20 * std::log10 (2 * std::sqrt (re * re + im * im) / (double) (x.size() - from) + 1e-30);
}

std::vector<float> left (const std::vector<float>& stereo) { return { stereo.begin(), stereo.begin() + (long) stereo.size() / 2 }; }
std::vector<float> right (const std::vector<float>& stereo) { return { stereo.begin() + (long) stereo.size() / 2, stereo.end() }; }
} // namespace

TEST_CASE ("compressor follows threshold and ratio", "[phase3]")
{
    fx2::Compressor c;
    c.prepare (48000);
    c.set (-30, 4, 1, 50, 0);
    // A steady tone 20 dB over the threshold ends up 15 dB lower (20 - 20 / 4).
    float l = 0, r = 0;
    for (int i = 0; i < 48000; ++i)
    {
        l = r = 0.1f; // -20 dBFS, DC is fine for the level detector
        c.tick (l, r);
    }
    REQUIRE (std::abs (c.reduction() - 7.5f) < 0.1f); // -20 is 10 dB over -30: 10 * 0.75
    c.set (-40, 4, 1, 50, 0);
    for (int i = 0; i < 48000; ++i)
    {
        l = r = 0.1f;
        c.tick (l, r);
    }
    REQUIRE (std::abs (c.reduction() - 15.0f) < 0.1f);
    REQUIRE (std::abs (20 * std::log10 (l) - (-35.0f)) < 0.1f);
}

TEST_CASE ("compressor off leaves the prototype sound", "[phase3]")
{
    auto v = preset (1);
    const auto in = responseInput();
    auto withSettings = v;
    withSettings[CompThreshold] = -50;
    withSettings[CompRatio] = 20;
    REQUIRE (renderStereo (v, in) == renderStereo (withSettings, in));
}

TEST_CASE ("compressor narrows the dynamics", "[phase3]")
{
    auto v = defaults();
    v[Head] = v[Speaker] = v[Equalizer] = v[Post] = v[Enhance] = 0;
    v[Gate] = 0;
    v[Boost] = 0;
    // A loud and a quiet burst.
    std::vector<float> in (48000, 0.0f);
    const auto loud = sine (220, 0.5f, 12000), quiet = sine (220, 0.02f, 12000);
    std::copy (loud.begin(), loud.end(), in.begin());
    std::copy (quiet.begin(), quiet.end(), in.begin() + 24000);
    auto spread = [&] (bool on)
    {
        auto w = v;
        w[CompOn] = on ? 1.f : 0.f;
        w[CompThreshold] = -40;
        w[CompRatio] = 8;
        const auto out = left (renderStereo (w, in));
        const std::vector<float> a (out.begin() + 4000, out.begin() + 12000), b (out.begin() + 28000, out.begin() + 36000);
        return rmsDb (a) - rmsDb (b);
    };
    REQUIRE (spread (false) > 26);
    REQUIRE (spread (true) < 14);
}

TEST_CASE ("jade drive pushes the mids and its tone knob is strong", "[phase3]")
{
    auto response = [] (float tone, float hz)
    {
        fx2::JadeDrive d;
        d.prepare (48000);
        d.set (0, tone, 0);
        const auto x = sine (hz, 0.001f, 24000); // small signal: the linear response
        std::vector<float> y (x.size());
        for (size_t i = 0; i < x.size(); ++i)
            y[i] = d.tick (x[i]);
        return toneDb (y, hz, 12000) - toneDb (x, hz, 12000);
    };
    // Mid hump: 1 kHz louder than 100 Hz.
    REQUIRE (response (50, 1000) - response (50, 100) > 6);
    // Tone 0 % against 100 %: at least 10 dB at 4 kHz (the prototype pedal's tone moved 0.3 dB in the chain).
    REQUIRE (response (100, 4000) - response (0, 4000) > 10);
}

TEST_CASE ("jade drive is selectable and audible in the chain", "[phase3]")
{
    auto v = preset (1);
    v[Boost] = 1;
    const auto in = responseInput();
    auto jade = v;
    jade[PedalType] = (float) fx2::JadeType;
    REQUIRE (rmsDelta (renderStereo (v, in), renderStereo (jade, in)) > 1e-3f);
    auto dark = jade, bright = jade;
    dark[Tone] = 0;
    bright[Tone] = 100;
    REQUIRE (rmsDelta (renderStereo (dark, in), renderStereo (bright, in)) > 1e-3f);
}

TEST_CASE ("chug band cuts only loud low notes", "[phase3]")
{
    auto run = [] (float amp)
    {
        eq::EqStage eqStage;
        eqStage.prepare (48000);
        auto v = defaults();
        for (int b = 0; b < 8; ++b)
            v[(size_t) (Band1 + b)] = 0;
        v[Chug] = 12;
        v[ChugFreq] = 120;
        const auto x = sine (120, amp, 24000);
        std::vector<float> l (x), r (x);
        float det[ChunkSize] {};
        for (size_t i = 0; i < x.size(); i += ChunkSize)
        {
            Chunk c { { l.data() + i, r.data() + i }, det, ChunkSize };
            eqStage.configure (v);
            eqStage.process (c, v);
        }
        return toneDb (l, 120, 12000) - toneDb (x, 120, 12000);
    };
    REQUIRE (run (0.003f) > -0.5);  // quiet (-50 dBFS): untouched
    REQUIRE (run (0.5f) < -9.0);    // loud chug: cut close to the full 12 dB
}

TEST_CASE ("doubler widens a mono guitar", "[phase3]")
{
    auto v = defaults();
    v[Head] = v[Speaker] = v[Equalizer] = v[Enhance] = v[Pedals] = 0;
    v[Reverb] = 0;
    std::mt19937 gen (4);
    std::normal_distribution<float> d (0, 0.1f);
    std::vector<float> in (48000);
    for (auto& s : in)
        s = d (gen);
    auto correlation = [&] (float amount)
    {
        auto w = v;
        w[Doubler] = amount;
        const auto out = renderStereo (w, in);
        const auto l = left (out), r = right (out);
        double lr = 0, ll = 0, rr = 0;
        for (size_t i = 4800; i < l.size(); ++i)
        {
            lr += (double) l[i] * r[i];
            ll += (double) l[i] * l[i];
            rr += (double) r[i] * r[i];
        }
        return lr / std::sqrt (ll * rr);
    };
    REQUIRE (correlation (0) > 0.999);
    REQUIRE (correlation (100) < 0.2);
}

TEST_CASE ("gate can listen to the enhanced DI", "[phase3]")
{
    // The enhancer's tightness removes a low rumble: keyed from the DI, the gate stays closed on it.
    auto v = defaults();
    v[Head] = v[Speaker] = v[Equalizer] = v[Post] = 0;
    v[Boost] = 0;
    v[Gate] = 1;
    v[Threshold] = -40;
    v[Tight] = 100;
    v[Blend] = 100;
    const auto rumble = sine (30, 0.05f, 48000); // -26 dBFS at 30 Hz
    auto level = [&] (float key)
    {
        auto w = v;
        w[GateKey] = key;
        return rmsDb (left (renderStereo (w, rumble)), 24000);
    };
    REQUIRE (level (0) - level (1) > 20);
}

TEST_CASE ("31 independent third-octave filters hit their centre gains in stereo", "[phase3][eq31]")
{
    auto values = defaults();
    for (int i = Band1; i <= Band8; ++i) values[(size_t) i] = 0;
    for (size_t i = 0; i < thirdOctaves.size(); ++i)
    {
        const auto freq = (float) thirdOctaves[i];
        const auto dry = sine (freq, .1f, 96000);
        const auto inputDb = rmsDb (dry, 48000);
        for (const float gain : { -6.f, 6.f })
        {
            CAPTURE (freq, gain);
            eq::EqStage stage;
            stage.prepare (48000);
            auto v = values;
            v[FineFirst + i] = gain;
            stage.configure (v);
            std::vector<float> l (dry), r (dry);
            for (float& x : r) x *= -.5f;
            for (size_t j = 0; j < l.size(); j += ChunkSize)
            {
                Chunk chunk { { l.data() + j, r.data() + j }, nullptr, ChunkSize };
                stage.process (chunk, v);
            }
            REQUIRE (std::abs (rmsDb (l, 48000) - inputDb - gain) < .02);
            REQUIRE (std::abs (rmsDb (r, 48000) - inputDb + 20 * std::log10 (2.) - gain) < .02);
        }
    }
}

TEST_CASE ("EQ bypass silences CHUG and both EQ banks", "[phase3][eq31]")
{
    auto v = defaults();
    v[Equalizer] = 0;
    v[Chug] = 12;
    for (size_t i = 0; i < thirdOctaves.size(); ++i) v[FineFirst + i] = 3;
    auto dry = sine (120, .5f, 24000);
    auto l = dry, r = dry;
    eq::EqStage stage;
    stage.prepare (48000);
    stage.configure (v);
    for (size_t j = 0; j < dry.size(); j += ChunkSize)
    {
        Chunk chunk { { l.data() + j, r.data() + j }, nullptr, ChunkSize };
        stage.process (chunk, v);
    }
    REQUIRE (l == dry);
    REQUIRE (r == dry);
    REQUIRE (stage.chugCut() < 1.e-6f);
}

TEST_CASE ("third-octave bank respects Nyquist and clears tails when flattened", "[phase3][eq31]")
{
    for (float rate : { 32000.f, 44100.f, 48000.f, 96000.f, 192000.f })
    {
        CAPTURE (rate);
        eq::GraphicBank bank;
        bank.prepare (rate);
        auto v = defaults();
        v[FineLast - 1] = v[FineLast] = 12;
        bank.configure (v);
        float l[ChunkSize] { 1.f }, r[ChunkSize] {};
        Chunk chunk { { l, r }, nullptr, ChunkSize };
        bank.process (chunk);
        if (rate < 40000) REQUIRE (std::abs (l[0] - 1.f) < 1.e-7f);
        else REQUIRE (l[0] > 1.01f);
        for (int i = FineFirst; i <= FineLast; ++i) v[(size_t) i] = i % 2 == 0 ? 12.f : -12.f;
        bank.configure (v);
        float peak = 0;
        for (int repeat = 0; repeat < 3000; ++repeat)
        {
            std::fill_n (l, ChunkSize, 0.f);
            bank.process (chunk);
            for (auto x : l) peak = std::isfinite (x) ? std::max (peak, std::abs (x)) : INFINITY;
        }
        REQUIRE (peak < 50);
        bank.configure (defaults());
        std::fill_n (l, ChunkSize, .25f);
        bank.process (chunk);
        for (int j = 0; j < ChunkSize; ++j)
        {
            REQUIRE (std::abs (l[j] - .25f) < 1.e-7f);
            REQUIRE (std::abs (r[j]) < 1.e-7f);
        }
    }
}
