#pragma once

#include "core/Engine.h"
#include "core/Presets.h"

#include <cmath>
#include <random>
#include <vector>

// One engine with its shared state, as the plugin owns it.
struct TestRig
{
    strata::IrExchange irs;
    strata::Tuner tuner;
    strata::Engine engine { irs, tuner };
};

// Renders mono `input` to stereo; returns L samples followed by R samples.
inline std::vector<float> renderStereo (const strata::Values& v, const std::vector<float>& input,
                                        int block = 128, float sampleRate = 48000.0f)
{
    TestRig rig;
    rig.engine.prepare (sampleRate);
    const int n = (int) input.size();
    std::vector<float> out ((size_t) n * 2);
    for (int j = 0; j < n; j += block)
    {
        const int len = std::min (block, n - j);
        rig.engine.process (v, input.data() + j, nullptr, out.data() + j, out.data() + n + j, len);
    }
    return out;
}

inline float rmsDelta (const std::vector<float>& a, const std::vector<float>& b)
{
    double sum = 0;
    for (size_t i = 0; i < a.size(); ++i)
    {
        const double d = (double) a[i] - (double) b[i];
        sum += d * d;
    }
    return (float) std::sqrt (sum / (double) a.size());
}

inline float maxAbsDelta (const std::vector<float>& a, const std::vector<float>& b)
{
    float m = 0;
    for (size_t i = 0; i < a.size(); ++i)
        m = std::max (m, std::abs (a[i] - b[i]));
    return m;
}

// Test excitation of the prototype's response test: 21120 frames of plucks, tones and noise.
inline std::vector<float> responseInput()
{
    constexpr int frames = 21120;
    std::mt19937 gen (741);
    std::vector<float> input (frames);
    for (int j = 0; j < frames; ++j)
    {
        const float t = (float) j / 48000.0f;
        const float env = t < 0.028f ? 0.24f : t < 0.158f ? 0.00065f : t < 0.23f ? 0.11f : t < 0.34f ? 0.005f : 0.065f;
        input[(size_t) j] = env * (0.48f * std::sin (290.59f * t) + 0.25f * std::sin (2070.0f * t)
                                   + 0.28f * ((float) gen() / 2147483648.0f - 1.0f));
    }
    return input;
}
