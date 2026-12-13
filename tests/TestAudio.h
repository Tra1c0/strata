#pragma once

#include <cstdint>
#include <fstream>
#include <stdexcept>
#include <vector>

#ifndef STRATA_ASSETS_DIR
 #error "STRATA_ASSETS_DIR must point to assets"
#endif

// The CC0 demo phrase: 320000 samples, 48 kHz, mono, 16-bit little-endian.
inline std::vector<float> loadPhrase()
{
    constexpr int frames = 320000;
    std::ifstream file (STRATA_ASSETS_DIR "/phrase.pcm", std::ios::binary);
    std::vector<int16_t> pcm (frames);
    if (! file.read (reinterpret_cast<char*> (pcm.data()), frames * 2))
        throw std::runtime_error ("phrase.pcm missing");
    std::vector<float> out (frames);
    for (int i = 0; i < frames; ++i)
        out[(size_t) i] = pcm[(size_t) i] / 32768.0f;
    return out;
}
