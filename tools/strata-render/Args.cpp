#include "Args.h"

#include "core/Params.h"
#include "core/Presets.h"

#include <charconv>
#include <cmath>
#include <cstring>

namespace strata
{
namespace
{
template <typename T>
bool parseNumber (const std::string& text, T& value)
{
    const char* end = text.data() + text.size();
    auto [ptr, ec] = std::from_chars (text.data(), end, value);
    return ec == std::errc() && ptr == end;
}
} // namespace

std::optional<RenderArgs> parseArgs (int argc, const char* const* argv, std::string& error)
{
    RenderArgs args;
    std::vector<std::string> positional;
    for (int i = 1; i < argc; ++i)
    {
        const std::string a = argv[i];
        auto next = [&] () -> std::optional<std::string>
        {
            if (i + 1 >= argc)
            {
                error = a + " needs a value";
                return std::nullopt;
            }
            return std::string (argv[++i]);
        };
        if (a == "--taps")
        {
            args.taps = true;
        }
        else if (a == "--input")
        {
            auto value = next();
            if (! value) return std::nullopt;
            if (*value != "1" && *value != "2") { error = "--input must be 1 or 2"; return std::nullopt; }
            args.inputChannel = *value == "2" ? 1 : 0;
        }
        else if (a == "--preset" || a == "--block")
        {
            auto value = next();
            int number = 0;
            if (! value || ! parseNumber (*value, number))
            {
                if (error.empty()) error = a + " needs a whole number";
                return std::nullopt;
            }
            if (a == "--preset")
            {
                if (number < 0 || number >= ProgramCount) { error = "--preset must be 0 to 9"; return std::nullopt; }
                args.preset = number;
            }
            else
            {
                if (number < 1 || number > 8192) { error = "--block must be 1 to 8192"; return std::nullopt; }
                args.block = number;
            }
        }
        else if (a == "--ir" || a == "--capture" || a == "--log")
        {
            auto value = next();
            if (! value) return std::nullopt;
            (a == "--ir" ? args.ir : a == "--capture" ? args.capture : args.log) = *value;
        }
        else if (a == "--set")
        {
            auto value = next();
            if (! value) return std::nullopt;
            const auto eq = value->find ('=');
            if (eq == std::string::npos) { error = "--set expects <id>=<value>"; return std::nullopt; }
            const auto id = value->substr (0, eq);
            float number = 0;
            if (! parseNumber (value->substr (eq + 1), number) || ! std::isfinite (number))
            {
                error = "--set " + id + ": not a number";
                return std::nullopt;
            }
            int index = -1;
            for (int p = 0; p < Count; ++p)
                if (id == defs[(size_t) p].id)
                    index = p;
            if (index < 0) { error = "--set: unknown parameter '" + id + "'"; return std::nullopt; }
            args.sets.emplace_back (index, number);
        }
        else if (! a.empty() && a[0] == '-')
        {
            error = "unknown option " + a;
            return std::nullopt;
        }
        else
        {
            positional.push_back (a);
        }
    }
    if (positional.size() != 2)
    {
        error = "expected an input and an output file";
        return std::nullopt;
    }
    args.in = positional[0];
    args.out = positional[1];
    return args;
}
} // namespace strata
