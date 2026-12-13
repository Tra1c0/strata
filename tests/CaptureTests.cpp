#include <NAM/get_dsp.h>

#include <catch2/catch_test_macros.hpp>

#include <filesystem>

namespace
{
std::filesystem::path example (const char* name)
{
    return std::filesystem::path (STRATA_NAM_EXAMPLES) / name;
}
} // namespace

TEST_CASE ("NAM core loads the example LSTM", "[capture]")
{
    auto dsp = nam::get_dsp (example ("lstm.nam"));
    REQUIRE (dsp != nullptr);
    REQUIRE (dsp->GetExpectedSampleRate() > 0);
}
