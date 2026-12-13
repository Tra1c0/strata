#pragma once

#include <cstdint>

namespace strata
{
// Loops the built-in CC0 demo phrase (48 kHz mono, 16-bit) as a stand-in guitar input.
class DemoLoop
{
public:
    DemoLoop();

    void reset() { position = 0.0; }

    // Writes n samples at `sampleRate`, resampling linearly from 48 kHz.
    void render (float* out, int n, double sampleRate);

private:
    const int16_t* samples = nullptr;
    int length = 0;
    double position = 0.0;
};
} // namespace strata
