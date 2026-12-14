#pragma once
// Practice click mixed after the chain: a short sine burst per beat, higher on the first beat
// of a bar. Runs free at its own tempo, or follows the host's beat position while it plays.
#include <algorithm>
#include <cmath>
#include <optional>

namespace strata
{
class Metronome
{
public:
    struct HostPosition
    {
        double ppq = 0;          // beat position at the first sample of the block
        double barStart = 0;     // beat position of the bar that contains it
        int beatsPerBar = 4;
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        reset();
    }

    void reset()
    {
        samplesToBeat = 0;
        beatInBar = 0;
        clickLeft = 0;
    }

    // Adds the click to `left` / `right` (right may be nullptr). `host`: follow the host's beats.
    void render (float* left, float* right, int n, double bpm, float gain, const std::optional<HostPosition>& host)
    {
        bpm = std::clamp (bpm, 20.0, 400.0);
        const double beatSamples = sr * 60.0 / bpm;
        for (int i = 0; i < n; ++i)
        {
            if (host)
            {
                // A beat k starts at this sample if it lies in [now, next).
                const double now = host->ppq + (double) i / beatSamples, next = now + 1.0 / beatSamples;
                const double k = std::ceil (now - 1.0e-9);
                if (k < next - 1.0e-9)
                {
                    const int bar = std::max (1, host->beatsPerBar);
                    const long long position = std::llround (k - host->barStart);
                    trigger (((position % bar) + bar) % bar == 0);
                }
            }
            else
            {
                if (samplesToBeat <= 0)
                {
                    trigger (beatInBar == 0);
                    beatInBar = (beatInBar + 1) % 4;
                    samplesToBeat += beatSamples;
                }
                samplesToBeat -= 1;
            }
            if (clickLeft > 0)
            {
                const double t = (double) (clickLength - clickLeft) / sr;
                const float s = gain * (float) (std::sin (2.0 * 3.141592653589793 * frequency * t) * std::exp (-t / 0.012));
                left[i] += s;
                if (right != nullptr)
                    right[i] += s;
                --clickLeft;
            }
        }
    }

private:
    void trigger (bool accent)
    {
        frequency = accent ? 1760.0 : 1320.0;
        clickLength = (int) (0.045 * sr);
        clickLeft = clickLength;
    }

    double sr = 48000, samplesToBeat = 0, frequency = 1320;
    int beatInBar = 0, clickLength = 0, clickLeft = 0;
};
} // namespace strata
