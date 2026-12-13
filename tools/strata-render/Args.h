#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace strata
{
struct RenderArgs
{
    std::string in, out, ir, capture;
    int preset = 0;
    int block = 128;
    std::vector<std::pair<int, float>> sets; // parameter index, plain value
};

// strata-render <in.wav> <out.wav> [--preset N] [--set <id>=<value>]... [--block N] [--ir <file.wav>] [--capture <file.nam>]
std::optional<RenderArgs> parseArgs (int argc, const char* const* argv, std::string& error);

inline constexpr const char* usage =
    "usage: strata-render <in.wav> <out.wav> [--preset 0-6] [--set <id>=<value>]... [--block 1-8192] [--ir <file.wav>] [--capture <file.nam>]";
} // namespace strata
