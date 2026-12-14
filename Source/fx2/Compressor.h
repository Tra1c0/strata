#pragma once

namespace strata::fx2
{
// Feed-forward compressor, stereo-linked, soft knee (6 dB). Gain changes follow attack and release
// in the log domain, so the timing is the same at every level.
class Compressor
{
public:
    void prepare (double sampleRate);
    void set (float thresholdDb, float ratio, float attackMs, float releaseMs, float levelDb);
    void reset() { reductionDb = 0; }
    // Processes one stereo sample in place.
    void tick (float& left, float& right);
    float reduction() const { return reductionDb; } // current gain reduction in dB (>= 0)

private:
    double sr = 48000;
    float threshold = -24, slope = 0.75f, attack = 0, release = 0, makeup = 1, reductionDb = 0;
};
} // namespace strata::fx2
