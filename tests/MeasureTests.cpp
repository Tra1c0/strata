// Measurements for the phase reports. Hidden: StrataTests "[.measure]"
#include "EngineHarness.h"
#include "TestAudio.h"
#include "amp/AmpSlot.h"

#include <NAM/dsp.h>
#include <NAM/get_dsp.h>

#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <complex>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace strata;

namespace
{
std::string readExample (const char* name)
{
    std::ifstream f (std::filesystem::path (STRATA_NAM_EXAMPLES) / name, std::ios::binary);
    std::stringstream s;
    s << f.rdbuf();
    return s.str();
}

// Third-octave band levels (dB) from 100 Hz to 10 kHz, by direct DFT power summation.
std::vector<double> bands (const std::vector<float>& x, double sr)
{
    const size_t n = 1 << 15;
    std::vector<double> power (n / 2, 0.0);
    int frames = 0;
    for (size_t start = 0; start + n <= x.size(); start += n / 2, ++frames)
    {
        std::vector<std::complex<double>> a (n);
        for (size_t i = 0; i < n; ++i)
            a[i] = x[start + i] * (0.5 - 0.5 * std::cos (2 * M_PI * (double) i / (double) n));
        // iterative radix-2 FFT
        for (size_t i = 1, j = 0; i < n; ++i)
        {
            size_t bit = n >> 1;
            for (; j & bit; bit >>= 1) j ^= bit;
            j ^= bit;
            if (i < j) std::swap (a[i], a[j]);
        }
        for (size_t len = 2; len <= n; len <<= 1)
        {
            const auto w = std::polar (1.0, -2 * M_PI / (double) len);
            for (size_t i = 0; i < n; i += len)
            {
                std::complex<double> wk (1);
                for (size_t k = 0; k < len / 2; ++k, wk *= w)
                {
                    const auto u = a[i + k], v = a[i + k + len / 2] * wk;
                    a[i + k] = u + v;
                    a[i + k + len / 2] = u - v;
                }
            }
        }
        for (size_t k = 0; k < n / 2; ++k)
            power[k] += std::norm (a[k]);
    }
    std::vector<double> out;
    for (double fc = 100; fc <= 10001; fc *= std::pow (2.0, 1.0 / 3))
    {
        double sum = 1e-30;
        for (size_t k = 1; k < n / 2; ++k)
        {
            const double f = (double) k * sr / (double) n;
            if (f >= fc / std::pow (2.0, 1.0 / 6) && f < fc * std::pow (2.0, 1.0 / 6))
                sum += power[k];
        }
        out.push_back (10 * std::log10 (sum));
    }
    return out;
}

std::vector<float> renderLeft (const Values& v, const std::vector<float>& in, const std::string* captureText)
{
    TestRig rig;
    rig.engine.prepare (48000);
    if (captureText != nullptr)
    {
        std::string error;
        rig.engine.amp().captures().post (amp::Capture::load (*captureText, 48000, amp::Quality::Full, 0, error));
    }
    std::vector<float> l (in.size()), r (in.size());
    for (size_t i = 0; i + 128 <= in.size(); i += 128)
        rig.engine.process (v, in.data() + i, nullptr, l.data() + i, r.data() + i, 128);
    return l;
}
} // namespace

TEST_CASE ("FX1 audibility behind the amp", "[.measure]")
{
    const auto phrase = loadPhrase();
    const auto a1 = readExample ("wavenet_a1_standard.nam");
    const auto clean = readExample ("lstm.nam");
    struct Case { const char* label; const std::string* capture; bool solo; bool boost; float gain; };
    const Case cases[] = {
        { "prototype amp, boost on", nullptr, false, true, 53 },
        { "prototype amp, boost off", nullptr, false, false, 53 },
        { "A1 capture, boost on", &a1, false, true, 50 },
        { "A1 capture, boost off", &a1, false, false, 50 },
        { "A1 capture, boost off, -10 dB", &a1, false, false, 25 },
        { "clean LSTM capture", &clean, false, false, 50 },
        { "DI solo (behind FX1)", nullptr, true, true, 53 },
    };
    for (const auto& c : cases)
    {
        auto v = defaults();
        v[Enhance] = 1;
        v[Solo] = c.solo ? 1.0f : 0.0f;
        v[Boost] = c.boost ? 1.0f : 0.0f;
        v[Gain] = c.gain;
        if (c.capture != nullptr)
        {
            v[Model] = (float) amp::CaptureModel;
            v[Bass] = v[Mid] = v[Treble] = v[Presence] = v[Master] = 0;
        }
        auto a = v, b = v;
        a[Target] = 1;
        b[Target] = 6;
        const auto ba = bands (renderLeft (a, phrase, c.capture), 48000), bb = bands (renderLeft (b, phrase, c.capture), 48000);
        double maxDiff = 0, meanDiff = 0;
        for (size_t k = 0; k < ba.size(); ++k)
        {
            maxDiff = std::max (maxDiff, std::abs (ba[k] - bb[k]));
            meanDiff += std::abs (ba[k] - bb[k]) / (double) ba.size();
        }
        std::printf ("%-32s target 1 vs 6: max %.1f dB, mean %.1f dB (third-octave 100 Hz - 10 kHz)\n", c.label, maxDiff, meanDiff);
    }
}

TEST_CASE ("NAM cost in 16-sample chunks", "[.measure]")
{
    for (const char* name : { "wavenet_a1_standard.nam", "A2.nam", "lstm.nam" })
    {
        auto time = [&] (int block)
        {
            auto dsp = nam::get_dsp (std::filesystem::path (STRATA_NAM_EXAMPLES) / name);
            dsp->ResetAndPrewarm (48000, block);
            std::vector<float> in (48000 * 10), out (in.size());
            for (size_t i = 0; i < in.size(); ++i)
                in[i] = 0.1f * (float) std::sin ((double) i * 0.03);
            const auto t0 = std::chrono::steady_clock::now();
            for (size_t i = 0; i + (size_t) block <= in.size(); i += (size_t) block)
            {
                float* ins[1] = { in.data() + i };
                float* outs[1] = { out.data() + i };
                dsp->process (ins, outs, block);
            }
            return std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        };
        const double t16 = time (16), t128 = time (128);
        std::printf ("%-26s 10 s audio: %.3f s in 16-sample chunks, %.3f s in 128 blocks (+%.0f %%), %.1f %% of one core\n",
                     name, t16, t128, 100 * (t16 / t128 - 1), 100 * t16 / 10);
    }
}
