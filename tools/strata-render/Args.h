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
    std::string log;       // JSON file with everything needed to repeat the render
    bool taps = false;     // also write <out>-di/-fx2/-amp/-cab.wav
    int inputChannel = 0;  // 0 = input 1, 1 = input 2
    int preset = 0;
    int block = 128;
    std::vector<std::pair<int, float>> sets; // parameter index, plain value
};

// strata-render <in.wav> <out.wav> [--preset N] [--set <id>=<value>]... [--block N] [--ir <file.wav>] [--capture <file.nam>]
//               [--input 1|2] [--taps] [--log <file.json>]
std::optional<RenderArgs> parseArgs (int argc, const char* const* argv, std::string& error);

inline constexpr const char* usage =
    "usage: strata-render <in.wav> <out.wav> [--preset 0-9] [--set <id>=<value>]... [--block 1-8192] [--ir <file.wav>] [--capture <file.nam>]\n"
    "                     [--input 1|2] [--taps] [--log <file.json>]\n"
    "  --taps  also writes <out>-di.wav, -fx2.wav, -amp.wav and -cab.wav (after FX1, FX2, amp and cab)\n"
    "  --log   writes the input, capture, IR and output hashes and every parameter value as JSON";
} // namespace strata
