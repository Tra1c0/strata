#pragma once

#include "core/Params.h"

namespace strata
{
inline constexpr int ProgramCount = 10;

const char* programName (int index);

// Factory sound `index` (0 ... ProgramCount-1). Out-of-range indices return the defaults.
Values preset (int index);
} // namespace strata
