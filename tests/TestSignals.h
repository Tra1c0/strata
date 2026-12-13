#pragma once

#include <cmath>
#include <random>
#include <vector>

// Karplus-Strong pluck, like tools/dimatch/synth.py: decay = T60 in seconds, loopDamp 0..1 darkens over time.
inline std::vector<float> ksPluck (float hz, float sr, float seconds, float decay, float loopDamp, unsigned seed = 1)
{
    const int n = (int) (seconds * sr);
    const int delay = std::max (2, (int) std::round (sr / hz - 0.5f));
    std::vector<double> y ((size_t) n, 0.0);
    std::mt19937 rng (seed);
    std::uniform_real_distribution<double> u (-1.0, 1.0);
    const double g = std::pow (10.0, -3.0 / (decay * hz));
    const double c1 = 0.5 * loopDamp, c0 = 1 - c1;
    for (int i = 0; i < n; ++i)
    {
        double x = i < delay ? u (rng) : 0.0;
        double fb = 0;
        if (i - delay >= 0) fb += c0 * y[(size_t) (i - delay)];
        if (i - delay - 1 >= 0) fb += c1 * y[(size_t) (i - delay - 1)];
        y[(size_t) i] = x + g * fb;
    }
    double peak = 1e-12;
    for (double v : y) peak = std::max (peak, std::abs (v));
    std::vector<float> out ((size_t) n);
    for (int i = 0; i < n; ++i) out[(size_t) i] = (float) (y[(size_t) i] / peak * 0.5);
    return out;
}

// Decay slope (dB/s) of a band, measured from `from` seconds for `length` seconds, 10 ms frames.
template <typename Filter>
inline double bandDecay (const std::vector<float>& x, float sr, Filter band, double from = 0.1, double length = 1.0)
{
    std::vector<double> level;
    const int frame = (int) (0.01 * sr);
    double acc = 0;
    int count = 0;
    for (size_t i = 0; i < x.size(); ++i)
    {
        const double y = band.tick (x[i]);
        if (i < (size_t) (from * sr) || i >= (size_t) ((from + length) * sr)) continue;
        acc += y * y;
        if (++count == frame)
        {
            level.push_back (10 * std::log10 (acc / frame + 1e-30));
            acc = 0;
            count = 0;
        }
    }
    const double n = (double) level.size();
    double st = 0, sl = 0, stt = 0, stl = 0;
    for (size_t i = 0; i < level.size(); ++i)
    {
        const double t = (double) i * 0.01;
        st += t; sl += level[i]; stt += t * t; stl += t * level[i];
    }
    return (n * stl - st * sl) / (n * stt - st * st);
}
