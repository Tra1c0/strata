#pragma once

#include "core/IrExchange.h"

#include <cstdint>
#include <vector>

namespace strata
{
// Decodes an uncompressed RIFF/WAVE impulse (mono or stereo, 16/24/32-bit PCM or 32-bit float,
// at most 32 MB) into the prototype's canonical form: mono, 48 kHz, at most 2048 samples, normalised.
// Returns false and leaves the meaning of `out` undefined if the file is unusable.
bool decodeIR (const std::vector<uint8_t>& bytes, Impulse& out);
} // namespace strata
