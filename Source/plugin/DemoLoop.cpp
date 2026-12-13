#include "plugin/DemoLoop.h"

#include <BinaryData.h>

namespace strata
{
DemoLoop::DemoLoop()
    : samples (reinterpret_cast<const int16_t*> (BinaryData::phrase_pcm)),
      length (BinaryData::phrase_pcmSize / 2)
{
}

void DemoLoop::render (float* out, int n, double sampleRate)
{
    const double step = 48000.0 / sampleRate;
    for (int i = 0; i < n; ++i)
    {
        const int k = (int) position;
        const int next = k + 1 < length ? k + 1 : 0;
        const float frac = (float) (position - k);
        out[i] = ((float) samples[k] + frac * (float) (samples[next] - samples[k])) / 32768.0f;
        position += step;
        if (position >= length)
            position -= length;
    }
}
} // namespace strata
