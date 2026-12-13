#pragma once

#include <vector>

namespace strata::factory
{
// JSON text of the shipped profiles, in parameter-choice order (generated at configure time).
const std::vector<const char*>& sourceJson();
const std::vector<const char*>& targetJson();
} // namespace strata::factory
