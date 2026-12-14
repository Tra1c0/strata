#include "eq/EqStage.h"

#include <algorithm>
#include <cmath>

namespace strata::eq
{
namespace
{
// Level of the low band (after the band-pass) where the CHUG band starts to cut, and how much it
// cuts per dB above: 3:1 downward compression of that band.
constexpr float thresholdDb = -30.0f;
constexpr float slope = 2.0f / 3.0f;
} // namespace

void EqStage::prepare (float sampleRate)
{
    sr = sampleRate;
    bands.prepare (sampleRate);
    graphic.prepare (sampleRate);
    detectHP = detectLP = bell[0] = bell[1] = legacy::Biquad {};
    env = cutDb = 0;
    attack = 1.0f - std::exp (-1.0f / (0.004f * sr));
    release = 1.0f - std::exp (-1.0f / (0.090f * sr));
}

void EqStage::configure (const Values& v)
{
    bands.configure (v);
    graphic.configure (v);
    depth = v[Chug];
    freq = v[ChugFreq];
    if (v[Equalizer] < 0.5f || depth <= 0.0f)
    {
        detectHP = detectLP = bell[0] = bell[1] = legacy::Biquad {};
        return;
    }
    // Band-pass detector around the CHUG frequency (half an octave each side).
    detectHP.high (freq * 0.7f, sr);
    detectLP.low (freq * 1.4f, sr);
}

void EqStage::process (Chunk& chunk, const Values& v)
{
    bands.process (chunk, v);
    if (v[Equalizer] < 0.5f)
    {
        cutDb = env = 0;
        return;
    }
    graphic.process (chunk);
    if (depth <= 0.0f)
    {
        cutDb = 0;
        env = 0;
        return;
    }
    // Detector on the mid signal, then one bell setting per chunk (16 samples).
    for (int i = 0; i < chunk.n; ++i)
    {
        const float low = detectLP.tick (detectHP.tick (0.5f * (chunk.ch[0][i] + chunk.ch[1][i])));
        const float a = std::abs (low);
        env += (a - env) * (a > env ? attack : release);
    }
    const float levelDb = 20.0f * std::log10 (env + 1.0e-9f);
    cutDb = std::clamp ((levelDb - thresholdDb) * slope, 0.0f, depth);
    for (int c = 0; c < 2; ++c)
    {
        bell[c].set (freq, 1.0f, -cutDb, sr);
        for (int i = 0; i < chunk.n; ++i)
            chunk.ch[c][i] = bell[c].tick (chunk.ch[c][i]);
    }
}
} // namespace strata::eq
